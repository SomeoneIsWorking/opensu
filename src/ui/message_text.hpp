// message_text — how a player message is put together (docs/design/ui-text.md): a reason from
// another program or job made into a sentence, and names in a row.
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace opensu::ui {

/// `text` as a sentence: its first letter a capital (openSU's name keeps its own), a full stop at
/// its end unless it ends a sentence already. Empty stays empty.
[[nodiscard]] std::string sentence(std::string_view text);

/// "Ana", "Ana and Ben", "Ana, Ben and Cy".
[[nodiscard]] std::string inOneRow(const std::vector<std::string>& names);

} // namespace opensu::ui
