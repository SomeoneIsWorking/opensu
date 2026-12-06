// icon_catalogue — the shipped icons by name, which file under the assets folder each is, and
// which one marks a store, a library of the player's own games or a dock section. `vector_icon`
// draws them.
#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include "library/game.hpp"
#include "library/sections.hpp"

namespace paintedwall::ui {

enum class Icon : std::uint8_t {
    Steam,
    Epic,
    Gog,
    Linux,
    Wine,
    AppImage,
    Libretro,
    DuckStation,
    Pcsx2,
    Home,
    HomeSelected,
    Library,
    LibrarySelected,
    Downloads,
    Windows,
    MacOs,
    Stream,
    /// Quick settings' tab icons, and its "+" tab.
    QuickSliders,
    QuickSound,
    QuickBrightness,
    QuickPower,
    QuickDisplay,
    QuickGamepad,
    QuickMoon,
    QuickStar,
    QuickNetwork,
    QuickPlus,
    QuickPlay,
    /// Menu rows' icons, drawn as Quick settings' are.
    Palette,
    Books,
    Chip,
    FolderDown,
    Picture,
    Glass,
    Puzzle,
    Globe,
    Person,
    Floppy,
    Info,
    Keyboard,
    Close,
    PersonPlus,
    People,
    Rotate,
    StateLoad,
    Reset,
    House,
    Search,
    Gear,
    Bookmark,
    Eye,
    More,
    Back,
    Pencil,
    Sync,
    Trash,
    PowerButton,
};

/// The store's icon, or nothing for a ROM.
[[nodiscard]] std::optional<Icon> iconFor(library::Source source) noexcept;
/// The shipped mark of the emulator named `name` (its catalog name), when one is drawn.
[[nodiscard]] std::optional<Icon> emulatorIcon(std::string_view name) noexcept;
/// The mark of a library of the player's own games: this OS's, or Windows' for those under Wine.
[[nodiscard]] Icon systemIcon(bool wine) noexcept;
/// A section's dock icon, as drawn while it is the active section or not.
[[nodiscard]] Icon dockIcon(library::Section section, bool selected) noexcept;

/// The icon's file under the assets folder.
[[nodiscard]] std::string_view iconFile(Icon icon) noexcept;

} // namespace paintedwall::ui
