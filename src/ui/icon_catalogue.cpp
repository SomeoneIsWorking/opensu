#include "icon_catalogue.hpp"

#include "library/player_folders.hpp"
#include "library/store_builds.hpp"

namespace opensu::ui {

static_assert(folderIcons.front().name == library::defaultFolderIcon);

/// The icons a source can name.
constexpr std::array sourceIcons{Icon::Steam, Icon::Epic, Icon::Gog, Icon::Puzzle};

std::optional<Icon> iconFor(library::Source source) noexcept {
    for (const Icon icon : sourceIcons) {
        if (iconFile(icon) == source.info().icon) {
            return icon;
        }
    }
    return std::nullopt;
}

std::string_view iconFile(Icon icon) noexcept {
    switch (icon) {
    case Icon::Steam:
        return "icons/steam.svg";
    case Icon::Epic:
        return "icons/epicgames.svg";
    case Icon::Gog:
        return "icons/gogdotcom.svg";
    case Icon::Linux:
        return "icons/linux.svg";
    case Icon::Wine:
        return "icons/wine.svg";
    case Icon::AppImage:
        return "icons/appimage.svg";
    case Icon::Libretro:
        return "icons/libretro.svg";
    case Icon::DuckStation:
        return "icons/duckstation.svg";
    case Icon::Pcsx2:
        return "icons/pcsx2.svg";
    case Icon::Home:
        return "icons/home.svg";
    case Icon::HomeSelected:
        return "icons/home_selected.svg";
    case Icon::Library:
        return "icons/library.svg";
    case Icon::LibrarySelected:
        return "icons/library_selected.svg";
    case Icon::Downloads:
        return "icons/downloads.svg";
    case Icon::Windows:
        return "icons/windows.svg";
    case Icon::MacOs:
        return "icons/macos.svg";
    case Icon::Stream:
        return "icons/stream.svg";
    case Icon::QuickSliders:
        return "icons/quick/sliders.svg";
    case Icon::QuickSound:
        return "icons/quick/sound.svg";
    case Icon::QuickBrightness:
        return "icons/quick/brightness.svg";
    case Icon::QuickPower:
        return "icons/quick/power.svg";
    case Icon::QuickDisplay:
        return "icons/quick/display.svg";
    case Icon::QuickGamepad:
        return "icons/quick/gamepad.svg";
    case Icon::QuickMoon:
        return "icons/quick/moon.svg";
    case Icon::QuickStar:
        return "icons/quick/star.svg";
    case Icon::QuickNetwork:
        return "icons/quick/network.svg";
    case Icon::QuickPlus:
        return "icons/quick/plus.svg";
    case Icon::QuickPlay:
        return "icons/quick/play.svg";
    case Icon::WifiWeak:
        return "icons/quick/wifi-weak.svg";
    case Icon::WifiFair:
        return "icons/quick/wifi-fair.svg";
    case Icon::WifiGood:
        return "icons/quick/wifi-good.svg";
    case Icon::WifiOff:
        return "icons/quick/wifi-off.svg";
    case Icon::Palette:
        return "icons/menu/palette.svg";
    case Icon::Books:
        return "icons/menu/books.svg";
    case Icon::Bluetooth:
        return "icons/menu/bluetooth.svg";
    case Icon::Dpad:
        return "icons/menu/dpad.svg";
    case Icon::Nodes:
        return "icons/menu/nodes.svg";
    case Icon::Chip:
        return "icons/menu/chip.svg";
    case Icon::FolderDown:
        return "icons/menu/folder-down.svg";
    case Icon::Picture:
        return "icons/menu/picture.svg";
    case Icon::Glass:
        return "icons/menu/glass.svg";
    case Icon::Puzzle:
        return "icons/menu/puzzle.svg";
    case Icon::Globe:
        return "icons/menu/globe.svg";
    case Icon::Bell:
        return "icons/menu/bell.svg";
    case Icon::Person:
        return "icons/menu/person.svg";
    case Icon::Floppy:
        return "icons/menu/floppy.svg";
    case Icon::Info:
        return "icons/menu/info.svg";
    case Icon::Keyboard:
        return "icons/menu/keyboard.svg";
    case Icon::Close:
        return "icons/menu/close.svg";
    case Icon::PersonPlus:
        return "icons/menu/person-plus.svg";
    case Icon::People:
        return "icons/menu/people.svg";
    case Icon::Rotate:
        return "icons/menu/rotate.svg";
    case Icon::StateLoad:
        return "icons/menu/state-load.svg";
    case Icon::Reset:
        return "icons/menu/reset.svg";
    case Icon::House:
        return "icons/menu/house.svg";
    case Icon::Search:
        return "icons/menu/search.svg";
    case Icon::Gear:
        return "icons/menu/gear.svg";
    case Icon::Bookmark:
        return "icons/menu/bookmark.svg";
    case Icon::Eye:
        return "icons/menu/eye.svg";
    case Icon::More:
        return "icons/menu/more.svg";
    case Icon::Back:
        return "icons/menu/back.svg";
    case Icon::Pencil:
        return "icons/menu/pencil.svg";
    case Icon::Sync:
        return "icons/menu/sync.svg";
    case Icon::Trash:
        return "icons/menu/trash.svg";
    case Icon::FolderFolder:
        return "icons/folder/folder.svg";
    case Icon::FolderHeart:
        return "icons/folder/heart.svg";
    case Icon::FolderTrophy:
        return "icons/folder/trophy.svg";
    case Icon::FolderSword:
        return "icons/folder/sword.svg";
    case Icon::FolderCar:
        return "icons/folder/car.svg";
    case Icon::FolderBall:
        return "icons/folder/ball.svg";
    case Icon::FolderGhost:
        return "icons/folder/ghost.svg";
    case Icon::FolderRocket:
        return "icons/folder/rocket.svg";
    case Icon::FolderMusic:
        return "icons/folder/music.svg";
    case Icon::FolderClock:
        return "icons/folder/clock.svg";
    case Icon::FolderFlag:
        return "icons/folder/flag.svg";
    case Icon::FolderShield:
        return "icons/folder/shield.svg";
    case Icon::PowerButton:
        return "icons/menu/power-button.svg";
    case Icon::Exit:
        return "icons/menu/exit.svg";
    case Icon::Monitor:
        return "icons/menu/monitor.svg";
    case Icon::MonitorDown:
        return "icons/menu/monitor-down.svg";
    case Icon::MonitorOff:
        return "icons/menu/monitor-off.svg";
    case Icon::Minimise:
        return "icons/menu/minimise.svg";
    case Icon::Store:
        return "icons/menu/store.svg";
    }
    return {};
}

std::optional<Icon> emulatorIcon(std::string_view name) noexcept {
    if (name == "DuckStation") {
        return Icon::DuckStation;
    }
    if (name == "PCSX2") {
        return Icon::Pcsx2;
    }
    return std::nullopt;
}

Icon systemIcon(bool wine) noexcept {
    if (wine || library::ownSystemName == "Windows") {
        return Icon::Windows;
    }
    return library::ownSystemName == "macOS" ? Icon::MacOs : Icon::Linux;
}

Icon folderIcon(std::string_view name) noexcept {
    for (const FolderIcon& each : folderIcons) {
        if (each.name == name) {
            return each.icon;
        }
    }
    return folderIcons.front().icon;
}

Icon dockIcon(library::Section section, bool selected) noexcept {
    if (section == library::Section::Home) {
        return selected ? Icon::HomeSelected : Icon::Home;
    }
    return selected ? Icon::LibrarySelected : Icon::Library;
}

} // namespace opensu::ui
