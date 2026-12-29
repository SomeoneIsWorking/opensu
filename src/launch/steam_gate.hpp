// launch — what a Steam launch needs from the Steam client opensu owns.
#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::launch {

/// Where the background Steam client stands.
enum class SteamState : std::uint8_t {
    /// Not started, or shut down.
    Stopped,
    /// Started, not yet logged on.
    Initializing,
    /// Logged on and able to take a launch.
    Ready,
    /// Could not start, or exited.
    Failed,
    /// A Steam client runs outside opensu, so a launch would escape it.
    Blocked,
};

/// A short lower-case name, as the control channel reports it.
[[nodiscard]] constexpr std::string_view name(SteamState state) noexcept {
    switch (state) {
    case SteamState::Stopped:
        return "stopped";
    case SteamState::Initializing:
        return "initializing";
    case SteamState::Ready:
        return "ready";
    case SteamState::Failed:
        return "failed";
    case SteamState::Blocked:
        return "blocked";
    }
    return "stopped";
}

/// Why a client that stopped at `state` short of Ready cannot take a request, for the player.
[[nodiscard]] inline std::string notReadyReason(SteamState state) {
    switch (state) {
    case SteamState::Blocked:
        return "Steam is running on the desktop; quit it to use it inside opensu";
    case SteamState::Initializing:
        return "Steam did not become ready";
    case SteamState::Stopped:
    case SteamState::Ready:
    case SteamState::Failed:
        break;
    }
    return "Steam did not start (" + std::string{name(state)} + ")";
}

/// What a launch in Steam's client asks the player and waits on.
struct SteamLaunchQuestion {
    struct Answer {
        std::string label{};
        /// What Steam takes for it.
        std::string value{};

        bool operator==(const Answer&) const = default;
    };
    /// Steam's name for it ("ShowEula").
    std::string request{};
    std::string text{};
    /// The first is the one to offer first.
    std::vector<Answer> answers{};
    /// The player may have their answer kept, so it is not asked again.
    bool keeps{false};

    bool operator==(const SteamLaunchQuestion&) const = default;
};

/// The player's answer to one: its value, or nothing to cancel the launch.
struct SteamLaunchReply {
    std::optional<std::string> value{};
    /// It is to be kept (`SteamLaunchQuestion::keeps`).
    bool keep{false};

    bool operator==(const SteamLaunchReply&) const = default;
};

/// What the Steam client says about one app: its latest launch and whether it runs.
struct SteamAppActivity {
    /// Steam's latest launch action for the app; ids only grow. 0 when none was seen.
    int actionId{0};
    /// The action's current task in Steam's words ("Synchronizing cloud"); empty when Steam
    /// has none for it.
    std::string task;
    /// Why the action failed, in Steam's words; empty unless it did.
    std::string error;
    /// The action is over, succeeded or not.
    bool actionEnded{true};
    /// What the action asks the player and waits on.
    std::optional<SteamLaunchQuestion> question{};
    /// Steam's name for a notice the action shows and waits on, which asks nothing; else empty.
    std::string notice{};
    /// Whether Steam runs the app; nothing until Steam has said since opensu started watching.
    std::optional<bool> running;
    /// Steam's launches cannot be read now (its DevTools unreachable), so the rest says nothing.
    bool unread{false};

    bool operator==(const SteamAppActivity&) const = default;
};

/// The Steam client as the handoff sees it. Implemented by steam::Client; an
/// interface so the handoff does not depend on the module that starts Steam.
class SteamGate {
  public:
    virtual ~SteamGate() = default;

    /// The current state. Callable from any thread.
    [[nodiscard]] virtual SteamState state() const = 0;

    /// Starts the client if openSU owns it and it is not running. Callable from any thread.
    virtual void ensureStarted() = 0;

    /// Whether openSU starts and stops this client; false for Normal. Callable from any
    /// thread.
    [[nodiscard]] virtual bool ownsClient() const = 0;

    /// Blocks while the client is initializing, until it is ready, fails, `timeout`
    /// passes or `cancelled` returns true. Returns the state it stopped at.
    [[nodiscard]] virtual SteamState waitReady(std::chrono::milliseconds timeout,
                                               const std::function<bool()>& cancelled) = 0;

    /// How far Steam is through an unfinished install or update of `appId`, 0 to 1; nothing
    /// when it has none queued. Callable from any thread.
    [[nodiscard]] virtual std::optional<double> updateProgress(std::string_view appId) const = 0;

    /// Steam's launch and run state for `appId`. Callable from any thread.
    [[nodiscard]] virtual SteamAppActivity activity(std::string_view appId) const = 0;

    /// Asks Steam to drop its launch of `appId`, as the Cancel on its library's Play button does.
    /// Callable from any thread.
    virtual void cancelLaunch(std::string_view appId) = 0;

    /// Answers what `appId`'s launch action `actionId` asked as `request` with `value`, and lets
    /// it go on; false when Steam does not take it. Callable from any thread.
    [[nodiscard]] virtual bool answerLaunch(std::string_view appId, int actionId,
                                            std::string_view request, std::string_view value) = 0;

    /// Whether Steam's games show in openSU's Gamescope, where the handoff can see their
    /// windows; a desktop Steam's show on the desktop.
    [[nodiscard]] virtual bool showsInSession() const = 0;

    /// The client's launcher: `steam` on the path, else `steam.sh` in the user's own Steam
    /// install; empty when there is neither. Callable from any thread.
    [[nodiscard]] virtual std::filesystem::path program() const = 0;
};

} // namespace opensu::launch
