// arguments — the command line, parsed once into typed values.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace opensu::config {

/// What a stage keeper is started with.
struct StageKeeper {
    std::string report;
    std::int32_t owner{0};
};

struct Arguments {
    /// `--render FILE`: render one frame to FILE and exit.
    std::optional<std::string> renderPath;
    /// `--keyboard`: with `--render`, draw the keyboard's prompts.
    bool keyboardPrompts{false};
    /// `--hidden`: the interactive shell with an unmapped window, no Gamescope session, no pads
    /// and a free control port, for maintainer runs and tests.
    bool hidden{false};
    /// `--session`: openSU is the login session, started by a session entry or the display
    /// manager, rather than an app on a desktop: Gamescope runs top level. The power list then
    /// offers Switch to desktop.
    bool loginSession{false};
    /// `--switch-to-session`: from the desktop, select openSU's login session and log out.
    bool switchToSession{false};
    /// `--steam`: a hidden run starts the Steam client in its mode as an ordinary run does; the
    /// maintainer ends the run with POST /quit so Steam is shut down with it.
    bool steam{false};
    /// `--stage`: a hidden run has the stage its games run on (Linux), so what the shell does to a
    /// game there (its mouse, its picture, its windows) works as in an ordinary run.
    bool stage{false};
    /// `--sound`: a hidden run plays the UI sounds on the default audio device as an ordinary run
    /// does; SDL's and the sound server's environment can route them elsewhere.
    bool sound{false};
    /// `--stage-keeper FILE PID`: the keeper of the stage games run on, which reports its display
    /// to FILE and waits while the openSU of process PID runs (`session::GameStage`).
    std::optional<StageKeeper> stageKeeper;
    /// `--video-coder CODEC`: code pictures for the openSU that started it (`stream/video_coder.hpp`).
    std::optional<std::string> videoCoder;
    /// `--play ID`: play the library's game ID, in the openSU that runs when one does.
    std::optional<std::string> play;
    /// `--add PATH`: add the game, ROM or folder at PATH, in the openSU that runs when one does.
    std::optional<std::string> add;
    /// `--running`: with `--play`, only in an openSU that runs; the exit status says whether one
    /// took it.
    bool onlyRunning{false};
    /// `--check-theme FOLDER`: say what is wrong with the interface theme in FOLDER and exit.
    std::optional<std::string> checkTheme;
    bool help{false};

    /// Whether the shell starts the Steam client: a hidden run only with `--steam`, so a killed
    /// one leaves no Steam behind.
    [[nodiscard]] bool startsSteam() const noexcept {
        return !hidden || steam;
    }

    /// Whether the shell opens the session its games run in: a hidden run only with `--stage`.
    [[nodiscard]] bool opensSession() const noexcept {
        return !hidden || stage;
    }

    /// Whether the shell opens the audio device: a hidden run only with `--sound`.
    [[nodiscard]] bool playsSounds() const noexcept {
        return !hidden || sound;
    }

    [[nodiscard]] static Arguments parse(std::span<const std::string> args);
};

} // namespace opensu::config
