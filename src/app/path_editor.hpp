// path_editor — choosing a folder, files, or a name to save under, on the folder chooser card: the
// path field at its top (typed on the on-screen keyboard or a physical one, Submit takes it), the
// name to save under, the button that takes the choice, the choice between file filters, the places
// to go to at once, the entry that drops the setting when the request has one, Up one level, the
// folders to go into and the files to pick. One request at a time: what it is for, where it starts,
// what makes an answer acceptable and what to do with it. An answer that is refused stays on screen
// with the reason on the card, under the field; saving over a file asks first.
#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "system_folder_picker.hpp"
#include "ui/folder_chooser.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

class PathEditor {
  public:
    /// The player's answer.
    struct Choice {
        /// What they chose; empty when they dropped the setting.
        std::vector<std::filesystem::path> paths;
        /// The filter it was left on.
        std::size_t filter{};

        /// The one thing chosen, or nothing when the setting was dropped.
        [[nodiscard]] std::optional<std::filesystem::path> path() const {
            return paths.empty() ? std::nullopt : std::optional{paths.front()};
        }
    };
    /// One of the choices of which files are listed ("Pictures").
    struct Filter {
        std::string name;
        ui::FolderChooser::Accept accepts;
        /// What a name to save under gets when it has no extension; empty for the request's.
        std::string extension{};
    };
    /// A folder the card goes to at once ("Home").
    struct Place {
        std::string name;
        std::filesystem::path folder;
    };
    /// What one choice asks.
    struct Request {
        /// The chooser's title ("Default install folder").
        std::string title;
        /// Who asks, under the title; empty when it is openSU itself.
        std::string note;
        /// Where the chooser opens: the folder now chosen, or where to look first.
        std::filesystem::path start;
        /// The entry that drops the choice ("Follow the default"); empty for none.
        std::string clearLabel;
        /// Why a folder (or file) is refused, or empty when it is fine.
        std::function<std::string(const std::filesystem::path&)> refusal;
        /// When set, a file is chosen, not a folder: the files it accepts are listed to pick.
        ui::FolderChooser::Accept files;
        /// The filters to choose between, in place of `files`, and the one it starts on.
        std::vector<Filter> filters;
        std::size_t filter{};
        /// Several files or folders may be chosen.
        bool several{false};
        /// When set, a file to save is named, starting from this name; the files listed lend
        /// theirs.
        std::optional<std::string> saveAs;
        /// What a name to save under gets when it has no extension; empty for nothing.
        std::string extension;
        /// Asks before a file that exists is saved over, and before one that does not is taken.
        bool asksReplace{true};
        bool asksCreate{false};
        /// Asked on the card even where the OS has a picker, whose answer may not be a path.
        bool onCard{false};
        /// Where the card goes at once; none shows no row for it.
        std::vector<Place> places;
        /// Takes the choice.
        std::function<void(const Choice&)> done;
        /// The player closed the card without one.
        std::function<void()> cancelled;
    };

    PathEditor(gpu2d::ui::Navigator& navigator, const ui::Chrome& chrome,
               audio::SdlSoundPlayer& sounds)
        : navigator_{navigator}, chrome_{chrome}, sounds_{sounds} {
    }

    /// Opens the chooser for `request`; a folder is asked of the OS's own picker where it has one.
    void begin(Request request);
    /// Puts the card back as it stood, after the shell closed its screens under the player.
    void reopen();
    /// Hands the OS picker's answer to the request once the picker closed.
    void poll();
    /// Whether the chooser is up.
    [[nodiscard]] bool active() const;

    // What the card asks.
    [[nodiscard]] const Request& request() const noexcept {
        return request_;
    }
    [[nodiscard]] const ui::FolderChooser& folders() const noexcept {
        return folders_;
    }
    /// The path in the field: the folder shown, or what was typed over it.
    [[nodiscard]] const std::string& typed() const noexcept {
        return typed_;
    }
    void type(std::string text) {
        typed_ = std::move(text);
        refusal_.clear();
    }
    /// The name to save under, as it stands.
    [[nodiscard]] const std::string& name() const noexcept {
        return name_;
    }
    void nameIt(std::string name) {
        name_ = std::move(name);
        refusal_.clear();
    }
    /// What is ticked of the several that may be, in the order ticked.
    [[nodiscard]] const std::vector<std::filesystem::path>& ticked() const noexcept {
        return ticked_;
    }
    /// The filter in force, by its place in the request's.
    [[nodiscard]] std::size_t filter() const noexcept {
        return filter_;
    }
    /// Why the last path offered was not taken, shown on the card; empty when none was refused.
    [[nodiscard]] const std::string& refusal() const noexcept {
        return refusal_;
    }
    /// Whether what stands on the card can be taken: a folder, a name, or something ticked.
    [[nodiscard]] bool takes() const;
    /// The path `text` from the clipboard goes in the field; a folder is shown, a file's folder is
    /// too, and the focus stays on the field for Enter to take it.
    void paste(const std::string& text);
    /// Takes the typed path; a folder, when a file is asked for, is shown instead.
    void submitTyped();
    /// Takes what stands on the card: what is ticked, the name in the folder shown, or that folder.
    void take();
    /// Takes `file`, one of the files listed; where several may be chosen it ticks it or clears
    /// its tick, and where one is saved it lends its name.
    void pick(const std::filesystem::path& file);
    /// Ticks `path`, one of the folders or files listed, or clears its tick.
    void tick(const std::filesystem::path& path);
    /// Lists by the request's filter `filter`.
    void filterBy(std::size_t filter);
    /// Lists the request's places to go to one; the focus stays, a step from the folders there.
    void askPlace();
    /// Drops the setting being chosen.
    void dropChoice();
    /// Shows `folder`, one of the folders listed or a place.
    void enter(const std::filesystem::path& folder);
    /// Goes up a level; reports whether there was one.
    bool up();
    /// Closes the chooser without an answer.
    void cancel();
    /// Closes the chooser for whoever asked and no longer wants an answer: nothing is told.
    void withdraw();

  private:
    /// Takes `path` if the request accepts it, else keeps why not for the card.
    void choose(const std::filesystem::path& path);
    /// Takes the name in the folder shown, asking before it replaces a file.
    void save();
    /// The name to save under, with the extension it is to have when it has none.
    [[nodiscard]] std::string fileName() const;
    /// Closes the card and hands `paths` to the request.
    void finish(std::vector<std::filesystem::path> paths);
    /// Closes the card with iiSU's Close sound.
    void close();
    /// Another folder shows: the field follows it.
    void follow();
    /// The same after a step from the list, and the focus goes to where it lands.
    void shown();

    gpu2d::ui::Navigator& navigator_;
    const ui::Chrome& chrome_;
    audio::SdlSoundPlayer& sounds_;
    Request request_;
    ui::FolderChooser folders_;
    std::string typed_;
    std::string name_;
    std::vector<std::filesystem::path> ticked_;
    std::size_t filter_{};
    std::string refusal_;
    std::unique_ptr<SystemFolderPicker> system_{openSystemFolderPicker()};
    /// The OS picker is up for `request_`.
    bool asking_{false};
};

} // namespace opensu::app
