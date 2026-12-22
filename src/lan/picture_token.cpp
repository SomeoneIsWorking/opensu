#include "picture_token.hpp"

#include <chrono>
#include <span>
#include <system_error>

#include "secrets/crypto.hpp"
#include "secrets/secret.hpp"
#include "wire.hpp"

namespace opensu::lan {

std::string pictureToken(const std::string& gameId, const std::filesystem::path& file) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (file.empty() || !fs::is_regular_file(file, ec)) {
        return {};
    }
    const std::uintmax_t size = fs::file_size(file, ec);
    // libc++'s file clock counts in a 128-bit type, which std::to_string does not take.
    const auto written = std::chrono::duration_cast<std::chrono::nanoseconds>(
                             fs::last_write_time(file, ec).time_since_epoch())
                             .count();
    if (ec) {
        return {};
    }
    const secrets::crypto::Bytes digest =
        secrets::crypto::sha256(gameId + "\n" + file.string() + "\n" + std::to_string(size) + "\n" +
                                std::to_string(written));
    return secrets::hexText(std::span{digest}.first(wire::coverTokenBytes));
}

} // namespace opensu::lan
