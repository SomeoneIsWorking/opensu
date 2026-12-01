#include "locations.hpp"

#include <optional>
#include <stdexcept>
#include <string>

namespace paintedwall::config {
namespace {

std::filesystem::path required(std::optional<std::filesystem::path> resolved, const char* what) {
    if (!resolved) {
        throw std::runtime_error{std::string{"Painted Wall's "} + what +
                                 " directory cannot be resolved from the environment"};
    }
    return *std::move(resolved);
}

} // namespace

Locations Locations::resolve(const lucent::platform::Environment& environment) {
    namespace platform = lucent::platform;
    return Locations{
        .configDir =
            required(platform::resolve_user_data_directory(PAINTEDWALL_LOCATION_NAME, environment),
                     "config"),
        .dataDir = required(
            platform::resolve_data_directory(PAINTEDWALL_LOCATION_NAME, environment), "data"),
        .cacheDir = required(
            platform::resolve_cache_directory(PAINTEDWALL_LOCATION_NAME, environment), "cache"),
        .runtimeDir = required(
            platform::resolve_runtime_directory(PAINTEDWALL_LOCATION_NAME, environment), "runtime"),
        .stateDir = required(
            platform::resolve_state_directory(PAINTEDWALL_LOCATION_NAME, environment), "state"),
    };
}

std::optional<Locations>
Locations::resolveFormer(const lucent::platform::Environment& environment) {
    namespace platform = lucent::platform;
    const char* name = PAINTEDWALL_FORMER_LOCATION_NAME;
    auto config = platform::resolve_user_data_directory(name, environment);
    auto data = platform::resolve_data_directory(name, environment);
    auto cache = platform::resolve_cache_directory(name, environment);
    auto runtime = platform::resolve_runtime_directory(name, environment);
    auto state = platform::resolve_state_directory(name, environment);
    if (!config || !data || !cache || !runtime || !state) {
        return std::nullopt;
    }
    return Locations{.configDir = *std::move(config),
                     .dataDir = *std::move(data),
                     .cacheDir = *std::move(cache),
                     .runtimeDir = *std::move(runtime),
                     .stateDir = *std::move(state)};
}

} // namespace paintedwall::config
