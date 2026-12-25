#include "request_options.hpp"

#include <charconv>
#include <stdexcept>

namespace opensu::file_requests {
namespace {

int number(const std::string& text) {
    int value = 0;
    const char* end = text.data() + text.size();
    const auto [read, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || read != end || value < 0) {
        throw std::invalid_argument{"not a number: " + text};
    }
    return value;
}

Kind kindOf(const std::string& word) {
    if (word == "open") {
        return Kind::Open;
    }
    if (word == "folder") {
        return Kind::Folder;
    }
    if (word == "save") {
        return Kind::Save;
    }
    if (word == "save-files") {
        return Kind::SaveFiles;
    }
    throw std::invalid_argument{"unknown word: " + word};
}

Filter filterOf(const std::string& text) {
    const std::size_t equals = text.find('=');
    if (equals == std::string::npos) {
        throw std::invalid_argument{"a filter is NAME=ENDINGS: " + text};
    }
    return {.name = text.substr(0, equals), .endings = text.substr(equals + 1)};
}

Through throughOf(const std::string& word) {
    if (word == "sdl") {
        return Through::Sdl;
    }
    if (word == "portal") {
        return Through::Portal;
    }
    throw std::invalid_argument{"--through takes sdl or portal, not " + word};
}

} // namespace

RequestOptions parseOptions(std::span<const std::string> args) {
    RequestOptions out;
    bool asked = false;
    for (std::size_t at = 0; at < args.size(); ++at) {
        const std::string& word = args[at];
        const auto value = [&args, &at, &word]() -> const std::string& {
            if (at + 1 >= args.size()) {
                throw std::invalid_argument{word + " needs a value"};
            }
            return args[++at];
        };
        if (word == "--help") {
            out.help = true;
        } else if (word == "--through") {
            out.through = throughOf(value());
        } else if (word == "--title") {
            out.title = value();
        } else if (word == "--start") {
            out.start = value();
        } else if (word == "--name") {
            out.names.push_back(value());
        } else if (word == "--filter") {
            out.filters.push_back(filterOf(value()));
        } else if (word == "--accept") {
            out.accept = value();
        } else if (word == "--multiple") {
            out.multiple = true;
        } else if (word == "--times") {
            out.times = number(value());
        } else if (word == "--withdraw-after") {
            out.withdrawAfter = std::chrono::milliseconds{number(value())};
        } else if (word == "--exit-after") {
            out.exitAfter = std::chrono::milliseconds{number(value())};
        } else if (word == "--window") {
            out.window = true;
        } else if (word == "--stay") {
            out.stay = true;
        } else {
            out.kind = kindOf(word);
            asked = true;
        }
    }
    if (!out.help && !asked) {
        throw std::invalid_argument{"say what to ask for: open, folder, save or save-files"};
    }
    if (out.through == Through::Sdl && (out.kind == Kind::SaveFiles || out.withdrawAfter)) {
        throw std::invalid_argument{"SDL cannot do that; use --through portal"};
    }
    return out;
}

} // namespace opensu::file_requests
