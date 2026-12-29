#include "layered_editor.hpp"

#include <algorithm>

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "bezel_folder.hpp"
#include "game_value_sheet.hpp"
#include "library/text_fold.hpp"
#include "lucent/text.h"
#include "setting_sheet.hpp"
#include "settings/framegen_settings.hpp"
#include "settings/scaling_settings.hpp"
#include "shader_preset_tree.hpp"
#include "ui/page_frame.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;
using settings::Layer;
using settings::Setting;
using settings::SettingType;

constexpr std::string_view rowPrefix = "row/";
constexpr std::string_view clearId = "clear";
constexpr std::string_view nextLaunch = "Applies next launch";
/// The panel's share of the window's width, and the most it takes.
constexpr float panelShare = 0.5f;
constexpr float panelMaxDp = 720.0f;

/// `scope` as a sentence names it: "this game", "Game Boy Advance".
std::string phrased(const LayeredSettings& settings, const Layer& scope) {
    return scope.kind == Layer::Kind::Game ? std::string{"this game"} : settings.scopeName(scope);
}

/// The row opening the page of `section`, or of `group` in it.
std::string pageRowId(const std::string& section, const std::string& group) {
    return group.empty() ? "section/" + section : "group/" + group;
}

/// The screen id of that page; "layered" for the list of categories.
std::string pageId(const std::string& section, const std::string& group) {
    if (section.empty()) {
        return "layered";
    }
    return group.empty() ? "layered/" + section : "layered/" + section + "/" + group;
}

std::string rowId(std::string_view key) {
    return std::string{rowPrefix} + std::string{key};
}

/// The rows `categories` hold for `section`.
std::vector<ui::SettingsRow> rowsIn(const std::vector<ui::SettingsCategory>& categories,
                                    std::string_view section) {
    std::vector<ui::SettingsRow> rows;
    for (const ui::SettingsCategory& category : categories) {
        if (category.id == section) {
            std::ranges::copy(category.rows, std::back_inserter(rows));
        }
    }
    return rows;
}

} // namespace

EditorFrame editorFrame(EditorLook look, const tk::Theme& theme, const ui::Chrome& chrome) {
    const float pad = theme.spacing.pad;
    if (look == EditorLook::Panel) {
        auto card = std::make_unique<tk::Card>();
        card->pad(tk::Insets::all(pad)).space(theme.spacing.gap * 2.0f);
        tk::Column& head = card->add<tk::Column>();
        tk::Column& body = card->add<tk::Column>();
        body.grow();
        body.space(theme.spacing.gap * 2.0f);
        card->add<tk::HintBar>();
        tk::Column* bodyAt = &body;
        tk::Column* headAt = &head;
        return EditorFrame{std::move(card), headAt, bodyAt};
    }
    auto root = std::make_unique<tk::Backdrop>();
    root->space(theme.spacing.gap);
    root->add<tk::Spacer>(0.0f).fixHeight(chrome.top / theme.scale);
    if (ui::narrow(theme, chrome)) {
        // The head above the pane: a narrow screen has no room for a side column.
        tk::Column& column = root->add<tk::Column>();
        column.pad(tk::Insets{pad, 0.0f, pad, 0.0f}).space(theme.spacing.gap);
        column.grow();
        tk::Column& head = column.add<tk::Column>();
        head.pad(tk::Insets{pad, 0.0f, 0.0f, 0.0f}).space(theme.spacing.gap);
        tk::Column& pane = column.add<tk::Column>();
        pane.grow();
        pane.space(theme.spacing.gap * 2.0f);
        root->add<tk::HintBar>();
        return EditorFrame{std::move(root), &head, &pane};
    }
    tk::Row& row = root->add<tk::Row>();
    row.align(tk::Align::Stretch);
    row.pad(tk::Insets{pad * 2.0f, 0.0f, pad * 2.0f, 0.0f}).space(pad);
    row.grow();
    tk::Column& head = row.add<tk::Column>();
    head.fixWidth(theme.spacing.sidebarWidth);
    head.pad(tk::Insets{theme.spacing.gap, pad, 0.0f, 0.0f}).space(theme.spacing.gap);
    tk::Column& pane = row.add<tk::Column>();
    pane.grow();
    pane.space(theme.spacing.gap * 2.0f);
    root->add<tk::HintBar>();
    return EditorFrame{std::move(root), &head, &pane};
}

gpu2d::Rect editorArea(EditorLook look, const gpu2d::Rect& viewport, const tk::Theme& theme,
                       const ui::Chrome& chrome) {
    // A panel on a narrow screen takes it all; half of it holds no row.
    if (look == EditorLook::Page || ui::narrow(theme, chrome)) {
        return viewport;
    }
    const float width = std::min(viewport.width * panelShare, theme.px(panelMaxDp));
    return gpu2d::Rect{viewport.x + viewport.width - width, viewport.y, width, viewport.height};
}

LayeredEditor::LayeredEditor(LayeredSettings& settings, tk::Navigator& navigator,
                             const ui::Chrome& chrome, OpenSearch search, EditorContext context,
                             EditorLook look, std::string title, EditorRows more,
                             std::string section, std::string group)
    : Screen{pageId(section, group), std::move(title)}, settings_{settings}, navigator_{navigator},
      chrome_{chrome}, context_{std::move(context)}, look_{look},
      schema_{settings_.schemaOf(context_)}, search_{search}, more_{std::move(more)},
      pages_{settings_, navigator_, chrome_, std::move(search), context_, look_, schema_, more_},
      section_{std::move(section)}, group_{std::move(group)} {
}

std::vector<settings::ScopedValue> EditorPages::values() const {
    return settings_.rows(schema_, context_, context_.scopes.back());
}

std::string EditorPages::addCategories(tk::Column& rows,
                                       const std::vector<settings::ScopedValue>& values) const {
    std::string first;
    const std::vector<ui::SettingsCategory> more =
        more_.rows ? more_.rows() : std::vector<ui::SettingsCategory>{};
    std::vector<std::string> sections{settings::sectionOrder.begin(), settings::sectionOrder.end()};
    const auto list = [&sections](const std::string& section) {
        if (std::ranges::find(sections, section) == sections.end()) {
            sections.push_back(section);
        }
    };
    for (const settings::ScopedValue& value : values) {
        list(value.setting->section);
    }
    for (const ui::SettingsCategory& category : more) {
        list(category.id);
    }
    for (const std::string& section : sections) {
        const bool settings = std::ranges::any_of(values, [&section](const auto& value) {
            return value.setting->section == section;
        });
        const std::vector<ui::SettingsRow> own = rowsIn(more, section);
        if (settings || !own.empty()) {
            if (first.empty()) {
                first = pageRowId(section, {});
            }
            addPage(rows, values, section, {}, own);
        }
    }
    if (first.empty()) {
        rows.add<tk::Item>("empty", tk::Item::Text{"Nothing to set here",
                                                   "None of these settings are kept for " +
                                                       phrased(settings_, context_.scopes.back())});
    }
    addClear(rows);
    addDefaults(rows);
    return first;
}

std::vector<ui::SettingsRow> EditorPages::moreIn(std::string_view section) const {
    return more_.rows ? rowsIn(more_.rows(), section) : std::vector<ui::SettingsRow>{};
}

void EditorPages::addPage(tk::Column& rows, const std::vector<settings::ScopedValue>& values,
                          const std::string& section, const std::string& group,
                          const std::vector<ui::SettingsRow>& own) const {
    std::size_t settings = 0;
    std::size_t kept = 0;
    for (const settings::ScopedValue& value : values) {
        if (value.setting->section == section && (group.empty() || value.setting->group == group)) {
            ++settings;
            kept += value.from ? 1U : 0U;
        }
    }
    std::string line = kept == 0 ? lucent::text::counted(settings, "setting")
                                 : lucent::text::counted(kept, "changed setting");
    if (settings == 0) {
        line.clear();
        for (const ui::SettingsRow& row : own) {
            if (row.kind != ui::RowKind::Heading) {
                line += (line.empty() ? "" : ", ") + row.label;
            }
        }
    }
    // A section with a summary (Resolution and upscaling, Frame generation) shows what it does now.
    if (group.empty()) {
        if (std::optional<PresentationSummary> summary =
                settings_.summaryOf(section, context_,
                                    settings::scopeLookup(schema_, settings_.layersOf(),
                                                          context_.keys, context_.scopes.back()),
                                    settings_.scopeName(context_.scopes.back()))) {
            line = std::move(summary->line);
        }
    }
    const std::string& name = group.empty() ? section : group;
    rows.add<tk::Item>(pageRowId(section, group), tk::Item::Text{name, line})
        .onPress(
            [this, section = section, group = group] {
                navigator_.push(std::make_unique<LayeredEditor>(
                    settings_, navigator_, chrome_, search_, context_, look_,
                    group.empty() ? section : group, group.empty() ? more_ : EditorRows{}, section,
                    group));
            },
            "Open", true);
}

void EditorPages::openOn(const std::string& key) const {
    const settings::Setting* setting = schema_.find(key);
    if (setting == nullptr) {
        return;
    }
    const std::string& section = setting->section;
    const std::string& group = setting->group;
    auto page = std::make_unique<LayeredEditor>(settings_, navigator_, chrome_, search_, context_,
                                                look_, section, more_, section, std::string{});
    page->focusOn(group.empty() ? rowId(key) : pageRowId(section, group));
    navigator_.push(std::move(page));
    if (group.empty()) {
        return;
    }
    auto inner = std::make_unique<LayeredEditor>(settings_, navigator_, chrome_, search_, context_,
                                                 look_, group, EditorRows{}, section, group);
    inner->focusOn(rowId(key));
    navigator_.push(std::move(inner));
}

bool EditorPages::search(const std::string& title) const {
    if (!search_) {
        return false;
    }
    search_(SearchScope{
        .placeholder = "Search " + title,
        .find =
            [this, title](const std::string& text) {
                const std::string needle = library::foldText(text);
                std::vector<std::pair<int, SearchResult>> ranked;
                for (const settings::ScopedValue& value : values()) {
                    const settings::Setting& setting = *value.setting;
                    if (const std::optional<int> rank =
                            library::matchRank(library::foldText(setting.label), needle)) {
                        std::string where = title + " › " + setting.section;
                        if (!setting.group.empty()) {
                            where += " › " + setting.group;
                        }
                        ranked.emplace_back(*rank, SearchResult{.title = setting.label,
                                                                .detail = std::move(where),
                                                                .row = setting.key});
                    }
                }
                std::ranges::stable_sort(ranked, {}, &std::pair<int, SearchResult>::first);
                std::vector<SearchResult> lines;
                lines.reserve(ranked.size());
                for (auto& [rank, line] : ranked) {
                    lines.push_back(std::move(line));
                }
                return lines;
            },
        .open =
            [this](const SearchResult& picked) {
                openOn(picked.row);
            }});
    return true;
}

void EditorPages::addClear(tk::Column& rows) const {
    const Layer here = context_.scopes.back();
    const std::size_t kept = settings::keptCount(settings_.rows(schema_, context_, here));
    if (kept == 0) {
        return;
    }
    const bool game = here.kind == Layer::Kind::Game;
    const std::string whose = game ? std::string{"this game's"} : settings_.scopeName(here);
    const std::string under = here.kind == Layer::Kind::Global ? std::string{"its default"}
                                                               : std::string{"what it inherits"};
    rows.add<tk::Item>(std::string{clearId},
                       tk::Item::Text{"Clear " + whose + " settings",
                                      "Every value set here goes back to " + under})
        .value(lucent::text::counted(kept, "setting"))
        .onPress([this, here = here, whose = whose, under = under] {
            navigator_.push(tk::confirm("Clear " + whose + " settings?",
                                        "Every value set here goes back to " + under + ".", "Clear",
                                        [this, here = here] {
                                            settings_.clear(here);
                                        }));
        });
}

void EditorPages::addDefaults(tk::Column& rows) const {
    if (context_.scopes.back().kind != Layer::Kind::Game || context_.scopes.size() < 2) {
        return;
    }
    rows.add<tk::Item>("defaults", tk::Item::Text{"Defaults for other games",
                                                  "What this game follows where it has no value "
                                                  "of its own"})
        .onPress(
            [this] {
                navigator_.push(std::make_unique<GameDefaultsScreen>(settings_, navigator_, chrome_,
                                                                     search_, context_, look_));
            },
            "Open", true);
}

bool LayeredEditor::below(const settings::ScopedValue& value) const {
    return (section_.empty() || value.setting->section == section_) &&
           (group_.empty() || value.setting->group == group_);
}

std::optional<std::uint64_t> LayeredEditor::revision() const {
    gpu2d::Fingerprint out;
    out.add(seen_(settings_.layersOf(),
                  more_.rows ? more_.rows() : std::vector<ui::SettingsCategory>{}));
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> LayeredEditor::build(const tk::Theme& theme) {
    EditorFrame frame = editorFrame(look_, theme, chrome_);
    frame.head->add<tk::Label>(title(), tk::TextRole::Title, look_ == EditorLook::Page);
    std::vector<settings::ScopedValue> values = settings_.rows(schema_, context_, scope());
    std::erase_if(values, [this](const settings::ScopedValue& value) {
        return !below(value);
    });
    const auto changed = static_cast<std::size_t>(
        std::ranges::count_if(values, [](const settings::ScopedValue& value) {
            return value.from.has_value();
        }));
    // A category may hold only rows of the game's own.
    if (!values.empty()) {
        frame.head->add<tk::Label>(changed == 0 ? std::string{"Every setting at its default"}
                                                : lucent::text::counted(changed, "changed setting"),
                                   tk::TextRole::Caption);
    }
    tk::List& list = frame.body->add<tk::List>("rows", theme.spacing.gap);
    list.grow();
    addRows(list.rows(), values);
    return std::move(frame.root);
}

void LayeredEditor::addRows(tk::Column& rows, const std::vector<settings::ScopedValue>& values) {
    firstRow_.clear();
    if (section_.empty()) {
        firstRow_ = pages_.addCategories(rows, values);
        return;
    }
    if (group_.empty()) {
        // The game's own rows lead their category: Button mapping above the controls settings.
        const std::vector<ui::SettingsRow> own = pages_.moreIn(section_);
        if (look_ == EditorLook::Panel && section_ == settings::compatibilitySection &&
            !own.empty()) {
            rows.add<tk::SectionHeading>(std::string{nextLaunch});
        }
        for (const ui::SettingsRow& row : own) {
            if (firstRow_.empty() && row.kind != ui::RowKind::Heading) {
                firstRow_ = row.id;
            }
            ui::addRow(rows, row, *more_.actions);
        }
        addSummary(rows, section_);
    }
    std::vector<std::string> listed;
    for (const settings::ScopedValue& value : values) {
        const std::string& group = value.setting->group;
        if (group_.empty() && !group.empty()) {
            if (std::ranges::find(listed, group) == listed.end()) {
                listed.push_back(group);
                if (firstRow_.empty()) {
                    firstRow_ = pageRowId(section_, group);
                }
                pages_.addPage(rows, values, section_, group);
            }
            continue;
        }
        if (firstRow_.empty()) {
            firstRow_ = rowId(value.setting->key);
        }
        addRow(rows, value);
    }
}

void LayeredEditor::addSummary(tk::Column& rows, const std::string& section) {
    std::optional<PresentationSummary> summary = settings_.summaryOf(
        section, context_,
        settings::scopeLookup(schema_, settings_.layersOf(), context_.keys, scope()),
        settings_.scopeName(scope()));
    if (summary) {
        rows.add<tk::Item>(summary->id,
                           tk::Item::Text{std::move(summary->line), std::move(summary->note)});
    }
}

void LayeredEditor::addRow(tk::Column& rows, const settings::ScopedValue& value) {
    const Setting& setting = *value.setting;
    const bool game = scope().kind == Layer::Kind::Game;
    std::string line = setting.help;
    if (look_ == EditorLook::Panel && setting.takes == settings::Takes::NextLaunch) {
        line = std::string{nextLaunch} + (line.empty() ? "" : ". ") + line;
    }
    std::string source = game ? sourceName(settings_, value)
                              : (value.from ? settings_.scopeName(*value.from) : "Default");
    tk::Item& row =
        rows.add<tk::Item>(rowId(setting.key), tk::Item::Text{setting.label, std::move(line)});
    row.value(valueLabel(setting, value.value)).chip(std::move(source), value.from.has_value());
    row.onPress(
        [this, key = setting.key] {
            change(key);
        },
        "Change", true);
    if (game && value.own) {
        row.onAction(
            tk::Action::Secondary,
            [this, key = setting.key] {
                settings_.remove(scope(), key);
            },
            "Remove");
    }
}

void LayeredEditor::change(const std::string& key) {
    const Setting& setting = *schema_.find(key);
    if (scope().kind != Layer::Kind::Game) {
        navigator_.push(std::make_unique<SettingSheet>(settings_, navigator_, chrome_, context_,
                                                       look_, key, setting.label));
    } else if (setting.type == SettingType::Path) {
        navigator_.push(std::make_unique<PathPickerScreen>(settings_, navigator_, chrome_, context_,
                                                           scope(), look_, key));
    } else {
        navigator_.push(
            std::make_unique<GameValueSheet>(settings_, chrome_, context_, key, setting.label));
    }
}

gpu2d::Rect LayeredEditor::area(const gpu2d::Rect& viewport, const tk::Theme& theme) const {
    return editorArea(look_, viewport, theme, chrome_);
}

std::vector<tk::Hint> LayeredEditor::hints() const {
    std::vector<tk::Hint> hints{tk::Hint{{tk::Action::Back}, "Back"}};
    if (search_) {
        hints.push_back(tk::Hint{{tk::Action::Tertiary}, "Search"});
    }
    return hints;
}

std::string LayeredEditor::initialFocus() const {
    return focus_.empty() ? firstRow_ : focus_;
}

bool LayeredEditor::act(tk::Action action, tk::ActContext& /*context*/) {
    if (action != tk::Action::Tertiary && action != tk::Action::Search) {
        return false;
    }
    return pages_.search(title());
}

PathPickerScreen::PathPickerScreen(LayeredSettings& settings, tk::Navigator& navigator,
                                   const ui::Chrome& chrome, EditorContext context, Layer scope,
                                   EditorLook look, std::string key)
    : Screen{"shader-presets", {}}, settings_{settings}, navigator_{navigator}, chrome_{chrome},
      context_{std::move(context)}, scope_{std::move(scope)}, look_{look}, key_{std::move(key)},
      presets_{bezels() ? bezelsIn(bezelRoot(settings_.looks())) : settings_.shaders().presets()} {
}

bool PathPickerScreen::bezels() const {
    return key_ == settings::bezelKey;
}

void PathPickerScreen::open(const std::string& folder) {
    folder_ = folder;
    const PresetFolder shown = presetFolder(presets_, folder_);
    if (!shown.folders.empty()) {
        navigator_.focus("folder/" + shown.folders.front().path);
    } else if (!shown.presets.empty()) {
        navigator_.focus("preset/" + shown.presets.front().path);
    }
}

std::string PathPickerScreen::title() const {
    const std::string name{bezels() ? settings::bezelLabel : settings::shaderLabel};
    return folder_.empty() ? name : name + " › " + presetCrumbs(folder_);
}

void PathPickerScreen::pick(const std::string* value) {
    if (value == nullptr) {
        settings_.remove(scope_, key_);
    } else {
        settings_.set(context_, scope_, key_, *value);
    }
    close();
}

std::optional<std::uint64_t> PathPickerScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(seen_(settings_.layersOf()));
    chrome_.print(out);
    return out.value();
}

void PathPickerScreen::addTop(tk::Column& rows, const std::string* own) {
    const settings::Resolved inherited =
        scope_.kind == Layer::Kind::Global
            ? settings::Resolved{}
            : settings_.layersOf().inherited(context_.keys, scope_, key_, std::string{});
    rows.add<tk::Item>("inherit",
                       tk::Item::Text{inherited.from
                                          ? "Use " + presetLabel(inherited.value) + " from " +
                                                settings_.scopeName(*inherited.from)
                                          : "Use the default: None",
                                      (bezels() ? "Removes the bezel set for "
                                                : "Removes the preset set for ") +
                                          phrased(settings_, scope_)})
        .mark(own == nullptr)
        .onPress([this] {
            pick(nullptr);
        });
    rows.add<tk::Item>("none",
                       tk::Item::Text{"None", bezels() ? "The visual preset's frame, if it has one"
                                                       : "No preset, so Sampling and Filter apply"})
        .mark(own != nullptr && own->empty())
        .onPress([this] {
            const std::string none;
            pick(&none);
        });
    if (presets_.empty()) {
        rows.add<tk::Item>(
            "missing", bezels() ? tk::Item::Text{"No overlays here",
                                                 "Put PNG overlays, or a Bezel Project pack, in " +
                                                     bezelRoot(settings_.looks()).string()}
                                : tk::Item::Text{"No presets downloaded",
                                                 "Download Shader presets in Settings › "
                                                 "Emulators"});
    }
}

std::unique_ptr<tk::Widget> PathPickerScreen::build(const tk::Theme& theme) {
    EditorFrame frame = editorFrame(look_, theme, chrome_);
    frame.head->add<tk::Label>(title(), tk::TextRole::Title, look_ == EditorLook::Page);
    frame.head->add<tk::Label>("For " + phrased(settings_, scope_), tk::TextRole::Caption);
    tk::List& list = frame.body->add<tk::List>("presets/" + folder_, theme.spacing.gap);
    list.grow();
    tk::Column& rows = list.rows();
    const settings::SettingLayers& layers = settings_.layersOf();
    const std::string* own = layers.at(scope_, key_);
    if (folder_.empty()) {
        addTop(rows, own);
    }
    const PresetFolder shown = presetFolder(presets_, folder_);
    for (const PresetFolder::Child& child : shown.folders) {
        const bool chosen = own != nullptr && presetBelow(*own, child.path);
        const std::string_view inside =
            chosen ? std::string_view{*own}.substr(child.path.size() + 1) : std::string_view{};
        rows.add<tk::Item>("folder/" + child.path, tk::Item::Text{child.name, {}})
            .value(chosen ? "Chosen: " + (inside.empty() ? std::string{"each game's own"}
                                                         : presetLabel(inside))
                          : lucent::text::counted(child.presets, bezels() ? "overlay" : "preset"))
            .onPress(
                [this, path = child.path] {
                    open(path);
                },
                "Open", true);
    }
    if (bezels() && !folder_.empty() && !shown.presets.empty()) {
        const std::string byGame = folder_ + "/";
        rows.add<tk::Item>("byGame", tk::Item::Text{"Each game's own",
                                                    "The one here named like the game's file"})
            .mark(own != nullptr && *own == byGame)
            .onPress([this, byGame] {
                pick(&byGame);
            });
    }
    for (const library::roms::ShaderPreset& preset : shown.presets) {
        rows.add<tk::Item>("preset/" + preset.path, tk::Item::Text{preset.name, preset.path})
            .mark(own != nullptr && *own == preset.path)
            .onPress([this, path = preset.path] {
                pick(&path);
            });
    }
    return std::move(frame.root);
}

gpu2d::Rect PathPickerScreen::area(const gpu2d::Rect& viewport, const tk::Theme& theme) const {
    return editorArea(look_, viewport, theme, chrome_);
}

tk::Screen::BackReply PathPickerScreen::back(tk::ActContext& context) {
    if (folder_.empty()) {
        return BackReply::Pop;
    }
    const std::string left = "folder/" + folder_;
    const std::size_t slash = folder_.rfind('/');
    folder_.resize(slash == std::string::npos ? 0 : slash);
    context.focus(left);
    return BackReply::Stay;
}

std::string PathPickerScreen::initialFocus() const {
    const std::string* own = settings_.layersOf().at(scope_, key_);
    if (own != nullptr && own->empty()) {
        return "none";
    }
    // The folder holding the preset kept, or the first one when the scope keeps none.
    const PresetFolder top = presetFolder(presets_, {});
    for (const PresetFolder::Child& child : top.folders) {
        if (own == nullptr || presetBelow(*own, child.path)) {
            return "folder/" + child.path;
        }
    }
    return own == nullptr ? std::string{"inherit"} : "preset/" + *own;
}

} // namespace opensu::app
