#include "friends_screen.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <utility>

#include "gpu2d/fingerprint.hpp"

#include "library/shelf.hpp"
#include "lucent/text.h"
#include "ui/chat_bubble.hpp"
#include "ui/image_view.hpp"
#include "ui/moment_text.hpp"
#include "ui/page_frame.hpp"
#include "ui/person_card.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;
namespace friends = library::fumarole::friends;
using friends::Friend;
using friends::State;
using Way = FriendsController::Way;

constexpr std::size_t columns = 3;
constexpr std::size_t narrowColumns = 1;
constexpr const char* between = "  ·  ";
constexpr float showingDp = 420.0f;
constexpr float pictureDp = 96.0f;
constexpr float slimPictureDp = 56.0f;
/// The conversation's width beside the person's column of 1.
constexpr float chatShare = 1.9f;
constexpr float bubbleGapDp = 3.0f;
/// One person's messages this close stand together, with one time under them.
constexpr std::int64_t togetherSeconds{300};
constexpr const char* messagesId = "friend/messages";
constexpr const char* writingId = "friend/writing";
constexpr const char* sendId = "friend/send";
/// Steam's limit for a message.
constexpr std::size_t messageMostBytes = 2048;
/// The game's art cut to a band, width over height, so the buttons under it stay on the page.
constexpr float artAspect = 2.4f;

ui::Presence presenceOf(const Friend& who) {
    if (who.playing) {
        return ui::Presence::Playing;
    }
    switch (who.state) {
    case State::Online:
        return ui::Presence::Online;
    case State::Busy:
    case State::Away:
        return ui::Presence::Away;
    case State::Offline:
        break;
    }
    return ui::Presence::Offline;
}

/// "Last online 3 hours ago"; "Offline" when Steam does not say.
std::string lastSeenText(std::int64_t seconds) {
    using std::chrono::system_clock;
    if (seconds == 0) {
        return "Offline";
    }
    const system_clock::time_point at{std::chrono::seconds{seconds}};
    const auto ago = std::chrono::duration_cast<std::chrono::minutes>(system_clock::now() - at);
    constexpr std::int64_t hour = 60;
    constexpr std::int64_t day = 24 * hour;
    constexpr std::int64_t month = 30 * day;
    const std::int64_t minutes = std::max<std::int64_t>(ago.count(), 1);
    if (minutes >= month) {
        return "Last online " + ui::momentText(at).substr(0, 10);
    }
    const auto counted = [](std::int64_t count, const char* unit) {
        return "Last online " + lucent::text::counted(static_cast<std::uint64_t>(count), unit) +
               " ago";
    };
    if (minutes >= day) {
        return counted(minutes / day, "day");
    }
    return minutes >= hour ? counted(minutes / hour, "hour") : counted(minutes, "minute");
}

std::string stateText(const Friend& who) {
    switch (who.state) {
    case State::Online:
        return "Online";
    case State::Busy:
        return "Busy";
    case State::Away:
        return "Away";
    case State::Offline:
        break;
    }
    return lastSeenText(who.lastSeen);
}

std::string gameText(const Friend& who) {
    return who.game.empty() ? "In a game" : who.game;
}

std::string lineOf(const Friend& who) {
    if (!who.playing) {
        return stateText(who);
    }
    return who.doing.empty() ? gameText(who) : gameText(who) + between + who.doing;
}

std::string nameOf(const Friend& who) {
    return who.name.empty() ? "Steam friend" : who.name;
}

/// "12 friends · 3 online".
std::string countText(const std::vector<Friend>& all) {
    const auto online = std::ranges::count_if(all, [](const Friend& who) {
        return who.playing || who.state != State::Offline;
    });
    return lucent::text::counted(all.size(), "friend") + between + std::to_string(online) +
           " online";
}

/// A line in the middle of `column`.
void addCentred(tk::Column& column, const std::string& text, gpu2d::Colour colour) {
    tk::Row& row = column.add<tk::Row>();
    row.add<tk::Spacer>();
    row.add<tk::Label>(text, tk::TextRole::Caption).colour(colour);
    row.add<tk::Spacer>();
}

struct Group {
    const char* id;
    const char* title;
    ui::Presence first;
    ui::Presence second;
};
constexpr std::array groups{
    Group{"friends/playing", "Playing", ui::Presence::Playing, ui::Presence::Playing},
    Group{"friends/online", "Online", ui::Presence::Online, ui::Presence::Away},
    Group{"friends/offline", "Offline", ui::Presence::Offline, ui::Presence::Offline}};

} // namespace

FriendsScreen::FriendsScreen(FriendsController& controller, const ui::Chrome& chrome,
                             ui::ScreenImages& images)
    : Screen{"friends", std::string{library::Place{library::PlaceKind::Friends}.name()}},
      controller_{controller}, chrome_{chrome}, images_{images} {
}

std::optional<std::uint64_t> FriendsScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(controller_.revision());
    chrome_.print(out);
    return out.value();
}

tk::Choice& FriendsScreen::addShowing(tk::Container& to) {
    std::vector<std::string> labels;
    std::size_t chosen = 0;
    const std::string now = controller_.showing();
    for (const friends::Showing& showing : friends::showings) {
        if (showing.key == now) {
            chosen = labels.size();
        }
        labels.emplace_back(showing.label);
    }
    return to.add<tk::Choice>("friends/showing", tk::Item::Text{"Friends see you as", {}},
                              std::move(labels), chosen, [this](std::size_t index) {
                                  controller_.showAs(std::string{friends::showings.at(index).key});
                              });
}

std::unique_ptr<tk::Widget> FriendsScreen::build(const tk::Theme& theme) {
    ui::PageFrame<tk::Column> frame = ui::pageFrame<tk::Column>(theme, chrome_);
    const FriendsService::State& state = controller_.state();
    tk::Row& heading = frame.body->add<tk::Row>();
    heading.align(tk::Align::Centre).space(theme.spacing.pad);
    heading.add<tk::Label>(title(), tk::TextRole::Title);
    heading
        .add<tk::Label>(state.asking ? std::string{"Asking Steam"}
                        : state.live ? countText(state.friends)
                                     : std::string{},
                        tk::TextRole::Caption)
        .colour(theme.colours.inkMuted)
        .grow();
    if (!state.error.empty()) {
        frame.body->add<tk::Label>(state.error, tk::TextRole::Body, true)
            .colour(theme.colours.danger);
        tk::Row& again = frame.body->add<tk::Row>();
        again.add<tk::Button>("friends/retry", "Try again", [this] {
            controller_.retry();
        });
        again.add<tk::Spacer>();
        return std::move(frame.root);
    }
    if (ui::narrow(theme, chrome_)) {
        addShowing(*frame.body);
    } else {
        addShowing(heading).fixWidth(showingDp);
        heading.add<tk::Button>("friends/notifications", "Notifications", [this] {
            controller_.openNotifications();
        });
    }
    if (state.friends.empty()) {
        if (state.live) {
            frame.body
                ->add<tk::Label>("No friends on this Steam account yet. Add them in Steam.",
                                 tk::TextRole::Body, true)
                .colour(theme.colours.inkMuted);
        }
        return std::move(frame.root);
    }
    tk::ScrollView& scroll = frame.body->add<tk::ScrollView>("friends/scroll");
    scroll.grow();
    tk::Column& content = scroll.content<tk::Column>();
    content.space(theme.spacing.pad * 0.75f);
    content.pad(tk::Insets::all(theme.shape.focusRing + theme.shape.focusGap));
    for (const Group& group : groups) {
        tk::Grid* grid = nullptr;
        for (const Friend& who : state.friends) {
            const ui::Presence presence = presenceOf(who);
            if (presence != group.first && presence != group.second) {
                continue;
            }
            if (grid == nullptr) {
                content.add<tk::SectionHeading>(group.title);
                grid = &content.add<tk::Grid>(group.id,
                                              ui::narrow(theme, chrome_) ? narrowColumns : columns);
                grid->space(theme.spacing.pad * 0.75f);
            }
            const auto with = state.conversations.find(who.id);
            const bool unread = with != state.conversations.end() && with->second.unread != 0;
            grid->add<ui::PersonCard>(
                std::string{friendCardPrefix} + who.id, images_, controller_.picture(who), presence,
                ui::PersonCardText{nameOf(who), lineOf(who), unread ? "New message" : ""},
                [this, id = who.id] {
                    controller_.openFriend(id);
                });
        }
    }
    return std::move(frame.root);
}

FriendScreen::FriendScreen(FriendsController& controller, const ui::Chrome& chrome,
                           ui::ScreenImages& images, std::string who)
    : Screen{"friend", {}}, controller_{controller}, chrome_{chrome}, images_{images},
      who_{std::move(who)} {
}

std::optional<std::uint64_t> FriendScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(controller_.revision());
    out.add(scrolledBack());
    chrome_.print(out);
    return out.value();
}

std::string FriendScreen::initialFocus() const {
    return writingId;
}

std::unique_ptr<tk::Widget> FriendScreen::build(const tk::Theme& theme) {
    const Friend* who = controller_.state().find(who_);
    if (who == nullptr) {
        // No longer a friend, or the connection ended: the list says which.
        close();
        ui::PageFrame<tk::Column> frame = ui::pageFrame<tk::Column>(theme, chrome_);
        return std::move(frame.root);
    }
    if (ui::narrow(theme, chrome_) || chrome_.height > chrome_.width) {
        ui::PageFrame<tk::Column> frame = ui::pageFrame<tk::Column>(theme, chrome_);
        addPerson(frame.body->add<tk::Column>(), theme, *who, true);
        tk::Column& chat = frame.body->add<tk::Column>();
        chat.grow();
        addChat(chat, theme, *who);
        return std::move(frame.root);
    }
    ui::PageFrame<tk::Row> frame = ui::pageFrame<tk::Row>(theme, chrome_);
    frame.body->space(theme.spacing.pad * 2.0f);
    tk::Column& person = frame.body->add<tk::Column>();
    person.grow();
    addPerson(person, theme, *who, false);
    tk::Column& chat = frame.body->add<tk::Column>();
    chat.grow(chatShare);
    addChat(chat, theme, *who);
    return std::move(frame.root);
}

void FriendScreen::addPerson(tk::Column& column, const tk::Theme& theme, const Friend& who,
                             bool slim) {
    column.space(theme.spacing.pad);
    tk::Row& person = column.add<tk::Row>();
    person.align(tk::Align::Centre).space(theme.spacing.pad);
    person.add<ui::ImageView>(images_, controller_.picture(who), 1.0f)
        .standIn(ui::Icon::Person)
        .fixWidth(slim ? slimPictureDp : pictureDp);
    tk::Column& words = person.add<tk::Column>();
    words.grow();
    words.space(theme.spacing.gap);
    words.add<tk::Label>(nameOf(who), tk::TextRole::Title, true);
    const ui::Presence presence = presenceOf(who);
    words.add<tk::Label>(who.playing ? gameText(who) : stateText(who), tk::TextRole::Body, true)
        .colour(presence == ui::Presence::Offline ? theme.colours.inkMuted
                                                  : ui::presenceColour(theme, presence));
    const auto muted = [&theme](tk::Column& to, const std::string& text) {
        if (!text.empty()) {
            to.add<tk::Label>(text, tk::TextRole::Body, true).colour(theme.colours.inkMuted);
        }
    };
    if (!who.playing) {
        addSilence(column);
        return;
    }
    muted(words, who.doing);
    const library::Game* game = controller_.gameOf(who);
    if (!slim && game != nullptr && !game->artworkWide.empty()) {
        column.add<ui::ImageView>(images_, game->artworkWide, artAspect);
    }
    const Way way = controller_.wayInto(who);
    if (way == Way::Install) {
        muted(column, "Install the game to join.");
    } else if (way == Way::NotOwned) {
        muted(column, "Joining takes the game, which is not in the library.");
    }
    if (game == nullptr) {
        addSilence(column);
        return;
    }
    tk::Row& buttons = column.add<tk::Row>();
    buttons.space(theme.spacing.gap * 2.0f);
    if (way == Way::Join) {
        buttons.add<tk::Button>(
            "friend/join", "Join",
            [this] {
                controller_.join(who_);
            },
            tk::ButtonKind::Primary);
    }
    buttons.add<tk::Button>("friend/game", "Game page", [this] {
        controller_.openGame(who_);
    });
    buttons.add<tk::Spacer>();
    addSilence(column);
}

void FriendScreen::addSilence(tk::Column& column) {
    if (!controller_.notifies()) {
        return;
    }
    const bool silenced = controller_.silenced(who_);
    column.add<tk::Toggle>("friend/notify", tk::Item::Text{"New messages in the corner", ""},
                           !silenced, [this, silenced](bool) {
                               controller_.silence(who_, !silenced);
                           });
}

bool FriendScreen::scrolledBack() const {
    const tk::ViewState::Scroll* scroll = view().findScroll(messagesId);
    return scroll != nullptr && scroll->offset.target() < scroll->limit - 1.0f;
}

void FriendScreen::toNewest() {
    tk::ViewState::Scroll& scroll = view().scroll(messagesId);
    scroll.offset.aim(scroll.limit);
}

bool FriendScreen::act(tk::Action action, tk::ActContext& /*context*/) {
    const std::string& on = view().focused;
    if ((action != tk::Action::Up && action != tk::Action::Down) ||
        (on != writingId && on != sendId)) {
        return false;
    }
    tk::ViewState::Scroll& scroll = view().scroll(messagesId);
    const float step = scroll.viewport * (action == tk::Action::Up ? -0.5f : 0.5f);
    const float to = std::clamp(scroll.offset.target() + step, 0.0f, scroll.limit);
    if (to == scroll.offset.target()) {
        // Past the oldest, Up goes on to what stands over the conversation.
        return action == tk::Action::Down;
    }
    scroll.offset.aim(to);
    return true;
}

void FriendScreen::send() {
    if (controller_.send(who_)) {
        toNewest();
    }
}

void FriendScreen::addChat(tk::Column& column, const tk::Theme& theme, const Friend& who) {
    column.space(theme.spacing.pad * 0.75f);
    const auto& all = controller_.state().conversations;
    const auto found = all.find(who.id);
    const FriendsService::Conversation none;
    const FriendsService::Conversation& with = found == all.end() ? none : found->second;
    if (with.messages.empty() && with.outgoing.empty()) {
        tk::Column& empty = column.add<tk::Column>();
        empty.grow();
        empty.add<tk::Spacer>();
        const std::string says = !with.error.empty() ? with.error
                                 : with.answered     ? "Say hello to " + nameOf(who)
                                                     : std::string{"Asking Steam for the messages"};
        addCentred(empty, says, with.error.empty() ? theme.colours.inkMuted : theme.colours.danger);
        empty.add<tk::Spacer>();
    } else {
        if (!with.error.empty()) {
            column.add<tk::Label>(with.error, tk::TextRole::Body, true)
                .colour(theme.colours.danger);
        }
        tk::ScrollView& scroll = column.add<tk::ScrollView>(std::string{messagesId});
        scroll.followEnd().grow();
        addMessages(scroll.content<tk::Column>(), theme, with);
    }
    const bool back = scrolledBack();
    if (!back && !with.messages.empty()) {
        seen_ = with.messages.front();
    }
    if (back && !with.messages.empty() && seen_ != with.messages.front()) {
        tk::Row& row = column.add<tk::Row>();
        row.add<tk::Spacer>();
        row.add<tk::Button>("friend/newest", "New messages", [this] {
            toNewest();
            view().focused = writingId;
        });
        row.add<tk::Spacer>();
    }
    addWriting(column, theme);
}

void FriendScreen::addMessages(tk::Column& content, const tk::Theme& theme,
                               const FriendsService::Conversation& with) {
    using std::chrono::system_clock;
    const tk::Insets inside =
        tk::Insets::symmetric(theme.spacing.pad * 0.9f, theme.spacing.pad * 0.6f);
    content.space(bubbleGapDp);
    // A short conversation stands at the bottom, over the writing line.
    content.add<tk::Spacer>();
    const system_clock::time_point now = system_clock::now();
    const auto under = [&](bool mine, const std::string& text) {
        tk::Row& row = content.add<tk::Row>();
        row.pad(tk::Insets::symmetric(theme.spacing.gap, 0.0f));
        if (mine) {
            row.add<tk::Spacer>();
        }
        row.add<tk::Label>(text, tk::TextRole::Caption).colour(theme.colours.inkMuted);
        if (!mine) {
            row.add<tk::Spacer>();
        }
    };
    std::string day;
    for (std::size_t i = with.messages.size(); i-- > 0;) {
        const friends::Message& message = with.messages[i];
        const system_clock::time_point at{std::chrono::seconds{message.time}};
        if (std::string on = ui::dayText(at, now); on != day) {
            content.add<tk::Spacer>(0.0f).fixHeight(theme.spacing.gap);
            addCentred(content, on, theme.colours.inkMuted);
            day = std::move(on);
        }
        ui::ChatBubble& bubble =
            content.add<ui::ChatBubble>(message.mine ? ui::ChatSide::Mine : ui::ChatSide::Theirs);
        bubble.pad(inside);
        bubble.words(theme, message.text);
        const friends::Message* next = i == 0 ? nullptr : &with.messages[i - 1];
        const bool ends =
            next == nullptr || next->mine != message.mine ||
            next->time - message.time > togetherSeconds ||
            ui::dayText(system_clock::time_point{std::chrono::seconds{next->time}}, now) != day;
        if (ends) {
            under(message.mine, ui::hourText(at));
            content.add<tk::Spacer>(0.0f).fixHeight(theme.spacing.gap);
        }
    }
    for (const FriendsService::Outgoing& each : with.outgoing) {
        ui::ChatBubble& bubble = content.add<ui::ChatBubble>(ui::ChatSide::Mine);
        bubble.waiting().pad(inside);
        bubble.words(theme, each.text);
        if (!each.failed) {
            under(true, "Sending");
            continue;
        }
        tk::Row& row = content.add<tk::Row>();
        row.align(tk::Align::Centre).space(theme.spacing.pad);
        row.add<tk::Spacer>();
        row.add<tk::Label>("Not sent", tk::TextRole::Caption).colour(theme.colours.danger);
        row.add<tk::Button>("friend/again/" + std::to_string(each.key), "Try again",
                            [this, key = each.key] {
                                controller_.resend(who_, key);
                                view().focused = writingId;
                                toNewest();
                            });
    }
}

void FriendScreen::addWriting(tk::Column& column, const tk::Theme& theme) {
    tk::Row& row = column.add<tk::Row>();
    row.align(tk::Align::Centre).space(theme.spacing.pad * 0.75f);
    row.add<tk::TextField>(std::string{writingId}, "Message", controller_.draft(who_),
                           [this](std::string text) {
                               controller_.edit(who_, std::move(text));
                           })
        .placeholder("Write a message")
        .limit(messageMostBytes)
        .onSubmit(
            [this] {
                send();
                // The next one is written straight on.
                view().editing = writingId;
                view().caret = 0;
            },
            "Send")
        .grow();
    row.add<tk::Button>(
        std::string{sendId}, "Send",
        [this] {
            send();
        },
        tk::ButtonKind::Primary);
}

} // namespace opensu::app
