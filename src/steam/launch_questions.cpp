#include "launch_questions.hpp"

#include <algorithm>
#include <array>

namespace opensu::steam {
namespace {

using Question = launch::SteamLaunchQuestion;

/// One answer to a request, whose `details` tell apart what Steam asks under one name; empty for
/// any.
struct Known {
    std::string_view request;
    std::string_view details;
    std::string_view text;
    std::string_view label;
    std::string_view value;
};

constexpr std::string_view cloudRequest = "SynchronizingCloud";
constexpr std::string_view controllerRequest = "SynchronizingControllerConfig";
constexpr std::string_view playAnyway = "Play anyway";
constexpr std::string_view conflictText =
    "Its saves on this device and in Steam Cloud are different. The ones not kept are lost.";

constexpr std::array known{
    Known{licenceRequest, "", "Playing it means accepting its licence agreement.", "Accept", ""},
    Known{cloudRequest, "cloudconflict", conflictText, "Keep Steam Cloud's", "KeepRemote"},
    Known{cloudRequest, "cloudconflict", conflictText, "Keep this device's", "KeepLocal"},
    Known{cloudRequest, "syncfailed", "Its saves could not be synced with Steam Cloud.", playAnyway,
          "IgnoreCloud"},
    Known{cloudRequest, "pendingcloudsessions",
          "It still runs on another device, or its saves there are not in Steam Cloud yet.",
          playAnyway, "IgnorePendingCloudSessions"},
    Known{controllerRequest, "cloudconflict",
          "Steam's controller settings on this device and in Steam Cloud are different.",
          "Keep Steam Cloud's", "KeepRemote"},
    Known{controllerRequest, "cloudconflict", "", "Keep this device's", "KeepLocal"},
    Known{controllerRequest, "syncfailed",
          "Steam's controller settings could not be synced with Steam Cloud.", playAnyway,
          "IgnoreCloud"},
    Known{"KickingOtherSession", "",
          "This Steam account is playing somewhere else. Playing here ends the game there.",
          "Play here", "KickOtherSession"},
    Known{"RunningInstallScript", "", "Its first-time setup failed.", playAnyway,
          "IgnoreInstallError"},
    Known{"ShowVROculusOnly", "", "It is made for a VR headset.", playAnyway, "1"},
    Known{"ShowCDKey", "",
          "It asks for its CD key, which Steam shows on the game's page under Manage.", "Go on",
          ""},
};

} // namespace

std::optional<Question> questionOf(std::string_view request, std::string_view details,
                                   const std::vector<Question::Answer>& options) {
    Question question{.request = std::string{request}};
    if (request == launchOptionRequest) {
        if (options.empty()) {
            return std::nullopt;
        }
        question.text = "How should it start?";
        question.answers = options;
        return question;
    }
    for (const Known& one : known) {
        if (one.request != request || (!one.details.empty() && one.details != details)) {
            continue;
        }
        if (question.answers.empty()) {
            question.text = one.text;
        }
        question.answers.push_back(
            {.label = std::string{one.label}, .value = std::string{one.value}});
    }
    return question.answers.empty() ? std::nullopt : std::optional{std::move(question)};
}

bool isNotice(std::string_view request) noexcept {
    constexpr std::array<std::string_view, 2> notices{"ShowInterstitials", "ShowGameArgs"};
    return std::ranges::find(notices, request) != notices.end();
}

} // namespace opensu::steam
