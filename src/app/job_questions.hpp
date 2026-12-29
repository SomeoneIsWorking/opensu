// job_questions — what a job asks the player for (`InstallJob::Status::question`), over the shell:
// a choice on a dialog, a file on the folder chooser, a page in openSU's browser. A dialog or
// chooser that something closed unanswered comes back; one whose job ended goes with it. Leaving it
// stops the job.
#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "install_job.hpp"
#include "path_editor.hpp"

namespace opensu::app {

class JobQuestions {
  public:
    struct Hooks {
        /// Where the job stands; nothing before the first.
        std::function<std::optional<InstallJob::Status>()> job;
        std::function<void(std::string text)> answer;
        std::function<void()> cancel;
        /// Whether a question has to wait, as over a running game.
        std::function<bool()> waits;
        /// Opens a page question's page, and gives what it ended with, or nothing once it was left.
        /// Why it cannot, already told to the player; empty when it opened.
        std::function<std::string(const plugin::program::Question& page,
                                  std::function<void(std::optional<std::string>)> ended)>
            openPage;
        /// Closes that page, whose job is over.
        std::function<void()> closePage;
    };

    JobQuestions(gpu2d::ui::Navigator& navigator, PathEditor& paths, audio::SdlSoundPlayer& sounds,
                 std::filesystem::path home, Hooks hooks)
        : navigator_{navigator}, paths_{paths}, sounds_{sounds}, home_{std::move(home)},
          hooks_{std::move(hooks)} {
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
    void showPage(const Question& asked);
    /// Takes down the question shown, whose job is over.
    void withdraw();
    void answer(std::string text);
    void leave();

    gpu2d::ui::Navigator& navigator_;
    PathEditor& paths_;
    audio::SdlSoundPlayer& sounds_;
    std::filesystem::path home_;
    Hooks hooks_;
    std::optional<Question> shown_;
};

} // namespace opensu::app
