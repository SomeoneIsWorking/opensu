// browser_options — opensu-browser's command line: the page to open, the profile it keeps its
// cookies and cache in, and the address prefix whose first visit it prints and exits on (a store's
// sign-in redirect), or the picking mode that prints the address of a picture the player picks.
#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace opensu::browser {

struct Options {
    std::string url;
    std::filesystem::path profile;
    /// Empty when no address ends the run.
    std::string watch;
    /// Picking a picture: its context menu and the bar offer it, and picking one ends the run.
    bool pickImage{false};
    bool help{false};
};

/// What `--help` prints.
inline constexpr std::string_view usage =
    "usage: opensu-browser [--profile DIR] [--watch PREFIX] [--pick-image] URL\n"
    "\n" OPENSU_DISPLAY_NAME
    "'s browser: a full-screen page with Back, Forward, Reload, an address field and\n"
    "Close.\n"
    "\n"
    "  --profile DIR   keep cookies and cache in DIR (default: none kept)\n"
    "  --watch PREFIX  when the page reaches an address starting with PREFIX, print it on\n"
    "                  standard output and exit 0\n"
    "  --pick-image    offer Use as cover on a picture's menu and Use this image on the bar\n"
    "                  while the page is a picture; print the picked picture's address on\n"
    "                  standard output and exit 0\n"
    "\n"
    "Exit status: 0 when closed, the watched address is reached or a picture is picked; 1\n"
    "for a bad command line.\n";

/// The options in `args` (argv without the program); nothing when they are not a valid command
/// line.
[[nodiscard]] std::optional<Options> parseOptions(std::span<const std::string_view> args);

/// Whether a picture at `uri` can be picked: one on the web, which openSU downloads.
[[nodiscard]] bool pickable(std::string_view uri);

/// What the address field's text opens: itself when it is an address, else a web search for it.
[[nodiscard]] std::string addressOf(std::string_view typed);

} // namespace opensu::browser
