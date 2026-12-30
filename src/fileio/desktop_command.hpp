// desktop_command — a program's path as the first word of a desktop entry's Exec value.
#pragma once

#include <string>

namespace opensu::fileio {

/// `program` as that word, quoted and escaped where it has to be, `%` included.
[[nodiscard]] std::string desktopCommandWord(const std::string& program);

} // namespace opensu::fileio
