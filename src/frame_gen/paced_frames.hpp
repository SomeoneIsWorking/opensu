// paced_frames — frame generation for frames that arrive in CPU RGBA, uploaded to the generator's
// device, or as a hardware decoder's NV12 DMA-BUFs, turned into RGBA there (`Nv12Input`); the
// frames between two generated at the times its pacer (`framegen::CFramePacer`) plans, exported as
// DMA-BUFs where the device can (`ExportedImage`) or else read back, and for each present the real
// frame or the generated one it shows. The remote play guest and the runner keep their frames' own
// details beside it, by the real frame's index.
#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "frame_gen/dmabuf_plane.hpp"
#include "frame_gen/exported_image.hpp"
#include "frame_gen/generator_gpu.hpp"
#include "frame_gen/interpolator.hpp"
#include "frame_gen/nv12_input.hpp"
#include "frame_gen/ready_need.hpp"
#include "frame_gen/ready_watch.hpp"
#include "framegen/FramePacer.h"
#include "settings/framegen_settings.hpp"

namespace opensu::frame_gen {

/// Real frames whose images and outputs are kept: the interval shown, the one after, and the next.
inline constexpr std::uint64_t bufferedFrames = 3;

/// A generated frame in a DMA-BUF: one RGBA plane, in GENERAL layout and released to the foreign
/// queue family; `lease` keeps it from being written again until its reader lets go.
struct ExportedPicture {
    DmabufPlane plane;
    std::uint32_t width{0};
    std::uint32_t height{0};
    std::shared_ptr<const void> lease;
};

/// What a present shows: real frame `real`, or, when `generated`, a frame generated before it at
/// `t` between the one before and it, read back into `rgba` or `exported`.
struct Shown {
    std::uint64_t real{0};
    bool generated{false};
    std::span<const std::uint8_t> rgba;
    std::optional<ExportedPicture> exported;
    float t{1.0F};
};

/// Where generated frames go: read back into CPU memory, or exported as DMA-BUFs where the device
/// can, read back where it cannot.
enum class GeneratedOut : std::uint8_t { ReadBack, Dmabuf };

class PacedFrames {
  public:
    /// Frames between real ones made by `generator` on `gpu`, the content's pixels `pixel`, paced
    /// by the game's `settings`, each real frame's first generated frame planned at least as late
    /// as the generator's recent frames took to be ready (`ReadyNeed`).
    PacedFrames(GeneratorDevice& gpu, std::unique_ptr<Interpolator> generator,
                const settings::FrameGenSettings& settings, SourcePixel pixel, GeneratedOut out);
    ~PacedFrames();
    PacedFrames(const PacedFrames&) = delete;
    PacedFrames& operator=(const PacedFrames&) = delete;
    PacedFrames(PacedFrames&&) = delete;
    PacedFrames& operator=(PacedFrames&&) = delete;

    /// A real frame of `width` by `height` in RGBA, ready at `readyNs` and here at `arrivalNs`,
    /// on a display refreshing every `refreshNs`: its index, which `Shown::real` names. A new
    /// size starts a session. Throws `std::runtime_error` when generation fails.
    std::uint64_t add(std::span<const std::uint8_t> rgba, std::uint32_t width, std::uint32_t height,
                      std::uint64_t readyNs, std::uint64_t arrivalNs, std::uint64_t refreshNs);
    /// The same for a picture in DMA-BUFs, read on the GPU; needs `GeneratorDevice::importsDmabuf`.
    std::uint64_t add(const Nv12Picture& picture, std::uint64_t readyNs, std::uint64_t arrivalNs,
                      std::uint64_t refreshNs);
    /// When the pacer plans the next picture of a rate that leaves the display refreshes without
    /// one; 0 where every refresh may have one or the plan is still to come. Nothing before the
    /// next real frame while real ones show as they come.
    [[nodiscard]] std::optional<std::uint64_t> dueNs(std::uint64_t refreshNs) const;
    /// What the present at `nowNs` shows; nothing keeps the one shown but an exported one's lease.
    [[nodiscard]] std::optional<Shown> vblank(std::uint64_t nowNs, std::uint64_t refreshNs);

    /// Whether generated frames are exported as DMA-BUFs rather than read back.
    [[nodiscard]] bool exports() const noexcept {
        return !modifiers_.empty();
    }
    /// Reads generated frames back from the next real frame on, as for a reader that cannot sample
    /// the exported ones.
    void readBack();

    [[nodiscard]] std::uint32_t width() const noexcept {
        return width_;
    }
    [[nodiscard]] std::uint32_t height() const noexcept {
        return height_;
    }
    [[nodiscard]] std::uint32_t maxGenerated() const noexcept {
        return pacer_.GetMaxGeneratedPerFrame();
    }
    [[nodiscard]] std::uint64_t realIn() const noexcept {
        return realIn_;
    }
    [[nodiscard]] std::uint64_t shown() const noexcept {
        return shown_;
    }
    [[nodiscard]] std::uint64_t shownGenerated() const noexcept {
        return shownGenerated_;
    }
    [[nodiscard]] std::uint64_t dropped() const noexcept {
        return pacer_.GetDroppedOutputs();
    }
    [[nodiscard]] std::optional<framegen::PacingState> state() const noexcept {
        return state_;
    }
    /// The counts in one line: real frames in, presents and generated frames shown, outputs
    /// dropped, the pacer's state and the ready time it plans for.
    [[nodiscard]] std::string summary() const;

  private:
    /// The submissions of a real frame's interval's generated images, and the last submission
    /// that uses its slot's image or buffers.
    struct Slot {
        std::vector<std::uint64_t> generated;
        std::uint64_t busy{0};
    };

    [[nodiscard]] std::size_t slotOf(std::uint64_t interval, std::uint32_t generated) const;
    [[nodiscard]] std::optional<std::uint64_t>
    sequenceOf(const framegen::PacedOutput_t& output) const;
    /// An image of output `at` that no picture holds, made when every one is held.
    ExportedImage& freeImage(std::size_t at);
    void begin(std::uint32_t width, std::uint32_t height);
    /// The next real frame's index, its slot free for it; a new size starts a session.
    std::uint64_t enter(std::uint32_t width, std::uint32_t height);
    /// Paces real frame `index`, its slot's image written, and generates what its plan asks.
    std::uint64_t pace(std::uint64_t index, std::chrono::steady_clock::time_point came,
                       std::uint64_t readyNs, std::uint64_t arrivalNs, std::uint64_t refreshNs);

    GeneratorDevice& gpu_;
    std::unique_ptr<Interpolator> generator_;
    framegen::CFramePacer pacer_;
    SourcePixel pixel_;
    std::uint32_t width_{0};
    std::uint32_t height_{0};
    std::vector<std::unique_ptr<GeneratorImage>> sources_;
    std::vector<std::unique_ptr<HostBuffer>> uploads_;
    /// Read back: an image and its buffer per output.
    std::vector<std::unique_ptr<GeneratorImage>> outputs_;
    std::vector<std::unique_ptr<HostBuffer>> readbacks_;
    /// Exported: the modifiers the images may take, the images of each output, and the one each
    /// output was last generated into.
    std::vector<std::uint64_t> modifiers_;
    std::vector<std::vector<std::unique_ptr<ExportedImage>>> exported_;
    std::vector<ExportedImage*> written_;
    /// The next real frame starts a session: the way out changed.
    bool restart_{false};
    /// Made with the first picture in DMA-BUFs.
    std::unique_ptr<Nv12Input> nv12_;
    std::array<Slot, bufferedFrames> slots_{};
    /// Real frames since the session began, the last of them the generator took, and its state.
    std::uint64_t frames_{0};
    std::optional<std::uint64_t> lastAdded_;
    std::optional<framegen::PacingState> state_;
    /// The rate the last plan aimed for; 0 while unknown.
    double targetFps_{0.0};
    ReadyNeed need_;
    std::uint64_t needNs_{0};
    ReadyWatch watch_;
    std::uint64_t realIn_{0};
    std::uint64_t shown_{0};
    std::uint64_t shownGenerated_{0};
};

} // namespace opensu::frame_gen
