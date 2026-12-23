// control_token — what a caller of the control channel shows to be the player's own: a word new at
// each start, in a file under the runtime folder that only the player's account can read. The
// machine's other accounts reach the same loopback port.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace opensu::app {

/// The request header that carries the token.
inline constexpr const char* controlTokenHeader = "X-OpenSU-Token";

/// Where the openSU whose channel listens on `port` keeps its token: `control-<port>.token`.
[[nodiscard]] std::filesystem::path controlTokenFile(const std::filesystem::path& runtimeDir,
                                                     std::uint16_t port);
[[nodiscard]] std::string makeControlToken();
/// Writes `token` to `file` for callers, once the port is openSU's. A file that cannot be written
/// is logged; no caller then gets in.
void publishControlToken(const std::filesystem::path& file, const std::string& token);
/// The token in `file`; empty when there is none to read.
[[nodiscard]] std::string readControlToken(const std::filesystem::path& file);

} // namespace opensu::app
