// fumarole_lines — the JSON lines spoken with fumarole's sessions: the values of an answer by their
// keys, and a command's words as the line a session takes. Pure.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <nlohmann/json_fwd.hpp>

namespace opensu::library::fumarole {

/// `words` as the line a fumarole session takes.
[[nodiscard]] std::string commandLine(const std::vector<std::string>& words);

namespace lines {

/// The value at `key`, or an empty one where it is missing or of another kind.
[[nodiscard]] std::string textOf(const nlohmann::json& object, const char* key);
[[nodiscard]] std::uint64_t countOf(const nlohmann::json& object, const char* key);
[[nodiscard]] bool flagOf(const nlohmann::json& object, const char* key);
[[nodiscard]] std::vector<std::string> textsOf(const nlohmann::json& object, const char* key);

} // namespace lines
} // namespace opensu::library::fumarole
