// override_words — what a sheet of levels says, a setting's (`SettingSheet`) and a button's
// bindings (`MappingEditor`): the level that decides over a row, the heading and rows that add an
// override, and the marks that take one away.
#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace opensu::app {

inline constexpr std::string_view addOverrideHeading = "Add override";
/// The button beside a row that removes what its level keeps; X does it from the pad.
inline constexpr std::string_view removeMark = "\xC3\x97";

/// The level whose value is used in place of a row's, and that value.
struct DecidedBy {
    std::string level;
    std::string value;
};

/// A level's second line: "PlayStation uses 4:3 over this", else whether it is an override
/// (`allGames` false) or what all games have (`kept`: set, else the default).
[[nodiscard]] std::string levelLine(bool allGames, bool kept, const std::optional<DecidedBy>& over);
/// The second line of a row that adds an override: the value one removed this run comes back with,
/// else the value in use without one.
[[nodiscard]] std::string addLine(const std::string& now,
                                  const std::optional<std::string>& removed);

} // namespace opensu::app
