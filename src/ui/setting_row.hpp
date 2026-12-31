// setting_row — a settings-like row as its owner describes it: what kind it is, its words and its
// value. Every toolkit screen of rows turns each into the widget of its kind (`row_widgets`).
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "config/interface_style.hpp"
#include "device/battery.hpp"
#include "icon_catalogue.hpp"
#include "pad_look.hpp"
#include "runner_mark.hpp"

namespace opensu::ui {

enum class RowKind : std::uint8_t {
    /// On or off.
    Toggle,
    /// One of `choices`, stepped with Left and Right.
    Choice,
    /// A level between `low` and `high`, stepped with Left and Right.
    Slider,
    /// A folder, chosen on the folder chooser.
    Folder,
    /// Does something when pressed.
    Action,
    /// A fact; nothing to press.
    Info,
    /// A heading over the rows after it; nothing to press.
    Heading,
    /// Opens a page of more rows, named by the row's id.
    Page,
};

/// What a row reads when the command line or the environment openSU was started with set it.
inline constexpr std::string_view startedWith = "Set by how " OPENSU_DISPLAY_NAME " was started";

/// What an interface style's picture is drawn from: the player's own covers, and one wide one.
struct PreviewArt {
    /// The styles, in the choices' order.
    std::vector<config::InterfaceStyle> styles;
    std::vector<std::filesystem::path> covers;
    std::filesystem::path wide;

    bool operator==(const PreviewArt&) const = default;
};

/// What the card of a connected controller shows beside its row's label and note.
struct PadFacts {
    PadMake make{PadMake::Xbox};
    /// Its colour (`PadColour::key`); empty for none.
    std::string colour;
    std::size_t player{1};
    std::optional<device::BatteryStatus> battery;
    /// The buttons held now, by name; empty for none.
    std::string held;

    bool operator==(const PadFacts&) const = default;
};

/// One line of a category.
struct SettingsRow {
    /// The owner's name for the row, stable across refreshes.
    std::string id;
    RowKind kind{RowKind::Info};
    std::string label;
    /// A short line under the label saying what the row does or where its value comes from.
    std::string note;
    /// What a choice, folder or action reads: the chosen value, the folder, or the result.
    std::string value;
    bool on{false};
    int level{0};
    int low{0};
    int high{0};
    /// How far Left or Right moves a slider.
    int step{1};
    /// What follows a slider's number ("%"); empty for none.
    std::string unit;
    /// A choice's options; its owner moves `step` places among them for Left, Right or a pick.
    std::vector<std::string> choices;
    std::size_t chosen{0};
    /// For the interface styles: shown as pictures of themselves, on a screen that has pictures.
    std::optional<PreviewArt> previews{};
    /// For an action that throws something away: what the question asked before it runs says.
    std::string confirm;
    /// The question's button; empty for the label's first word ("Remove").
    std::string confirmVerb;
    /// What X does to the row, as its hint names it ("Forget"); empty when nothing.
    std::string secondary;
    /// For one that throws something away: what the question asked before it runs says.
    std::string secondaryConfirm{};
    /// An action that plays a game streamed from another openSU (`library::playsStreamed`):
    /// it shows the stream icon.
    bool streams{false};
    /// Whether Quick settings may take it.
    bool pinnable{true};
    /// A Play's or Install's library mark, shown before the stream icon.
    std::optional<RunnerMark> runner;
    /// Drawn before the label, on a screen that has icons.
    std::optional<Icon> icon{};
    /// A console whose glyph is drawn there instead, by its system.
    std::string console{};
    /// A picture drawn there instead, over the icon until it is loaded.
    std::filesystem::path picture{};
    /// For an action that goes to a place: whether the player is there, which marks it. Its value
    /// is a fact about the place and no button.
    std::optional<bool> here{};
    /// For a connected controller: shown as its card (`PadCard`), on a screen that has pictures.
    std::optional<PadFacts> pad{};

    bool operator==(const SettingsRow&) const = default;
};

/// A row of `kind` with its label, note and value.
[[nodiscard]] SettingsRow makeRow(std::string id, RowKind kind, std::string label, std::string note,
                                  std::string value);
/// A switch row.
[[nodiscard]] SettingsRow makeToggle(std::string id, std::string label, std::string note, bool on);
/// Where a slider stands and how far it goes.
struct SliderRange {
    int level{};
    int low{};
    int high{};
    int step{1};
    std::string unit{};
};
/// A slider row over `range`.
[[nodiscard]] SettingsRow makeSlider(std::string id, std::string label, std::string note,
                                     SliderRange range);
/// The options of a choice and the one chosen.
struct Options {
    std::vector<std::string> labels;
    std::size_t chosen{};
};
/// A choice row; its value reads the chosen option.
[[nodiscard]] SettingsRow makeChoice(std::string id, std::string label, std::string note,
                                     Options options);
/// Every entry of `all` as a choice's options, labelled by `label`, `now` chosen.
template <typename All, typename T, typename Label>
Options optionsOf(const All& all, T now, Label label) {
    Options options;
    for (std::size_t i = 0; i < all.size(); ++i) {
        options.labels.emplace_back(label(all[i]));
        if (all[i] == now) {
            options.chosen = i;
        }
    }
    return options;
}
/// The entry `step` places from `now` in `offered`, wrapping; A steps forward.
template <typename T> T stepped(const std::vector<T>& offered, const T& now, int step) {
    const auto at = std::ranges::find(offered, now);
    const auto from = at == offered.end() ? 0 : at - offered.begin();
    const auto count = static_cast<long>(offered.size());
    const long next = (from + (step == 0 ? 1 : step) % count + count) % count;
    return offered[static_cast<std::size_t>(next)];
}

/// A heading over the rows after it.
[[nodiscard]] SettingsRow makeHeading(std::string label);
/// A row opening the page `id`, reading `value`.
[[nodiscard]] SettingsRow makePage(std::string id, std::string label, std::string note,
                                   std::string value);

/// What a row's button reads when a press shows the `waiting` updates it counts; empty for none.
[[nodiscard]] std::string seeUpdates(std::size_t waiting);

/// Another name a page is looked for by, and the row it means; empty for the page itself.
struct OtherName {
    std::string name;
    std::string row;

    bool operator==(const OtherName&) const = default;
};

struct SettingsCategory {
    std::string id;
    std::string label;
    std::vector<SettingsRow> rows;
    /// Drawn before the label on its tab.
    std::optional<Icon> icon{};
    /// Names it had or may be looked for by; a search finds it by them too.
    std::vector<OtherName> alsoCalled{};
    /// A line under its title, where the title stands over the rows.
    std::string note{};

    bool operator==(const SettingsCategory&) const = default;
};

/// `row` with `icon` before its label.
[[nodiscard]] inline SettingsRow withIcon(SettingsRow row, Icon icon) {
    row.icon = icon;
    return row;
}
/// `page` with `icon` on its tab.
[[nodiscard]] inline SettingsCategory withIcon(SettingsCategory page, Icon icon) {
    page.icon = icon;
    return page;
}

} // namespace opensu::ui
