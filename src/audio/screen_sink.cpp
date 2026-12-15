#include "screen_sink.hpp"

#include <nlohmann/json.hpp>

namespace opensu::audio {
namespace {

/// `pci-0000:09:00.1` and `0000:09:00.0` are functions of one PCI device: same domain, bus, slot.
bool sameDevice(std::string_view busPath, std::string_view gpu) {
    constexpr std::string_view prefix = "pci-";
    if (!busPath.starts_with(prefix)) {
        return false;
    }
    busPath.remove_prefix(prefix.size());
    const std::size_t function = gpu.rfind('.');
    if (function == std::string_view::npos) {
        return false;
    }
    return busPath.size() > function &&
           busPath.substr(0, function + 1) == gpu.substr(0, function + 1);
}

/// `object[key]` when both are objects, else an empty object.
nlohmann::json member(const nlohmann::json& object, const char* key) {
    if (!object.is_object()) {
        return nlohmann::json::object();
    }
    const auto found = object.find(key);
    return found != object.end() && found->is_object() ? *found : nlohmann::json::object();
}

std::string textOf(const nlohmann::json& object, const char* key) {
    if (!object.is_object()) {
        return {};
    }
    const auto found = object.find(key);
    return found != object.end() && found->is_string() ? found->get<std::string>() : std::string{};
}

} // namespace

std::vector<NamedSink> sinksOf(std::string_view sinks) {
    const nlohmann::json sinkList = nlohmann::json::parse(sinks, nullptr, false);
    std::vector<NamedSink> named;
    if (!sinkList.is_array()) {
        return named;
    }
    for (const nlohmann::json& sink : sinkList) {
        NamedSink entry{.sink = textOf(sink, "name"), .description = textOf(sink, "description")};
        if (!entry.sink.empty()) {
            named.push_back(std::move(entry));
        }
    }
    return named;
}

std::optional<ScreenSink> screenSinkOf(const ScreenIdentity& screen, std::string_view cards,
                                       std::string_view sinks) {
    if (screen.monitorName.empty()) {
        return std::nullopt;
    }
    const nlohmann::json cardList = nlohmann::json::parse(cards, nullptr, false);
    if (!cardList.is_array()) {
        return std::nullopt;
    }
    std::optional<ScreenSink> found;
    bool available = false;
    for (const nlohmann::json& card : cardList) {
        const nlohmann::json properties = member(card, "properties");
        if (!sameDevice(textOf(properties, "device.bus_path"), screen.gpu)) {
            continue;
        }
        const nlohmann::json ports = member(card, "ports");
        for (const auto& [port, info] : ports.items()) {
            const nlohmann::json portProperties = member(info, "properties");
            if (textOf(portProperties, "device.product.name") == screen.monitorName) {
                found = ScreenSink{
                    .card = textOf(card, "name"), .port = port, .sink = {}, .description = {}};
                available = textOf(info, "availability") != "not available";
            }
        }
    }
    if (!found || !available) {
        return found;
    }
    const nlohmann::json sinkList = nlohmann::json::parse(sinks, nullptr, false);
    if (!sinkList.is_array()) {
        return found;
    }
    for (const nlohmann::json& sink : sinkList) {
        const nlohmann::json properties = member(sink, "properties");
        if (textOf(properties, "device.name") == found->card &&
            textOf(sink, "active_port") == found->port) {
            found->sink = textOf(sink, "name");
            found->description = textOf(sink, "description");
        }
    }
    return found;
}

} // namespace opensu::audio
