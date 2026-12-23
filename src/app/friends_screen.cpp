#include "friends_screen.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <utility>

#include "gpu2d/fingerprint.hpp"

#include "library/shelf.hpp"
#include "lucent/text.h"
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
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> FriendScreen::build(const tk::Theme& theme) {
    const Friend* who = controller_.state().find(who_);
    if (who == nullptr) {
        // No longer a friend, or the connection ended: the list says which.
        close();
        ui::PageFrame<tk::Column> frame = ui::pageFrame<tk::Column>(theme, chrome_);
        return std::move(frame.root);
    }
    if (ui::narrow(theme, chrome_)) {
        ui::PageFrame<tk::Column> frame = ui::pageFrame<tk::Column>(theme, chrome_);
        addPerson(frame.body->add<tk::Column>(), theme, *who);
        tk::Column& messages = frame.body->add<tk::Column>();
        messages.grow();
        addMessages(messages, theme, *who);
        return std::move(frame.root);
    }
    ui::PageFrame<tk::Row> frame = ui::pageFrame<tk::Row>(theme, chrome_);
    frame.body->space(theme.spacing.pad * 2.0f);
    tk::Column& person = frame.body->add<tk::Column>();
    person.grow();
    addPerson(person, theme, *who);
    tk::Column& messages = frame.body->add<tk::Column>();
    messages.grow(1.3f);
    addMessages(messages, theme, *who);
    return std::move(frame.root);
}

void FriendScreen::addPerson(tk::Column& column, const tk::Theme& theme, const Friend& who) {
    column.space(theme.spacing.pad);
    tk::Row& person = column.add<tk::Row>();
    person.align(tk::Align::Centre).space(theme.spacing.pad);
    person.add<ui::ImageView>(images_, controller_.picture(who), 1.0f)
        .standIn(ui::Icon::Person)
        .fixWidth(pictureDp);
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
        return;
    }
    muted(words, who.doing);
    const library::Game* game = controller_.gameOf(who);
    if (game != nullptr && !game->artworkWide.empty()) {
        column.add<ui::ImageView>(images_, game->artworkWide, artAspect);
    }
    const Way way = controller_.wayInto(who);
    if (way == Way::Install) {
        muted(column, "Install the game to join.");
    } else if (way == Way::NotOwned) {
        muted(column, "The game isn't in your library, so you can't join.");
    }
    if (game == nullptr) {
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
}

void FriendScreen::addMessages(tk::Column& column, const tk::Theme& theme, const Friend& who) {
    column.space(theme.spacing.pad);
    const auto& all = controller_.state().conversations;
    const auto found = all.find(who.id);
    const FriendsService::Conversation with =
        found == all.end() ? FriendsService::Conversation{} : found->second;
    tk::Row& heading = column.add<tk::Row>();
    heading.align(tk::Align::Centre).space(theme.spacing.pad);
    heading.add<tk::Label>("Messages", tk::TextRole::Heading).grow();
    if (with.loading || with.sending) {
        heading.add<tk::Label>(with.sending ? "Sending" : "Asking Steam", tk::TextRole::Caption)
            .colour(theme.colours.inkMuted);
    }
    heading.add<tk::Button>("friend/message", "Write", [this] {
        controller_.write(who_);
    });
    if (!with.error.empty()) {
        column.add<tk::Label>(with.error, tk::TextRole::Body, true).colour(theme.colours.danger);
    }
    if (with.messages.empty()) {
        if (with.answered) {
            column.add<tk::Label>("No messages lately", tk::TextRole::Body, true)
                .colour(theme.colours.inkMuted);
        }
        return;
    }
    tk::ScrollView& scroll = column.add<tk::ScrollView>("friend/messages");
    scroll.grow();
    tk::Column& content = scroll.content<tk::Column>();
    content.space(theme.spacing.gap * 2.0f);
    for (const friends::Message& message : with.messages) {
        tk::Card& card = content.add<tk::Card>();
        card.pad(tk::Insets::all(theme.spacing.pad * 0.75f)).space(theme.spacing.gap * 0.5f);
        const std::string when = ui::momentText(
            std::chrono::system_clock::time_point{std::chrono::seconds{message.time}});
        card.add<tk::Label>((message.mine ? std::string{"You"} : nameOf(who)) + between + when,
                            tk::TextRole::Caption)
            .colour(message.mine ? theme.colours.inkMuted : theme.accentInk());
        card.add<tk::Label>(message.text, tk::TextRole::Body, true);
    }
}

} // namespace opensu::app
