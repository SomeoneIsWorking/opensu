#include "gog_cloud.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <fstream>
#include <stdexcept>
#include <system_error>
#include <utility>

#include <nlohmann/json.hpp>

#include "clock/iso_time.hpp"
#include "fileio/ignoring_case.hpp"
#include "fileio/relative_path.hpp"
#include "game.hpp"
#include "gog_content.hpp"
#include "gog_game_client.hpp"
#include "zip/zlib_text.hpp"

namespace opensu::library::gog {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

/// Galaxy's version its configuration is asked for (Heroic's GOG_REMOTE_CONFIG_COMPONENT_VERSION).
constexpr std::string_view galaxyVersion = "2.0.45";
/// GOG's mark of a deleted file: the MD5 of an empty gzip stream (gogdl/saves.py).
constexpr std::string_view deletedMd5 = "aadd86936a80ee8a369579c3926f1b3c";
/// How gogdl names itself to GOG's cloud (gogdl/saves.py).
constexpr const char* cloudClient =
    "GOGGalaxyCommunicationService/2.0.13.27 (Windows_32bit) dont_sync_marker/true "
    "installation_source/gog";
constexpr std::size_t largestListing = std::size_t{16} << 20U;
constexpr std::size_t largestSave = std::size_t{512} << 20U;
constexpr long notFound = 404;

std::string textOf(const json& value, const char* key) {
    const auto found = value.find(key);
    return found != value.end() && found->is_string() ? found->get<std::string>() : std::string{};
}

json objectIn(const json& value, const char* key) {
    const auto found = value.is_object() ? value.find(key) : value.end();
    return value.is_object() && found != value.end() && found->is_object() ? *found
                                                                           : json::object();
}

} // namespace

std::vector<CloudLocation> cloudLocationsIn(std::string_view config, std::string_view clientId) {
    const json document = json::parse(config, nullptr, false);
    const json storage =
        objectIn(objectIn(objectIn(document, "content"), "Windows"), "cloudStorage");
    const auto enabled = storage.find("enabled");
    if (enabled == storage.end() || !enabled->is_boolean() || !enabled->get<bool>()) {
        return {};
    }
    std::vector<CloudLocation> locations;
    if (const auto listed = storage.find("locations");
        listed != storage.end() && listed->is_array()) {
        for (const json& entry : *listed) {
            CloudLocation location{.name = entry.is_object() ? textOf(entry, "name") : "",
                                   .place = entry.is_object() ? textOf(entry, "location") : ""};
            if (!location.name.empty() && !location.place.empty()) {
                locations.push_back(std::move(location));
            }
        }
    }
    if (locations.empty()) {
        locations.push_back({.name = "__default",
                             .place = "<?APPLICATION_DATA_LOCAL?>/GOG.com/Galaxy/Applications/" +
                                      std::string{clientId} + "/Storage/Shared/Files"});
    }
    return locations;
}

std::string installedClientId(const fs::path& installFolder, std::string_view id) {
    std::ifstream in{installFolder / ("goggame-" + std::string{id} + ".info")};
    const json info = json::parse(in, nullptr, false);
    return info.is_object() ? textOf(info, "clientId") : std::string{};
}

std::vector<CloudLocation> askCloudLocations(const std::stop_token& stop, const net::WebClient& web,
                                             const Endpoints& endpoints,
                                             std::string_view clientId) {
    return cloudLocationsIn(
        bodyOf(web.get(stop, endpoints.remoteConfig + "/components/galaxy_client/clients/" +
                                 net::percentEncode(clientId) +
                                 "?component_version=" + std::string{galaxyVersion}),
               "save folders"),
        clientId);
}

fs::path windowsUserFolder(const fs::path& prefix) {
    const fs::path users = prefix / "drive_c" / "users";
    std::error_code ec;
    if (fs::is_directory(users / "steamuser", ec)) {
        return users / "steamuser";
    }
    for (fs::directory_iterator entry{users, ec}, end; !ec && entry != end; entry.increment(ec)) {
        if (entry->path().filename() != "Public" && entry->is_directory(ec)) {
            return entry->path();
        }
    }
    return {};
}

fs::path folderOf(std::string_view place, const fs::path& installFolder, const fs::path& user) {
    constexpr std::string_view open = "<?";
    constexpr std::string_view close = "?>";
    const std::size_t end = place.find(close);
    if (!place.starts_with(open) || end == std::string_view::npos) {
        return {};
    }
    const std::string_view variable = place.substr(open.size(), end - open.size());
    std::string rest{place.substr(end + close.size())};
    std::ranges::replace(rest, '\\', '/');
    rest.erase(0, std::min(rest.find_first_not_of('/'), rest.size()));
    while (rest.ends_with('/')) {
        rest.pop_back();
    }
    if (!fileio::staysInside(rest)) {
        return {};
    }
    if (variable == "INSTALL") {
        return installFolder.empty() ? fs::path{} : fileio::underIgnoringCase(installFolder, rest);
    }
    constexpr std::array<std::pair<std::string_view, std::string_view>, 5> folders{
        {{"SAVED_GAMES", "Saved Games"},
         {"DOCUMENTS", "Documents"},
         {"APPLICATION_DATA_LOCAL", "AppData/Local"},
         {"APPLICATION_DATA_LOCAL_LOW", "AppData/LocalLow"},
         {"APPLICATION_DATA_ROAMING", "AppData/Roaming"}}};
    const auto known = std::ranges::find(folders, variable, [](const auto& entry) {
        return entry.first;
    });
    if (known == folders.end() || user.empty()) {
        return {};
    }
    return fileio::underIgnoringCase(fileio::underIgnoringCase(user, known->second), rest);
}

std::vector<CloudFile> cloudFilesIn(std::string_view listing) {
    const json document = json::parse(listing, nullptr, false);
    if (!document.is_array()) {
        throw std::runtime_error{"GOG's list of cloud saves has an unexpected shape"};
    }
    std::vector<CloudFile> files;
    for (const json& entry : document) {
        if (!entry.is_object()) {
            continue;
        }
        CloudFile file{.name = textOf(entry, "name"),
                       .md5 = textOf(entry, "hash"),
                       .modified = clock::parseIsoTime(textOf(entry, "last_modified")).value_or(0),
                       .bytes = 0};
        if (const auto bytes = entry.find("bytes");
            bytes != entry.end() && bytes->is_number_unsigned()) {
            file.bytes = bytes->get<std::uint64_t>();
        }
        if (!file.name.empty() && file.md5 != deletedMd5) {
            files.push_back(std::move(file));
        }
    }
    return files;
}

CloudSaves::CloudSaves(const std::stop_token& stop, const net::WebClient& web, const Auth& auth,
                       std::string_view id)
    : web_{web} {
    const std::optional<GameClient> client = askGameClient(stop, web, auth.endpoints(), id);
    if (!client) {
        throw std::runtime_error{"GOG names no client of this game"};
    }
    const Token token = auth.gameToken(stop, *client);
    root_ = auth.endpoints().cloudStorage + "/v1/" + token.userId + "/" + client->id;
    authorization_ = "Authorization: Bearer " + token.accessToken;
}

net::WebClient::Answer CloudSaves::send(const std::stop_token& stop, const std::string& method,
                                        const std::string& name, std::optional<std::string> body,
                                        std::vector<std::string> headers) const {
    headers.push_back(authorization_);
    headers.push_back(std::string{"User-Agent: "} + cloudClient);
    headers.push_back(std::string{"X-Object-Meta-User-Agent: "} + cloudClient);
    const std::string url = name.empty() ? root_ : root_ + "/" + net::percentEncodePath(name);
    const net::WebClient::Guard guard{.maxBody = name.empty() ? largestListing : largestSave,
                                      .refusal =
                                          [this](const std::string& hop) {
                                              return hop.starts_with(root_)
                                                         ? std::string{}
                                                         : "GOG's cloud sends nowhere else";
                                          },
                                      .progress = {}};
    net::Result<net::WebClient::Answer> answer =
        web_.request(stop, url, headers, guard,
                     net::WebClient::Sent{
                         .method = method, .body = std::move(body), .user = {}, .password = {}});
    if (answer.stopped()) {
        throw RequestStopped{};
    }
    if (!answer) {
        throw std::runtime_error{"cannot reach GOG's cloud saves (" + answer.error() + ")"};
    }
    // An account that never saved this game has no list, and a file may be gone already.
    const bool none = answer->status == notFound && (name.empty() || method == "DELETE");
    if (answer->status / 100 != 2 && !none) {
        throw std::runtime_error{std::format("GOG's cloud answered HTTP {} for {}", answer->status,
                                             name.empty() ? "the list" : name)};
    }
    return std::move(*answer);
}

std::vector<CloudFile> CloudSaves::list(const std::stop_token& stop) const {
    const net::WebClient::Answer answer =
        send(stop, "GET", {}, std::nullopt, {"Accept: application/json"});
    return answer.status == notFound ? std::vector<CloudFile>{} : cloudFilesIn(answer.body);
}

std::string CloudSaves::read(const std::stop_token& stop, const CloudFile& file) const {
    const net::WebClient::Answer answer = send(stop, "GET", file.name, std::nullopt, {});
    std::optional<std::string> bytes =
        md5Hex(answer.body) == file.md5 ? zip::inflateGzip(answer.body, largestSave) : std::nullopt;
    if (!bytes) {
        throw std::runtime_error{file.name + " arrived different from GOG's copy"};
    }
    return std::move(*bytes);
}

void CloudSaves::write(const std::stop_token& stop, const std::string& name, std::string_view bytes,
                       std::int64_t modified) const {
    std::optional<std::string> packed = zip::gzip(bytes);
    if (!packed) {
        throw std::runtime_error{name + " cannot be packed"};
    }
    const std::string written =
        std::format("{:%FT%T}+00:00", std::chrono::sys_seconds{std::chrono::seconds{modified}});
    std::vector<std::string> headers{
        "Content-Encoding: gzip",
        "Content-Type: application/octet-stream",
        "X-Object-Meta-LocalLastModified: " + written,
        "Etag: " + md5Hex(*packed),
    };
    static_cast<void>(send(stop, "PUT", name, std::move(packed), std::move(headers)));
}

void CloudSaves::remove(const std::stop_token& stop, const std::string& name) const {
    static_cast<void>(send(stop, "DELETE", name, std::nullopt, {}));
}

std::string CloudSaves::storedMd5(std::string_view bytes) {
    const std::optional<std::string> packed = zip::gzip(bytes);
    return packed ? md5Hex(*packed) : std::string{};
}

} // namespace opensu::library::gog
