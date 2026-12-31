// icon_catalogue — the shipped icons by name, which file under the assets folder each is, and
// which one marks a store, a library of the player's own games or a dock section. `vector_icon`
// draws them.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "library/game.hpp"
#include "library/sections.hpp"

namespace opensu::ui {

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
    /// The parts of QuickNetwork a weaker signal fills, and the stroke across it with none.
    WifiWeak,
    WifiFair,
    WifiGood,
    WifiOff,
    /// Menu rows' icons, drawn as Quick settings' are.
    Palette,
    Books,
    Chip,
    Bluetooth,
    /// A directional pad.
    Dpad,
    /// Machines joined in a network.
    Nodes,
    FolderDown,
    Picture,
    Glass,
    Puzzle,
    Globe,
    Bell,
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
    Exit,
    Monitor,
    MonitorDown,
    MonitorOff,
    Minimise,
    Store,
    /// The folders' own icons.
    FolderFolder,
    FolderHeart,
    FolderTrophy,
    FolderSword,
    FolderCar,
    FolderBall,
    FolderGhost,
    FolderRocket,
    FolderMusic,
    FolderClock,
    FolderFlag,
    FolderShield,
};

/// A folder's icon as `library::PlayerFolder` names it, and the icon drawn for it.
struct FolderIcon {
    std::string_view name;
    Icon icon;
};

/// The icons a folder can have, in the order the picker shows them; the first is a new folder's.
inline constexpr std::array folderIcons{
    FolderIcon{"folder", Icon::FolderFolder}, FolderIcon{"star", Icon::QuickStar},
    FolderIcon{"heart", Icon::FolderHeart},   FolderIcon{"pad", Icon::QuickGamepad},
    FolderIcon{"people", Icon::People},       FolderIcon{"trophy", Icon::FolderTrophy},
    FolderIcon{"sword", Icon::FolderSword},   FolderIcon{"car", Icon::FolderCar},
    FolderIcon{"ball", Icon::FolderBall},     FolderIcon{"ghost", Icon::FolderGhost},
    FolderIcon{"rocket", Icon::FolderRocket}, FolderIcon{"music", Icon::FolderMusic},
    FolderIcon{"clock", Icon::FolderClock},   FolderIcon{"flag", Icon::FolderFlag},
    FolderIcon{"shield", Icon::FolderShield}, FolderIcon{"puzzle", Icon::Puzzle},
    FolderIcon{"book", Icon::Books},          FolderIcon{"globe", Icon::Globe},
    FolderIcon{"moon", Icon::QuickMoon},
};

/// The icon drawn for a folder's icon `name`; the folder drawing for a name not in the set.
[[nodiscard]] Icon folderIcon(std::string_view name) noexcept;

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

} // namespace opensu::ui
