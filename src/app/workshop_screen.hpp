// workshop_screen — a game's Workshop on the interface toolkit. One tab holds the items subscribed
// to with how each stands on this device, the other the game's Workshop by order, tag and words,
// a page at a time; both as cards with their picture. An item's page has its pictures beside
// Subscribe or Unsubscribe, its facts, its text and the items that belong with it.
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "ui/screen_stack.hpp"
#include "workshop_controller.hpp"

namespace opensu::app {

class WorkshopScreen final : public gpu2d::ui::Screen {
  public:
    WorkshopScreen(WorkshopController& controller, const ui::Chrome& chrome,
                   ui::ScreenImages& images);

    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] BackReply back(gpu2d::ui::ActContext& context) override;
    bool act(gpu2d::ui::Action action, gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;

  private:
    void addBrowseControls(gpu2d::ui::Container& body, const gpu2d::ui::Theme& theme);
    void addItems(gpu2d::ui::Container& body, const gpu2d::ui::Theme& theme,
                  const WorkshopListing& listing);

    WorkshopController& controller_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
};

class WorkshopItemScreen final : public gpu2d::ui::Screen {
  public:
    WorkshopItemScreen(WorkshopController& controller, const ui::Chrome& chrome,
                       ui::ScreenImages& images, std::string item);

    [[nodiscard]] const std::string& item() const noexcept {
        return item_;
    }
    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] std::string initialFocus() const override;

  private:
    void addPictures(gpu2d::ui::Column& column, const gpu2d::ui::Theme& theme,
                     const library::fumarole::workshop::Item& item);
    void addFacts(gpu2d::ui::Column& column, const gpu2d::ui::Theme& theme,
                  const WorkshopItemPage& page);

    WorkshopController& controller_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
    std::string item_;
};

} // namespace opensu::app
