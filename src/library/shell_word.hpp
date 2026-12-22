// shell_word — text as one word of a POSIX shell's command line.
#pragma once

#include <string>
#include <string_view>

namespace opensu::library {

/// `text` in single quotes, so a shell reads it as one word and expands nothing in it.
[[nodiscard]] std::string shellWord(std::string_view text);

} // namespace opensu::library
