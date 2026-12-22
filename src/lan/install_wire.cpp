#include "install_wire.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <utility>

#include <nlohmann/json.hpp>

#include "wire.hpp"

namespace opensu::lan::wire {
namespace {

using nlohmann::json;

struct StageKey {
    InstallStage stage;
    std::string_view key;
};
constexpr std::array<StageKey, 9> stageKeys{{{InstallStage::Asked, "asked"},
                                             {InstallStage::Queued, "queued"},
                                             {InstallStage::Downloading, "downloading"},
                                             {InstallStage::Paused, "paused"},
                                             {InstallStage::Installing, "installing"},
                                             {InstallStage::Licence, "licence"},
                                             {InstallStage::Finished, "finished"},
                                             {InstallStage::Failed, "failed"},
                                             {InstallStage::Cancelled, "cancelled"}}};
constexpr int wholePercent = 100;

std::optional<InstallStage> stageOf(std::string_view key) {
    const auto found = std::ranges::find(stageKeys, key, &StageKey::key);
    return found == stageKeys.end() ? std::nullopt : std::optional{found->stage};
}

/// A count field no larger than `Number` holds; nothing when it is absent or not one.
template <typename Number> std::optional<Number> numberField(const json& entry, const char* name) {
    const auto found = entry.find(name);
    if (found == entry.end() || !found->is_number_unsigned()) {
        return std::nullopt;
    }
    const auto value = found->get<std::uint64_t>();
    if (value > static_cast<std::uint64_t>(std::numeric_limits<Number>::max())) {
        return std::nullopt;
    }
    return static_cast<Number>(value);
}

} // namespace

std::string_view key(InstallStage stage) noexcept {
    const auto found = std::ranges::find(stageKeys, stage, &StageKey::stage);
    return found == stageKeys.end() ? std::string_view{} : found->key;
}

bool isOver(InstallStage stage) noexcept {
    return stage == InstallStage::Finished || stage == InstallStage::Failed ||
           stage == InstallStage::Cancelled;
}

std::string write(const std::vector<InstallStatus>& installs) {
    json list = json::array();
    for (const InstallStatus& install : installs) {
        json entry{{"game", install.game}, {"title", install.title}, {"stage", key(install.stage)}};
        if (install.percent) {
            entry["percent"] = static_cast<unsigned>(std::clamp(*install.percent, 0, wholePercent));
        }
        if (install.total != 0) {
            entry["done"] = install.done;
            entry["total"] = install.total;
        }
        if (install.perSecond) {
            entry["perSecond"] = *install.perSecond;
        }
        if (install.secondsLeft) {
            entry["secondsLeft"] = static_cast<unsigned>(std::max(*install.secondsLeft, 0));
        }
        if (!install.note.empty()) {
            entry["note"] = install.note;
        }
        list.push_back(std::move(entry));
    }
    return json{{"installs", std::move(list)}}.dump();
}

std::optional<std::vector<InstallStatus>> readInstalls(std::string_view body) {
    const json document = json::parse(body, nullptr, false);
    if (!document.is_object() || !document.contains("installs") ||
        !document["installs"].is_array()) {
        return std::nullopt;
    }
    std::vector<InstallStatus> installs;
    for (const json& entry : document["installs"]) {
        if (!entry.is_object()) {
            continue;
        }
        const std::optional<InstallStage> stage = stageOf(textField(entry, "stage"));
        std::string game = textField(entry, "game");
        if (!stage || game.empty()) {
            continue;
        }
        std::optional<int> percent = numberField<int>(entry, "percent");
        if (percent) {
            percent = std::min(*percent, wholePercent);
        }
        installs.push_back(
            InstallStatus{.game = std::move(game),
                          .title = textField(entry, "title"),
                          .stage = *stage,
                          .percent = percent,
                          .done = numberField<std::uint64_t>(entry, "done").value_or(0),
                          .total = numberField<std::uint64_t>(entry, "total").value_or(0),
                          .perSecond = numberField<std::uint64_t>(entry, "perSecond"),
                          .secondsLeft = numberField<int>(entry, "secondsLeft"),
                          .note = textField(entry, "note")});
    }
    return installs;
}

std::string write(const InstallsSeen& seen) {
    return json{{"seen", seen.games}}.dump();
}

std::optional<InstallsSeen> readInstallsSeen(std::string_view body) {
    const json document = json::parse(body, nullptr, false);
    if (!document.is_object()) {
        return std::nullopt;
    }
    return InstallsSeen{textsField(document, "seen")};
}

std::string write(const LicenceAnswer& answer) {
    return json{{"game", answer.game}, {"accept", answer.accept}}.dump();
}

std::optional<LicenceAnswer> readLicenceAnswer(std::string_view body) {
    const json document = json::parse(body, nullptr, false);
    if (!document.is_object()) {
        return std::nullopt;
    }
    std::string game = textField(document, "game");
    const auto accept = document.find("accept");
    if (game.empty() || accept == document.end() || !accept->is_boolean()) {
        return std::nullopt;
    }
    return LicenceAnswer{std::move(game), accept->get<bool>()};
}

} // namespace opensu::lan::wire
