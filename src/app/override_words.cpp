#include "override_words.hpp"

namespace opensu::app {

std::string levelLine(bool allGames, bool kept, const std::optional<DecidedBy>& over) {
    if (over) {
        return over->level + " uses " + over->value + " over this";
    }
    if (allGames) {
        return kept ? "Every game, unless overridden below" : "The default, for every game";
    }
    return "Override, in effect";
}

std::string addLine(const std::string& now, const std::optional<std::string>& removed) {
    return removed ? "Puts back " + *removed : "Uses " + now + " now";
}

} // namespace opensu::app
