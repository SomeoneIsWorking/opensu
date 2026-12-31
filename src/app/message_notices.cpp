#include "message_notices.hpp"

#include <algorithm>
#include <utility>

namespace opensu::app {
namespace {

using Choice = settings::MessageNoticesChoice;

std::string subjectOf(const std::string& id) {
    return "message/" + id;
}

} // namespace

bool MessageNotices::on() const {
    return preferences_.values().messageNotices != Choice::Off;
}

bool MessageNotices::tellsText() const {
    return preferences_.values().messageNotices == Choice::Text && !hooks_.watched();
}

bool MessageNotices::silenced(const std::string& id) const {
    const std::vector<std::string>& all = preferences_.values().silencedFriends;
    return std::ranges::find(all, id) != all.end();
}

void MessageNotices::silence(const std::string& id, bool silenced) {
    std::vector<std::string>& all = preferences_.values().silencedFriends;
    std::erase(all, id);
    if (silenced) {
        all.push_back(id);
        std::erase_if(unread_, [&id](const Came& each) {
            return each.id == id;
        });
        hooks_.drop(subjectOf(id));
    }
    preferences_.save();
}

void MessageNotices::came(const Friend& from, const std::string& text) {
    if (!on() || silenced(from.id) || hooks_.reads(from.id)) {
        return;
    }
    std::erase_if(unread_, [&from](const Came& each) {
        return each.id == from.id;
    });
    unread_.push_back({.id = from.id,
                       .name = from.name.empty() ? "Steam friend" : from.name,
                       .avatar = from.avatar,
                       .text = text,
                       .waits = !preferences_.values().doNotDisturb && !hooks_.watched()});
}

void MessageNotices::service() {
    if (unread_.empty()) {
        return;
    }
    const auto& conversations = service_.state().get().conversations;
    std::erase_if(unread_, [this, &conversations](const Came& each) {
        const auto with = conversations.find(each.id);
        const bool read = !on() || with == conversations.end() || with->second.unread == 0;
        if (read) {
            hooks_.drop(subjectOf(each.id));
        }
        return read;
    });
    for (Came& each : unread_) {
        if (!each.waits) {
            continue;
        }
        std::filesystem::path picture =
            each.avatar.empty() ? std::filesystem::path{} : hooks_.picture(each.avatar);
        if (picture.empty() && !each.avatar.empty() && hooks_.loading(each.avatar)) {
            continue;
        }
        each.waits = false;
        hooks_.show({.heading = "New message",
                     .title = each.name,
                     .text = tellsText() ? each.text : std::string{},
                     .picture = std::move(picture),
                     .icon = ui::Icon::Person,
                     .subject = subjectOf(each.id)});
    }
}

std::optional<MessageNotices::Newest> MessageNotices::newest() const {
    if (unread_.empty()) {
        return std::nullopt;
    }
    const Came& last = unread_.back();
    return Newest{
        .friendId = last.id, .name = last.name, .text = tellsText() ? last.text : std::string{}};
}

} // namespace opensu::app
