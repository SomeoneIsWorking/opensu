#include "file_request_controller.hpp"

#include <algorithm>
#include <system_error>
#include <utility>

#include "settings/install_folders.hpp"

namespace opensu::app {
namespace {

namespace fs = std::filesystem;
using host::FileRequest;
using Kind = FileRequest::Kind;

std::string titleOf(const FileRequest& request) {
    if (!request.title.empty()) {
        return request.title;
    }
    switch (request.kind) {
    case Kind::Folder:
        return request.several ? "Choose folders" : "Choose a folder";
    case Kind::Save:
        return "Save a file";
    case Kind::SaveInto:
        return "Choose a folder to save in";
    case Kind::Open:
        break;
    }
    return request.several ? "Choose files" : "Choose a file";
}

std::string noteOf(const FileRequest& request,
                   const std::optional<FileRequestController::Asker>& asker) {
    const std::string who = asker ? asker->title : "A program";
    switch (request.kind) {
    case Kind::Folder:
        return who + (request.several ? " asks for folders" : " asks for a folder");
    case Kind::Save:
        return who + " asks where to save a file";
    case Kind::SaveInto:
        return who + " asks where to save " +
               (request.names.size() == 1 ? request.names.front()
                                          : std::to_string(request.names.size()) + " files");
    case Kind::Open:
        break;
    }
    return who + (request.several ? " asks for files" : " asks for a file");
}

std::string fileRefusal(const fs::path& file, bool mustExist) {
    std::error_code error;
    if (mustExist) {
        return fs::exists(file, error) ? std::string{} : "that file does not exist";
    }
    return fs::is_directory(file.parent_path(), error) ? std::string{}
                                                       : "that folder does not exist";
}

/// Whether a Windows program can open a file called `name`.
bool windowsName(const std::string& name) {
    return name.find_first_of("<>:\"|?*\\") == std::string::npos && !name.ends_with('.') &&
           !name.ends_with(' ');
}

/// `name` in `folder`, numbered when a file there has it already ("photo (2).png").
fs::path freeName(const fs::path& folder, const fs::path& name) {
    fs::path out = folder / name;
    std::error_code error;
    for (int number = 2; fs::exists(out, error); ++number) {
        out = folder / (name.stem().string() + " (" + std::to_string(number) + ")" +
                        name.extension().string());
    }
    return out;
}

} // namespace

const FileRequest* FileRequestController::shown() const {
    if (!shown_) {
        return nullptr;
    }
    const std::vector<FileRequest>& pending = requests_.pending();
    const auto held = std::ranges::find(pending, *shown_, &FileRequest::id);
    return held == pending.end() ? nullptr : &*held;
}

std::size_t FileRequestController::waiting() const {
    return requests_.pending().size() - (shown() == nullptr ? 0 : 1);
}

std::string FileRequestController::playerOf(const FileRequest& request) const {
    return byGame_ && !guests_.refused(request.id) ? playedFrom_() : std::string{};
}

void FileRequestController::withdraw() {
    if (there_.empty()) {
        paths_.withdraw();
    } else {
        guests_.withdraw();
    }
}

void FileRequestController::takeAnswer() {
    const std::optional<GuestFiles::Outcome> outcome = guests_.outcome();
    if (!outcome) {
        return;
    }
    if (outcome->choice) {
        answer(*outcome->choice);
    } else if (const std::optional<std::uint64_t> id = std::exchange(shown_, std::nullopt)) {
        requests_.cancel(*id);
    }
}

void FileRequestController::service() {
    requests_.service();
    if (shown_ && shown() == nullptr) {
        shown_.reset();
        withdraw();
    }
    if (shown_ && !there_.empty()) {
        takeAnswer();
    }
    if (const FileRequest* request = shown(); request != nullptr && playerOf(*request) != there_) {
        withdraw();
        show(*request);
    }
    if (shown_ && there_.empty() && !paths_.active()) {
        // The shell closed its screens, as it does when the game's window comes up.
        paths_.reopen();
    }
    if (!shown_ && !requests_.pending().empty() && !paths_.active()) {
        show(requests_.pending().front());
    }
    guests_.service();
}

void FileRequestController::show(const FileRequest& request) {
    const std::optional<Asker> asker =
        request.process == 0 ? std::nullopt : askerOf_(request.process);
    PathEditor::Request card;
    card.title = titleOf(request);
    card.note = noteOf(request, asker);
    card.start = !request.folder.empty()           ? request.folder
                 : asker && !asker->folder.empty() ? asker->folder
                                                   : places_.home;
    card.several = request.several;
    card.onCard = true;
    card.places = placesFor(asker);
    const bool files = request.kind == Kind::Open || request.kind == Kind::Save;
    if (files) {
        card.files = [](const fs::path&) {
            return true;
        };
        for (const FileRequest::Filter& filter : request.filters) {
            card.filters.push_back(
                {.name = filter.name, .accepts = filter.accepts, .extension = filter.extension});
        }
        card.filter = request.filter;
    }
    switch (request.kind) {
    case Kind::Open:
        card.refusal = [mustExist = request.mustExist](const fs::path& file) {
            return fileRefusal(file, mustExist);
        };
        card.asksCreate = request.asksCreate;
        break;
    case Kind::Folder:
        card.refusal = [](const fs::path& folder) {
            return settings::refusal(folder, settings::Need::Read);
        };
        break;
    case Kind::Save:
        card.saveAs = request.name;
        card.extension = request.extension;
        card.asksReplace = request.asksReplace;
        card.refusal = [windowsNames = request.windowsNames](const fs::path& file) {
            return windowsNames && !windowsName(file.filename().string())
                       ? "Windows cannot use that name for a file"
                       : settings::refusal(file.parent_path(), settings::Need::Write);
        };
        break;
    case Kind::SaveInto:
        card.refusal = [](const fs::path& folder) {
            return settings::refusal(folder, settings::Need::Write);
        };
        break;
    }
    card.done = [this](const PathEditor::Choice& choice) {
        answer(choice);
    };
    card.cancelled = [this] {
        if (shown_) {
            requests_.cancel(*std::exchange(shown_, std::nullopt));
        }
    };
    shown_ = request.id;
    byGame_ = asker.has_value();
    there_ = playerOf(request);
    if (there_.empty()) {
        paths_.begin(std::move(card));
    } else {
        guests_.begin(there_, request.id, std::move(card));
    }
}

std::vector<PathEditor::Place>
FileRequestController::placesFor(const std::optional<Asker>& asker) const {
    std::vector<PathEditor::Place> out;
    if (asker && !asker->folder.empty()) {
        out.push_back({.name = asker->title + "'s folder", .folder = asker->folder});
    }
    out.push_back({.name = "Home", .folder = places_.home});
    for (const fs::path& mounts : places_.mountDirs) {
        std::error_code error;
        for (const fs::directory_entry& drive : fs::directory_iterator{mounts, error}) {
            // A mount point with nothing in it holds no drive now.
            std::error_code unread;
            if (drive.is_directory(unread) && !fs::is_empty(drive.path(), unread) && !unread) {
                out.push_back({.name = drive.path().filename().string(), .folder = drive.path()});
            }
        }
    }
    return out;
}

void FileRequestController::answer(const PathEditor::Choice& choice) {
    const FileRequest* request = shown();
    if (request == nullptr) {
        return;
    }
    host::FileChoice out{.paths = choice.paths, .filter = choice.filter};
    if (request->kind == Kind::SaveInto && !choice.paths.empty()) {
        out.paths.clear();
        for (const std::string& name : request->names) {
            out.paths.push_back(freeName(choice.paths.front(), name));
        }
    }
    shown_.reset();
    requests_.choose(request->id, out);
}

} // namespace opensu::app
