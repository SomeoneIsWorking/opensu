#include "shell_word.hpp"

#include <utility>

namespace opensu::library {

std::string shellWord(std::string_view text) {
    std::string word = "'";
    for (const char c : text) {
        if (c == '\'') {
            word += "'\\''";
        } else {
            word += c;
        }
    }
    return word + "'";
}

std::vector<std::string> shellWords(std::string_view line) {
    constexpr std::string_view escapedInDoubleQuotes = "\"\\$`";
    std::vector<std::string> words;
    std::string word;
    bool started = false;
    char quote = '\0';
    for (std::size_t at = 0; at < line.size(); ++at) {
        const char c = line[at];
        const bool escapes =
            c == '\\' && quote != '\'' && at + 1 < line.size() &&
            (quote == '\0' || escapedInDoubleQuotes.find(line[at + 1]) != std::string_view::npos);
        if (escapes) {
            word += line[++at];
            started = true;
        } else if (quote != '\0' && c == quote) {
            quote = '\0';
        } else if (quote != '\0') {
            word += c;
        } else if (c == '\'' || c == '"') {
            quote = c;
            started = true;
        } else if (c == ' ' || c == '\t' || c == '\n') {
            if (std::exchange(started, false)) {
                words.push_back(std::exchange(word, {}));
            }
        } else {
            word += c;
            started = true;
        }
    }
    if (quote != '\0') {
        return {};
    }
    if (started) {
        words.push_back(std::move(word));
    }
    return words;
}

} // namespace opensu::library
