// game_value_sheet — one setting of one game over the dimmed screen: "Use <value> from <level>",
// which leaves it to what the game inherits, then the setting's values. What a pick sets is the
// game's own alone; the levels under it are set in Settings › Runners › Emulators and in Defaults
// for other games (`GameDefaultsScreen`).
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "gpu2d/ui/navigator.hpp"
#include "gpu2d/ui/screen.hpp"

#include "layered_editor.hpp"
#include "layered_settings.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

/// Where a game's value comes from, on its row: "This game", "From PlayStation", "From every game"
/// or "Default".
[[nodiscard]] std::string sourceName(const LayeredSettings& settings,
                                     const settings::ScopedValue& value);

class GameValueSheet final : public gpu2d::ui::Screen {
  public:
    /// `key` is a setting of `context`'s schema, `label` what it is called; the context's last
    /// level is the game.
    GameValueSheet(LayeredSettings& settings, const ui::Chrome& chrome, EditorContext context,
                   std::string key, std::string label);

    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] bool overlay() const override {
        return true;
    }
    void paintBackdrop(gpu2d::ui::Painter& painter, const gpu2d::Rect& viewport) const override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;
    [[nodiscard]] std::string initialFocus() const override;

  private:
    /// Keeps `value` for the game, or leaves it to what it inherits, and closes the sheet.
    void pick(const std::string* value);
    void addValues(gpu2d::ui::Column& rows, const settings::ScopedValue& value);

    gpu2d::ui::ModelRevision<settings::SettingLayers> seen_;
    LayeredSettings& settings_;
    const ui::Chrome& chrome_;
    EditorContext context_;
    settings::Schema schema_;
    std::string key_;
    std::string focus_;
};

/// The levels under a game that its settings come from, every game first, each opening the editor
/// on it.
class GameDefaultsScreen final : public gpu2d::ui::Screen {
  public:
    GameDefaultsScreen(LayeredSettings& settings, gpu2d::ui::Navigator& navigator,
                       const ui::Chrome& chrome, OpenSearch search, EditorContext context,
                       EditorLook look);

    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] gpu2d::Rect area(const gpu2d::Rect& viewport,
                                   const gpu2d::ui::Theme& theme) const override;
    [[nodiscard]] bool overlay() const override {
        return look_ == EditorLook::Panel;
    }
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;

  private:
    gpu2d::ui::ModelRevision<settings::SettingLayers> seen_;
    LayeredSettings& settings_;
    gpu2d::ui::Navigator& navigator_;
    const ui::Chrome& chrome_;
    OpenSearch search_;
    EditorContext context_;
    EditorLook look_;
};

} // namespace opensu::app
