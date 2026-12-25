// install_questions — what an install asks the player for (`InstallJob::Status::question`), over
// the shell: a choice on a dialog, a file on the folder chooser. One that something closed
// unanswered comes back; one whose install ended goes with it. Leaving it stops the install.
#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "installs.hpp"
#include "path_editor.hpp"

namespace opensu::app {

class InstallQuestions {
  public:
    /// `waits` says whether a question has to wait, as over a running game.
    InstallQuestions(Installs& installs, gpu2d::ui::Navigator& navigator, PathEditor& paths,
                     audio::SdlSoundPlayer& sounds, std::filesystem::path home,
                     std::function<bool()> waits)
        : installs_{installs}, navigator_{navigator}, paths_{paths}, sounds_{sounds},
          home_{std::move(home)}, waits_{std::move(waits)} {
    }

    /// Shows the question there is, or takes down the one that is over. Main loop only.
    void service();

  private:
    using Question = plugin::program::Question;

    [[nodiscard]] const gpu2d::ui::Screen* dialog() const;
    /// Whether the question shown is still on the screen.
    [[nodiscard]] bool up() const;
    void show(const Question& asked, const std::string& title);
    void showChoice(const Question& asked, const std::string& title);
    void showFile(const Question& asked, const std::string& title);
    void answer(std::string text);
    void leave();

    Installs& installs_;
    gpu2d::ui::Navigator& navigator_;
    PathEditor& paths_;
    audio::SdlSoundPlayer& sounds_;
    std::filesystem::path home_;
    std::function<bool()> waits_;
    std::optional<Question> shown_;
};

} // namespace opensu::app
