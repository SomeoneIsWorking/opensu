#include "message_notices_choice.hpp"

#include <algorithm>

namespace opensu::settings {

std::string_view key(MessageNoticesChoice choice) noexcept {
    switch (choice) {
    case MessageNoticesChoice::Off:
        return "off";
    case MessageNoticesChoice::Name:
        return "name";
    case MessageNoticesChoice::Text:
        return "text";
    }
    return {};
}

std::optional<MessageNoticesChoice> messageNoticesChoiceOf(std::string_view spelling) noexcept {
    const auto found =
        std::ranges::find_if(allMessageNoticesChoices, [spelling](MessageNoticesChoice choice) {
            return key(choice) == spelling;
        });
    return found == allMessageNoticesChoices.end() ? std::nullopt : std::optional{*found};
}

std::string_view label(MessageNoticesChoice choice) noexcept {
    switch (choice) {
    case MessageNoticesChoice::Off:
        return "Off";
    case MessageNoticesChoice::Name:
        return "Name only";
    case MessageNoticesChoice::Text:
        return "Name and message";
    }
    return {};
}

} // namespace opensu::settings
