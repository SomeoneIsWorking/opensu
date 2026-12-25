#include "gog_game_client.hpp"

#include <stdexcept>

#include <nlohmann/json.hpp>

#include "game.hpp"
#include "gog_builds.hpp"
#include "zip/zlib_text.hpp"

namespace opensu::library::gog {
namespace {

using nlohmann::json;

constexpr std::size_t maxManifest = std::size_t{16} << 20U;

} // namespace

std::string bodyOf(const net::Result<std::string>& answer, const char* what) {
    if (answer.stopped()) {
        throw RequestStopped{};
    }
    if (!answer) {
        throw std::runtime_error{"cannot read GOG's " + std::string{what} + " (" + answer.error() +
                                 ")"};
    }
    return *answer;
}

std::optional<GameClient> clientIn(std::string_view manifest) {
    const std::optional<std::string> plain = manifest.starts_with('{')
                                                 ? std::optional{std::string{manifest}}
                                                 : zip::inflateZlib(manifest, maxManifest);
    const json document = plain ? json::parse(*plain, nullptr, false) : json{};
    const auto text = [&document](const char* key) {
        const auto found = document.find(key);
        return found != document.end() && found->is_string() ? found->get<std::string>()
                                                             : std::string{};
    };
    if (!document.is_object()) {
        return std::nullopt;
    }
    GameClient client{.id = text("clientId"), .secret = text("clientSecret")};
    return client.id.empty() || client.secret.empty() ? std::nullopt : std::optional{client};
}

std::optional<GameClient> askGameClient(const std::stop_token& stop, const net::WebClient& web,
                                        const Endpoints& endpoints, std::string_view id) {
    const std::string builds =
        bodyOf(web.get(stop, endpoints.content + "/products/" + std::string{id} +
                                 "/os/windows/builds?generation=2"),
               "builds");
    const std::optional<std::string> manifest = offeredWindowsManifest(builds);
    return manifest ? clientIn(bodyOf(web.get(stop, *manifest), "build manifest")) : std::nullopt;
}

} // namespace opensu::library::gog
