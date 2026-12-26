// achievement_settings — Settings › Game settings › Achievements: the RetroAchievements account
// (`RetroAchievementsAccount`) with its status, signing in on two cards, the name and then the
// password or the account's web API key, and Sign out. Both show as dots and are wiped when their
// card closes.
#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "keyboard_pad.hpp"
#include "observe/observable.hpp"
#include "retroachievements_account.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class AchievementSettings {
  public:
    struct Parts {
        RetroAchievementsAccount& account;
        gpu2d::ui::Navigator& navigator;
        KeyboardPad& keyboard;
        audio::SdlSoundPlayer& sounds;
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
    };

    explicit AchievementSettings(Parts parts);
    ~AchievementSettings();
    AchievementSettings(const AchievementSettings&) = delete;
    AchievementSettings& operator=(const AchievementSettings&) = delete;
    AchievementSettings(AchievementSettings&&) = delete;
    AchievementSettings& operator=(AchievementSettings&&) = delete;

    static constexpr std::string_view categoryId = "achievements";

    [[nodiscard]] ui::SettingsCategory page() const;
    [[nodiscard]] static bool owns(const std::string& id);
    void run(const std::string& id, int step);
    /// Takes what the account did. Main loop only.
    void service();

    /// The account as the page shows it, to watch.
    [[nodiscard]] const observe::Observable<RetroAchievementsAccount::Status>&
    status() const noexcept {
        return shown_;
    }
    /// Whether a card is up.
    [[nodiscard]] bool typing() const;

  private:
    using Kind = RetroAchievementsAccount::Login::Kind;

    /// The card for the name, then the one for what `kind` signs in with.
    void askName(Kind kind);
    void askSecret(Kind kind);
    /// Closes the card that is up.
    void closeCard();
    [[nodiscard]] const gpu2d::ui::Screen* card() const;

    Parts parts_;
    std::string name_;
    /// The password or the key while its card is up.
    std::string secret_;
    observe::Observable<RetroAchievementsAccount::Status> shown_;
};

} // namespace opensu::app
