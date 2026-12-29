#include "title_match.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <utility>
#include <vector>

#include "rom_titles.hpp"
#include "text_fold.hpp"
#include "titles.hpp"

namespace opensu::library {
namespace {

using Words = std::vector<std::string>;

/// The longer spellings before those they start with.
constexpr std::array<std::string_view, 6> makers{"disney-pixar ", "disney/pixar ",
                                                 "disney pixar ", "disney\xE2\x80\xA2pixar ",
                                                 "disney's ",     "disney "};
constexpr std::array<std::string_view, 4> fillers{"the", "a", "an", "and"};
constexpr std::array<std::pair<std::string_view, std::string_view>, 9> romanNumbers{{{"ii", "2"},
                                                                                     {"iii", "3"},
                                                                                     {"iv", "4"},
                                                                                     {"v", "5"},
                                                                                     {"vi", "6"},
                                                                                     {"vii", "7"},
                                                                                     {"viii", "8"},
                                                                                     {"ix", "9"},
                                                                                     {"xi", "11"}}};
/// Words at a title's end that leave it the same game.
constexpr std::array<std::string_view, 8> releaseWords{
    "hd", "remastered", "revamped", "recompiled", "recomp", "port", "coop", "x360"};
/// What an "Edition" at the end is called.
constexpr std::array<std::string_view, 6> editions{"gold",     "deluxe",   "definitive",
                                                   "complete", "enhanced", "special"};

/// The fewest words a subtitle names a game by without its series.
constexpr std::size_t fewestSubtitleWords = 2;

template <std::size_t Count>
bool among(const std::array<std::string_view, Count>& words, std::string_view word) {
    return std::ranges::find(words, word) != words.end();
}

Words wordsOf(std::string_view text) {
    Words words;
    const std::string spelt = titleWords(text);
    for (std::size_t at = 0; at < spelt.size();) {
        const std::size_t end = std::min(spelt.find(' ', at), spelt.size());
        std::string word = spelt.substr(at, end - at);
        at = end + 1;
        const auto number = std::ranges::find(
            romanNumbers, word, &std::pair<std::string_view, std::string_view>::first);
        if (number != romanNumbers.end()) {
            word = number->second;
        }
        if (word == "op" && !words.empty() && words.back() == "co") {
            words.back() = "coop";
        } else if (!among(fillers, word)) {
            words.push_back(std::move(word));
        }
    }
    return words;
}

bool holdsDigit(std::string_view word) {
    return std::ranges::any_of(word, [](unsigned char c) {
        return std::isdigit(c) != 0;
    });
}

bool isNumber(std::string_view word) {
    return std::ranges::all_of(word, [](unsigned char c) {
        return std::isdigit(c) != 0;
    });
}

/// "Spider-Man" is "Spiderman".
std::string joined(const Words& words) {
    std::string text;
    for (const std::string& word : words) {
        text += word;
    }
    return text;
}

Words withoutRelease(Words words) {
    while (words.size() > 1) {
        if (among(releaseWords, words.back())) {
            words.pop_back();
        } else if (words.size() > 2 && words.back() == "edition" &&
                   among(editions, words[words.size() - 2])) {
            words.resize(words.size() - 2);
        } else {
            break;
        }
    }
    return words;
}

/// A title taken apart for comparing.
struct Spelt {
    explicit Spelt(std::string_view title) {
        const std::string clean =
            foldText(roms::cleanTitle(roms::withoutTrademarks(std::string{title})));
        const std::string_view named = withoutMaker(clean);
        whole = joined(wordsOf(named));
        plain = joined(withoutRelease(wordsOf(named)));
        const std::size_t cut = std::min(subtitleAt(named), named.size());
        const Words ahead = withoutRelease(wordsOf(named.substr(0, cut)));
        const Words behind = withoutRelease(wordsOf(named.substr(cut)));
        base = joined(ahead);
        subtitle = joined(behind);
        subtitleWords = behind.size();
        numbered = std::ranges::any_of(ahead, holdsDigit);
        Words series = ahead;
        std::erase_if(series, isNumber);
        seriesName = joined(series);
        seriesNumbered = series.size() != ahead.size();
    }

    std::string whole;
    /// Without the words of a release.
    std::string plain;
    /// Before and after the subtitle's mark.
    std::string base;
    std::string subtitle;
    std::size_t subtitleWords{0};
    bool numbered{false};
    /// `base` without its number.
    std::string seriesName;
    bool seriesNumbered{false};
};

constexpr std::size_t noMatch = 5;

/// How well `name` names the game `title` does, 0 best.
std::size_t distance(const Spelt& title, const Spelt& name) {
    if (title.whole.empty() || name.whole.empty()) {
        return noMatch;
    }
    if (title.whole == name.whole) {
        return 0;
    }
    if (title.plain == name.plain) {
        return 1;
    }
    const bool bothSubtitled = !title.subtitle.empty() && !name.subtitle.empty();
    if (bothSubtitled && title.subtitle == name.subtitle && !title.seriesName.empty() &&
        title.seriesName == name.seriesName && title.seriesNumbered != name.seriesNumbered) {
        return 2;
    }
    if (!bothSubtitled && title.base == name.base && title.numbered) {
        return 3;
    }
    if (title.subtitle.empty() && title.plain == name.subtitle &&
        name.subtitleWords >= fewestSubtitleWords) {
        return 4;
    }
    return noMatch;
}

} // namespace

std::optional<std::size_t> matchingTitle(std::string_view title,
                                         std::span<const std::string> names) {
    const Spelt wanted{title};
    std::optional<std::size_t> best;
    std::size_t nearest = noMatch;
    for (std::size_t at = 0; at < names.size(); ++at) {
        // A title in another script has no words to compare.
        const std::size_t far = names[at] == title ? 0 : distance(wanted, Spelt{names[at]});
        if (far < nearest) {
            nearest = far;
            best = at;
        }
    }
    return best;
}

std::string_view withoutMaker(std::string_view title) {
    for (const std::string_view maker : makers) {
        const bool leads =
            title.size() > maker.size() &&
            std::ranges::equal(title.substr(0, maker.size()), maker, [](char a, char b) {
                return std::tolower(static_cast<unsigned char>(a)) ==
                       std::tolower(static_cast<unsigned char>(b));
            });
        if (leads) {
            return title.substr(maker.size());
        }
    }
    return title;
}

} // namespace opensu::library
