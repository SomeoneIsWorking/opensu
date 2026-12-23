// remote_touch — the on-screen pad over a remote game on a touchscreen, shown as the game's Touch
// controls setting says (`settings::touchWanted`) at its size: the runner's `touch::TouchLayer` on
// the shell's window. What the fingers hold comes out as a pad's
// events, so the buttons go to the host and the pause button to the Guide by the pad's own path;
// the controls are a texture the shell draws over the picture, uploaded when they change.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <SDL3/SDL_gpu.h>

#include "gamepad/event.hpp"
#include "gpu2d/texture.hpp"
#include "settings/video_settings.hpp"
#include "touch/shooter_keys.hpp"
#include "touch/touch_layer.hpp"

namespace opensu::app {

class RemoteTouch {
  public:
    /// The art is read from `art` (assets/touch).
    RemoteTouch(SDL_GPUDevice& device, std::filesystem::path art);

    /// The player's size for the controls, a percentage; laid out again when it changed.
    void sized(int percent);
    /// Shows `wish`'s layout where no panel is up; laid out again when it changed.
    void wished(const touch::LayoutWish& wish);
    /// Shows the panel `text` writes (`touch::panelText`) in place of the layout; empty text, the
    /// layout.
    void panel(const std::string& text);
    /// The frame's `fingers` on the controls laid out for `surface`, a panel around the picture at
    /// `picture`, or with `shown` false none of them, every finger let go: the pad events for what
    /// changed, in order.
    [[nodiscard]] std::vector<gamepad::Event> follow(bool shown,
                                                     const touch::WindowSurface& surface,
                                                     const touch::Box& picture,
                                                     std::span<const touch::Finger> fingers);
    /// Where the controls' analog sticks lean; at rest while they are not shown.
    [[nodiscard]] gamepad::Sticks sticks() const {
        return shown_ ? layer_.sticks() : gamepad::Sticks{};
    }
    /// What the Shooter's controls press as keys and mouse buttons; nothing for any other layout
    /// or while they are not shown.
    [[nodiscard]] touch::DeskInput desk() const;
    /// How far the Shooter's look moved since the last frame, in dp.
    [[nodiscard]] std::pair<float, float> takeLook() {
        return layer_.takeLook();
    }
    /// How much of the window's bottom the controls keep from the picture.
    [[nodiscard]] int band() const {
        return shown_ ? static_cast<int>(layer_.band()) : 0;
    }
    /// Whether the controls are up, so a finger's pointer events are theirs.
    [[nodiscard]] bool shown() const noexcept {
        return shown_;
    }
    /// The controls to draw; nothing while they are not shown. Throws gpu2d::GpuError when it
    /// cannot reach the device.
    [[nodiscard]] std::optional<gpu2d::TextureView> view();
    /// Counts the changes of what `view` gives.
    [[nodiscard]] std::uint64_t revision() const noexcept {
        return revision_;
    }

  private:
    /// The events taking the held buttons from `held_` to what the layer holds now, which for the
    /// Shooter is only the pause button's Guide: the rest go as keys and mouse (`desk`).
    void noteHeld(std::vector<gamepad::Event>& events);
    [[nodiscard]] bool shooter() const {
        return wish_.layout == settings::TouchLayout::Shooter && wish_.keyboard;
    }

    SDL_GPUDevice* device_;
    touch::TouchLayer layer_;
    touch::WindowSurface laidOut_;
    touch::Box laidAround_;
    std::string panel_;
    touch::LayoutWish wish_;
    /// The panel or the size changed since the controls were laid out.
    bool panelChanged_{false};
    int percent_{settings::touchSizeDefault};
    std::vector<gamepad::Button> held_;
    std::optional<gpu2d::Texture> texture_;
    std::uint64_t revision_{0};
    bool shown_{false};
};

} // namespace opensu::app
