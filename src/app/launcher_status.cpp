#include "launcher_status.hpp"

#include <algorithm>

namespace opensu::app {
namespace {

ui::ServiceState steamState(launch::SteamState state) {
    switch (state) {
    case launch::SteamState::Initializing:
        return ui::ServiceState::Starting;
    case launch::SteamState::Ready:
        return ui::ServiceState::Ready;
    case launch::SteamState::Failed:
        return ui::ServiceState::Failed;
    case launch::SteamState::Blocked:
        return ui::ServiceState::Blocked;
    case launch::SteamState::Stopped:
        break;
    }
    return ui::ServiceState::Hidden;
}

ui::ServiceState storeState(library::Source source,
                            std::span<const library::SourceStatus> sources) {
    const auto found = std::ranges::find(sources, source, &library::SourceStatus::source);
    if (found == sources.end()) {
        return ui::ServiceState::Hidden;
    }
    switch (found->availability) {
    case library::Availability::Ready:
        return ui::ServiceState::Ready;
    case library::Availability::Loading:
        return ui::ServiceState::Starting;
    case library::Availability::Attention:
    case library::Availability::Absent:
        break;
    }
    return ui::ServiceState::Hidden;
}

std::string_view name(ui::Icon icon) {
    switch (icon) {
    case ui::Icon::Steam:
        return "steam";
    case ui::Icon::Epic:
        return "epic";
    case ui::Icon::Gog:
        return "gog";
    case ui::Icon::Downloads:
        return "downloads";
    case ui::Icon::Monitor:
        return "nowPlaying";
    case ui::Icon::MonitorOff:
    case ui::Icon::FolderFolder:
    case ui::Icon::FolderHeart:
    case ui::Icon::FolderTrophy:
    case ui::Icon::FolderSword:
    case ui::Icon::FolderCar:
    case ui::Icon::FolderBall:
    case ui::Icon::FolderGhost:
    case ui::Icon::FolderRocket:
    case ui::Icon::FolderMusic:
    case ui::Icon::FolderClock:
    case ui::Icon::FolderFlag:
    case ui::Icon::FolderShield:
    case ui::Icon::Linux:
    case ui::Icon::Wine:
    case ui::Icon::AppImage:
    case ui::Icon::Libretro:
    case ui::Icon::Home:
    case ui::Icon::HomeSelected:
    case ui::Icon::Library:
    case ui::Icon::LibrarySelected:
    case ui::Icon::DuckStation:
    case ui::Icon::Bluetooth:
    case ui::Icon::Dpad:
    case ui::Icon::Nodes:
    case ui::Icon::Pcsx2:
    case ui::Icon::Windows:
    case ui::Icon::MacOs:
    case ui::Icon::Exit:
    case ui::Icon::MonitorDown:
    case ui::Icon::Minimise:
    case ui::Icon::Store:
    case ui::Icon::Stream:
    case ui::Icon::QuickSliders:
    case ui::Icon::QuickSound:
    case ui::Icon::QuickBrightness:
    case ui::Icon::QuickPower:
    case ui::Icon::QuickDisplay:
    case ui::Icon::QuickGamepad:
    case ui::Icon::QuickMoon:
    case ui::Icon::QuickStar:
    case ui::Icon::QuickNetwork:
    case ui::Icon::QuickPlus:
    case ui::Icon::QuickPlay:
    case ui::Icon::WifiWeak:
    case ui::Icon::WifiFair:
    case ui::Icon::WifiGood:
    case ui::Icon::WifiOff:
    case ui::Icon::Palette:
    case ui::Icon::Books:
    case ui::Icon::Chip:
    case ui::Icon::FolderDown:
    case ui::Icon::Picture:
    case ui::Icon::Glass:
    case ui::Icon::Puzzle:
    case ui::Icon::Globe:
    case ui::Icon::Person:
    case ui::Icon::Floppy:
    case ui::Icon::Info:
    case ui::Icon::Keyboard:
    case ui::Icon::Close:
    case ui::Icon::PersonPlus:
    case ui::Icon::People:
    case ui::Icon::Rotate:
    case ui::Icon::StateLoad:
    case ui::Icon::Reset:
    case ui::Icon::House:
    case ui::Icon::Search:
    case ui::Icon::Gear:
    case ui::Icon::Bookmark:
    case ui::Icon::Eye:
    case ui::Icon::More:
    case ui::Icon::Back:
    case ui::Icon::Pencil:
    case ui::Icon::Sync:
    case ui::Icon::Trash:
    case ui::Icon::PowerButton:
        break;
    }
    return "unknown";
}

std::string_view name(ui::ServiceState state) {
    switch (state) {
    case ui::ServiceState::Starting:
        return "starting";
    case ui::ServiceState::Ready:
        return "ready";
    case ui::ServiceState::Failed:
        return "failed";
    case ui::ServiceState::Blocked:
        return "blocked";
    case ui::ServiceState::Hidden:
        break;
    }
    return "hidden";
}

ui::LauncherBadge downloadsBadge(std::span<const DownloadRow> rows, std::size_t updates) {
    ui::LauncherBadge badge{.icon = ui::Icon::Downloads,
                            .source = std::nullopt,
                            .page = ui::BadgePage::Downloads,
                            .state = ui::ServiceState::Hidden,
                            .progress = std::nullopt};
    std::uint64_t done = 0;
    std::uint64_t total = 0;
    double fractions = 0.0;
    int measured = 0;
    for (const DownloadRow& row : rows) {
        if (ended(row.state)) {
            continue;
        }
        badge.state = ui::ServiceState::Ready;
        ++badge.count;
        if (row.bytesTotal > 0) {
            done += std::min(row.bytesDone, row.bytesTotal);
            total += row.bytesTotal;
        }
        if (row.fraction) {
            fractions += std::clamp(*row.fraction, 0.0, 1.0);
            ++measured;
        }
    }
    if (total > 0) {
        badge.progress = static_cast<double>(done) / static_cast<double>(total);
    } else if (measured > 0) {
        badge.progress = fractions / measured;
    } else if (badge.state == ui::ServiceState::Ready) {
        badge.state = ui::ServiceState::Starting;
    }
    // Updates waiting show the badge too, still and without a ring.
    if (updates > 0 && badge.state == ui::ServiceState::Hidden) {
        badge.state = ui::ServiceState::Ready;
    }
    badge.count += updates;
    return badge;
}

} // namespace

std::vector<ui::LauncherBadge> launcherBadges(std::optional<launch::SteamState> steamClient,
                                              std::span<const DownloadRow> downloads,
                                              std::span<const library::SourceStatus> sources,
                                              std::size_t running, std::size_t updates) {
    return {ui::LauncherBadge{.icon = ui::Icon::Steam,
                              .source = library::Source::Steam,
                              .state = steamClient ? steamState(*steamClient)
                                                   : storeState(library::Source::Steam, sources)},
            ui::LauncherBadge{.icon = ui::Icon::Epic,
                              .source = library::Source::Epic,
                              .state = storeState(library::Source::Epic, sources)},
            ui::LauncherBadge{.icon = ui::Icon::Gog,
                              .source = library::Source::Gog,
                              .state = storeState(library::Source::Gog, sources)},
            downloadsBadge(downloads, updates),
            ui::LauncherBadge{.icon = ui::Icon::Monitor,
                              .source = std::nullopt,
                              .page = ui::BadgePage::NowPlaying,
                              .state = running > 0 ? ui::ServiceState::Ready
                                                   : ui::ServiceState::Hidden}};
}

std::string describe(std::span<const ui::LauncherBadge> badges) {
    std::string out;
    for (const ui::LauncherBadge& badge : badges) {
        if (badge.state == ui::ServiceState::Hidden) {
            continue;
        }
        if (!out.empty()) {
            out += ' ';
        }
        out.append(name(badge.icon)).append("=").append(name(badge.state));
        if (badge.progress) {
            out += ":" + std::to_string(static_cast<int>(*badge.progress * 100.0)) + "%";
        }
        if (badge.count > 0) {
            out += "#" + std::to_string(badge.count);
        }
    }
    return out;
}

} // namespace opensu::app
