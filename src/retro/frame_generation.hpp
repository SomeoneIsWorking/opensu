// frame_generation — frame generation in the runner: each frame the core draws in pixels goes to
// the chosen generator on a generator device of its own, scaled up nearest first (Painted Wall's
// `frame_gen::flow` by `frame_gen::flowContentScale`, Lossless's by
// `frame_gen::losslessContentScale`), and each present at the display's refresh shows the real
// frame or one generated before it (`frame_gen::PacedFrames`), drawn through the compositor and
// the player's shaders as a real frame is. A real frame shows one core frame later than without
// it. Built where frame_gen is (Linux, Android); elsewhere `open` says it is not.
#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include "frame_compositor.hpp"
#include "settings/framegen_settings.hpp"

namespace paintedwall::retro {

class FrameGeneration {
  public:
    FrameGeneration() = default;
    virtual ~FrameGeneration() = default;
    FrameGeneration(const FrameGeneration&) = delete;
    FrameGeneration& operator=(const FrameGeneration&) = delete;
    FrameGeneration(FrameGeneration&&) = delete;
    FrameGeneration& operator=(FrameGeneration&&) = delete;

    /// Frame generation by `settings`' generator, paced by `settings`, Lossless's shaders read from
    /// `losslessDll`, its own work on the calling thread counted when `measuring`; nothing with why
    /// when it cannot run here.
    [[nodiscard]] static std::unique_ptr<FrameGeneration>
    open(const settings::FrameGenSettings& settings, const std::filesystem::path& losslessDll,
         bool measuring, std::string& why);

    /// The core's frame in CPU RGBA, drawn at `nowNs` on a display refreshing every `refreshNs`;
    /// false once generation has stopped.
    [[nodiscard]] virtual bool real(const FrameImage& frame, std::uint64_t nowNs,
                                    std::uint64_t refreshNs) = 0;
    /// Waits for the frames generated so far, for a run that shows every one it can (--frame-pngs).
    virtual void settle() = 0;
    /// What the present at `nowNs` shows, its pixels kept until the next real frame; nothing keeps
    /// the one shown.
    [[nodiscard]] virtual std::optional<FrameImage> present(std::uint64_t nowNs,
                                                            std::uint64_t refreshNs) = 0;
    /// Real frames in, presents and generated frames shown, and the pacer's state.
    [[nodiscard]] virtual std::string summary() const = 0;
    /// Its work per real frame and per present while measuring (`[perf]` lines); nothing
    /// otherwise.
    virtual void reportWork() const = 0;
};

} // namespace paintedwall::retro
