#include "lutris_config.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <system_error>

#include "fileio/checked_bytes.hpp"

namespace opensu::library::lutris {
namespace {

namespace fs = std::filesystem;

std::string_view trimmed(std::string_view text) {
    const std::size_t first = text.find_first_not_of(" \t\r");
    if (first == std::string_view::npos) {
        return {};
    }
    const std::size_t last = text.find_last_not_of(" \t\r");
    return text.substr(first, last - first + 1);
}

/// How many hexadecimal digits follow the escape `\<kind>`; 0 for one that names a character.
std::size_t hexDigitsOf(char kind) {
    switch (kind) {
    case 'x':
        return 2;
    case 'u':
        return 4;
    case 'U':
        return 8;
    default:
        return 0;
    }
}

/// The text of a double-quoted scalar's inside, its escapes read.
std::string unescaped(std::string_view text) {
    std::string out;
    for (std::size_t at = 0; at < text.size(); ++at) {
        if (text[at] != '\\' || at + 1 == text.size()) {
            out += text[at];
            continue;
        }
        const char kind = text[++at];
        const std::string_view digits = text.substr(at + 1, hexDigitsOf(kind));
        std::uint32_t code = 0;
        if (!digits.empty() &&
            std::from_chars(digits.data(), digits.data() + digits.size(), code, 16).ec ==
                std::errc{}) {
            fileio::appendUtf8(out, code);
            at += digits.size();
        } else {
            out += kind == 't' ? '\t' : kind;
        }
    }
    return out;
}

/// The value a scalar as written stands for.
std::string valueOf(std::string_view written) {
    const bool quoted = written.size() >= 2 && written.back() == written.front();
    if (quoted && written.front() == '"') {
        return unescaped(written.substr(1, written.size() - 2));
    }
    if (!quoted || written.front() != '\'') {
        return std::string{written};
    }
    std::string out;
    const std::string_view inside = written.substr(1, written.size() - 2);
    for (std::size_t at = 0; at < inside.size(); ++at) {
        out += inside[at];
        // A quote inside is written twice.
        if (inside.substr(at).starts_with("''")) {
            ++at;
        }
    }
    return out;
}

/// Adds a folded value's next line to `value`: a space stands for the break, and nothing where a
/// double-quoted one escapes it.
void addFolded(std::string& value, std::string_view line) {
    const std::size_t backslashes = value.size() - (value.find_last_not_of('\\') + 1);
    if (value.starts_with('"') && backslashes % 2 == 1) {
        value.pop_back();
    } else {
        value += ' ';
    }
    value += line;
}

/// One mapping open above the line being read.
struct Open {
    std::size_t indent{0};
    std::string key;
};

/// One `key: value` line and the mappings above it.
struct Leaf {
    std::size_t indent{0};
    std::vector<std::string> mappings;
    std::string key;
    std::string value;
};

std::vector<Leaf> leavesOf(const fs::path& file) {
    std::ifstream in{file};
    std::vector<Open> open;
    std::vector<Leaf> leaves;
    // Whether the line before was a value's, which a deeper line goes on with.
    bool inValue = false;
    for (std::string line; std::getline(in, line);) {
        const std::string_view text{line};
        const std::size_t indent = text.find_first_not_of(' ');
        if (indent == std::string_view::npos) {
            continue;
        }
        if (inValue && indent > leaves.back().indent) {
            addFolded(leaves.back().value, trimmed(text));
            continue;
        }
        inValue = false;
        if (text[indent] == '#' || text[indent] == '-') {
            continue;
        }
        const std::size_t colon = text.find(':', indent);
        if (colon == std::string_view::npos) {
            continue;
        }
        while (!open.empty() && open.back().indent >= indent) {
            open.pop_back();
        }
        const std::string key = valueOf(trimmed(text.substr(indent, colon - indent)));
        const std::string_view value = trimmed(text.substr(colon + 1));
        if (value.empty()) {
            open.push_back(Open{indent, key});
            continue;
        }
        std::vector<std::string> mappings;
        mappings.reserve(open.size());
        for (const Open& mapping : open) {
            mappings.push_back(mapping.key);
        }
        leaves.push_back(Leaf{indent, std::move(mappings), key, std::string{value}});
        inValue = true;
    }
    for (Leaf& leaf : leaves) {
        leaf.value = valueOf(leaf.value);
    }
    return leaves;
}

/// Whether `mappings` are the first `count` of `keys` and nothing more.
bool under(const std::vector<std::string>& mappings, std::size_t count,
           std::initializer_list<std::string_view> keys) {
    return mappings.size() == count && std::equal(mappings.begin(), mappings.end(), keys.begin());
}

} // namespace

Folders foldersOf(const fs::path& xdgDataHome, const fs::path& xdgConfigHome) {
    Folders folders{.data = xdgDataHome / "lutris", .config = xdgConfigHome / "lutris"};
    std::error_code error;
    if (xdgConfigHome.empty() || !fs::is_directory(folders.config, error)) {
        folders.config = folders.data;
    }
    return folders;
}

fs::path wineDir(const fs::path& lutrisData) {
    return lutrisData / "runners" / "wine";
}

std::string configValue(const fs::path& file, std::initializer_list<std::string_view> keys) {
    for (Leaf& leaf : leavesOf(file)) {
        if (under(leaf.mappings, keys.size() - 1, keys) && leaf.key == *std::prev(keys.end())) {
            return std::move(leaf.value);
        }
    }
    return {};
}

std::vector<std::pair<std::string, std::string>>
configMapping(const fs::path& file, std::initializer_list<std::string_view> keys) {
    std::vector<std::pair<std::string, std::string>> found;
    for (Leaf& leaf : leavesOf(file)) {
        if (under(leaf.mappings, keys.size(), keys)) {
            found.emplace_back(std::move(leaf.key), std::move(leaf.value));
        }
    }
    return found;
}

fs::path gameConfig(const fs::path& lutrisConfig, std::string_view configpath) {
    return lutrisConfig / "games" / (std::string{configpath} + ".yml");
}

} // namespace opensu::library::lutris
