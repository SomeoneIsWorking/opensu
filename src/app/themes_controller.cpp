#include "themes_controller.hpp"

#include <algorithm>
#include <memory>
#include <utility>

#include "themes_screen.hpp"

namespace opensu::app {

using theme::InstalledThemes;

ThemesController::ThemesController(Parts parts) : parts_{std::move(parts)} {
}

void ThemesController::open() {
    if (isOpen()) {
        return;
    }
    refresh();
    rebuild();
    parts_.navigator.push(std::make_unique<ThemesScreen>(*this, parts_.chrome, parts_.images));
}

bool ThemesController::isOpen() const {
    return std::ranges::any_of(parts_.navigator.screens(), [](const gpu2d::ui::Screen* screen) {
        return dynamic_cast<const ThemesScreen*>(screen) != nullptr;
    });
}

void ThemesController::refresh() {
    // A picture that did not come is asked for again.
    parts_.pictures.forget();
    parts_.downloads.refresh();
}

bool ThemesController::inUse(std::string_view id) {
    return parts_.settings.current()->id == parts_.settings.idOf(id);
}

void ThemesController::service() {
    for (const ThemeDownloads::Ended& ended : parts_.downloads.take()) {
        tell(ended);
    }
    if (parts_.downloads.generation() != generation_ || parts_.settings.current()->id != current_) {
        rebuild();
    }
    if (std::exchange(wasOpen_, isOpen()) && !wasOpen_) {
        parts_.pictures.forget();
    }
}

void ThemesController::tell(const ThemeDownloads::Ended& ended) {
    using Outcome = ThemeDownloads::Ended::Outcome;
    switch (ended.outcome) {
    case Outcome::Installed:
        parts_.say(ended.name + " is here. Use shows " OPENSU_DISPLAY_NAME " in it.", false);
        break;
    case Outcome::Updated:
        parts_.say(ended.name + " is up to date", false);
        if (inUse(ended.id)) {
            parts_.settings.reopen();
        }
        break;
    case Outcome::Removed:
        parts_.say(ended.name + " removed", false);
        break;
    case Outcome::Failed:
        parts_.say(ended.name + ": " + ended.why, true);
        return;
    }
    parts_.changed();
}

void ThemesController::rebuild() {
    using Doing = ThemeDownloads::Doing;
    generation_ = parts_.downloads.generation();
    current_ = parts_.settings.current()->id;
    const ThemeDownloads::Standing standing = parts_.downloads.standing();
    reading_ = standing.reading;
    shown_.clear();
    for (const theme::CatalogueTheme& each : standing.themes) {
        OfferedTheme offered{.theme = each};
        if (const auto here = standing.here.find(each.id); here != standing.here.end()) {
            offered.installed = here->second.owner == InstalledThemes::Owner::Catalogue;
            offered.taken = here->second.owner == InstalledThemes::Owner::Player;
            offered.update = theme::newerThan(each, here->second);
        }
        offered.inUse = offered.installed && inUse(each.id);
        if (const auto work = standing.work.find(each.id); work != standing.work.end()) {
            const Doing doing = work->second.doing;
            offered.cancels = doing != Doing::Removing;
            offered.doing = doing == Doing::Removing ? "Removing"
                            : doing == Doing::Waiting
                                ? "Waiting"
                                : "Downloading, " + std::to_string(work->second.percent) + "%";
        }
        shown_.push_back(std::move(offered));
    }
    ++revision_;
    if (std::exchange(updates_, standing.updates()) != updates_) {
        parts_.changed();
    }
}

const OfferedTheme* ThemesController::find(std::string_view id) const {
    const auto found = std::ranges::find_if(shown_, [id](const OfferedTheme& each) {
        return each.theme.id == id;
    });
    return found == shown_.end() ? nullptr : &*found;
}

std::string ThemesController::status() const {
    using Reading = ThemeDownloads::Reading;
    if (reading_ == Reading::UnderWay) {
        return "Looking for new themes";
    }
    // With no list at all, `nothing` says it.
    return reading_ == Reading::Failed && !shown_.empty()
               ? "New themes could not be looked for: no connection"
               : std::string{};
}

std::string ThemesController::nothing() const {
    using Reading = ThemeDownloads::Reading;
    switch (reading_) {
    case Reading::NotAsked:
    case Reading::UnderWay:
        return "Looking for themes";
    case Reading::Failed:
        return "The themes could not be reached. Check that this device is online, then choose "
               "Check again.";
    case Reading::Nothing:
    case Reading::Done:
        break;
    }
    return "There are no themes to get yet. One of your own goes in a folder in " +
           parts_.settings.folder().string() + ".";
}

std::filesystem::path ThemesController::picture(const OfferedTheme& theme) {
    return parts_.pictures.want(parts_.downloads.pictureOf(theme.theme));
}

bool ThemesController::pictureLoading(const theme::CatalogueTheme& theme) const {
    return parts_.pictures.loading(parts_.downloads.pictureOf(theme));
}

std::uint64_t ThemesController::revision() const {
    return revision_ + parts_.pictures.arrivals();
}

bool ThemesController::details(const std::string& id) {
    const OfferedTheme* offered = find(id);
    if (offered == nullptr) {
        return false;
    }
    parts_.navigator.push(
        std::make_unique<ThemeDetails>(*this, parts_.chrome, parts_.images, offered->theme));
    return true;
}

void ThemesController::get(const std::string& id) {
    parts_.downloads.get(id);
}

void ThemesController::cancel(const std::string& id) {
    parts_.downloads.cancel(id);
}

void ThemesController::use(const std::string& id) {
    parts_.settings.choose(inUse(id) ? std::string{} : parts_.settings.idOf(id));
    parts_.changed();
}

void ThemesController::remove(const std::string& id) {
    if (inUse(id)) {
        parts_.settings.choose({});
    }
    parts_.downloads.remove(id);
}

} // namespace opensu::app
