// agent_access — whether agents may use this device (`settings::Settings::agentAccess`): the
// player's switch in Settings and on the quick menu. Off, the control channel refuses every request
// (`allowed`, which its thread reads), and the root helper stops the machine's remote logins; until
// this openSU's helper is in place its row says they still work and offers the install. On gives
// back the logins that were there. Only the player's rows change it.
#pragma once

#include <atomic>
#include <functional>
#include <future>
#include <string>
#include <string_view>
#include <vector>

#include "host/root_helper.hpp"
#include "observe/observable.hpp"
#include "preferences.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class AgentAccess {
  public:
    static constexpr std::string_view pageId = "agents";

    struct Hooks {
        /// Says why the remote logins could not be changed.
        std::function<void(const std::string& why)> refused;
        /// Starts installing the helper (`rootHelperWords`).
        std::function<void()> installHelper;
    };

    /// `helper`, null where there is none, outlives it. Sets the saved choice on the machine.
    AgentAccess(Preferences& preferences, host::RootHelper* helper, Hooks hooks);

    /// Whether an agent's request is answered. Any thread.
    [[nodiscard]] bool allowed() const noexcept {
        return allowed_.load();
    }
    [[nodiscard]] std::vector<ui::SettingsRow> rows() const;
    [[nodiscard]] static bool owns(const std::string& id);
    void run(const std::string& id);
    /// Stops the logins again where they are to be stopped, as at start and once the helper is
    /// installed.
    void applySaved();
    /// Takes the helper's answer, and the setting where a settings request changed it; once a
    /// frame.
    void service();
    /// Whether no change of the logins is running.
    [[nodiscard]] bool idle() const noexcept {
        return !changing_.valid();
    }
    /// Counts each change of what the rows say, to watch.
    [[nodiscard]] const observe::Observable<int>& changes() const noexcept {
        return changes_;
    }

  private:
    [[nodiscard]] bool stopsLogins() const;
    /// Answers agents as the setting now says.
    void follow();
    /// Has the helper bring the logins to the setting, one change at a time.
    void setLogins();

    Preferences& preferences_;
    host::RootHelper* helper_;
    Hooks hooks_;
    std::atomic<bool> allowed_;
    observe::Observable<int> changes_;
    /// What the running change sets, and whether another is wanted after it.
    bool asked_{true};
    std::future<std::string> changing_;
};

} // namespace opensu::app
