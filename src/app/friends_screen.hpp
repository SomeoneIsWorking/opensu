// friends_screen — the Friends screens on the interface toolkit. The list has the friends in a
// game, those online and the rest, each a card with their picture, name and what they do. A
// friend's page has the game they play with Join, and the messages with them, newest first.
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/screen.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "friends_controller.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

class FriendsScreen final : public gpu2d::ui::Screen {
  public:
    FriendsScreen(FriendsController& controller, const ui::Chrome& chrome,
                  ui::ScreenImages& images);

    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;

  private:
    gpu2d::ui::Choice& addShowing(gpu2d::ui::Container& to);

    FriendsController& controller_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
};

/// One friend's page, by their Steam id; it closes when they are no longer listed.
class FriendScreen final : public gpu2d::ui::Screen {
  public:
    FriendScreen(FriendsController& controller, const ui::Chrome& chrome, ui::ScreenImages& images,
                 std::string who);

    [[nodiscard]] const std::string& who() const noexcept {
        return who_;
    }
    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;

  private:
    void addPerson(gpu2d::ui::Column& column, const gpu2d::ui::Theme& theme,
                   const FriendsController::Friend& who);
    void addMessages(gpu2d::ui::Column& column, const gpu2d::ui::Theme& theme,
                     const FriendsController::Friend& who);

    FriendsController& controller_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
    std::string who_;
};

} // namespace opensu::app
