#include "download.hpp"

#include <atomic>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "digest.hpp"

namespace opensu::epic {
namespace {

using nlohmann::json;

constexpr std::size_t largestAnswer = std::size_t{1024} * 1024;
constexpr std::size_t largestManifest = std::size_t{512} * 1024 * 1024;
/// More than a chunk's own header needs.
constexpr std::uint64_t aroundChunk = std::uint64_t{64} * 1024;

std::string textAt(const json& document, const char* field) {
    const auto found = document.find(field);
    return found != document.end() && found->is_string() ? found->get<std::string>()
                                                         : std::string{};
}

/// A build's chunks, from `first` of the servers that have them, and the next once one fails.
class Chunks final : public content::Store {
  public:
    Chunks(const net::WebClient& web, const Manifest& manifest, std::vector<std::string> servers,
           std::size_t first)
        : web_{web}, manifest_{manifest}, servers_{std::move(servers)}, server_{first} {
    }

    [[nodiscard]] Arrival
    fetch(std::size_t piece, int /*attempt*/, const std::stop_token& stop,
          const std::function<void(std::uint64_t arrived)>& arrived) const override {
        const content::Piece& wanted = manifest_.build.pieces[piece];
        const std::size_t server = server_;
        const net::Result<net::WebClient::Answer> answer = web_.request(
            stop, servers_[server] + "/" + manifest_.chunks[piece].path, {std::string{userAgent}},
            {.maxBody = static_cast<std::size_t>(wanted.packedSize + aroundChunk),
             .refusal = {},
             .progress = [&arrived](std::uint64_t received, std::uint64_t) {
                 arrived(received);
                 return true;
             }});
        if (answer.stopped()) {
            throw content::Stopped{};
        }
        if (!answer || answer->status != 200) {
            leave(server);
            return {.bytes = std::nullopt,
                    .reason = answer ? "HTTP " + std::to_string(answer->status) : answer.error()};
        }
        std::optional<std::string> bytes = unpackChunk(answer->body, wanted.size);
        const std::string& sum = manifest_.chunks[piece].sha1;
        if (!bytes || bytes->size() != wanted.size || (!sum.empty() && sha1(*bytes) != sum)) {
            leave(server);
            return {.bytes = std::nullopt, .reason = "damaged on the way"};
        }
        return {.bytes = std::move(bytes), .reason = {}};
    }

    [[nodiscard]] bool isPiece(std::size_t piece, std::string_view bytes) const override {
        const std::string& sum = manifest_.chunks[piece].sha1;
        return !sum.empty() && sha1(bytes) == sum;
    }

    [[nodiscard]] bool isFile(const content::File& file, const std::filesystem::path& place,
                              const std::stop_token& stop) const override {
        const std::optional<std::string> sum = sha1Of(place, stop);
        return sum && hexOf(*sum) == file.sum;
    }

  private:
    /// Every chunk after this one goes to the next server, unless another worker moved on already.
    void leave(std::size_t server) const {
        server_.compare_exchange_strong(server, (server + 1) % servers_.size());
    }

    const net::WebClient& web_;
    const Manifest& manifest_;
    std::vector<std::string> servers_;
    mutable std::atomic<std::size_t> server_;
};

} // namespace

struct Download::Offer {
    /// Its manifest, on each server that has the build.
    std::vector<std::string> manifests;
    /// The servers' folders the chunks lie under.
    std::vector<std::string> servers;
};

Download::Offer Download::offered(const std::stop_token& stop, const Asset& asset) const {
    const std::string url = hosts_.launcher + "/launcher/api/public/assets/v2/platform/" +
                            asset.system + "/namespace/" + net::percentEncode(asset.space) +
                            "/catalogItem/" + net::percentEncode(asset.item) + "/app/" +
                            net::percentEncode(asset.app) + "/label/Live";
    const net::Result<net::WebClient::Answer> answer = web_.request(
        stop, url, {std::string{userAgent}, session_.header(stop)}, {.maxBody = largestAnswer});
    if (answer.stopped()) {
        throw Stopped{};
    }
    if (!answer || answer->status != 200) {
        throw std::runtime_error{
            "Epic does not say where the game is (" +
            (answer ? "HTTP " + std::to_string(answer->status) : answer.error()) + ")."};
    }
    const json document = json::parse(answer->body, nullptr, false);
    Offer offer;
    const json::json_pointer manifests{"/elements/0/manifests"};
    if (!document.is_object() || !document.contains(manifests) ||
        !document.at(manifests).is_array()) {
        throw NothingOffered{"Epic offers no download of this game."};
    }
    for (const json& manifest : document.at(manifests)) {
        if (!manifest.is_object()) {
            continue;
        }
        std::string address = textAt(manifest, "uri");
        const std::size_t name = address.rfind('/');
        if (name == std::string::npos) {
            continue;
        }
        offer.servers.push_back(address.substr(0, name));
        char join = '?';
        if (const auto params = manifest.find("queryParams");
            params != manifest.end() && params->is_array()) {
            for (const json& param : *params) {
                if (param.is_object()) {
                    address += join + textAt(param, "name") + "=" + textAt(param, "value");
                    join = '&';
                }
            }
        }
        offer.manifests.push_back(std::move(address));
    }
    if (offer.manifests.empty()) {
        throw NothingOffered{"Epic offers no download of this game."};
    }
    return offer;
}

std::pair<Manifest, std::size_t> Download::read(const std::stop_token& stop,
                                                const Offer& offer) const {
    std::string reason;
    for (std::size_t server = 0; server < offer.manifests.size(); ++server) {
        const net::Result<net::WebClient::Answer> answer = web_.request(
            stop, offer.manifests[server], {std::string{userAgent}}, {.maxBody = largestManifest});
        if (answer.stopped()) {
            throw Stopped{};
        }
        if (answer && answer->status == 200) {
            return {readManifest(answer->body), server};
        }
        reason = answer ? "HTTP " + std::to_string(answer->status) : answer.error();
    }
    throw std::runtime_error{"The game's file list did not come (" + reason + ")."};
}

Manifest Download::manifest(const std::stop_token& stop, const Asset& asset) const {
    return read(stop, offered(stop, asset)).first;
}

Manifest Download::into(const std::stop_token& stop, const Asset& asset,
                        const std::filesystem::path& folder, const std::filesystem::path& files,
                        const content::Report& report) const {
    const Offer offer = offered(stop, asset);
    auto [manifest, server] = read(stop, offer);
    const Chunks chunks{web_, manifest, offer.servers, server};
    try {
        content::fill(stop,
                      {.store = chunks, .build = manifest.build, .folder = folder, .record = files},
                      report);
    } catch (const content::Stopped&) {
        throw Stopped{};
    }
    return std::move(manifest);
}

} // namespace opensu::epic
