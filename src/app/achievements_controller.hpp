// achievements_controller — a game's achievements page: which game it shows, its achievements in
// the order they are read (unlocked ones first, newest first, then the rest as the game lists
// them), and the secret ones the player had shown.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "achievement_book.hpp"
#include "artwork/web_pictures.hpp"
#include "audio/sdl_sound_player.hpp"
#include "library/game.hpp"
#include "ui/screen_images.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

struct AchievementsView {
    /// The Steam app shown; 0 while the page is closed.
    std::uint32_t app{0};
    std::string game{};
    GameAchievements achievements{};
    /// The ids of the locked secret ones whose text the player asked for.
    std::set<std::string> shown{};

    bool operator==(const AchievementsView&) const = default;
};

class AchievementsController {
  public:
    struct Parts {
        gpu2d::ui::Navigator& navigator;
        const ui::Chrome& chrome;
        ui::ScreenImages& images;
        audio::SdlSoundPlayer& sounds;
        AchievementBook& book;
        artwork::WebPictures& pictures;
    };

    explicit AchievementsController(Parts parts);

    /// "12 of 40 unlocked" for `game`'s row; nothing, and no row, when it has no achievements.
    [[nodiscard]] std::optional<std::string> summary(const library::Game& game) const;
    void open(const library::Game& game);
    void close();
    [[nodiscard]] bool isOpen() const;
    /// Follows the files while the page is open. Main loop only.
    void service();

    // What the screen asks.
    [[nodiscard]] const AchievementsView& view() const noexcept {
        return view_;
    }
    [[nodiscard]] std::uint64_t revision() const noexcept {
        return revision_ + parts_.pictures.arrivals();
    }
    [[nodiscard]] std::filesystem::path picture(const library::Achievement& achievement) const;
    /// Whether `achievement`'s text stays covered.
    [[nodiscard]] bool covered(const library::Achievement& achievement) const;
    /// Shows a covered one's text.
    void uncover(const std::string& id);

  private:
    void take(std::uint32_t app);

    Parts parts_;
    AchievementsView view_;
    std::uint64_t revision_{0};
};

} // namespace opensu::app
