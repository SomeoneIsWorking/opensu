#include "gog_content.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <span>
#include <stdexcept>

#include <nlohmann/json.hpp>
#include <openssl/evp.h>

#include "fileio/relative_path.hpp"
#include "lucent/text.h"

namespace opensu::library::gog {
namespace {

using nlohmann::json;

constexpr int supportedVersion = 2;
constexpr std::size_t md5Digits = 32;
constexpr std::string_view everyLanguage = "*";
constexpr std::string_view pathMark = "{path}";

json parsed(std::string_view text, const char* what) {
    json document = json::parse(text, nullptr, false);
    if (!document.is_object()) {
        throw std::runtime_error{"GOG's " + std::string{what} + " has an unexpected shape"};
    }
    return document;
}

const json::array_t noItems;

/// The array at `key`, empty when there is none.
const json::array_t& listAt(const json& object, const char* key) {
    const auto found = object.find(key);
    return found != object.end() && found->is_array() ? found->get_ref<const json::array_t&>()
                                                      : noItems;
}

bool lists(const json::array_t& values, std::string_view text) {
    return std::ranges::any_of(values, [text](const json& value) {
        return value.is_string() && value.get_ref<const std::string&>() == text;
    });
}

std::string hash(const json& object, const char* key) {
    std::string value = object.value(key, "");
    if (value.size() != md5Digits ||
        value.find_first_not_of("0123456789abcdef") != std::string::npos) {
        throw std::runtime_error{"GOG names a file part by something other than its hash"};
    }
    return value;
}

std::vector<Chunk> chunksOf(const json& object) {
    std::vector<Chunk> chunks;
    for (const json& chunk : listAt(object, "chunks")) {
        chunks.push_back({.packedMd5 = hash(chunk, "compressedMd5"),
                          .packedSize = chunk.value("compressedSize", std::uint64_t{0}),
                          .md5 = hash(chunk, "md5"),
                          .size = chunk.value("size", std::uint64_t{0})});
    }
    return chunks;
}

/// `item`'s path in the game's folder.
std::string placeOf(const json& item, std::string_view product) {
    std::string path = item.value("path", "");
    std::ranges::replace(path, '\\', '/');
    while (path.starts_with('/')) {
        path.erase(0, 1);
    }
    while (path.ends_with('/')) {
        path.pop_back();
    }
    if (path.empty() || !fileio::staysInside(path)) {
        throw std::runtime_error{"GOG lists a file outside the game's folder: " + path};
    }
    if (lists(listAt(item, "flags"), "support")) {
        return "gog-support/" + std::string{product} + "/" + path;
    }
    return path;
}

bool speaksEnglish(const json& depot) {
    const json::array_t& languages = listAt(depot, "languages");
    return languages.empty() || lists(languages, everyLanguage) || lists(languages, "en-US") ||
           lists(languages, "en");
}

bool runsOn(const json& depot, std::string_view bits) {
    const json::array_t& bitness = listAt(depot, "osBitness");
    return bitness.empty() || lists(bitness, bits);
}

} // namespace

std::uint64_t ContentFile::size() const noexcept {
    if (slice) {
        return slice->size;
    }
    std::uint64_t total = 0;
    for (const Chunk& chunk : chunks) {
        total += chunk.size;
    }
    return total;
}

Build parseBuild(std::string_view manifest, std::string_view product) {
    const json document = parsed(manifest, "build");
    if (document.value("version", 0) != supportedVersion) {
        throw std::runtime_error{"GOG offers this game in an older format openSU does not read"};
    }
    Build build{.id = document.value("buildId", ""),
                .folder = document.value("installDirectory", ""),
                .depots = {},
                .dependencies = {}};
    if (build.folder.empty() || build.folder.find('/') != std::string::npos ||
        !fileio::staysInside(build.folder)) {
        throw std::runtime_error{"GOG names no folder for this game"};
    }
    std::vector<const json*> depots;
    for (const json& depot : listAt(document, "depots")) {
        if (depot.is_object() && depot.value("productId", "") == product && speaksEnglish(depot)) {
            depots.push_back(&depot);
        }
    }
    // A game with no 64-bit files at all is a 32-bit one.
    const auto wide = [](const json* depot) {
        return runsOn(*depot, "64");
    };
    const std::string_view bits = std::ranges::any_of(depots, wide) ? "64" : "32";
    for (const json* depot : depots) {
        if (runsOn(*depot, bits)) {
            build.depots.push_back(hash(*depot, "manifest"));
        }
    }
    if (build.depots.empty()) {
        throw std::runtime_error{"GOG lists no files for this game"};
    }
    for (const json& dependency : listAt(document, "dependencies")) {
        if (dependency.is_string()) {
            build.dependencies.push_back(dependency.get<std::string>());
        }
    }
    return build;
}

DepotContent parseDepot(std::string_view manifest, std::string_view product) {
    const json document = parsed(manifest, "file list");
    const auto depot = document.find("depot");
    if (depot == document.end() || !depot->is_object()) {
        throw std::runtime_error{"GOG's file list has an unexpected shape"};
    }
    std::vector<Chunk> container;
    if (const auto shared = depot->find("smallFilesContainer");
        shared != depot->end() && shared->is_object()) {
        container = chunksOf(*shared);
    }
    DepotContent content;
    for (const json& item : listAt(*depot, "items")) {
        const std::string type = item.is_object() ? item.value("type", "") : "";
        if (type == "DepotDirectory") {
            content.folders.push_back(placeOf(item, product));
        } else if (type == "DepotFile") {
            ContentFile file{.path = placeOf(item, product), .chunks = {}};
            const auto place = item.find("sfcRef");
            if (place != item.end() && place->is_object() && !container.empty()) {
                file.chunks = container;
                file.slice = ContentFile::Slice{.offset = place->value("offset", std::uint64_t{0}),
                                                .size = place->value("size", std::uint64_t{0})};
            } else {
                file.chunks = chunksOf(item);
            }
            content.files.push_back(std::move(file));
        }
    }
    return content;
}

std::vector<std::string> parseDependencies(std::string_view repository,
                                           const std::vector<std::string>& wanted) {
    const json document = parsed(repository, "list of shared parts");
    std::vector<std::string> manifests;
    for (const json& depot : listAt(document, "depots")) {
        if (!depot.is_object() ||
            std::ranges::find(wanted, depot.value("dependencyId", "")) == wanted.end()) {
            continue;
        }
        const json program = depot.value("executable", json::object());
        if (!program.is_object() || !program.value("path", "").starts_with("__redist")) {
            manifests.push_back(hash(depot, "manifest"));
        }
    }
    return manifests;
}

std::vector<std::string> parseLinks(std::string_view answer) {
    const json document = parsed(answer, "download answer");
    std::multimap<int, std::string> byPriority;
    for (const json& link : listAt(document, "urls")) {
        const std::string format = link.is_object() ? link.value("url_format", "") : "";
        const json parameters =
            link.is_object() ? link.value("parameters", json::object()) : json::object();
        std::string address;
        // The answer's own `path` stays before the chunk's.
        for (std::size_t at = 0; at < format.size();) {
            const std::size_t open = format.find('{', at);
            const std::size_t close = format.find('}', open);
            if (open == std::string::npos || close == std::string::npos) {
                address += format.substr(at);
                break;
            }
            address += format.substr(at, open - at);
            const std::string name = format.substr(open + 1, close - open - 1);
            if (const auto value = parameters.find(name); value != parameters.end()) {
                address += value->is_string() ? value->get<std::string>() : value->dump();
            }
            if (name == "path") {
                address += pathMark;
            }
            at = close + 1;
        }
        if (address.find(pathMark) != std::string::npos) {
            byPriority.emplace(link.value("priority", 0), std::move(address));
        }
    }
    if (byPriority.empty()) {
        throw std::runtime_error{"GOG gives no address to download this game from"};
    }
    std::vector<std::string> addresses;
    for (auto& [priority, address] : byPriority) {
        addresses.push_back(std::move(address));
    }
    return addresses;
}

std::string chunkUrl(std::string_view address, std::string_view name) {
    std::string url{address};
    const std::size_t at = url.find(pathMark);
    if (at != std::string::npos) {
        const bool slash = at > 0 && url[at - 1] == '/';
        url.replace(at, pathMark.size(), (slash ? "" : "/") + shardedName(name));
    }
    return url;
}

std::string shardedName(std::string_view name) {
    std::string sharded{name.substr(0, 2)};
    sharded.append("/").append(name.substr(2, 2)).append("/").append(name);
    return sharded;
}

std::string md5Hex(std::string_view bytes) {
    std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
    unsigned int length = 0;
    if (EVP_Digest(bytes.data(), bytes.size(), digest.data(), &length, EVP_md5(), nullptr) != 1) {
        throw std::runtime_error{"libcrypto cannot hash"};
    }
    return lucent::text::hex(std::span{digest}.first(length));
}

} // namespace opensu::library::gog
