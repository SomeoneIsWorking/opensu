// sections — the dock's places.
//
// iiSU's primary navigation (navigation.md §1) cycles its sections with L1 and R1 and wraps.
// opensu has Home, the games installed here, and Library, every launcher, console and store
// library, then a tab for each of the player's folders shown as one (Favourites from the start).
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::library {

/// What a dock tab shows (iiSU `tg3`: Home, Roms), and a player's folder as a tab.
enum class Section : std::uint8_t {
    Home,
    Library,
    Folder,
};

/// One tab of the dock: Home, Library, or the player's folder `folder`.
struct Tab {
    Section section{Section::Home};
    /// The folder's id for a `Folder` tab; empty otherwise.
    std::string folder{};

    bool operator==(const Tab&) const = default;
};

/// The section as the control channel and the settings file spell it: "home", "library",
/// "folder".
[[nodiscard]] std::string_view key(Section section) noexcept;

/// The section as the player reads it: "Home", "Library"; empty for a folder, named by its own.
[[nodiscard]] std::string_view label(Section section) noexcept;

/// The tab as the control channel spells it: "home", "library", "folder:<id>".
[[nodiscard]] std::string key(const Tab& tab);

/// The dock's tabs, which is showing, and L1 and R1 moving between them (iiSU `jk2` case 16).
class Sections {
  public:
    [[nodiscard]] const Tab& active() const noexcept {
        return tabs_[active_];
    }
    [[nodiscard]] std::size_t activeIndex() const noexcept {
        return active_;
    }
    /// Home, Library, then the folder tabs in the order they were made tabs.
    [[nodiscard]] const std::vector<Tab>& tabs() const noexcept {
        return tabs_;
    }

    /// Makes the folder tabs `folders`, in order, after Home and Library. The active tab stays
    /// active; when its folder is no longer a tab, Library is. Gives whether the active tab
    /// changed.
    bool setFolders(const std::vector<std::string>& folders);

    /// Moves `delta` tabs along the dock, wrapping at both ends, and returns the new one.
    const Tab& cycle(int delta) noexcept;

    /// How many steps along the dock lead from the active tab to `to`, forwards and wrapping;
    /// `cycle` takes it. 0 when `to` is no tab.
    [[nodiscard]] int stepsTo(const Tab& to) const noexcept;

    /// Whether a step of `by` from the active tab passes the tabs' end.
    [[nodiscard]] bool atEnd(int by) const noexcept {
        return by > 0 ? active_ + 1 == tabs_.size() : active_ == 0;
    }

  private:
    std::vector<Tab> tabs_{Tab{Section::Home}, Tab{Section::Library}};
    std::size_t active_{0};
};

} // namespace opensu::library
