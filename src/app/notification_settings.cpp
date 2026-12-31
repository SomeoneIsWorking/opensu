#include "notification_settings.hpp"

#include "ui/row_widgets.hpp"

namespace opensu::app {
namespace {

using Choice = settings::MessageNoticesChoice;

constexpr const char* messagesId = "notifications.messages";

} // namespace

std::vector<ui::SettingsRow> NotificationSettings::rows() const {
    if (!offered_()) {
        return {};
    }
    const settings::Settings& values = preferences_.values();
    std::vector<ui::SettingsRow> rows{ui::makeChoice(
        messagesId, "Friends' messages",
        "A new message on Steam shows in the corner, over a game too. The Steam "
        "account stays signed in while " OPENSU_DISPLAY_NAME " runs",
        ui::optionsOf(settings::allMessageNoticesChoices, values.messageNotices, [](Choice choice) {
            return std::string{settings::label(choice)};
        }))};
    if (values.messageNotices != Choice::Off) {
        rows.push_back(ui::makeToggle(std::string{quietId}, "Do not disturb",
                                      "Nothing shows in the corner. New messages wait in the "
                                      "Guide and in Friends",
                                      values.doNotDisturb));
    }
    return rows;
}

bool NotificationSettings::owns(const std::string& id) {
    return id.starts_with("notifications.");
}

void NotificationSettings::run(const std::string& id, int step) {
    settings::Settings& values = preferences_.values();
    if (id == messagesId) {
        const std::vector<Choice> all{settings::allMessageNoticesChoices.begin(),
                                      settings::allMessageNoticesChoices.end()};
        values.messageNotices = ui::stepped(all, values.messageNotices, step);
    } else if (id == quietId) {
        values.doNotDisturb = !values.doNotDisturb;
    } else {
        return;
    }
    preferences_.save();
}

} // namespace opensu::app
