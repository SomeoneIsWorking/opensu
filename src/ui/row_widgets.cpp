#include "row_widgets.hpp"

#include <cstddef>
#include <utility>
#include <vector>

#include "gpu2d/ui/widgets.hpp"

#include "icon_widgets.hpp"
#include "pad_card.hpp"
#include "style_picker.hpp"

namespace opensu::ui {
namespace {

namespace tk = gpu2d::ui;

/// Between controllers' cards, in dp.
constexpr float cardGap = 14.0f;

/// The first word of `label`: what a question's button does ("Remove", "Close").
std::string verbOf(const std::string& label) {
    return label.substr(0, label.find(' '));
}

/// Gives `item` the row's second action, when it has one.
void addSecondary(tk::Item& item, const SettingsRow& row, RowActions& actions) {
    if (!row.secondary.empty()) {
        item.onAction(
            tk::Action::Secondary,
            [&actions, row] {
                actions.secondary(row);
            },
            row.secondary);
    }
}

/// The row's item: with a Play's library mark and stream icon, when the screen has icons.
tk::Item& itemOf(tk::Column& rows, const SettingsRow& row, ScreenImages* images) {
    tk::Item::Text text{row.label, row.note};
    std::vector<RunnerMark> marks = playMarks(row.runner, row.streams);
    if (!marks.empty() && images != nullptr) {
        return rows.add<IconItem>(row.id, std::move(text), *images, std::move(marks));
    }
    return rows.add<tk::Item>(row.id, std::move(text));
}

tk::Item* made(tk::Column& rows, const SettingsRow& row, RowActions& actions, ScreenImages* images);
void add(tk::Column& rows, const SettingsRow& row, RowActions& actions, ScreenImages* images);

} // namespace

void addRow(tk::Column& rows, const SettingsRow& row, RowActions& actions) {
    add(rows, row, actions, nullptr);
}

void addRow(tk::Column& rows, const SettingsRow& row, RowActions& actions, ScreenImages& images) {
    add(rows, row, actions, &images);
}

void addRows(tk::Column& rows, std::span<const SettingsRow> list, RowActions& actions,
             ScreenImages& images, std::size_t cardsAcross) {
    tk::Grid* cards = nullptr;
    for (const SettingsRow& row : list) {
        if (!row.pad || row.kind != RowKind::Page) {
            cards = nullptr;
            addRow(rows, row, actions, images);
            continue;
        }
        if (cards == nullptr) {
            cards = &rows.add<tk::Grid>("cards/" + row.id, cardsAcross);
            cards->space(cardGap);
        }
        PadCard::Actions does;
        does.pressed = [&actions, id = row.id] {
            actions.openPage(id);
        };
        if (!row.secondary.empty()) {
            does.secondary = [&actions, row] {
                actions.secondary(row);
            };
            does.secondaryName = row.secondary;
        }
        cards->add<PadCard>(row.id, images, *row.pad, row.label, row.note, std::move(does));
    }
}

void addPadCard(tk::Column& to, const SettingsRow& row, ScreenImages& images) {
    to.add<PadCard>(row.id, images, row.pad.value_or(PadFacts{}), row.label, row.note,
                    PadCard::Actions{});
}

namespace {

tk::Item* made(tk::Column& rows, const SettingsRow& row, RowActions& actions,
               ScreenImages* images) {
    const tk::Item::Text text{row.label, row.note};
    switch (row.kind) {
    case RowKind::Heading:
        rows.add<tk::SectionHeading>(row.label);
        return nullptr;
    case RowKind::Toggle:
        return &rows.add<tk::Toggle>(row.id, text, row.on, [&actions, id = row.id](bool) {
            actions.run(id, 0);
        });
    case RowKind::Choice:
        if (row.choices.size() < 2) {
            return &rows.add<tk::Item>(row.id, text).value(row.value);
        }
        if (row.previews && images != nullptr) {
            rows.add<StylePicker>(
                row, *images, [&actions, id = row.id, chosen = row.chosen](std::size_t picked) {
                    actions.run(id, static_cast<int>(picked) - static_cast<int>(chosen));
                });
            return nullptr;
        }
        return &rows.add<tk::Choice>(
            row.id, text, row.choices, row.chosen,
            [&actions, id = row.id, chosen = row.chosen](std::size_t picked) {
                if (picked != chosen) {
                    actions.run(id, static_cast<int>(picked) - static_cast<int>(chosen));
                }
            });
    case RowKind::Slider:
        return &rows.add<tk::Slider>(row.id, text, tk::Slider::Range{row.low, row.high, row.step},
                                     row.level,
                                     [&actions, id = row.id](int level) {
                                         actions.setLevel(id, level);
                                     })
                    .unit(row.unit);
    case RowKind::Folder:
        return &rows.add<tk::Item>(row.id, text)
                    .value(row.value)
                    .onPress(
                        [&actions, id = row.id] {
                            actions.run(id, 0);
                        },
                        "Choose", true);
    case RowKind::Page:
        return &rows.add<tk::Item>(row.id, text)
                    .value(row.value)
                    .onPress(
                        [&actions, id = row.id] {
                            actions.openPage(id);
                        },
                        "Open", true);
    case RowKind::Action: {
        tk::Item& item = itemOf(rows, row, images)
                             .value(row.value)
                             .asButton(!row.here)
                             .mark(row.here.value_or(false))
                             .onPress([&actions, id = row.id] {
                                 actions.run(id, 0);
                             });
        if (!row.confirm.empty()) {
            item.confirmFirst(row.label + "?", row.confirm,
                              row.confirmVerb.empty() ? verbOf(row.label) : row.confirmVerb);
        }
        addSecondary(item, row, actions);
        return &item;
    }
    case RowKind::Info:
        return &rows.add<tk::Item>(row.id, text).value(row.value);
    }
    return nullptr;
}

void add(tk::Column& rows, const SettingsRow& row, RowActions& actions, ScreenImages* images) {
    tk::Item* item = made(rows, row, actions, images);
    if (item == nullptr || images == nullptr) {
        return;
    }
    if (!row.console.empty()) {
        item->leading(consoleMark(*images, row.console));
    } else if (!row.picture.empty()) {
        item->leading(pictureMark(*images, row.picture, row.icon.value_or(Icon::Person)));
    } else if (row.icon) {
        item->leading(iconMark(*images, *row.icon));
    }
}

} // namespace

} // namespace opensu::ui
