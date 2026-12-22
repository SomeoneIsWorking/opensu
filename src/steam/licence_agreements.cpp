#include "licence_agreements.hpp"

#include <nlohmann/json.hpp>

#include "library/game.hpp"
#include "lucent/log.h"

namespace opensu::steam {
namespace {

using nlohmann::json;

/// `appId` as a call's argument; empty, with `error`, when it is no Steam app id.
std::string argumentOf(std::string_view appId, std::string& error) {
    if (!library::isSteamAppId(appId)) {
        error = "not a Steam app id: " + std::string{appId};
        return {};
    }
    return std::string{appId};
}

} // namespace

std::optional<std::vector<Eula>> LicenceAgreements::pending(std::string_view appId,
                                                            std::string& error) {
    const std::string app = argumentOf(appId, error);
    if (app.empty()) {
        return std::nullopt;
    }
    const std::optional<json> list =
        devTools_.evaluate("SteamClient.Apps.LoadEula(" + app + ")", error);
    if (!list || !list->is_array()) {
        error = "Steam did not list the licence agreements: " + error;
        return std::nullopt;
    }
    std::vector<Eula> eulas;
    for (const json& eula : *list) {
        eulas.push_back(Eula{.id = eula.value("id", ""),
                             .url = eula.value("url", ""),
                             .version = eula.value("version", 0)});
    }
    return eulas;
}

bool LicenceAgreements::accept(std::string_view appId, const std::vector<Eula>& eulas,
                               std::string& error) {
    const std::string app = argumentOf(appId, error);
    if (app.empty()) {
        return false;
    }
    for (const Eula& eula : eulas) {
        std::string call{"SteamClient.Apps.MarkEulaAccepted("};
        call.append(app).append(",").append(json(eula.id).dump()).append(",");
        call.append(std::to_string(eula.version)).append(")");
        if (!devTools_.evaluate(call, error)) {
            error.insert(0, "Steam did not record the licence agreement: ");
            return false;
        }
        lucent::info("steam", "player accepted {} for {}", eula.id, app);
    }
    return true;
}

} // namespace opensu::steam
