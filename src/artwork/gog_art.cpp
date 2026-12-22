#include "gog_art.hpp"

#include <nlohmann/json.hpp>

namespace opensu::artwork {

std::string gogImageUrl(std::string_view body, std::string_view picture, std::string_view formatter,
                        std::string_view extension) {
    const nlohmann::json document = nlohmann::json::parse(body, nullptr, false);
    const nlohmann::json game =
        document.is_object() ? document.value("game", nlohmann::json{}) : nlohmann::json{};
    const nlohmann::json image =
        game.is_object() ? game.value(std::string{picture}, nlohmann::json{}) : nlohmann::json{};
    if (!image.is_object()) {
        return {};
    }
    std::string url = image.value("url_format", "");
    const auto fill = [&url](std::string_view key, std::string_view value) {
        for (std::size_t at = url.find(key); at != std::string::npos; at = url.find(key, at)) {
            url.replace(at, key.size(), value);
            at += value.size();
        }
    };
    fill("{formatter}", formatter);
    fill("{ext}", extension);
    return url;
}

} // namespace opensu::artwork
