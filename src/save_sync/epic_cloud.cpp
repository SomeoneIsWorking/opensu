#include "epic_cloud.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include <nlohmann/json.hpp>

#include "clock/iso_time.hpp"
#include "json_text.hpp"
#include "launch/command.hpp"

namespace opensu::save_sync {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

constexpr std::string_view manifestEnd = ".manifest";

} // namespace

std::optional<std::string> cloudSaveIn(std::string_view output, std::string_view app) {
    // cli.py:sync_saves logs `Checking "<title>" (<app>)`, then the cloud save's UTC time as
    // core.py:check_savegame_state reads it from the manifest's name: at debug level when both
    // sides have a save, as "- Cloud save date:" when only the cloud has one.
    constexpr std::array<std::string_view, 2> labels{"Remote save date: ", "- Cloud save date: "};
    constexpr std::size_t dateSize = 19;
    const std::string checked = "(" + std::string{app} + ")";
    bool seen = false;
    std::string save;
    while (!output.empty()) {
        std::string_view line = output.substr(0, output.find('\n'));
        output.remove_prefix(std::min(output.size(), line.size() + 1));
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
            line.remove_suffix(1);
        }
        if (line.find("Checking \"") != std::string_view::npos && line.ends_with(checked)) {
            seen = true;
        }
        for (const std::string_view label : labels) {
            const std::size_t at = line.find(label);
            if (at == std::string_view::npos || line.size() < at + label.size() + dateSize) {
                continue;
            }
            // "2026-11-04 18:09:00" as "2026.11.04-18.09.00.manifest"
            std::string name{line.substr(at + label.size(), dateSize)};
            std::ranges::replace(name, '-', '.');
            std::ranges::replace(name, ':', '.');
            name[10] = '-';
            name += manifestEnd;
            if (cloudSaveTime(name)) {
                save = std::move(name);
            }
        }
    }
    return seen ? std::optional{save} : std::nullopt;
}

std::optional<std::int64_t> cloudSaveTime(std::string_view manifest) {
    // YYYY.MM.DD-HH.MM.SS.manifest, as legendary names an upload by its local save's UTC time.
    constexpr std::size_t stampSize = 19;
    if (manifest.size() != stampSize + manifestEnd.size() || !manifest.ends_with(manifestEnd)) {
        return std::nullopt;
    }
    std::string iso{manifest.substr(0, stampSize)};
    if (iso[4] != '.' || iso[7] != '.' || iso[10] != '-' || iso[13] != '.' || iso[16] != '.') {
        return std::nullopt;
    }
    iso[4] = '-';
    iso[7] = '-';
    iso[10] = 'T';
    iso[13] = ':';
    iso[16] = ':';
    return clock::parseIsoTime(iso);
}

EpicCloud::EpicCloud(std::string legendary) : legendary_{std::move(legendary)} {
}

bool EpicCloud::serves(const library::Game& game) const {
    return game.source == library::Source::Epic && game.installed && game.cloudSaves &&
           !game.sourceId.empty();
}

std::optional<std::string> EpicCloud::legendary(const std::vector<std::string>& arguments,
                                                std::string& error) const {
    const std::optional<launch::Captured> result =
        launch::runCaptured(legendary_, arguments, launch::CaptureErrors::Merged);
    if (!result) {
        error = "legendary is not installed";
        return std::nullopt;
    }
    if (result->status != 0) {
        const auto command = std::ranges::find_if(arguments, [](const std::string& argument) {
            return !argument.starts_with('-');
        });
        error = "legendary " + (command == arguments.end() ? std::string{} : *command) +
                " failed (status " + std::to_string(result->status) + ")";
        return std::nullopt;
    }
    return result->output;
}

fs::path EpicCloud::saveFolder(const std::string& app, std::string& error) const {
    const auto kept = [this, &app] {
        const std::optional<launch::Captured> info =
            launch::runCaptured(legendary_, {"info", app, "--json", "--offline"});
        if (!info || info->status != 0) {
            return fs::path{};
        }
        const json document = json::parse(info->output, nullptr, false);
        if (!document.is_object() || !document.contains("install") ||
            !document["install"].is_object()) {
            return fs::path{};
        }
        return fs::path{textField(document["install"], "save_path")};
    };
    if (fs::path folder = kept(); !folder.empty()) {
        return folder;
    }
    if (!legendary({"sync-saves", app, "--skip-upload", "--skip-download", "-y", "--accept-path"},
                   error)) {
        return {};
    }
    fs::path folder = kept();
    if (folder.empty()) {
        error = "legendary knows no save folder of it";
    }
    return folder;
}

std::optional<CloudSaveSet> EpicCloud::newestOf(const std::string& app, std::string& error) const {
    const std::optional<std::string> checked =
        legendary({"-v", "sync-saves", app, "--skip-upload", "--skip-download", "-y"}, error);
    if (!checked) {
        return std::nullopt;
    }
    std::optional<std::string> save = cloudSaveIn(*checked, app);
    if (!save) {
        error = "legendary did not check its saves";
        return std::nullopt;
    }
    const std::int64_t made = cloudSaveTime(*save).value_or(0);
    return CloudSaveSet{.mark = std::move(*save), .modified = made, .bytes = 0};
}

std::optional<CloudLook> EpicCloud::look(const std::stop_token& /*stop*/, const library::Game& game,
                                         std::string& error) {
    fs::path folder = saveFolder(game.sourceId, error);
    std::optional<CloudSaveSet> cloud =
        folder.empty() ? std::nullopt : newestOf(game.sourceId, error);
    if (!cloud) {
        return std::nullopt;
    }
    return CloudLook{.folders = {SaveFolder{.name = {}, .folder = std::move(folder)}},
                     .cloud = std::move(*cloud)};
}

std::optional<CloudSaveSet> EpicCloud::take(const std::stop_token& /*stop*/,
                                            const library::Game& game, const CloudLook& seen,
                                            std::string& error) {
    if (!legendary({"sync-saves", game.sourceId, "--force-download", "-y", "--accept-path"},
                   error)) {
        return std::nullopt;
    }
    return seen.cloud;
}

bool EpicCloud::copy(const std::stop_token& /*stop*/, const library::Game& /*game*/,
                     const CloudLook& /*seen*/, const fs::path& /*into*/, std::string& error) {
    error = "legendary brings saves only into the game's own folder";
    return false;
}

std::optional<CloudSaveSet> EpicCloud::give(const std::stop_token& /*stop*/,
                                            const library::Game& game, const CloudLook& /*seen*/,
                                            std::string& error) {
    if (!legendary({"sync-saves", game.sourceId, "--force-upload", "-y", "--accept-path"}, error)) {
        return std::nullopt;
    }
    return newestOf(game.sourceId, error);
}

} // namespace opensu::save_sync
