// now_playing_screen — the Now playing page on the interface toolkit: a card per running game with
// its cover, title, where it runs, how long it has and who plays it, and the buttons its entry
// offers (`NowPlayingController`).
#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "now_playing_controller.hpp"
#include "ui/screen_images.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

class NowPlayingScreen final : public gpu2d::ui::Screen {
  public:
    NowPlayingScreen(NowPlayingController& controller, const ui::Chrome& chrome,
                     ui::ScreenImages& images)
        : Screen{"nowPlaying", "Now playing"}, controller_{controller}, chrome_{chrome},
          images_{images} {
    }

    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] BackReply back(gpu2d::ui::ActContext& context) override;
    bool act(gpu2d::ui::Action action, gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;

  private:
    gpu2d::ui::ModelRevision<std::vector<NowPlayingEntry>, bool> seen_;
    NowPlayingController& controller_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
    /// The first game has had the focus since the page opened.
    bool gameFocused_{false};
};

/// The id of button `action` on the entry `key`.
[[nodiscard]] std::string nowPlayingButtonId(const std::string& key, std::size_t action);

} // namespace opensu::app
