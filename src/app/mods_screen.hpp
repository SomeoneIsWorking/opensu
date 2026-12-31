// mods_screen — a game's mods on the interface toolkit: cards with each mod's picture, version and
// author and whether it is on, and a mod's own page with its switch, its place in the order, what
// it says of itself and Remove.
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "mods_controller.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

class ModsScreen final : public gpu2d::ui::Screen {
  public:
    ModsScreen(ModsController& controller, const ui::Chrome& chrome, ui::ScreenImages& images);

    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] std::string initialFocus() const override;
    [[nodiscard]] BackReply back(gpu2d::ui::ActContext& context) override;
    bool act(gpu2d::ui::Action action, gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;

  private:
    void addInstalled(gpu2d::ui::Column& body, const gpu2d::ui::Theme& theme);
    /// The mod in focus that the game lets be turned; null for none.
    [[nodiscard]] const ModsView::Row* focused() const;

    ModsController& controller_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
};

class ModScreen final : public gpu2d::ui::Screen {
  public:
    ModScreen(ModsController& controller, const ui::Chrome& chrome, ui::ScreenImages& images,
              std::string mod);

    /// Its id.
    [[nodiscard]] const std::string& mod() const noexcept {
        return mod_;
    }
    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;

  private:
    void addFacts(gpu2d::ui::Column& column, const gpu2d::ui::Theme& theme,
                  const ModsView::Row& row);

    ModsController& controller_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
    std::string mod_;
};

} // namespace opensu::app
