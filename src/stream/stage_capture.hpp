// stage_capture — the stage's picture for everything in this process that shows or sends it: the
// shell's own picture of the stage and remote play's host. Gamescope publishes one PipeWire node
// with one output port, whose format and buffers every link to it shares, so the process holds one
// link (`StageLink`) and hands each frame to every subscription. The frames are Gamescope's linear
// NV12 DMA-BUFs, BT.709 full range, which every subscriber takes where they lie, on the GPU: no
// frame is copied or read by the CPU on its way. The link asks Gamescope for the size the newest
// subscription that asks one wants, in place, and for the screen's own size when none does.
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "display/game_display.hpp"
#include "gpu2d/imported_picture.hpp"

namespace opensu::stream {

/// A picture's width and height in pixels; zero for none.
struct PictureSize {
    int width{0};
    int height{0};

    bool operator==(const PictureSize&) const = default;
};

/// A frame's planes in memory: the luma plane, then the interleaved chroma plane at half the size
/// each way, both rows `stride` bytes apart. What an encoder that reads planes takes (the codecs'
/// own tests); the stage hands none out, and `readStagePicture` reads one only for a look.
struct CapturedFrame {
    int width{0};
    int height{0};
    std::size_t stride{0};
    std::span<const std::uint8_t> luma;
    std::span<const std::uint8_t> chroma;
    /// When it arrived, on `wire::nowMicros`'s clock.
    std::uint64_t capturedUs{0};
};

/// One frame as the link hands it over: Gamescope's buffer, which goes back to it once every
/// holder of `picture.owner` let go, and when it arrived, on `wire::nowMicros`'s clock. Its
/// descriptors name that buffer's memory as long as `picture.owner` is held, a renegotiation of the
/// stream in between or not.
struct StageFrame {
    gpu2d::ImportedYcbcr picture;
    std::uint64_t capturedUs{0};
};

/// `picture` on descriptors of its own, its buffer free to go back to Gamescope, which may draw a
/// later frame into it. Nothing when the descriptors cannot be duplicated.
[[nodiscard]] std::optional<gpu2d::ImportedYcbcr>
keepStagePicture(const gpu2d::ImportedYcbcr& picture);

/// `picture`'s planes read by the CPU, handed to `read` during the call: for a look at a frame
/// (the control channel's), never on a frame's way. False when it cannot be mapped.
bool readStagePicture(const gpu2d::ImportedYcbcr& picture,
                      const std::function<void(const CapturedFrame&)>& read);

/// The process's one link to a Gamescope's PipeWire node.
class StageLink {
  public:
    /// Takes each frame, on the link's thread.
    using Hand = std::function<void(const StageFrame&)>;

    StageLink() = default;
    virtual ~StageLink() = default;
    StageLink(const StageLink&) = delete;
    StageLink& operator=(const StageLink&) = delete;
    StageLink(StageLink&&) = delete;
    StageLink& operator=(StageLink&&) = delete;

    /// Asks Gamescope for frames of `size`'s shape, the focused window fitted into them and no
    /// larger either way than the screen; 0 by 0 for the screen's own size. Renegotiates the link
    /// in place; throws `std::runtime_error` when PipeWire refuses.
    virtual void ask(PictureSize size) = 0;

    /// Why this system has no stage to capture; empty where it has.
    [[nodiscard]] static std::string missing();

    /// Links to the node of the Gamescope whose Wayland socket is `gamescopeSocket`, handing its
    /// frames to `hand`; throws `std::runtime_error` saying why it cannot.
    [[nodiscard]] static std::unique_ptr<StageLink>
    open(const std::filesystem::path& gamescopeSocket, Hand hand);
};

class StageCapture {
  public:
    /// Opens a link to the stage of these names; throws `std::runtime_error` when it cannot.
    using Opener = std::function<std::unique_ptr<StageLink>(const display::GameDisplay& stage,
                                                            StageLink::Hand hand)>;

    /// Takes each frame, on the link's thread: the frame left in Gamescope's DMA-BUF, given back
    /// once its `owner` is let go, from any thread. Its descriptors stay open for the call only;
    /// one kept longer goes through `keepStagePicture`.
    using Take = std::function<void(gpu2d::ImportedYcbcr picture, std::uint64_t capturedUs)>;
    /// A subscriber; one of the two is set. `picture` subscribers (the shell's picture) are handed
    /// each frame first, so one that codes it (remote play) does not hold up the shell's picture.
    struct Subscriber {
        Take coded;
        Take picture;
    };

    /// A subscriber's frames, until it is let go; no call reaches the subscriber after that, and
    /// its size ask goes with it.
    class Subscription {
      public:
        Subscription(const Subscription&) = delete;
        Subscription& operator=(const Subscription&) = delete;
        Subscription(Subscription&&) = delete;
        Subscription& operator=(Subscription&&) = delete;
        ~Subscription();

        /// Frames of `size`'s shape from now on (`StageLink::ask`); throws `std::runtime_error`
        /// when the link cannot follow.
        void fit(PictureSize size);

      private:
        friend class StageCapture;
        Subscription(StageCapture& stage, std::uint64_t id) : stage_{stage}, id_{id} {
        }

        StageCapture& stage_;
        std::uint64_t id_;
    };

    /// The stage `display`, whose Wayland socket is in `runtimeDir`.
    StageCapture(std::filesystem::path runtimeDir, display::GameDisplaySource display);
    /// The stage `display`, linked through `open`.
    StageCapture(Opener open, display::GameDisplaySource display);
    ~StageCapture() = default;
    StageCapture(const StageCapture&) = delete;
    StageCapture& operator=(const StageCapture&) = delete;
    StageCapture(StageCapture&&) = delete;
    StageCapture& operator=(StageCapture&&) = delete;

    /// Frames for `subscriber` from now on, the link opened for the first; throws
    /// `std::runtime_error` when the stage cannot be captured. Outlived by this.
    [[nodiscard]] Subscription subscribe(Subscriber subscriber);

    /// Lets go of the link to a stage that ended and, once it is back, opens one for those still
    /// subscribed, at the size they ask. Each turn of the loop.
    void service();

  private:
    using Clock = std::chrono::steady_clock;

    struct Entry {
        std::uint64_t id;
        Subscriber subscriber;
    };

    /// Opens the link at the size asked; throws `std::runtime_error`. Under `mutex_`.
    void link();
    /// Closes a link to a stage that ended.
    void dropEnded();
    void leave(std::uint64_t id) noexcept;
    void fit(std::uint64_t id, PictureSize size);
    /// The size the newest subscription that asks one asks; 0 by 0 for none. Under `mutex_`.
    [[nodiscard]] PictureSize wanted() const;
    /// On the link's thread.
    void hand(const StageFrame& frame);

    Opener open_;
    display::GameDisplaySource display_;
    /// The link and the asks, from any thread; never taken on the link's thread.
    std::mutex mutex_;
    std::unique_ptr<StageLink> link_;
    /// The run of the stage `link_` is to.
    unsigned run_{0};
    /// When a link that could not be opened again is tried next, and whether that was said.
    Clock::time_point nextTry_{};
    bool refused_{false};
    std::map<std::uint64_t, PictureSize> asks_;
    PictureSize asked_;
    std::uint64_t nextId_{0};
    /// The subscribers, taken by the link's thread for each frame.
    std::mutex subscribersMutex_;
    std::vector<Entry> subscribers_;
};

} // namespace opensu::stream
