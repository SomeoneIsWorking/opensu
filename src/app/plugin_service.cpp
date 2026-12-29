#include "plugin_service.hpp"

#include <algorithm>
#include <utility>

#include "lucent/log.h"

namespace opensu::app {
namespace {

plugin::PluginHost::Locations locationsFor(const config::Config& environment) {
    return {.bundled = environment.assetsDir / "plugins",
            .user = environment.dataDir / "plugins",
            .tokens = {.home = environment.home,
                       .xdgData = environment.xdgDataHome,
                       .xdgConfig = environment.xdgConfigHome,
                       .xdgCache = environment.xdgCacheHome},
            .limits = {},
            .programData = environment.dataDir / "plugin-data",
            .programLogs = environment.stateDir / "plugins"};
}

bool hasPrograms(const std::vector<plugin::PluginInfo>& plugins) {
    return std::ranges::any_of(plugins, [](const plugin::PluginInfo& info) {
        return info.manifest.program.has_value();
    });
}

} // namespace

PluginService::PluginService(const config::Config& environment, Preferences& preferences,
                             bool active, Hooks hooks)
    : locations_{locationsFor(environment)}, preferences_{preferences}, hooks_{std::move(hooks)} {
    if (active) {
        host_ = std::make_unique<plugin::PluginHost>(locations_, programs_);
        startChosen();
        publish();
    }
}

void PluginService::publish() {
    plugins_.set(host_ ? host_->plugins() : std::vector<plugin::PluginInfo>{});
}

void PluginService::setActive(bool active) {
    if (active == (host_ != nullptr)) {
        return;
    }
    const bool hadPrograms = hasPrograms(plugins_.get());
    if (active) {
        host_ = std::make_unique<plugin::PluginHost>(locations_, programs_);
        startChosen();
    } else {
        for (const plugin::PluginInfo& info : host_->plugins()) {
            reports_.erase(info.manifest.id);
        }
        host_.reset();
        turnedOff_ = true;
    }
    lucent::info("plugins", "plugins {}", active ? "on" : "off");
    publish();
    if (hadPrograms || hasPrograms(plugins_.get())) {
        hooks_.programsChanged();
    }
}

void PluginService::reread() {
    if (!host_) {
        return;
    }
    // The old one turns its programs off before the new one turns them on.
    host_.reset();
    host_ = std::make_unique<plugin::PluginHost>(locations_, programs_);
    startChosen();
    publish();
    hooks_.programsChanged();
}

void PluginService::startChosen() {
    for (const plugin::PluginInfo& info : host_->plugins()) {
        if (enabled(info)) {
            host_->start(info.manifest.id);
        }
    }
}

bool PluginService::enabled(const plugin::PluginInfo& info) const {
    if (info.state == plugin::PluginInfo::State::Refused) {
        return false;
    }
    const auto& choices = preferences_.values().plugins;
    const auto found = choices.find(info.manifest.id);
    if (info.bundled) {
        return found == choices.end() || found->second.enabled;
    }
    return found != choices.end() && found->second.enabled && !needsConsent(info);
}

bool PluginService::needsConsent(const plugin::PluginInfo& info) const {
    if (info.bundled) {
        return false;
    }
    const auto& choices = preferences_.values().plugins;
    const auto found = choices.find(info.manifest.id);
    return found == choices.end() || found->second.granted != info.manifest.permissions();
}

void PluginService::setEnabled(const std::string& id, bool on) {
    if (!host_) {
        return;
    }
    const auto info = std::ranges::find_if(host_->plugins(), [&id](const plugin::PluginInfo& it) {
        return it.manifest.id == id;
    });
    if (info == host_->plugins().end() || info->state == plugin::PluginInfo::State::Refused) {
        return;
    }
    auto& choices = preferences_.values().plugins;
    if (on && info->bundled) {
        choices.erase(id);
    } else {
        choices[id] = settings::PluginChoice{.enabled = on,
                                             .granted = on ? info->manifest.permissions()
                                                           : std::vector<std::string>{}};
    }
    preferences_.save();
    if (on) {
        host_->start(id);
    } else {
        host_->stop(id);
        reports_.erase(id);
        turnedOff_ = true;
    }
    const bool program = info->manifest.program.has_value();
    publish();
    if (program) {
        hooks_.programsChanged();
    }
}

void PluginService::listed(const library::CatalogSnapshot& snapshot) {
    if (!host_) {
        return;
    }
    for (const plugin::PluginInfo& info : plugins_.get()) {
        const std::optional<library::Source> source = programs_.sourceOf(info.manifest.id);
        const auto status = std::ranges::find_if(snapshot.sources, [&source](const auto& each) {
            return source == each.source;
        });
        if (!source || status == snapshot.sources.end() ||
            status->availability == library::Availability::Loading) {
            continue;
        }
        const auto games = std::ranges::count(snapshot.games, *source, &library::Game::source);
        // The shell tells of one whose earlier games stand.
        if (status->availability != library::Availability::Ready &&
            status->detail != info.problem) {
            hooks_.say(status->detail, true);
        }
        host_->listed(info.manifest.id, static_cast<std::size_t>(games), *status);
    }
    publish();
}

void PluginService::request(const std::vector<library::Game>& games) {
    if (host_) {
        host_->refresh(games);
    }
}

void PluginService::service() {
    if (std::exchange(turnedOff_, false)) {
        hooks_.playTimeChanged();
    }
    if (!host_) {
        return;
    }
    std::optional<plugin::PluginHost::Update> update = host_->take();
    if (!update) {
        return;
    }
    for (auto& [id, report] : update->playTime) {
        reports_.set(id, std::move(report));
    }
    for (const auto& [id, reason] : update->stopped) {
        const auto info = std::ranges::find_if(host_->plugins(), [&id](const auto& it) {
            return it.manifest.id == id;
        });
        std::string text = info != host_->plugins().end() ? info->manifest.name : id;
        text += " stopped: ";
        text += reason;
        hooks_.say(text, true);
    }
    if (!update->playTime.empty()) {
        hooks_.playTimeChanged();
    }
    publish();
}

} // namespace opensu::app
