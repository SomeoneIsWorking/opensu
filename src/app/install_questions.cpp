#include "install_questions.hpp"

#include <algorithm>
#include <memory>
#include <system_error>
#include <utility>
#include <vector>

#include "gpu2d/ui/screen.hpp"
#include "library/text_fold.hpp"

namespace opensu::app {
namespace {

/// The question's dialog, told apart from others on the stack.
class AskDialog final : public gpu2d::ui::Dialog {
  public:
    using Dialog::Dialog;
};

} // namespace

const gpu2d::ui::Screen* InstallQuestions::dialog() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    const auto found = std::ranges::find_if(open, [](const gpu2d::ui::Screen* screen) {
        return dynamic_cast<const AskDialog*>(screen) != nullptr;
    });
    return found == open.end() ? nullptr : *found;
}

bool InstallQuestions::up() const {
    return shown_ && (shown_->kind == Question::Kind::File ? paths_.active() : dialog() != nullptr);
}

void InstallQuestions::service() {
    const std::optional<Installs::Status> status = installs_.status();
    const Question* asked = nullptr;
    std::string title;
    if (status && status->job.phase == InstallJob::Phase::Question && status->job.question) {
        asked = &*status->job.question;
        title = status->job.title;
    }
    if (shown_ && (asked == nullptr || *asked != *shown_)) {
        // Its install ended.
        if (shown_->kind == Question::Kind::File) {
            paths_.withdraw();
        } else if (const gpu2d::ui::Screen* open = dialog()) {
            navigator_.closeFrom(*open);
        }
        shown_.reset();
    }
    if (asked != nullptr && !waits_() && !up()) {
        show(*asked, title);
    }
}

void InstallQuestions::show(const Question& asked, const std::string& title) {
    const bool file = asked.kind == Question::Kind::File;
    if (file && shown_) {
        // The shell closed its screens, as it does when a game comes up.
        paths_.reopen();
        return;
    }
    if (file && paths_.active()) {
        // The chooser is up for something else.
        return;
    }
    shown_ = asked;
    if (file) {
        showFile(asked, title);
    } else {
        showChoice(asked, title);
    }
}

void InstallQuestions::showChoice(const Question& asked, const std::string& title) {
    std::vector<gpu2d::ui::Dialog::Choice> choices;
    choices.reserve(asked.choices.size() + 1);
    for (const Question::Choice& choice : asked.choices) {
        choices.push_back(
            {choice.label,
             [this, id = choice.id] {
                 answer(id);
             },
             choices.empty() ? gpu2d::ui::ButtonKind::Primary : gpu2d::ui::ButtonKind::Normal});
    }
    choices.push_back({"Cancel",
                       [this] {
                           leave();
                       },
                       gpu2d::ui::ButtonKind::Normal, true});
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<AskDialog>(title, asked.text, std::move(choices)));
}

void InstallQuestions::showFile(const Question& asked, const std::string& title) {
    PathEditor::Request card;
    card.title = title;
    card.note = asked.text;
    card.start = home_;
    card.onCard = true;
    card.files = [extensions = asked.extensions](const std::filesystem::path& file) {
        const std::string extension = library::foldText(file.extension().string());
        return extensions.empty() ||
               (extension.starts_with('.') &&
                std::ranges::find(extensions, extension.substr(1)) != extensions.end());
    };
    card.refusal = [](const std::filesystem::path& file) {
        std::error_code error;
        return std::filesystem::is_regular_file(file, error)
                   ? std::string{}
                   : std::string{"that file does not exist"};
    };
    card.done = [this](const PathEditor::Choice& choice) {
        if (const std::optional<std::filesystem::path> file = choice.path()) {
            answer(file->string());
        }
    };
    card.cancelled = [this] {
        leave();
    };
    paths_.begin(std::move(card));
}

void InstallQuestions::answer(std::string text) {
    shown_.reset();
    installs_.answer(std::move(text));
}

void InstallQuestions::leave() {
    shown_.reset();
    installs_.cancel();
}

} // namespace opensu::app
