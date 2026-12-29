#include "path_choice.hpp"

#include <algorithm>
#include <system_error>
#include <utility>

namespace opensu::app {

namespace fs = std::filesystem;

PathChoice::PathChoice(Request request) : request_{std::move(request)} {
    filter_ = request_.filter < request_.filters.size() ? request_.filter : 0;
    if (!request_.filters.empty()) {
        request_.files = request_.filters[filter_].accepts;
    }
    folders_.open(request_.start, request_.files);
    typed_ = folders_.current().string();
    name_ = request_.saveAs.value_or(std::string{});
}

PathCard PathChoice::card() const {
    PathCard out{.title = request_.title,
                 .note = request_.note,
                 .files = static_cast<bool>(request_.files),
                 .saves = request_.saveAs.has_value(),
                 .several = request_.several,
                 .drop = request_.clearLabel,
                 .folder = folders_.current().string(),
                 .hasParent = folders_.hasParent(),
                 .problem = folders_.problem(),
                 .typed = typed_,
                 .name = name_,
                 .refusal = refusal_,
                 .folders = {},
                 .listed = {},
                 .ticked = {},
                 .filters = {},
                 .filter = filter_,
                 .places = {},
                 .question = question_};
    for (const ui::FolderEntry& entry : folders_.folders()) {
        out.folders.push_back({.name = entry.name, .path = entry.path.string()});
    }
    for (const ui::FolderEntry& entry : folders_.files()) {
        out.listed.push_back({.name = entry.name, .path = entry.path.string()});
    }
    for (const fs::path& path : ticked_) {
        out.ticked.push_back(path.string());
    }
    for (const Filter& filter : request_.filters) {
        out.filters.push_back(filter.name);
    }
    for (const Place& place : request_.places) {
        out.places.push_back({.name = place.name, .path = place.folder.string()});
    }
    return out;
}

void PathChoice::step() {
    refusal_.clear();
    question_.reset();
    ++version_;
}

void PathChoice::type(std::string text) {
    step();
    typed_ = std::move(text);
}

void PathChoice::nameIt(std::string name) {
    step();
    name_ = std::move(name);
}

bool PathChoice::accepts(const fs::path& path) {
    refusal_ = request_.refusal ? request_.refusal(path) : std::string{};
    return refusal_.empty();
}

void PathChoice::finish(std::vector<fs::path> paths) {
    // Whoever takes it may ask for the next choice at once, in this one's place.
    const auto done = request_.done;
    done({.paths = std::move(paths), .filter = filter_});
}

void PathChoice::choose(const fs::path& path) {
    if (!accepts(path)) {
        return;
    }
    std::error_code error;
    if (!request_.asksCreate || fs::exists(path, error)) {
        finish({path});
        return;
    }
    asked_ = path;
    question_ = PathCard::Question{.title = "Create " + path.filename().string() + "?",
                                   .text = "There is no file with that name yet.",
                                   .yes = "Create"};
}

std::string PathChoice::fileName() const {
    const std::string& own =
        request_.filters.empty() ? request_.extension : request_.filters[filter_].extension;
    const std::string& extension = own.empty() ? request_.extension : own;
    return name_.empty() || extension.empty() || fs::path{name_}.has_extension()
               ? name_
               : name_ + "." + extension;
}

void PathChoice::take() {
    step();
    if (request_.saveAs) {
        save();
    } else if (!ticked_.empty()) {
        finish(ticked_);
    } else if (!request_.files) {
        choose(folders_.current());
    }
}

void PathChoice::save() {
    const std::string name = fileName();
    const fs::path file = folders_.current() / name;
    std::error_code error;
    if (name_.empty()) {
        refusal_ = "type a name for the file";
        return;
    }
    if (name_ == "." || name_ == ".." || file.filename() != fs::path{name}) {
        refusal_ = "that name cannot be used for a file";
        return;
    }
    if (fs::is_directory(file, error)) {
        refusal_ = "a folder here has that name";
        return;
    }
    if (!request_.asksReplace || !fs::exists(file, error)) {
        choose(file);
        return;
    }
    if (!accepts(file)) {
        return;
    }
    asked_ = file;
    question_ = PathCard::Question{.title = "Replace " + name + "?",
                                   .text = "This folder has a file with that name. What is in it "
                                           "now will be lost.",
                                   .yes = "Replace"};
}

void PathChoice::confirm() {
    if (!question_) {
        return;
    }
    step();
    finish({asked_});
}

void PathChoice::submitTyped() {
    step();
    const fs::path path = ui::typedPath(typed_);
    std::error_code error;
    if (request_.files && fs::is_directory(path, error)) {
        enter(path);
        return;
    }
    if (request_.saveAs) {
        if (!fs::is_directory(path.parent_path(), error)) {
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

void PathChoice::paste(const std::string& text) {
    step();
    const fs::path path = ui::typedPath(text);
    std::error_code error;
    const bool folder = fs::is_directory(path, error);
    if (folder || fs::is_regular_file(path, error)) {
        folders_.open(folder ? path : path.parent_path(), request_.files);
    }
    typed_ = path.string();
}

void PathChoice::pick(const fs::path& file) {
    if (request_.saveAs) {
        nameIt(file.filename().string());
    } else if (request_.several) {
        tick(file);
    } else {
        step();
        choose(file);
    }
}

void PathChoice::tick(const fs::path& path) {
    step();
    if (!accepts(path)) {
        return;
    }
    if (const auto held = std::ranges::find(ticked_, path); held != ticked_.end()) {
        ticked_.erase(held);
    } else {
        ticked_.push_back(path);
    }
}

void PathChoice::filterBy(std::size_t filter) {
    if (filter >= request_.filters.size()) {
        return;
    }
    step();
    filter_ = filter;
    request_.files = request_.filters[filter].accepts;
    folders_.filter(request_.files);
}

void PathChoice::goTo(std::size_t place) {
    if (place < request_.places.size()) {
        enter(request_.places[place].folder);
    }
}

void PathChoice::dropChoice() {
    step();
    finish({});
}

void PathChoice::enter(const fs::path& folder) {
    step();
    folders_.enter(folder);
    typed_ = folders_.current().string();
}

bool PathChoice::up() {
    if (!folders_.up()) {
        return false;
    }
    step();
    typed_ = folders_.current().string();
    return true;
}

} // namespace opensu::app
