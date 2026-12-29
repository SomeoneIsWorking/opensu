#include "plugin_settings.hpp"

#include <algorithm>

#include "config/config.hpp"
#include "lucent/text.h"

namespace opensu::app {
namespace {

using plugin::PluginInfo;
using ui::RowKind;

constexpr std::string_view rowPrefix = "plugins.";
constexpr std::string_view accessSuffix = ".access";
constexpr std::string_view accountSuffix = ".account";

std::string rowId(const PluginInfo& info) {
    return std::string{rowPrefix} + info.manifest.id;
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

/// What turning a program plugin on means, for the player to accept.
std::string programConsent(const plugin::Manifest& manifest, const plugin::ProgramPart& program,
                           const std::string& folder) {
    std::string body = manifest.name + " " + manifest.version + " is a plugin you added, from " +
                       folder +
                       ".\n\nIt is a program that runs with your full rights and is not in a "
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
    for (const PluginInfo& info : plugins_.plugins()) {
        const std::string origin = info.bundled ? "Bundled" : "Added by you";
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
    if (page.rows.empty()) {
        page.rows.push_back(ui::makeRow("plugins.none", RowKind::Info, "No plugins",
                                        "Plugins you add go in the data folder's plugins folder",
                                        ""));
    }
    return page;
}

bool PluginSettings::owns(const std::string& id) {
    return id.starts_with(rowPrefix);
}

void PluginSettings::run(const std::string& id, int step) {
    if (step != 0) {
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
    } else if (plugins_.needsConsent(*info)) {
        ask(*info);
    } else {
        plugins_.setEnabled(info->manifest.id, true);
    }
}

void PluginSettings::account(const PluginInfo& info) {
    const std::optional<library::Source> source = plugins_.programs().sourceOf(info.manifest.id);
    if (!source) {
        return;
    }
    if (info.signedOut) {
        account_(*source, PluginAccountJob::Task::SignIn);
        return;
    }
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    navigator_.push(gpu2d::ui::confirm(
        "Sign out of " + info.manifest.name + "?",
        "Its games leave your library until you sign in again. Installed ones stay on the disk.",
        "Sign out", [this, source = *source] {
            account_(source, PluginAccountJob::Task::SignOut);
        }));
}

void PluginSettings::ask(const PluginInfo& info) {
    const std::string folder = config::shownPath(info.dir, home_);
    confirm(info, info.manifest.program
                      ? programConsent(info.manifest, *info.manifest.program, folder)
                      : luaConsent(info));
}

std::string PluginSettings::luaConsent(const PluginInfo& info) const {
    std::string body = info.manifest.name + " " + info.manifest.version +
                       " is a plugin you added, from " + config::shownPath(info.dir, home_) +
                       ". It runs in a sandbox and can use only what is listed here.\n\n";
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
