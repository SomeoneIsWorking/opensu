#include "job_questions.hpp"

#include <algorithm>
#include <memory>
#include <system_error>
#include <utility>
#include <vector>

#include "gpu2d/ui/screen.hpp"
#include "library/text_fold.hpp"

namespace opensu::app {
namespace {

/// A question's dialog, told apart from others on the stack by whose it is.
class AskDialog final : public gpu2d::ui::Dialog {
  public:
    AskDialog(const JobQuestions& owner, std::string title, std::string text,
              std::vector<Choice> choices)
        : Dialog{std::move(title), std::move(text), std::move(choices)}, owner_{&owner} {
    }
    [[nodiscard]] bool of(const JobQuestions& owner) const noexcept {
        return owner_ == &owner;
    }

  private:
    const JobQuestions* owner_;
};

} // namespace

const gpu2d::ui::Screen* JobQuestions::dialog() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    const auto found = std::ranges::find_if(open, [this](const gpu2d::ui::Screen* screen) {
        const auto* ask = dynamic_cast<const AskDialog*>(screen);
        return ask != nullptr && ask->of(*this);
    });
    return found == open.end() ? nullptr : *found;
}

bool JobQuestions::up() const {
    if (!shown_) {
        return false;
    }
    switch (shown_->kind) {
    case Question::Kind::File:
        return paths_.active();
    case Question::Kind::Page:
        // Its end answers or leaves the question.
        return true;
    case Question::Kind::Choice:
        break;
    }
    return dialog() != nullptr;
}

void JobQuestions::withdraw() {
    // Forgotten first, as a page closed here tells of its end.
    const std::optional<Question> over = std::exchange(shown_, std::nullopt);
    if (!over) {
        return;
    }
    if (over->kind == Question::Kind::File) {
        paths_.withdraw();
    } else if (over->kind == Question::Kind::Page) {
        hooks_.closePage();
    } else if (const gpu2d::ui::Screen* open = dialog()) {
        navigator_.closeFrom(*open);
    }
}

void JobQuestions::service() {
    const std::optional<InstallJob::Status> job = hooks_.job();
    const Question* asked = nullptr;
    std::string title;
    if (job && job->phase == InstallJob::Phase::Question && job->question) {
        asked = &*job->question;
        title = job->title;
    }
    if (shown_ && (asked == nullptr || *asked != *shown_)) {
        withdraw();
    }
    if (asked != nullptr && !hooks_.waits() && !up()) {
        show(*asked, title);
    }
}

void JobQuestions::show(const Question& asked, const std::string& title) {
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
    } else if (asked.kind == Question::Kind::Page) {
        showPage(asked);
    } else {
        showChoice(asked, title);
    }
}

void JobQuestions::showChoice(const Question& asked, const std::string& title) {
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
    navigator_.push(std::make_unique<AskDialog>(*this, title, asked.text, std::move(choices)));
}

void JobQuestions::showFile(const Question& asked, const std::string& title) {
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

void JobQuestions::showPage(const Question& asked) {
    const std::string failure = hooks_.openPage(asked, [this](std::optional<std::string> ended) {
        if (!shown_) {
            return;
        }
        if (ended) {
            answer(std::move(*ended));
        } else if (shown_->end.empty()) {
            // Closing it is how such a page is over.
            answer({});
        } else {
            leave();
        }
    });
    if (!failure.empty()) {
        leave();
    }
}

void JobQuestions::answer(std::string text) {
    shown_.reset();
    hooks_.answer(std::move(text));
}

void JobQuestions::leave() {
    shown_.reset();
    hooks_.cancel();
}

} // namespace opensu::app
