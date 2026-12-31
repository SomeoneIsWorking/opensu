// notification_settings — Settings › Notifications: what a friend's new message shows, and do not
// disturb. The page is there while a store lists the player's friends.
#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "preferences.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class NotificationSettings {
  public:
    static constexpr std::string_view pageId = "notifications";
    /// Do not disturb, as Quick settings holds it.
    static constexpr std::string_view quietId = "notifications.quiet";

    /// `offered` says whether there are friends to hear from.
    NotificationSettings(Preferences& preferences, std::function<bool()> offered)
        : preferences_{preferences}, offered_{std::move(offered)} {
    }

    /// The page's rows; none while it is not there.
    [[nodiscard]] std::vector<ui::SettingsRow> rows() const;
    [[nodiscard]] static bool owns(const std::string& id);
    void run(const std::string& id, int step);

  private:
    Preferences& preferences_;
    std::function<bool()> offered_;
};

} // namespace opensu::app
