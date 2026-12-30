#include "desktop_command.hpp"

#include <string_view>

namespace opensu::fileio {
namespace {

/// What needs no quotes.
constexpr std::string_view plain =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_./+-:,@";
constexpr std::string_view escaped = "\"`$\\";

} // namespace

std::string desktopCommandWord(const std::string& program) {
    if (!program.empty() && program.find_first_not_of(plain) == std::string::npos) {
        return program;
    }
    std::string word = "\"";
    for (const char c : program) {
        if (escaped.find(c) != std::string_view::npos) {
            // The Exec rule's backslash, itself escaped as a desktop entry string.
            word += "\\\\";
        }
        word += c == '\\' ? "\\\\" : c == '%' ? "%%" : std::string(1, c);
    }
    return word + "\"";
}

} // namespace opensu::fileio
