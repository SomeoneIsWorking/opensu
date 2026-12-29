#include "plugin_settings.hpp"

#include <algorithm>
#include <iterator>
#include <utility>
#include <vector>

#include "config/config.hpp"
#include "lucent/text.h"
#include "ui/size_text.hpp"

namespace opensu::app {
namespace {

using catalogue::Downloads;
using catalogue::InstalledFolders;
using plugin::PluginInfo;
using ui::RowKind;

constexpr std::string_view rowPrefix = "plugins.";
constexpr std::string_view accessSuffix = ".access";
constexpr std::string_view accountSuffix = ".account";
constexpr std::string_view getSuffix = ".get";
constexpr std::string_view removeSuffix = ".remove";

std::string rowId(const PluginInfo& info) {
    return std::string{rowPrefix} + info.manifest.id;
}

/// The row of what is done with the plugin `id`.
std::string rowId(const std::string& id, std::string_view suffix) {
    std::string row{rowPrefix};
    row += id;
    row += suffix;
    return row;
}

/// The plugin a row `id` that ends with `suffix` is of; empty for another row.
std::string pluginOf(std::string_view id, std::string_view suffix) {
    if (!id.starts_with(rowPrefix) || !id.ends_with(suffix)) {
        return {};
    }
    id.remove_prefix(rowPrefix.size());
    id.remove_suffix(suffix.size());
    return std::string{id};
}

/// What is being done to the plugin `id` now; empty for nothing.
std::string doingOf(const Downloads::Standing& offers, const std::string& id) {
    const auto work = offers.work.find(id);
    if (work == offers.work.end()) {
        return {};
    }
    switch (work->second.doing) {
    case Downloads::Doing::Waiting:
        return "Waiting";
    case Downloads::Doing::Removing:
        return "Removing";
    case Downloads::Doing::Getting:
        break;
    }
    return "Downloading, " + std::to_string(work->second.percent) + "%";
}

/// Whether `info` runs and has an account whose state its listing told.
bool accountKnown(const PluginInfo& info) {
    return info.state == PluginInfo::State::Running && info.listed && info.manifest.program &&
           std::ranges::find(info.manifest.program->capabilities, "account") !=
               info.manifest.program->capabilities.end();
}

/// How a program plugin that is on is doing.
std::string programStateOf(const PluginInfo& info) {
    if (!info.problem.empty()) {
        return info.problem;
    }
    return info.listed ? lucent::text::counted(*info.listed, "game") : std::string{"On"};
}

/// How the plugin is doing, for its switch's note.
std::string stateOf(const PluginInfo& info, bool consent) {
    switch (info.state) {
    case PluginInfo::State::Off:
        return consent ? "Off. Turning it on asks you to accept what it can use" : "Off";
    case PluginInfo::State::Loading:
        return "Starting";
    case PluginInfo::State::Stopped:
        return "Stopped: " + info.problem;
    case PluginInfo::State::Refused:
        return "Cannot run: " + info.problem;
    case PluginInfo::State::Running:
        break;
    }
    if (info.manifest.program) {
        return programStateOf(info);
    }
    if (info.faults > 0) {
        return "Fault " + std::to_string(info.faults) + " of " +
               std::to_string(plugin::faultLimit) + ": " + info.problem;
    }
    std::string text = info.reported
                           ? "Play time for " + lucent::text::counted(*info.reported, "game")
                           : std::string{"Running"};
    if (info.listed) {
        text += "; emulator lists " + lucent::text::counted(*info.listed, "game") + ", " +
                std::to_string(info.matched) + " matched";
    }
    return text;
}

/// What a program plugin says it uses, on one line.
std::string accessText(const plugin::ProgramPart& program) {
    std::string text = "Not in a sandbox";
    if (!program.access.empty()) {
        text += ". It says it uses: ";
        const char* between = "";
        for (const std::string& line : program.access) {
            text += between + line;
            between = "; ";
        }
    }
    return text;
}

/// What turning a program plugin on means, for the player to accept; `from` says where it came
/// from.
std::string programConsent(const plugin::Manifest& manifest, const plugin::ProgramPart& program,
                           const std::string& from) {
    std::string body = manifest.name + " " + manifest.version + " " + from +
                       "\n\nIt is a program that runs with your full rights and is not in a "
                       "sandbox: it can read, change and delete your files, use the network and "
                       "start other programs. " OPENSU_DISPLAY_NAME " does not limit it.\n\n";
    if (program.access.empty()) {
        body += "It does not say what it uses.\n";
    } else {
        body += "Its author says it uses:\n";
        for (const std::string& line : program.access) {
            body += "- " + line + "\n";
        }
    }
    return body + "\nTurn it on only if you trust where it came from.";
}

} // namespace

ui::SettingsCategory PluginSettings::page() const {
    ui::SettingsCategory page{std::string{categoryId}, "Plugins", {}};
    const Downloads::Standing offers = downloads_.standing();
    for (const PluginInfo& info : plugins_.plugins()) {
        const std::string origin = info.bundled       ? "Bundled"
                                   : downloaded(info) ? "From " OPENSU_DISPLAY_NAME "'s plugins"
                                                      : "Added by you";
        if (info.state == PluginInfo::State::Refused) {
            page.rows.push_back(ui::makeRow(rowId(info), RowKind::Info, info.manifest.name,
                                            origin + ". " + stateOf(info, false), "Cannot run"));
            continue;
        }
        page.rows.push_back(ui::makeToggle(rowId(info), info.manifest.name,
                                           origin + " · " + info.manifest.version + " · " +
                                               stateOf(info, plugins_.needsConsent(info)),
                                           plugins_.enabled(info)));
        if (accountKnown(info)) {
            page.rows.push_back(ui::makeRow(
                rowId(info) + std::string{accountSuffix}, RowKind::Action,
                (info.signedOut ? "Sign in to " : "Sign out of ") + info.manifest.name,
                info.signedOut ? "Its games show once you sign in" : "Its games leave your library",
                {}));
        }
        if (info.manifest.program) {
            page.rows.push_back(ui::makeRow(rowId(info) + std::string{accessSuffix}, RowKind::Info,
                                            "What it can use", accessText(*info.manifest.program),
                                            "Runs with your full rights"));
            continue;
        }
        std::string access;
        for (const std::filesystem::path& path : info.readPaths) {
            access += (access.empty() ? "" : ", ") + config::shownPath(path, home_);
        }
        std::string hosts;
        for (const std::string& host : info.hosts) {
            hosts += (hosts.empty() ? "" : ", ") + host;
        }
        page.rows.push_back(ui::makeRow(rowId(info) + std::string{accessSuffix}, RowKind::Info,
                                        "What it can use",
                                        hosts.empty() ? "No network" : "Connects to " + hosts,
                                        access.empty() ? "Reads no files" : "Reads " + access));
    }
    addOffers(page, offers);
    if (page.rows.empty()) {
        page.rows.push_back(ui::makeRow("plugins.none", RowKind::Info, "No plugins",
                                        "Plugins you add go in the data folder's plugins folder",
                                        ""));
    }
    return page;
}

void PluginSettings::addOffers(ui::SettingsCategory& page,
                               const Downloads::Standing& offers) const {
    using Reading = Downloads::Reading;
    std::vector<ui::SettingsRow> toAdd;
    for (const catalogue::Entry& entry : offers.offered) {
        const auto here = offers.here.find(entry.id);
        if (here != offers.here.end() && here->second.owner != InstalledFolders::Owner::Nobody) {
            if (catalogue::newerThan(entry, here->second)) {
                page.rows.push_back(
                    ui::makeRow(rowId(entry.id, getSuffix), RowKind::Action, "Update " + entry.name,
                                "Version " + entry.version + " · " + ui::sizeText(entry.size()),
                                doingOf(offers, entry.id)));
            }
            continue;
        }
        toAdd.push_back(ui::makeRow(
            rowId(entry.id, getSuffix), RowKind::Action, "Add " + entry.name,
            entry.note + " · " + ui::sizeText(entry.size()), doingOf(offers, entry.id)));
    }
    for (const PluginInfo& info : plugins_.plugins()) {
        if (downloaded(info)) {
            page.rows.push_back(ui::makeRow(rowId(info.manifest.id, removeSuffix), RowKind::Action,
                                            "Remove " + info.manifest.name, {},
                                            offers.work.contains(info.manifest.id)
                                                ? doingOf(offers, info.manifest.id)
                                                : std::string{}));
        }
    }
    if (toAdd.empty() && offers.offered.empty() &&
        (offers.reading == Reading::UnderWay || offers.reading == Reading::Failed)) {
        toAdd.push_back(ui::makeRow("plugins.offers", RowKind::Info, "Plugins to add",
                                    offers.reading == Reading::Failed
                                        ? "The list could not be reached. Check that this device "
                                          "is online, then open this page again"
                                        : "Looking for plugins",
                                    {}));
    }
    if (!toAdd.empty()) {
        page.rows.push_back(ui::makeHeading("More plugins"));
        std::ranges::move(toAdd, std::back_inserter(page.rows));
    }
}

const PluginInfo* PluginSettings::find(std::string_view id) const {
    const auto found = std::ranges::find_if(plugins_.plugins(), [id](const PluginInfo& it) {
        return it.manifest.id == id;
    });
    return found == plugins_.plugins().end() ? nullptr : &*found;
}

bool PluginSettings::downloaded(const PluginInfo& info) const {
    if (info.bundled) {
        return false;
    }
    const Downloads::Standing offers = downloads_.standing();
    const auto here = offers.here.find(info.dir.filename().string());
    return here != offers.here.end() && here->second.owner == InstalledFolders::Owner::Catalogue;
}

void PluginSettings::service(bool shown) {
    if (!std::exchange(wasShown_, shown) && shown) {
        downloads_.refresh();
    }
    for (const Downloads::Ended& ended : downloads_.take()) {
        take(ended, shown);
    }
    offers_.set(downloads_.generation());
}

void PluginSettings::take(const Downloads::Ended& ended, bool shown) {
    using Outcome = Downloads::Ended::Outcome;
    const bool wanted = ended.id == wanted_;
    if (wanted) {
        wanted_.clear();
    }
    if (ended.outcome == Outcome::Failed) {
        hooks_.say(wanted && downloads_.standing().reading == Downloads::Reading::Failed
                       ? OPENSU_DISPLAY_NAME "'s plugins could not be reached. Check that this "
                                             "device is online, then try again."
                       : ended.name + ": " + ended.why,
                   true);
        return;
    }
    plugins_.reread();
    switch (ended.outcome) {
    case Outcome::Installed: {
        const PluginInfo* info = find(ended.id);
        if ((shown || wanted) && info != nullptr && plugins_.needsConsent(*info)) {
            ask(*info);
        } else if (info == nullptr || !plugins_.enabled(*info)) {
            hooks_.say(ended.name + " is here. Turn it on in Settings › System › Plugins.", false);
        }
        break;
    }
    case Outcome::Updated:
        hooks_.say(ended.name + " is up to date", false);
        break;
    case Outcome::Removed:
        hooks_.say(ended.name + " removed", false);
        break;
    case Outcome::Failed:
        break;
    }
}

void PluginSettings::bringOn(const std::string& id) {
    if (const PluginInfo* here = find(id)) {
        turnOn(*here);
        return;
    }
    wanted_ = id;
    downloads_.refresh();
    downloads_.get(id);
}

void PluginSettings::turnOn(const PluginInfo& info) {
    if (info.state == PluginInfo::State::Refused) {
        hooks_.say(info.manifest.name + ": " + stateOf(info, false), true);
    } else if (plugins_.needsConsent(info)) {
        ask(info);
    } else {
        plugins_.setEnabled(info.manifest.id, true);
    }
}

void PluginSettings::get(const std::string& id) {
    if (downloads_.standing().work.contains(id)) {
        downloads_.cancel(id);
    } else {
        downloads_.get(id);
    }
}

void PluginSettings::askRemove(const PluginInfo& info) {
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    navigator_.push(gpu2d::ui::confirm(
        "Remove " + info.manifest.name + "?",
        "What it brought leaves your library until you add it again. Installed games and what the "
        "plugin keeps stay on the disk.",
        "Remove", [this, id = info.manifest.id] {
            plugins_.setEnabled(id, false);
            downloads_.remove(id);
        }));
}

bool PluginSettings::owns(const std::string& id) {
    return id.starts_with(rowPrefix);
}

void PluginSettings::run(const std::string& id, int step) {
    if (step != 0) {
        return;
    }
    if (const std::string wanted = pluginOf(id, getSuffix); !wanted.empty()) {
        get(wanted);
        return;
    }
    if (const PluginInfo* leaving = find(pluginOf(id, removeSuffix))) {
        askRemove(*leaving);
        return;
    }
    const auto info = std::ranges::find_if(plugins_.plugins(), [&id](const PluginInfo& it) {
        return (rowId(it) == id || rowId(it) + std::string{accountSuffix} == id) &&
               it.state != PluginInfo::State::Refused;
    });
    if (info == plugins_.plugins().end()) {
        return;
    }
    if (id.ends_with(accountSuffix)) {
        account(*info);
        return;
    }
    if (plugins_.enabled(*info)) {
        plugins_.setEnabled(info->manifest.id, false);
    } else {
        turnOn(*info);
    }
}

void PluginSettings::account(const PluginInfo& info) {
    const std::optional<library::Source> source = plugins_.programs().sourceOf(info.manifest.id);
    if (!source) {
        return;
    }
    if (info.signedOut) {
        hooks_.account(*source, PluginAccountJob::Task::SignIn);
        return;
    }
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    navigator_.push(gpu2d::ui::confirm(
        "Sign out of " + info.manifest.name + "?",
        "Its games leave your library until you sign in again. Installed ones stay on the disk.",
        "Sign out", [this, source = *source] {
            hooks_.account(source, PluginAccountJob::Task::SignOut);
        }));
}

void PluginSettings::ask(const PluginInfo& info) {
    const std::string from =
        downloaded(info)
            ? "comes from " OPENSU_DISPLAY_NAME "'s own plugins, checked as published."
            : "is a plugin you added, from " + config::shownPath(info.dir, home_) + ".";
    confirm(info, info.manifest.program
                      ? programConsent(info.manifest, *info.manifest.program, from)
                      : luaConsent(info, from));
}

std::string PluginSettings::luaConsent(const PluginInfo& info, const std::string& from) const {
    std::string body = info.manifest.name + " " + info.manifest.version + " " + from +
                       " It runs in a sandbox and can use only what is listed here.\n\n";
    if (info.readPaths.empty()) {
        body += "It reads no files.\n";
    }
    for (const std::filesystem::path& path : info.readPaths) {
        body += "It can read what is in " + config::shownPath(path, home_) + ".\n";
    }
    if (info.hosts.empty()) {
        body += "It does not use the network.\n";
    }
    for (const std::string& host : info.hosts) {
        body += "It can download from " + host + " over HTTPS.\n";
    }
    return body + "\nTurn it on only if you trust where it came from.";
}

void PluginSettings::confirm(const PluginInfo& info, std::string body) {
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    navigator_.push(gpu2d::ui::confirm("Turn on " + info.manifest.name + "?", std::move(body),
                                       "Turn on", [this, id = info.manifest.id] {
                                           plugins_.setEnabled(id, true);
                                       }));
}

} // namespace opensu::app
