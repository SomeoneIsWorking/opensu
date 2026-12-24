// stage_frames: counts the frames a running Gamescope hands a new link, as openSU's stage takes
// them, and checks that a frame held across a change of size keeps its memory. Run by
// tools/stage_frames.py, which starts the Gamescope and the window it shows.

#include <atomic>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <exception>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <variant>

#include <sys/stat.h>

#include "stage_capture.hpp"

namespace {

/// The inode of the DMA-BUF `frame`'s descriptor names; nothing when it names none.
std::optional<ino_t> memoryOf(const opensu::stream::StageFrame& frame) {
    struct stat named{};
    if (::fstat(std::get<gpu2d::DmabufPlane>(frame.picture.luma).fd, &named) != 0) {
        return std::nullopt;
    }
    return named.st_ino;
}

/// The first frame a link hands over, held, and its memory as it came.
class FirstFrame {
  public:
    void take(const opensu::stream::StageFrame& frame) {
        const std::scoped_lock lock{mutex_};
        if (!frame_) {
            frame_ = frame;
            memory_ = memoryOf(frame);
        }
    }
    /// Whether the frame's descriptor still names the memory it came in.
    [[nodiscard]] bool kept() {
        const std::scoped_lock lock{mutex_};
        return frame_ && memory_ && memoryOf(*frame_) == memory_;
    }

  private:
    std::mutex mutex_;
    std::optional<opensu::stream::StageFrame> frame_;
    std::optional<ino_t> memory_;
};

} // namespace

int main(int argc, char** argv) {
    if (argc != 3 || std::string_view{argv[1]} == "--help") {
        std::puts("stage_frames <gamescope socket> <milliseconds>\n"
                  "Links to the Gamescope as openSU's stage does and prints the frames taken, then "
                  "those\n"
                  "taken after asking for another picture size, then 1 when the first frame, held\n"
                  "all along, still has its memory, else 0.");
        return argc == 2 ? 0 : 2;
    }
    const std::string_view wanted{argv[2]};
    int count = 0;
    if (std::from_chars(wanted.data(), wanted.data() + wanted.size(), count).ec != std::errc{}) {
        std::fputs("the milliseconds are not a number\n", stderr);
        return 2;
    }
    const std::chrono::milliseconds each{count};
    try {
        std::atomic<int> frames{0};
        FirstFrame held;
        const auto stage = opensu::stream::StageLink::open(
            argv[1], [&frames, &held](const opensu::stream::StageFrame& frame) {
                held.take(frame);
                ++frames;
            });
        std::this_thread::sleep_for(each);
        const int first = frames.exchange(0);
        stage->ask({.width = 960, .height = 540});
        std::this_thread::sleep_for(each);
        std::printf("%d %d %d\n", first, frames.load(), held.kept() ? 1 : 0);
    } catch (const std::exception& failure) {
        std::fprintf(stderr, "%s\n", failure.what());
        return 1;
    }
    return 0;
}
