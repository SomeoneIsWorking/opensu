// control_commands — what each control channel command does to the running game, run by the frame
// loop between frames: the state slot saved and loaded, reset, live video settings, Rotate screen,
// the core's
// options listed and changed, the last frame read back, and Save and close, after
// which the game runs no more frames.
#pragma once

#include <memory>
#include <string>
#include <utility>

#include "fileio/frame_record.hpp"

#include "control_server.hpp"
#include "core.hpp"
#include "core_options.hpp"
#include "presenter.hpp"
#include "resume_state.hpp"
#include "save_memory.hpp"
#include "save_state.hpp"
#include "screen_turn.hpp"

namespace opensu::retro {

/// The last image `presenter` showed as PNG; empty with `error` when there is none or it fails.
[[nodiscard]] std::string framePng(Presenter& presenter, std::string& error);

class ControlCommands {
  public:
    struct Parts {
        Core& core;
        SaveState& state;
        SaveMemory& saves;
        ResumeState& resume;
        Presenter& presenter;
        CoreOptions& options;
        ScreenTurn& screen;
        /// Whether the run is a netplay session, whose machines must stay the same.
        bool netplay;
    };

    explicit ControlCommands(Parts parts) : parts_{parts} {
    }

    /// Runs `request` on the game. Frame loop only, between frames.
    [[nodiscard]] ControlAnswer perform(const ControlRequest& request);

    /// Whether Save and close was done: the game waits to be closed, its frames stopped.
    [[nodiscard]] bool suspended() const noexcept {
        return suspended_;
    }

    /// Whether the shell's Guide asks the game to wait for it.
    /// `/quit` came: the frame loop ends.
    [[nodiscard]] bool quitting() const noexcept {
        return quitting_;
    }
    /// Whether a command took the game to another moment since the last call.
    [[nodiscard]] bool takeMoved() noexcept {
        return std::exchange(moved_, false);
    }
    [[nodiscard]] bool held() const noexcept {
        return held_;
    }

    /// Hands the control channel's record the frame just shown, when one is due. Frame loop only,
    /// after each present.
    void recordShown();

  private:
    [[nodiscard]] ControlAnswer suspend();

    [[nodiscard]] ControlAnswer startRecord(const ControlRequest& request);
    [[nodiscard]] ControlAnswer stopRecord();

    Parts parts_;
    std::unique_ptr<fileio::FrameRecord> record_;
    bool suspended_{false};
    bool held_{false};
    bool moved_{false};
    bool quitting_{false};
};

} // namespace opensu::retro
