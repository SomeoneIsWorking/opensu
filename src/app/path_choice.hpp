// path_choice — choosing a folder, files, or a name to save under, without a screen: what the
// choice asks, the folder it stands in, what is typed, named and ticked, why an answer is refused,
// and the question before a file is replaced or created. `PathEditor` shows one on the card here;
// `GuestFiles` drives one for the player of a game on another openSU.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "path_card.hpp"
#include "ui/folder_chooser.hpp"

namespace opensu::app {

class PathChoice {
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

    /// Nothing is asked.
    PathChoice() = default;
    explicit PathChoice(Request request);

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
    /// The name to save under, as it stands.
    [[nodiscard]] const std::string& name() const noexcept {
        return name_;
    }
    /// What is ticked of the several that may be, in the order ticked.
    [[nodiscard]] const std::vector<std::filesystem::path>& ticked() const noexcept {
        return ticked_;
    }
    /// The filter in force, by its place in the request's.
    [[nodiscard]] std::size_t filter() const noexcept {
        return filter_;
    }
    /// Why the last path offered was not taken; empty when none was refused.
    [[nodiscard]] const std::string& refusal() const noexcept {
        return refusal_;
    }
    /// What the player is asked before the choice is taken; `confirm` takes it, any other step
    /// leaves it.
    [[nodiscard]] const std::optional<PathCard::Question>& question() const noexcept {
        return question_;
    }
    /// All of it as the card shows it.
    [[nodiscard]] PathCard card() const;
    [[nodiscard]] std::uint64_t version() const noexcept {
        return version_;
    }

    // The steps of `PathCardOwner`.
    void type(std::string text);
    void nameIt(std::string name);
    void paste(const std::string& text);
    void submitTyped();
    void take();
    void pick(const std::filesystem::path& file);
    void tick(const std::filesystem::path& path);
    void filterBy(std::size_t filter);
    /// Goes to the request's place `place`.
    void goTo(std::size_t place);
    void dropChoice();
    void enter(const std::filesystem::path& folder);
    bool up();
    /// Yes to `question`.
    void confirm();

  private:
    /// A step begins: what the last one refused or asked is over.
    void step();
    /// Whether the request takes `path`, else keeps why not.
    [[nodiscard]] bool accepts(const std::filesystem::path& path);
    /// Takes `path` if the request accepts it.
    void choose(const std::filesystem::path& path);
    /// Takes the name in the folder shown, asking before it replaces a file.
    void save();
    /// The name to save under, with the extension it is to have when it has none.
    [[nodiscard]] std::string fileName() const;
    /// Hands `paths` to the request.
    void finish(std::vector<std::filesystem::path> paths);

    Request request_;
    ui::FolderChooser folders_;
    std::string typed_;
    std::string name_;
    std::vector<std::filesystem::path> ticked_;
    std::size_t filter_{};
    std::string refusal_;
    std::optional<PathCard::Question> question_;
    /// What Yes to `question_` takes.
    std::filesystem::path asked_;
    std::uint64_t version_{};
};

} // namespace opensu::app
