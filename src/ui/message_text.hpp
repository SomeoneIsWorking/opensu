// message_text — a reason from another program or job made into a sentence for a player message
// (docs/design/ui-text.md).
#pragma once

#include <string>
#include <string_view>

namespace opensu::ui {

/// `text` as a sentence: its first letter a capital (openSU's name keeps its own), a full stop at
/// its end unless it ends a sentence already. Empty stays empty.
[[nodiscard]] std::string sentence(std::string_view text);

} // namespace opensu::ui
