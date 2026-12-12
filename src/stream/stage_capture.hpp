// stage_capture — the stage's picture for everything in this process that shows or sends it: the
// shell's own picture of the stage and remote play's host. Gamescope publishes one PipeWire node
// with one output port, whose format and buffers every link to it shares, so the process holds one
// link (`StageLink`) and hands each frame to every subscription. The frames are Gamescope's linear
// NV12 DMA-BUFs, BT.709 full range; a subscriber reads them as planes mapped for the CPU or takes
// the buffer itself. The link asks Gamescope for the size the newest subscription that asks one
// wants, in place, and for the screen's own size when none does.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <vector>

#include "gpu2d/dmabuf_picture.hpp"

namespace opensu::stream {

/// A picture's width and height in pixels; zero for none.
struct PictureSize {
    int width{0};
    int height{0};

    bool operator==(const PictureSize&) const = default;
};

/// One frame as Gamescope composed it: the luma plane, then the interleaved chroma plane at half
/// the size each way, both rows `stride` bytes apart.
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
/// holder of `picture.owner` let go, and the same buffer's planes mapped for the CPU, readable
/// only during the hand-over (empty when the buffer could not be mapped).
struct StageFrame {
    gpu2d::DmabufYcbcr picture;
    CapturedFrame planes;
};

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

    /// Whether a subscriber reads the frames' planes on the CPU (remote play's encoder). Without
    /// one the link hands over the DMA-BUF alone: making a 4K frame readable for the CPU syncs the
    /// buffer every frame (`DMA_BUF_IOCTL_SYNC`, a wait for Gamescope's write) for nothing.
    void readPlanes(bool read) noexcept {
        readPlanes_.store(read, std::memory_order_relaxed);
    }
    [[nodiscard]] bool readsPlanes() const noexcept {
        return readPlanes_.load(std::memory_order_relaxed);
    }

    /// Why this system has no stage to capture; empty where it has.
    [[nodiscard]] static std::string missing();

    /// Links to the node of the Gamescope whose Wayland socket is `gamescopeSocket`, handing its
    /// frames to `hand`; throws `std::runtime_error` saying why it cannot.
    [[nodiscard]] static std::unique_ptr<StageLink>
    open(const std::filesystem::path& gamescopeSocket, Hand hand);

  private:
    std::atomic<bool> readPlanes_{false};
};

class StageCapture {
  public:
    /// Opens the link when the first subscription comes.
    using Opener = std::function<std::unique_ptr<StageLink>(StageLink::Hand)>;

    /// What a subscriber takes each frame in, on the link's thread; one of the two is set. Picture
    /// subscribers are handed each frame first, so one that codes does not hold up the shell's
    /// picture.
    struct Subscriber {
        /// The frame's planes, readable only during the call.
        std::function<void(const CapturedFrame&)> frame;
        /// The frame left in Gamescope's DMA-BUF, given back once its `owner` is let go, from any
        /// thread.
        std::function<void(gpu2d::DmabufYcbcr picture, std::uint64_t capturedUs)> picture;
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

    /// The stage whose Gamescope's Wayland socket is `gamescopeSocket`.
    explicit StageCapture(const std::filesystem::path& gamescopeSocket);
    /// A stage linked through `open`.
    explicit StageCapture(Opener open);
    ~StageCapture() = default;
    StageCapture(const StageCapture&) = delete;
    StageCapture& operator=(const StageCapture&) = delete;
    StageCapture(StageCapture&&) = delete;
    StageCapture& operator=(StageCapture&&) = delete;

    /// Frames for `subscriber` from now on, the link opened for the first; throws
    /// `std::runtime_error` when the stage cannot be captured. Outlived by this.
    [[nodiscard]] Subscription subscribe(Subscriber subscriber);

  private:
    struct Entry {
        std::uint64_t id;
        Subscriber subscriber;
    };

    void leave(std::uint64_t id) noexcept;
    /// Tells the link whether any subscriber takes planes (`StageLink::readPlanes`).
    void syncReaders();
    void fit(std::uint64_t id, PictureSize size);
    /// The size the newest subscription that asks one asks; 0 by 0 for none. Under `mutex_`.
    [[nodiscard]] PictureSize wanted() const;
    /// On the link's thread.
    void hand(const StageFrame& frame);

    Opener open_;
    /// The link and the asks, from any thread; never taken on the link's thread.
    std::mutex mutex_;
    std::unique_ptr<StageLink> link_;
    std::map<std::uint64_t, PictureSize> asks_;
    PictureSize asked_;
    std::uint64_t nextId_{0};
    /// The subscribers, taken by the link's thread for each frame.
    std::mutex subscribersMutex_;
    std::vector<Entry> subscribers_;
};

} // namespace opensu::stream
