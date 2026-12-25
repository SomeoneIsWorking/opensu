#include "release_index.hpp"

#include <nlohmann/json.hpp>

#include "lucent/log.h"

namespace opensu::library::roms {
namespace {

using json = nlohmann::json;

/// One check asks for many releases; they are answered from one copy of the index.
constexpr std::chrono::minutes askedAgainAfter{10};

} // namespace

std::optional<std::string> indexedRelease(std::string_view text, const std::string& api,
                                          std::int64_t now) {
    const json index = json::parse(text, nullptr, false);
    if (!index.is_object() || !index.contains("made") || !index["made"].is_number_integer() ||
        !index.contains("releases") || !index["releases"].is_object()) {
        return std::nullopt;
    }
    if (std::chrono::seconds{now - index["made"].get<std::int64_t>()} > indexLasts) {
        return std::nullopt;
    }
    const auto found = index["releases"].find(api);
    return found != index["releases"].end() ? std::optional{found->dump()} : std::nullopt;
}

std::optional<std::string> publishedRelease(const std::stop_token& stop,
                                            const net::KeptListings& listings,
                                            const std::string& address, const std::string& api) {
    const net::Result<std::string> text = listings.get(stop, address, {}, askedAgainAfter);
    if (!text) {
        if (!text.stopped()) {
            lucent::info("emulators", "the release index cannot be read: {}", text.error());
        }
        return std::nullopt;
    }
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    std::optional<std::string> release =
        indexedRelease(*text, api, std::chrono::duration_cast<std::chrono::seconds>(now).count());
    if (!release) {
        lucent::info("emulators", "the release index does not answer for {}", api);
    }
    return release;
}

} // namespace opensu::library::roms
