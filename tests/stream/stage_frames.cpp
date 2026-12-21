// stage_frames: counts the frames a running Gamescope hands a new link, as openSU's stage takes
// them. Run by tools/stage_frames.py, which starts the Gamescope and the window it shows.

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <string_view>
#include <thread>

#include "stage_capture.hpp"

int main(int argc, char** argv) {
    if (argc != 3 || std::string_view{argv[1]} == "--help") {
        std::puts("stage_frames <gamescope socket> <milliseconds>\n"
                  "Links to the Gamescope as openSU's stage does and prints the frames taken, then "
                  "those\n"
                  "taken after asking for another picture size.");
        return argc == 2 ? 0 : 2;
    }
    const std::chrono::milliseconds each{std::atoi(argv[2])};
    try {
        std::atomic<int> frames{0};
        const auto stage =
            opensu::stream::StageLink::open(argv[1], [&frames](const opensu::stream::StageFrame&) {
                ++frames;
            });
        std::this_thread::sleep_for(each);
        const int first = frames.exchange(0);
        stage->ask({.width = 960, .height = 540});
        std::this_thread::sleep_for(each);
        std::printf("%d %d\n", first, frames.load());
    } catch (const std::exception& failure) {
        std::fprintf(stderr, "%s\n", failure.what());
        return 1;
    }
    return 0;
}
