// browser_options — paintedwall-browser's command line: the page to open, the profile it keeps its
// cookies and cache in, and the address prefix whose first visit it prints and exits on (a store's
// sign-in redirect).
#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace paintedwall::browser {

struct Options {
    std::string url;
    std::filesystem::path profile;
    /// Empty when no address ends the run.
    std::string watch;
    bool help{false};
};

/// What `--help` prints.
inline constexpr std::string_view usage =
    "usage: paintedwall-browser [--profile DIR] [--watch PREFIX] URL\n"
    "\n"
    "Painted Wall's browser: a full-screen page with Back, Forward, Reload, an address field and\n"
    "Close.\n"
    "\n"
    "  --profile DIR   keep cookies and cache in DIR (default: none kept)\n"
    "  --watch PREFIX  when the page reaches an address starting with PREFIX, print it on\n"
    "                  standard output and exit 0\n"
    "\n"
    "Exit status: 0 when closed or the watched address is reached, 1 for a bad command line.\n";

/// The options in `args` (argv without the program); nothing when they are not a valid command
/// line.
[[nodiscard]] std::optional<Options> parseOptions(std::span<const std::string_view> args);

/// What the address field's text opens: itself when it is an address, else a web search for it.
[[nodiscard]] std::string addressOf(std::string_view typed);

} // namespace paintedwall::browser
