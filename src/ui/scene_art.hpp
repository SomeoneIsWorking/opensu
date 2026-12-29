// scene_art — the picture behind a home style: the focused game's wide art once the focus rests on
// it, faded over from the last one's, or for a game without any its cover blurred over the place
// with the cover whole on it; or, for a style that asks, either one blurred dark. It waits and
// fades as the palette does (`GameTint`). It also keeps the games' logos. Those of the tiles
// beside the focus are decoded ahead.
#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "gpu2d/image_loader.hpp"

#include "game_tint.hpp"
#include "home_layout.hpp"
#include "paint.hpp"
#include "tile.hpp"

namespace opensu::ui {

class SceneArt {
  public:
    using Clock = std::chrono::steady_clock;

    /// Where the pictures stand, which they are decoded for; one with no place is not loaded.
    struct Places {
        Rect art{};
        /// The cover of a game without wide art.
        Rect cover{};
        Rect logo{};
        /// Whether the art is only colour and light behind what stands on it: blurred and dark.
        bool blurred{false};
        /// Where a wide picture is cut to its place, across: its subject stands right of the words.
        float across{0.6f};
        /// How far down the art it starts to fade out, to nothing at its foot; 1 for not at all.
        float fadeFrom{1.0f};
        /// Whether the logo stands on a light ground.
        bool lightGround{false};
    };

    explicit SceneArt(gpu2d::ImageLoader& images) noexcept : images_{images} {
    }

    void setPlaces(const Places& places);
    /// The shelf changed: a picture may be another under the same name.
    void refresh();
    /// The focused tile, null for none, and the ones beside it, at `now`.
    void follow(const Tile* focused, const std::array<const Tile*, 2>& beside,
                Clock::time_point now);
    /// Goes straight to the focused tile's art, for a still frame.
    void settle();

    /// Whether a fade runs at `now`.
    [[nodiscard]] bool moving(Clock::time_point now) const noexcept;
    /// The focused game's logo; null while it is on its way or when it has none.
    [[nodiscard]] const gpu2d::Texture* logo() const noexcept;
    /// The clear pixels round `logo()` on each side.
    [[nodiscard]] int logoMargin() const noexcept;
    /// Whether the logo is still on its way.
    [[nodiscard]] bool logoPending() const noexcept {
        return wanted_.logo.pending();
    }

    /// Draws the picture that fills the art's place; what it leaves out shows what is under it.
    void paintGround(Canvas& canvas, float alpha, Clock::time_point now) const;
    /// Draws the whole cover of a game without wide art, over the shades.
    void paintCover(Canvas& canvas, float alpha, float radius, Clock::time_point now) const;

  private:
    /// What one tile puts behind the home; none of it for a tile without pictures.
    struct Scene {
        std::string id;
        /// Its wide art, or its cover blurred, or either as `Places::blurred` has it.
        gpu2d::ImageHandle ground{};
        bool wide{false};
        gpu2d::ImageHandle cover{};
        gpu2d::ImageHandle logo{};
        /// A console's colours, which stand for the picture it has none of.
        std::optional<std::pair<Colour, Colour>> wash{};

        [[nodiscard]] bool pending() const noexcept {
            return ground.pending() || cover.pending();
        }
    };

    /// `tile`'s, its cover standing for its wide art unless `wide`.
    [[nodiscard]] Scene sceneOf(const Tile& tile, bool wide = true) const;
    [[nodiscard]] static std::string idOf(const Tile& tile);
    void show(Clock::time_point now);
    [[nodiscard]] float faded(Clock::time_point now) const noexcept;
    void paintGround(Canvas& canvas, const Scene& scene, float alpha) const;
    void paintCover(Canvas& canvas, const Scene& scene, float alpha, float radius) const;

    gpu2d::ImageLoader& images_;
    Places places_;
    /// What is focused, since when; what shows, and what it faded from.
    Scene wanted_;
    Clock::time_point wantedAt_{};
    Scene shown_;
    Scene before_;
    Clock::time_point shownAt_{};
    /// The scenes of the tiles beside the focus, so their pictures are there when it moves.
    std::array<Scene, 2> beside_;
    bool stale_{false};
};

} // namespace opensu::ui
