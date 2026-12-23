#include "agent_access.hpp"

#include <chrono>
#include <utility>

#include "lucent/log.h"
#include "ui/row_widgets.hpp"

namespace opensu::app {
namespace {

constexpr const char* switchId = "agents.access";
constexpr const char* loginsId = "agents.stopLogins";

} // namespace

AgentAccess::AgentAccess(Preferences& preferences, host::RootHelper* helper, Hooks hooks)
    : preferences_{preferences}, helper_{helper}, hooks_{std::move(hooks)},
      allowed_{preferences.values().agentAccess} {
    applySaved();
}

bool AgentAccess::stopsLogins() const {
    return helper_ != nullptr && helper_->installed();
}

std::vector<ui::SettingsRow> AgentAccess::rows() const {
    const bool on = preferences_.values().agentAccess;
    const char* hint = on ? "Agents may start games and press buttons in " OPENSU_DISPLAY_NAME
                            ", and log in to this device from elsewhere"
                       : stopsLogins()
                           ? "No agent gets an answer, and nobody can log in from elsewhere (SSH), "
                             "you included"
                           : OPENSU_DISPLAY_NAME " answers no agent. Logins from elsewhere (SSH) "
                                                 "still work";
    std::vector<ui::SettingsRow> rows{ui::makeToggle(switchId, "Agent access", hint, on)};
    if (!on && helper_ != nullptr && !stopsLogins()) {
        const std::string blocker = helper_->installBlocker();
        rows.push_back(ui::makeRow(
            loginsId, blocker.empty() ? ui::RowKind::Action : ui::RowKind::Info,
            "Stop logins from elsewhere too",
            blocker.empty() ? "Installs a small root helper; asks for your password once" : blocker,
            {}));
    }
    return rows;
}

bool AgentAccess::owns(const std::string& id) {
    return id == switchId || id == loginsId;
}

void AgentAccess::run(const std::string& id) {
    if (id == loginsId) {
        hooks_.installHelper();
        return;
    }
    settings::Settings& values = preferences_.values();
    values.agentAccess = !values.agentAccess;
    preferences_.save();
    follow();
}

void AgentAccess::follow() {
    const bool on = preferences_.values().agentAccess;
    if (allowed_.exchange(on) != on) {
        lucent::info("agents", "agents are {}", on ? "allowed" : "not allowed");
        setLogins();
    }
}

void AgentAccess::applySaved() {
    if (!preferences_.values().agentAccess) {
        // Stopped again even when it was before: an update of the system may have started them.
        asked_ = true;
        setLogins();
    }
    changes_.set(changes_.get() + 1);
}

void AgentAccess::setLogins() {
    const bool wanted = preferences_.values().agentAccess;
    if (changing_.valid() || wanted == asked_ || !stopsLogins()) {
        return;
    }
    asked_ = wanted;
    changing_ = std::async(std::launch::async, [helper = helper_, wanted] {
        return helper->remoteLogins(wanted);
    });
}

void AgentAccess::service() {
    follow();
    if (!changing_.valid() ||
        changing_.wait_for(std::chrono::seconds{0}) != std::future_status::ready) {
        return;
    }
    if (const std::string why = changing_.get(); !why.empty()) {
        hooks_.refused(why);
    }
    setLogins();
}

} // namespace opensu::app
