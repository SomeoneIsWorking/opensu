#include "gog_art.hpp"

#include <nlohmann/json.hpp>

namespace opensu::artwork {

std::string gogImageUrl(std::string_view body, const GogImage& image) {
    const nlohmann::json document = nlohmann::json::parse(body, nullptr, false);
    const nlohmann::json game =
        document.is_object() ? document.value("game", nlohmann::json{}) : nlohmann::json{};
    const nlohmann::json found = game.is_object()
                                     ? game.value(std::string{image.picture}, nlohmann::json{})
                                     : nlohmann::json{};
    if (!found.is_object()) {
        return {};
    }
    std::string url = found.value("url_format", "");
    const auto fill = [&url](std::string_view key, std::string_view value) {
        for (std::size_t at = url.find(key); at != std::string::npos; at = url.find(key, at)) {
            url.replace(at, key.size(), value);
            at += value.size();
        }
    };
    fill("{formatter}", image.formatter);
    fill("{ext}", image.extension);
    return url;
}

} // namespace opensu::artwork
