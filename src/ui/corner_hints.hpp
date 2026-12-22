// corner_hints — which prompts the two bottom corners name (iiSU mw5.h and mw5.k). A prompt shows
// only while its button does something where the player is.
#pragma once

#include <vector>

#include "gamepad/event.hpp"

namespace opensu::ui {

/// What each button does now, as the shell's own handling of it says.
struct HintContext {
    /// B leaves a folder.
    bool back{false};
    /// B clears a search whose results are showing; it comes before leaving a folder.
    bool clearSearch{false};
    /// A does something: opens a folder, a game's details, or the details page's focused button.
    bool select{false};
    /// A opens the focused game's details page, which the prompt says.
    bool details{false};
    /// Start opens the focused tile's menu.
    bool menu{false};
    /// The search key, Y or a tap opens the search.
    bool search{false};
    /// Select (Tab on a keyboard) or a tap opens the page's layout, sort and filters.
    bool layout{false};
    /// X (F on a keyboard) or a tap shows the page without its folders, or with them again.
    bool flatten{false};
    /// The page shows without its folders now.
    bool flat{false};
    /// A pad was used last: Y names the search, since most pads have no Search button.
    bool pad{false};
    /// A TV remote was used last: OK and Back show, and OK held for the rest.
    bool remote{false};
};

/// What OK on a TV remote does held: lists the actions it has no key for.
inline constexpr const char* remoteRest = "Hold for more";

struct Prompt {
    /// The glyph's key as `ButtonGlyphPainter` names it.
    const char* key;
    const char* label;
    /// The button it names, which a tap on it presses.
    gamepad::Button button{gamepad::Button::None};

    bool operator==(const Prompt&) const = default;
};

/// How many prompts of the bottom-left panel every page of Home keeps room for: Search, Flat and
/// Layout. A folder's page with folders in it has Back too (`Hud::setStartPromptRoom`).
inline constexpr int homeStartPrompts = 3;

/// The bottom-left panel: B Back or Clear search, Search, Flat or Folders, Layout.
[[nodiscard]] std::vector<Prompt> startPrompts(const HintContext& context);
/// The bottom-right panel: A Select or Details, + Menu.
[[nodiscard]] std::vector<Prompt> endPrompts(const HintContext& context);

} // namespace opensu::ui
