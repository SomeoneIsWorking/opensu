#include "browser_options.hpp"

#include <algorithm>
#include <array>
#include <cctype>

namespace opensu::browser {

std::optional<Options> parseOptions(std::span<const std::string_view> args) {
    Options options;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string_view arg = args[i];
        if (arg == "--pick-image") {
            options.pickImage = true;
            continue;
        }
        if (arg == "--watch-text") {
            options.watchText = true;
            continue;
        }
        if (arg == "--help" || arg == "-h") {
            options.help = true;
            return options;
        }
        if (arg == "--profile" || arg == "--watch") {
            if (i + 1 >= args.size()) {
                return std::nullopt;
            }
            const std::string value{args[++i]};
            if (arg == "--profile") {
                options.profile = value;
            } else {
                options.watch = value;
            }
            continue;
        }
        if (arg.starts_with('-') || !options.url.empty()) {
            return std::nullopt;
        }
        options.url = std::string{arg};
    }
    if (options.url.empty() || (options.watchText && options.watch.empty())) {
        return std::nullopt;
    }
    return options;
}

std::string resultLine(std::string_view result) {
    std::string line{resultPrefix};
    line += result;
    std::ranges::replace_if(
        line,
        [](char c) {
            return c == '\n' || c == '\r';
        },
        ' ');
    line += '\n';
    return line;
}

bool pickable(std::string_view uri) {
    return uri.starts_with("https://") || uri.starts_with("http://");
}

std::string addressOf(std::string_view typed) {
    while (!typed.empty() && std::isspace(static_cast<unsigned char>(typed.front())) != 0) {
        typed.remove_prefix(1);
    }
    while (!typed.empty() && std::isspace(static_cast<unsigned char>(typed.back())) != 0) {
        typed.remove_suffix(1);
    }
    if (typed.find("://") != std::string_view::npos) {
        return std::string{typed};
    }
    const bool word = typed.find(' ') == std::string_view::npos;
    if (word && typed.find('.') != std::string_view::npos) {
        return "https://" + std::string{typed};
    }
    std::string query;
    for (const char c : typed) {
        const auto byte = static_cast<unsigned char>(c);
        if (std::isalnum(byte) != 0 || c == '-' || c == '_' || c == '.' || c == '~') {
            query += c;
        } else if (c == ' ') {
            query += '+';
        } else {
            constexpr std::array<char, 16> hex{'0', '1', '2', '3', '4', '5', '6', '7',
                                               '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
            query += '%';
            query += hex[byte >> 4U];
            query += hex[byte & 15U];
        }
    }
    return "https://duckduckgo.com/?q=" + query;
}

} // namespace opensu::browser
