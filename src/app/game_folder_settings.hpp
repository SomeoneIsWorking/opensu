// game_folder_settings — the Game folders section of Settings › Library: each folder the player
// added with Remove, which asks first, Add a game folder (the controller's chooser) and Forget game
// folders. Forgetting a folder touches no file; its games' covers and hiding come back with it.
#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "preferences.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class GameFolderSettings {
  public:
    struct Hooks {
        /// The player's game folders changed: kept, and read by the catalog from now on.
        std::function<void()> changed;
        /// Tells the player something done.
        std::function<void(const std::string& text)> say;
    };

    GameFolderSettings(Preferences& preferences, gpu2d::ui::Navigator& navigator,
                       audio::SdlSoundPlayer& sounds, Hooks hooks)
        : preferences_{preferences}, navigator_{navigator}, sounds_{sounds},
          hooks_{std::move(hooks)} {
    }

    /// The row whose press opens the chooser; the controller owns that flow.
    static constexpr std::string_view addId = "games.add";

    /// The section's rows, heading first.
    [[nodiscard]] std::vector<ui::SettingsRow> rows() const;
    /// Whether row `id` is one `run` acts on.
    [[nodiscard]] static bool owns(const std::string& id);
    /// Acts on row `id`: Remove asks first, Forget game folders forgets them all.
    void run(const std::string& id, int step);
    /// Adds the picked `folder`.
    void add(const std::filesystem::path& folder);

  private:
    void ask(const std::filesystem::path& folder);

    Preferences& preferences_;
    gpu2d::ui::Navigator& navigator_;
    audio::SdlSoundPlayer& sounds_;
    Hooks hooks_;
};

} // namespace opensu::app
