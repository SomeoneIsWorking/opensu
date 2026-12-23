#include "fumarole_lines.hpp"

#include <nlohmann/json.hpp>

namespace opensu::library::fumarole {

using nlohmann::json;

std::string commandLine(const std::vector<std::string>& words) {
    return json(words).dump(-1, ' ', false, json::error_handler_t::replace);
}

namespace lines {

std::string textOf(const json& object, const char* key) {
    const auto found = object.find(key);
    return found != object.end() && found->is_string() ? found->get<std::string>() : std::string{};
}

std::uint64_t countOf(const json& object, const char* key) {
    const auto found = object.find(key);
    return found != object.end() && found->is_number_unsigned() ? found->get<std::uint64_t>() : 0;
}

bool flagOf(const json& object, const char* key) {
    const auto found = object.find(key);
    return found != object.end() && *found == true;
}

std::vector<std::string> textsOf(const json& object, const char* key) {
    std::vector<std::string> texts;
    if (const auto found = object.find(key); found != object.end() && found->is_array()) {
        for (const json& text : *found) {
            if (text.is_string()) {
                texts.push_back(text.get<std::string>());
            }
        }
    }
    return texts;
}

} // namespace lines
} // namespace opensu::library::fumarole
