// touch_layer — on-screen controls for a touchscreen with no controller, the runner's and the ones
// over a remote game. It runs a `ControlPlan`, the layout it is wished (`console_layout`) unless
// it is given an arcade machine's panel (`arcade_layout`): each finger keeps the control it went
// down on, so several are held at once and a thumb slides within one; the buttons held reach the
// game as a pad's do, an analog stick's lean as the pad's stick, and the pause button holds Guide,
// which asks for the shell's menu as a pad's Guide does; the runner's Rotate screen button holds
// Rotate the same way. The pieces are composed into an overlay the size of the surface.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "gamepad/event.hpp"
#include "gamepad/pad_translator.hpp"
#include "touch/arcade_layout.hpp"
#include "touch/console_layout.hpp"
#include "touch/label_face.hpp"
#include "touch/touch_art.hpp"
#include "touch/touch_controls.hpp"
#include "touch/touch_surface.hpp"

namespace opensu::touch {

/// Where a control is on the target: a stick (`button` None, how far it reaches) or a button.
struct ControlPlace {
    gamepad::Button button{gamepad::Button::None};
    float x{0.0F};
    float y{0.0F};
    float radius{0.0F};
};

class TouchLayer {
  public:
    /// The art is read from `art` (assets/touch).
    explicit TouchLayer(std::filesystem::path art);

    /// Shows `panel` instead of the pad from the next `layout`.
    void setPanel(ArcadePanel panel);
    /// Goes back to the wished layout.
    void clearPanel();
    /// Shows `wish`'s layout from the next `layout`, where no panel is set.
    void setLayout(const LayoutWish& wish);
    /// Shows Rotate screen on the pad from the next `layout`, as a panel always does.
    void offerRotate();
    /// Draws the controls at `size` times their size from the next `layout`, as far as they fit.
    void setSize(float size);
    /// Places the controls on `surface`, a panel around the frame at `picture`; fingers down are
    /// let go.
    void layout(const WindowSurface& surface, const Box& picture = {});
    /// Where the controls are now.
    [[nodiscard]] std::vector<ControlPlace> places() const;
    /// How much of the target's bottom they keep from the picture.
    [[nodiscard]] float band() const {
        return plan_.band;
    }

    /// Takes a finger; reports whether the buttons held changed.
    bool finger(const Finger& finger);
    /// Lets every finger go; reports whether any button was held.
    bool releaseAll();
    /// Whether finger `id` is on a control.
    [[nodiscard]] bool onControl(std::uint64_t id) const {
        return touches_.contains(id);
    }
    /// The buttons the fingers hold now.
    [[nodiscard]] std::vector<gamepad::Button> held() const;
    /// Whether a finger holds `button`.
    [[nodiscard]] bool pressed(gamepad::Button button) const;
    /// Where the analog sticks lean, on the virtual pad's scale.
    [[nodiscard]] gamepad::Sticks sticks() const;
    /// How far fingers on the look area moved since it was last taken, in dp across and down.
    [[nodiscard]] std::pair<float, float> takeLook();

    /// The controls as an overlay the size of the surface, drawn again when what is held changed.
    [[nodiscard]] OverlayImage image();

  private:
    struct Touch {
        std::size_t control{0};
        std::vector<gamepad::Button> buttons;
        float x{0.0F};
        float y{0.0F};
    };
    /// How far each stick leans across and down, from -1 to 1: left, right.
    using Leans = std::array<std::pair<float, float>, 2>;

    /// The index of the control a finger at `x`, `y` takes.
    [[nodiscard]] std::optional<std::size_t> controlAt(float x, float y) const;
    [[nodiscard]] std::vector<gamepad::Button> buttonsAt(const Control& control, float x,
                                                         float y) const;
    /// How far a piece leaning `distance` moves on x and y for the directions held.
    [[nodiscard]] std::pair<float, float> leaning(float distance) const;
    [[nodiscard]] Leans leans() const;
    [[nodiscard]] LabelFace& labels();
    void draw();

    std::filesystem::path fontFile_;
    ArtSource art_;
    std::optional<ArcadePanel> panel_;
    LayoutWish wish_;
    /// Made at the first layout that has words.
    std::unique_ptr<LabelFace> labels_;
    ControlPlan plan_;
    float size_{1.0F};
    bool rotate_{false};
    unsigned width_{0};
    unsigned height_{0};
    std::map<std::uint64_t, Touch> touches_;
    /// Pixels per dp of the surface laid out, and the look moved since it was taken, in pixels.
    float dp_{1.0F};
    std::pair<float, float> look_{};
    std::vector<unsigned char> pixels_;
    bool dirty_{true};
};

} // namespace opensu::touch
