#include "path_editor.hpp"

#include <optional>
#include <utility>

#include "gpu2d/ui/screen.hpp"

#include "folder_chooser_screen.hpp"

namespace opensu::app {

bool PathEditor::active() const {
    return FolderChooserScreen::openFor(navigator_, *this) != nullptr;
}

void PathEditor::begin(Request request) {
    request.done = [this, done = std::move(request.done)](const Choice& choice) {
        close();
        done(choice);
    };
    const bool folder = !request.onCard && !request.files && request.filters.empty();
    choice_ = PathChoice{std::move(request)};
    ++opened_;
    if (system_ && folder && system_->open()) {
        asking_ = true;
        return;
    }
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    reopen();
}

void PathEditor::reopen() {
    navigator_.push(std::make_unique<FolderChooserScreen>(*this, chrome_));
}

void PathEditor::poll() {
    if (!asking_) {
        return;
    }
    const std::optional<std::string> answer = system_->take();
    if (!answer) {
        return;
    }
    asking_ = false;
    // The OS picker hands back only folders the app was granted, so its answer needs no check.
    if (!answer->empty()) {
        choice_.request().done({.paths = {std::filesystem::path{*answer}}});
    }
}

void PathEditor::close() {
    if (const gpu2d::ui::Screen* screen = FolderChooserScreen::openFor(navigator_, *this)) {
        // input-sound.md 3.4 Close: the player dismisses a panel.
        sounds_.play(audio::Effect::Close);
        navigator_.closeFrom(*screen);
    }
}

void PathEditor::cancel() {
    close();
    if (const auto cancelled = choice_.request().cancelled) {
        cancelled();
    }
}

void PathEditor::withdraw() {
    close();
}

void PathEditor::ask() {
    if (const std::optional<PathCard::Question>& question = choice_.question()) {
        navigator_.push(gpu2d::ui::confirm(question->title, question->text, question->yes, [this] {
            choice_.confirm();
        }));
    }
}

void PathEditor::take() {
    choice_.take();
    ask();
}

void PathEditor::submitTyped() {
    const std::filesystem::path before = choice_.folders().current();
    choice_.submitTyped();
    if (!active()) {
        return;
    }
    if (choice_.folders().current() != before && !choice_.request().saveAs) {
        shown();
    }
    ask();
}

void PathEditor::paste(const std::string& text) {
    choice_.paste(text);
    navigator_.focus(FolderChooserScreen::fieldId);
}

void PathEditor::pick(const std::filesystem::path& file) {
    choice_.pick(file);
    if (choice_.request().saveAs && active()) {
        navigator_.focus(FolderChooserScreen::useId);
    }
    ask();
}

void PathEditor::askPlace() {
    navigator_.push(FolderChooserScreen::placeList(choice_.card(), [this](std::size_t picked) {
        choice_.goTo(picked);
    }));
}

void PathEditor::enter(const std::filesystem::path& folder) {
    choice_.enter(folder);
    shown();
}

bool PathEditor::up() {
    if (!choice_.up()) {
        return false;
    }
    shown();
    return true;
}

void PathEditor::shown() {
    // input-sound.md 3.4 Navigation: a focus move in a list.
    sounds_.play(audio::Effect::Navigation);
    navigator_.focus(FolderChooserScreen::landing(choice_.card()));
}

} // namespace opensu::app
