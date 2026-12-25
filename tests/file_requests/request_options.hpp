// request_options — what file_request_program is told on its command line.
#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::file_requests {

enum class Kind : std::uint8_t { Open, Folder, Save, SaveFiles };
enum class Through : std::uint8_t { Sdl, Portal };

struct Filter {
    std::string name;
    /// The endings it takes ("png;jpg"), "*" for every file.
    std::string endings;
};

struct RequestOptions {
    bool help{false};
    Kind kind{Kind::Open};
    Through through{Through::Sdl};
    std::string title;
    /// The folder to start in; empty to name none.
    std::string start;
    /// The name proposed to save under; several for `SaveFiles`.
    std::vector<std::string> names;
    std::vector<Filter> filters;
    std::string accept;
    bool multiple{false};
    /// How many requests are up at once.
    int times{1};
    /// Close the request, or the program, this long after asking.
    std::optional<std::chrono::milliseconds> withdrawAfter;
    std::optional<std::chrono::milliseconds> exitAfter;
    /// Shows a window, as a game does.
    bool window{false};
    /// Keeps running once every request is answered.
    bool stay{false};
};

inline constexpr std::string_view usage =
    "file_request_program — asks the player for a file or folder as a game does, and prints the\n"
    "answers, one JSON object a line: request, response (chosen, cancelled, withdrawn, failed),\n"
    "paths, and through the portal the filter chosen. Exits once every request has its answer:\n"
    "0, or 1 when one failed.\n"
    "\n"
    "  file_request_program [options] open|folder|save|save-files\n"
    "\n"
    "  --through sdl|portal   SDL3's file dialogs (default), or the desktop portal over D-Bus\n"
    "  --title TEXT           the request's title\n"
    "  --start DIR            the folder to start in\n"
    "  --name NAME            the name to save under; may be repeated for save-files\n"
    "  --filter NAME=ENDINGS  a filter such as \"Pictures=png;jpg\" or \"All=*\"; may be repeated\n"
    "  --accept TEXT          what the button that takes the choice says\n"
    "  --multiple             several files or folders may be chosen\n"
    "  --times N              makes the request N times at once\n"
    "  --withdraw-after MS    closes the requests again after MS (portal only)\n"
    "  --exit-after MS        exits without waiting for an answer after MS\n"
    "  --window               shows a fullscreen window, as a game does\n"
    "  --stay                 keeps running once every request is answered\n"
    "  --help                 prints this\n";

/// Reads `args`. Throws std::invalid_argument naming what it cannot read.
[[nodiscard]] RequestOptions parseOptions(std::span<const std::string> args);

} // namespace opensu::file_requests
