// shell_word — text to and from the words of a POSIX shell's command line.
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace opensu::library {

/// `text` in single quotes, so a shell reads it as one word and expands nothing in it.
[[nodiscard]] std::string shellWord(std::string_view text);

/// `line` as a shell splits it: quotes of either kind and backslashes honoured, nothing expanded.
/// Empty when a quote is left open.
[[nodiscard]] std::vector<std::string> shellWords(std::string_view line);

} // namespace opensu::library
