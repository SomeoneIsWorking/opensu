#include "browser_shortcuts.hpp"

#include <charconv>
#include <memory>
#include <utility>

#include "gpu2d/ui/screen.hpp"
#include "library/web_lookup.hpp"
#include "lucent/text.h"
#include "ui/entry_screen.hpp"

namespace opensu::app {
namespace {

using settings::BrowserShortcut;
using ui::RowKind;

constexpr std::string_view prefix = "browser.";
constexpr std::string_view pagePrefix = "browser.shortcut.";
constexpr std::string_view namePrefix = "browser.name.";
constexpr std::string_view addressPrefix = "browser.address.";
constexpr std::string_view removePrefix = "browser.remove.";
constexpr std::string_view openPrefix = "browser.open.";
constexpr std::string_view addId = "browser.add";
constexpr std::string_view restoreId = "browser.restore";
constexpr const char* cardId = "browser-shortcut";
constexpr std::size_t longestName = 40;
constexpr std::size_t longestAddress = 512;
constexpr const char* addressNote =
    "{game} stands for the name of the game being played, {store} for its store page.";

std::string rowOf(std::string_view kind, std::size_t at) {
    return std::string{kind} + std::to_string(at);
}

/// The shortcut `id` of the kind `kind` names.
std::optional<std::size_t> placeIn(std::string_view id, std::string_view kind) {
    if (!id.starts_with(kind)) {
        return std::nullopt;
    }
    id.remove_prefix(kind.size());
    std::size_t at = 0;
    const auto [end, error] = std::from_chars(id.data(), id.data() + id.size(), at);
    if (error != std::errc{} || end != id.data() + id.size()) {
        return std::nullopt;
    }
    return at;
}

} // namespace

ui::SettingsCategory BrowserShortcuts::page() const {
    ui::SettingsCategory page{std::string{categoryId}, "Browser", {}};
    page.rows.push_back(ui::makeHeading("Shortcuts"));
    const std::vector<BrowserShortcut> shortcuts = preferences_.values().browserShortcutsNow();
    for (std::size_t at = 0; at < shortcuts.size(); ++at) {
        page.rows.push_back(
            ui::makePage(rowOf(pagePrefix, at), shortcuts[at].name, shortcuts[at].address, ""));
    }
    page.rows.push_back(ui::makeRow(std::string{addId}, RowKind::Action, "Add a shortcut",
                                    "Quick settings lists them while you play", ""));
    if (preferences_.values().browserShortcuts) {
        ui::SettingsRow restore =
            ui::makeRow(std::string{restoreId}, RowKind::Action,
                        "Restore the shortcuts " OPENSU_DISPLAY_NAME " came with",
                        "Removes the ones you added", "");
        restore.confirm = "The shortcuts you added or changed are removed.";
        restore.confirmVerb = "Restore";
        page.rows.push_back(std::move(restore));
    }
    for (ui::SettingsRow& row : page.rows) {
        row.pinnable = false;
    }
    return page;
}

std::optional<ui::SettingsCategory> BrowserShortcuts::subPage(const std::string& id) const {
    const std::optional<std::size_t> at = placeIn(id, pagePrefix);
    const std::vector<BrowserShortcut> shortcuts = preferences_.values().browserShortcutsNow();
    if (!at || *at >= shortcuts.size()) {
        return std::nullopt;
    }
    const BrowserShortcut& shortcut = shortcuts[*at];
    ui::SettingsRow remove =
        ui::makeRow(rowOf(removePrefix, *at), RowKind::Action, "Remove this shortcut", "", "");
    remove.confirm = shortcut.name + " leaves Quick settings.";
    ui::SettingsCategory page{
        id,
        shortcut.name,
        {ui::makeRow(rowOf(namePrefix, *at), RowKind::Action, "Name", "", shortcut.name),
         ui::makeRow(rowOf(addressPrefix, *at), RowKind::Action, "Address", shortcut.address, ""),
         std::move(remove)}};
    for (ui::SettingsRow& row : page.rows) {
        row.pinnable = false;
    }
    return page;
}

bool BrowserShortcuts::owns(const std::string& id) {
    return id.starts_with(prefix);
}

std::vector<ui::SettingsRow> BrowserShortcuts::quickRows() const {
    std::vector<ui::SettingsRow> rows;
    if (!hooks_.offered()) {
        return rows;
    }
    const std::vector<BrowserShortcut> shortcuts = preferences_.values().browserShortcutsNow();
    for (std::size_t at = 0; at < shortcuts.size(); ++at) {
        if (library::filledAddress(shortcuts[at].address, hooks_.game())) {
            rows.push_back(ui::withIcon(
                ui::makeRow(rowOf(openPrefix, at), RowKind::Action, shortcuts[at].name, "", ""),
                ui::Icon::Bookmark));
        }
    }
    return rows;
}

void BrowserShortcuts::run(const std::string& id, int step) {
    if (step != 0) {
        return;
    }
    if (id == addId) {
        ask(Asked::NewName, 0);
    } else if (id == restoreId) {
        preferences_.values().browserShortcuts.reset();
        preferences_.save();
        hooks_.changed();
    } else if (const auto opened = placeIn(id, openPrefix)) {
        open(*opened);
    } else if (const auto named = placeIn(id, namePrefix)) {
        ask(Asked::Name, *named);
    } else if (const auto pointed = placeIn(id, addressPrefix)) {
        ask(Asked::Address, *pointed);
    } else if (const auto removed = placeIn(id, removePrefix)) {
        remove(*removed);
    }
}

void BrowserShortcuts::open(std::size_t at) {
    const std::vector<BrowserShortcut> shortcuts = preferences_.values().browserShortcutsNow();
    if (at >= shortcuts.size()) {
        return;
    }
    const std::optional<std::string> address =
        library::filledAddress(shortcuts[at].address, hooks_.game());
    if (!address) {
        return;
    }
    std::string failure;
    if (!hooks_.open(*address, failure)) {
        hooks_.say("Couldn't open the browser: " + failure + ".", true);
    }
}

void BrowserShortcuts::ask(Asked asked, std::size_t at) {
    const std::vector<BrowserShortcut> shortcuts = preferences_.values().browserShortcutsNow();
    const bool changing = asked == Asked::Name || asked == Asked::Address;
    if (changing && at >= shortcuts.size()) {
        return;
    }
    const bool address = asked == Asked::Address || asked == Asked::NewAddress;
    asked_ = asked;
    at_ = at;
    draft_.clear();
    if (changing) {
        draft_ = address ? shortcuts[at].address : shortcuts[at].name;
    }
    std::string title = "Add a shortcut";
    if (asked == Asked::NewAddress) {
        title = newName_;
    } else if (changing) {
        title = shortcuts[at].name;
    }
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<ui::EntryScreen>(
        ui::Entry{.id = cardId,
                  .title = std::move(title),
                  .note = address ? addressNote : "The name Quick settings shows.",
                  .label = address ? "Address" : "Name",
                  .placeholder = address ? "https://" : "Name",
                  .secret = false,
                  .mostBytes = address ? longestAddress : longestName,
                  .text = [this]() -> const std::string& {
                      return draft_;
                  },
                  .changed =
                      [this](std::string text) {
                          draft_ = std::move(text);
                      },
                  .submitted =
                      [this] {
                          submit();
                      },
                  .cancelled =
                      [this] {
                          closeCard();
                      }}));
    keyboard_.open();
}

void BrowserShortcuts::submit() {
    if (!keep(std::string{lucent::text::trim(draft_)})) {
        return;
    }
    closeCard();
    if (asked_ == Asked::NewName) {
        ask(Asked::NewAddress, 0);
    }
}

bool BrowserShortcuts::keep(const std::string& text) {
    std::vector<BrowserShortcut> shortcuts = preferences_.values().browserShortcutsNow();
    if (asked_ == Asked::Name || asked_ == Asked::NewName) {
        if (text.empty()) {
            hooks_.say("A shortcut needs a name.", true);
            return false;
        }
        if (asked_ == Asked::NewName) {
            newName_ = text;
        } else if (at_ < shortcuts.size()) {
            shortcuts[at_].name = text;
            save(std::move(shortcuts));
        }
        return true;
    }
    std::optional<std::string> address = library::webAddressOf(text);
    if (!address) {
        hooks_.say("That is not a web address, like wiki.gg/search?q={game}.", true);
        return false;
    }
    if (asked_ == Asked::NewAddress) {
        shortcuts.push_back({newName_, std::move(*address)});
    } else if (at_ < shortcuts.size()) {
        shortcuts[at_].address = std::move(*address);
    }
    save(std::move(shortcuts));
    return true;
}

void BrowserShortcuts::remove(std::size_t at) {
    std::vector<BrowserShortcut> shortcuts = preferences_.values().browserShortcutsNow();
    if (at >= shortcuts.size()) {
        return;
    }
    shortcuts.erase(shortcuts.begin() + static_cast<std::ptrdiff_t>(at));
    // Its page goes with it.
    navigator_.pop();
    save(std::move(shortcuts));
}

void BrowserShortcuts::closeCard() {
    for (const gpu2d::ui::Screen* screen : navigator_.screens()) {
        if (screen->id() == cardId) {
            sounds_.play(audio::Effect::Close);
            navigator_.closeFrom(*screen);
            return;
        }
    }
}

void BrowserShortcuts::save(std::vector<BrowserShortcut> shortcuts) {
    preferences_.values().browserShortcuts = std::move(shortcuts);
    preferences_.save();
    hooks_.changed();
}

} // namespace opensu::app
