// layered_editor — the one editor of layered settings, for a game (its own level over its core's,
// its console's and the one for all games), Global, a console or a core. It opens on its categories
// (`settings::sectionOrder`), each a row leading to that category's page; a core's option groups
// lead on again to a page each. A setting's row shows the value in effect and a chip naming the
// level it comes from. On a console's or core's page A opens the setting's sheet (`SettingSheet`),
// which sets it for all games and adds or removes an override at each level; on a game's page a
// row sets that game alone (`GameValueSheet`), and Defaults for other games opens the editor on
// the levels under it. Frame generation and resolution and upscaling
// open on a one-line summary. As a page it fills the screen (Settings, a game's details); as a
// panel it stands at the right over the running game. The shader preset opens `PathPickerScreen`,
// the pack's folders in the same presentation.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "gpu2d/ui/navigator.hpp"
#include "gpu2d/ui/screen.hpp"

#include "layered_settings.hpp"
#include "search_scope.hpp"
#include "ui/row_widgets.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

enum class EditorLook : std::uint8_t {
    /// Fills the screen under the top bar.
    Page,
    /// A panel at the right, the running game showing beside it.
    Panel,
};

/// The tree a screen of a look lays out in: the side column (a page's) or the panel's head, and the
/// column its body goes in; the hint bar is under them.
struct EditorFrame {
    std::unique_ptr<gpu2d::ui::Widget> root;
    gpu2d::ui::Column* head{};
    gpu2d::ui::Column* body{};
};

[[nodiscard]] EditorFrame editorFrame(EditorLook look, const gpu2d::ui::Theme& theme,
                                      const ui::Chrome& chrome);
/// Where that tree stands in `viewport`.
[[nodiscard]] gpu2d::Rect editorArea(EditorLook look, const gpu2d::Rect& viewport,
                                     const gpu2d::ui::Theme& theme, const ui::Chrome& chrome);

/// Rows of a game beyond its settings, each in the category it opens with (`SettingsCategory::id`
/// a settings section, or one of its own).
struct EditorRows {
    std::function<std::vector<ui::SettingsCategory>()> rows;
    /// What they do; outlives the editor.
    ui::RowActions* actions{nullptr};
};

/// The rows of an editor that lead on to its pages: a row per category, a category's or a group's
/// page, the game's own rows and Clear. It holds what it is given by reference, so it lives as long
/// as the rows it adds: as a member of the editor, or of Quick settings' Game tab.
class EditorPages {
  public:
    EditorPages(LayeredSettings& settings, gpu2d::ui::Navigator& navigator,
                const ui::Chrome& chrome, OpenSearch search, const EditorContext& context,
                EditorLook look, const settings::Schema& schema, const EditorRows& more)
        : settings_{settings}, navigator_{navigator}, chrome_{chrome}, search_{std::move(search)},
          context_{context}, look_{look}, schema_{schema}, more_{more} {
    }

    /// The values `addCategories` lists: every setting the schema offers at the context's level.
    [[nodiscard]] std::vector<settings::ScopedValue> values() const;
    /// A row per category with a setting in `values` or a row of the game's own, each opening its
    /// page; then Clear. The first row's id.
    std::string addCategories(gpu2d::ui::Column& rows,
                              const std::vector<settings::ScopedValue>& values) const;
    /// The row opening the page of `section` (and `group` in it), with how many of its settings
    /// are changed, or `own`, the game's own rows in it, when it has no settings.
    void addPage(gpu2d::ui::Column& rows, const std::vector<settings::ScopedValue>& values,
                 const std::string& section, const std::string& group,
                 const std::vector<ui::SettingsRow>& own = {}) const;
    /// The game's own rows in `section`.
    [[nodiscard]] std::vector<ui::SettingsRow> moreIn(std::string_view section) const;
    /// Opens the page holding the setting `key`, over what is shown, on that setting: its
    /// section's, then its group's in it.
    void openOn(const std::string& key) const;
    /// The search card over every setting `values` offers, named under `title`; a result opens
    /// its page on it. False when nothing opens the card.
    bool search(const std::string& title) const;

  private:
    void addClear(gpu2d::ui::Column& rows) const;
    /// The row opening the levels a game's settings come from, on a game's own page.
    void addDefaults(gpu2d::ui::Column& rows) const;

    LayeredSettings& settings_;
    gpu2d::ui::Navigator& navigator_;
    const ui::Chrome& chrome_;
    OpenSearch search_;
    const EditorContext& context_;
    EditorLook look_;
    const settings::Schema& schema_;
    const EditorRows& more_;
};

class LayeredEditor final : public gpu2d::ui::Screen {
  public:
    /// `title` names what it edits. Without `section` it lists the categories; with it, that
    /// category's settings; with `group` too, only that group's (`Setting::group`).
    LayeredEditor(LayeredSettings& settings, gpu2d::ui::Navigator& navigator,
                  const ui::Chrome& chrome, OpenSearch search, EditorContext context,
                  EditorLook look, std::string title, EditorRows more = {},
                  std::string section = {}, std::string group = {});

    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] gpu2d::Rect area(const gpu2d::Rect& viewport,
                                   const gpu2d::ui::Theme& theme) const override;
    [[nodiscard]] bool overlay() const override {
        return look_ == EditorLook::Panel;
    }
    bool act(gpu2d::ui::Action action, gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;
    [[nodiscard]] std::string initialFocus() const override;
    /// Opens on row `row` instead of the first.
    void focusOn(std::string row) {
        focus_ = std::move(row);
    }

  private:
    gpu2d::ui::ModelRevision<settings::SettingLayers, std::vector<ui::SettingsCategory>> seen_;
    /// The level the editor was opened for: the game, else the console or core.
    [[nodiscard]] const settings::Layer& scope() const {
        return context_.scopes.back();
    }
    /// The page's rows into `rows`: the categories, a category's settings or a group's.
    void addRows(gpu2d::ui::Column& rows, const std::vector<settings::ScopedValue>& values);
    void addRow(gpu2d::ui::Column& rows, const settings::ScopedValue& value);
    /// Opens what sets `key`: the game's values on a game's page, else the sheet of every level.
    void change(const std::string& key);
    /// Whether `value` stands on this page, or on one it leads to.
    [[nodiscard]] bool below(const settings::ScopedValue& value) const;
    /// The summary over `section`'s rows, for a section that has one.
    void addSummary(gpu2d::ui::Column& rows, const std::string& section);
    LayeredSettings& settings_;
    gpu2d::ui::Navigator& navigator_;
    const ui::Chrome& chrome_;
    EditorContext context_;
    EditorLook look_;
    /// What may be set here, read once as the editor opens.
    settings::Schema schema_;
    /// The first row as last built.
    std::string firstRow_;
    std::string focus_;
    OpenSearch search_;
    EditorRows more_;
    EditorPages pages_;
    /// The category this page sets; empty for the list of categories.
    std::string section_;
    /// The group of `section_` this page sets; empty for the whole category.
    std::string group_;
};

/// The files one scope's Shader preset or Bezel picks from, by folder: "Use … from …" and None at
/// its top, then each folder's subfolders and files, and for overlays a folder's picture named like
/// the game. A pick keeps it and closes the picker.
class PathPickerScreen final : public gpu2d::ui::Screen {
  public:
    PathPickerScreen(LayeredSettings& settings, gpu2d::ui::Navigator& navigator,
                     const ui::Chrome& chrome, EditorContext context, settings::Layer scope,
                     EditorLook look, std::string key);

    [[nodiscard]] std::string title() const override;
    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] gpu2d::Rect area(const gpu2d::Rect& viewport,
                                   const gpu2d::ui::Theme& theme) const override;
    [[nodiscard]] bool overlay() const override {
        return look_ == EditorLook::Panel;
    }
    [[nodiscard]] BackReply back(gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::string initialFocus() const override;

  private:
    gpu2d::ui::ModelRevision<settings::SettingLayers> seen_;
    [[nodiscard]] bool bezels() const;
    /// The top's rows: the value above, None, and what to do when there are no files.
    void addTop(gpu2d::ui::Column& rows, const std::string* own);
    void pick(const std::string* value);
    /// Shows `folder`, its first row focused.
    void open(const std::string& folder);

    LayeredSettings& settings_;
    gpu2d::ui::Navigator& navigator_;
    const ui::Chrome& chrome_;
    EditorContext context_;
    settings::Layer scope_;
    EditorLook look_;
    std::string key_;
    std::vector<library::roms::ShaderPreset> presets_;
    /// The open folder's path in the pack, "" for its top.
    std::string folder_;
};

} // namespace opensu::app
