// lan_settings — the Settings screen's LAN category while LAN is on: the name this openSU
// goes by (renamed on an entry card), whether it can be found and on which port, the other openSUs
// found on the LAN with Pair, and the paired ones with Remove, which asks first, ROMs on
// <name>
// (`LanRoms`' page), and Share saves, off until the player turns it on.
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "keyboard_pad.hpp"
#include "lan_service.hpp"
#include "preferences.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class LanSettings {
  public:
    /// `holdsWifi`: Wi-Fi's scans can be held on this system (`LinkKeeper`).
    LanSettings(LanService& lan, Preferences& preferences, gpu2d::ui::Navigator& navigator,
                KeyboardPad& keyboard, audio::SdlSoundPlayer& sounds, bool holdsWifi)
        : lan_{lan}, preferences_{preferences}, navigator_{navigator}, keyboard_{keyboard},
          sounds_{sounds}, holdsWifi_{holdsWifi} {
    }

    /// The category's id, which its rows' ids start with.
    static constexpr std::string_view categoryId = "lan";

    [[nodiscard]] ui::SettingsCategory page() const;
    /// Host games for other devices (`lanShareGames`), which Settings › Network › Streaming shows.
    [[nodiscard]] ui::SettingsRow hostingRow() const;
    /// The Advanced rows under that page's others; none where the system has nothing to set.
    [[nodiscard]] std::vector<ui::SettingsRow> advancedStreamingRows() const;
    [[nodiscard]] static bool owns(const std::string& id);
    /// Acts on row `id`: the name opens its card, Pair pairs, Remove asks first, Share saves
    /// turns over.
    void run(const std::string& id, int step);

  private:
    /// Flips the control or copy switch row `id` names.
    void allow(const std::string& id);
    void askName();
    void closeName();

    LanService& lan_;
    Preferences& preferences_;
    gpu2d::ui::Navigator& navigator_;
    KeyboardPad& keyboard_;
    audio::SdlSoundPlayer& sounds_;
    bool holdsWifi_;
    /// The name as the card edits it.
    std::string draft_;
};

} // namespace opensu::app
