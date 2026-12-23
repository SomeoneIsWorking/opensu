// launch_options_prompt — asks a game's launch options over its settings page and keeps them
// (`library::launchOptionsKey`); what cannot be used is said and the card stays.
#pragma once

#include <functional>
#include <string>

#include "audio/sdl_sound_player.hpp"
#include "game_settings.hpp"
#include "gpu2d/ui/navigator.hpp"
#include "keyboard_pad.hpp"
#include "library/game.hpp"

namespace opensu::app {

class LaunchOptionsPrompt {
  public:
    /// Tells the player something; `error` marks a refusal.
    using Say = std::function<void(const std::string& text, bool error)>;

    LaunchOptionsPrompt(GameSettings& settings, gpu2d::ui::Navigator& navigator,
                        KeyboardPad& keyboard, audio::SdlSoundPlayer& sounds, Say say)
        : settings_{settings}, navigator_{navigator}, keyboard_{keyboard}, sounds_{sounds},
          say_{std::move(say)} {
    }

    void ask(const library::Game& game);

  private:
    void keep(const library::Game& game);
    void close();

    GameSettings& settings_;
    gpu2d::ui::Navigator& navigator_;
    KeyboardPad& keyboard_;
    audio::SdlSoundPlayer& sounds_;
    Say say_;
    std::string text_;
};

} // namespace opensu::app
