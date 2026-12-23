#include "control_token.hpp"

#include <cstddef>
#include <fstream>

#include "fileio/owner_only_write.hpp"
#include "lucent/log.h"
#include "secrets/crypto.hpp"
#include "secrets/secret.hpp"

namespace opensu::app {

std::filesystem::path controlTokenFile(const std::filesystem::path& runtimeDir,
                                       std::uint16_t port) {
    return runtimeDir / ("control-" + std::to_string(port) + ".token");
}

std::string makeControlToken() {
    constexpr std::size_t tokenBytes = 16;
    return secrets::hexText(secrets::crypto::randomBytes(tokenBytes));
}

void publishControlToken(const std::filesystem::path& file, const std::string& token) {
    std::string error;
    if (!fileio::writeOwnerOnly(file, token, error)) {
        lucent::error("control", "no caller can use the control channel: {}", error);
    }
}

std::string readControlToken(const std::filesystem::path& file) {
    std::ifstream in{file};
    std::string token;
    in >> token;
    return token;
}

} // namespace opensu::app
