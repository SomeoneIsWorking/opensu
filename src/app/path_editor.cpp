#include "path_editor.hpp"

#include <algorithm>
#include <memory>
#include <system_error>
#include <utility>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "folder_chooser_screen.hpp"

namespace opensu::app {

bool PathEditor::active() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    return std::ranges::any_of(open, [](const gpu2d::ui::Screen* screen) {
        return dynamic_cast<const FolderChooserScreen*>(screen) != nullptr;
    });
}

void PathEditor::begin(Request request) {
    request_ = std::move(request);
    filter_ = request_.filter < request_.filters.size() ? request_.filter : 0;
    if (!request_.filters.empty()) {
        request_.files = request_.filters[filter_].accepts;
    }
    if (system_ && !request_.onCard && !request_.files && system_->open()) {
        asking_ = true;
        return;
    }
    folders_.open(request_.start, request_.files);
    typed_ = folders_.current().string();
    name_ = request_.saveAs.value_or(std::string{});
    ticked_.clear();
    refusal_.clear();
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<FolderChooserScreen>(*this, chrome_));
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
        request_.done({.paths = {std::filesystem::path{*answer}}});
    }
}

void PathEditor::close() {
    for (const gpu2d::ui::Screen* screen : navigator_.screens()) {
        if (dynamic_cast<const FolderChooserScreen*>(screen) != nullptr) {
            // input-sound.md 3.4 Close: the player dismisses a panel.
            sounds_.play(audio::Effect::Close);
            navigator_.closeFrom(*screen);
            return;
        }
    }
}

void PathEditor::cancel() {
    close();
    if (request_.cancelled) {
        request_.cancelled();
    }
}

void PathEditor::withdraw() {
    close();
}

void PathEditor::finish(std::vector<std::filesystem::path> paths) {
    close();
    request_.done({.paths = std::move(paths), .filter = filter_});
}

void PathEditor::choose(const std::filesystem::path& path) {
    refusal_ = request_.refusal ? request_.refusal(path) : std::string{};
    if (!refusal_.empty()) {
        return;
    }
    std::error_code error;
    if (!request_.asksCreate || std::filesystem::exists(path, error)) {
        finish({path});
        return;
    }
    navigator_.push(gpu2d::ui::confirm("Create " + path.filename().string() + "?",
                                       "There is no file with that name yet.", "Create",
                                       [this, path] {
                                           finish({path});
                                       }));
}

std::string PathEditor::fileName() const {
    const std::string& own =
        request_.filters.empty() ? request_.extension : request_.filters[filter_].extension;
    const std::string& extension = own.empty() ? request_.extension : own;
    return name_.empty() || extension.empty() || std::filesystem::path{name_}.has_extension()
               ? name_
               : name_ + "." + extension;
}

bool PathEditor::takes() const {
    return !request_.files || request_.saveAs || !ticked_.empty();
}

void PathEditor::take() {
    if (request_.saveAs) {
        save();
    } else if (!ticked_.empty()) {
        finish(ticked_);
    } else if (!request_.files) {
        choose(folders_.current());
    }
}

void PathEditor::save() {
    const std::string name = fileName();
    const std::filesystem::path file = folders_.current() / name;
    std::error_code error;
    const auto refuse = [this](std::string why) {
        refusal_ = std::move(why);
    };
    if (name_.empty()) {
        refuse("type a name for the file");
        return;
    }
    if (name_ == "." || name_ == ".." || file.filename() != std::filesystem::path{name}) {
        refuse("that name cannot be used for a file");
        return;
    }
    if (std::filesystem::is_directory(file, error)) {
        refuse("a folder here has that name");
        return;
    }
    if (!request_.asksReplace || !std::filesystem::exists(file, error)) {
        choose(file);
        return;
    }
    refusal_ = request_.refusal ? request_.refusal(file) : std::string{};
    if (!refusal_.empty()) {
        return;
    }
    navigator_.push(gpu2d::ui::confirm("Replace " + name + "?",
                                       "This folder has a file with that name. What is in it now "
                                       "will be lost.",
                                       "Replace", [this, file] {
                                           finish({file});
                                       }));
}

void PathEditor::submitTyped() {
    const std::filesystem::path path = ui::typedPath(typed_);
    std::error_code error;
    if (request_.files && std::filesystem::is_directory(path, error)) {
        enter(path);
        return;
    }
    if (request_.saveAs) {
        if (!std::filesystem::is_directory(path.parent_path(), error)) {
            refusal_ = "that folder does not exist";
            return;
        }
        name_ = path.filename().string();
        folders_.enter(path.parent_path());
        save();
        return;
    }
    choose(path);
}

void PathEditor::paste(const std::string& text) {
    const std::filesystem::path path = ui::typedPath(text);
    std::error_code error;
    const bool folder = std::filesystem::is_directory(path, error);
    if (folder || std::filesystem::is_regular_file(path, error)) {
        folders_.open(folder ? path : path.parent_path(), request_.files);
    }
    typed_ = path.string();
    refusal_.clear();
    navigator_.focus(FolderChooserScreen::fieldId);
}

void PathEditor::pick(const std::filesystem::path& file) {
    if (request_.saveAs) {
        nameIt(file.filename().string());
        navigator_.focus(FolderChooserScreen::useId);
    } else if (request_.several) {
        tick(file);
    } else {
        choose(file);
    }
}

void PathEditor::tick(const std::filesystem::path& path) {
    refusal_ = request_.refusal ? request_.refusal(path) : std::string{};
    if (!refusal_.empty()) {
        return;
    }
    if (const auto held = std::ranges::find(ticked_, path); held != ticked_.end()) {
        ticked_.erase(held);
    } else {
        ticked_.push_back(path);
    }
}

void PathEditor::filterBy(std::size_t filter) {
    if (filter >= request_.filters.size()) {
        return;
    }
    filter_ = filter;
    request_.files = request_.filters[filter].accepts;
    folders_.filter(request_.files);
}

void PathEditor::askPlace() {
    std::vector<std::string> names;
    names.reserve(request_.places.size());
    // None is ticked while the folder shown is none of them.
    std::size_t here = request_.places.size();
    for (const Place& place : request_.places) {
        if (place.folder == folders_.current()) {
            here = names.size();
        }
        names.push_back(place.name);
    }
    navigator_.push(std::make_unique<gpu2d::ui::ChoiceList>(
        "Go to", std::move(names), here, [this](std::size_t picked) {
            folders_.enter(request_.places[picked].folder);
            follow();
        }));
}

void PathEditor::dropChoice() {
    finish({});
}

void PathEditor::enter(const std::filesystem::path& folder) {
    folders_.enter(folder);
    shown();
}

bool PathEditor::up() {
    if (!folders_.up()) {
        return false;
    }
    shown();
    return true;
}

void PathEditor::follow() {
    typed_ = folders_.current().string();
    refusal_.clear();
}

void PathEditor::shown() {
    follow();
    // input-sound.md 3.4 Navigation: a focus move in a list.
    sounds_.play(audio::Effect::Navigation);
    navigator_.focus(FolderChooserScreen::landing(*this));
}

} // namespace opensu::app
