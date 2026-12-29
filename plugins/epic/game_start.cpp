#include "game_start.hpp"

namespace opensu::epic {

std::vector<std::string> wordsOf(std::string_view line) {
    std::vector<std::string> words;
    std::string word;
    bool quoted = false;
    bool inside = false;
    for (const char c : line) {
        if (c == '"') {
            quoted = !quoted;
            inside = true;
        } else if ((c == ' ' || c == '\t') && !quoted) {
            if (inside) {
                words.push_back(std::move(word));
            }
            word.clear();
            inside = false;
        } else {
            word += c;
            inside = true;
        }
    }
    if (inside) {
        words.push_back(std::move(word));
    }
    return words;
}

std::vector<std::string> argumentsOf(const std::string& app, const Installed& game,
                                     const Session::Player& player,
                                     const std::optional<std::string>& code) {
    std::vector<std::string> args = wordsOf(game.arguments);
    if (code) {
        args.insert(args.end(),
                    {"-AUTH_LOGIN=unused", "-AUTH_PASSWORD=" + *code, "-AUTH_TYPE=exchangecode"});
    }
    args.insert(args.end(),
                {"-epicapp=" + app, "-epicenv=Prod", "-EpicPortal", "-epicusername=" + player.name,
                 "-epicuserid=" + player.id, "-epiclocale=en"});
    return args;
}

} // namespace opensu::epic
