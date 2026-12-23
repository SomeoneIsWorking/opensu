#include "play_handover.hpp"

#include <cstddef>
#include <stop_token>

#include "control_token.hpp"
#include "lucent/log.h"
#include "net/web_client.hpp"

namespace opensu::app {
namespace {

/// Posts `body` to `route` of the openSU that runs; whether it took it.
bool ask(const config::Config& config, const std::string& route, const std::string& body) {
    constexpr std::size_t mostAnswer = 4096;
    const net::WebClient web;
    const auto answer = web.request(
        std::stop_token{}, "http://127.0.0.1:" + std::to_string(config.controlPort) + route,
        {std::string{controlTokenHeader} + ": " +
         readControlToken(controlTokenFile(config.runtimeDir, config.controlPort))},
        net::WebClient::Guard{.maxBody = mostAnswer,
                              .refusal =
                                  [](const std::string&) {
                                      return std::string{};
                                  }},
        net::WebClient::Sent{.method = "POST", .body = body, .user = {}, .password = {}});
    if (!answer || answer->status != 200) {
        lucent::error("play", "the " OPENSU_DISPLAY_NAME " that runs did not take {}: {}", body,
                      answer ? answer->body : answer.error());
        return false;
    }
    return true;
}

} // namespace

bool playInRunning(const config::Config& config, const std::string& id) {
    return ask(config, "/game/play", id);
}

bool addInRunning(const config::Config& config, const std::string& path) {
    return ask(config, "/game/add", path);
}

} // namespace opensu::app
