#include "friends_controller.hpp"

#include <algorithm>
#include <memory>
#include <utility>

#include "friends_screen.hpp"
#include "ui/entry_screen.hpp"

namespace opensu::app {
namespace {

namespace friends = library::fumarole::friends;

constexpr const char* writeCardId = "friend/write";
/// Steam's limit for a message.
constexpr std::size_t messageMostBytes = 2048;

bool ours(const gpu2d::ui::Screen* screen) {
    return dynamic_cast<const FriendsScreen*>(screen) != nullptr;
}

} // namespace

FriendsController::FriendsController(Parts parts)
    : parts_{std::move(parts)},
      counted_{parts_.service.state().subscribe([this](const FriendsService::State&) {
          ++revision_;
      })} {
}

bool FriendsController::isOpen() const {
    return std::ranges::any_of(parts_.navigator.screens(), ours);
}

std::string FriendsController::openName() const {
    const auto* top = dynamic_cast<const FriendScreen*>(parts_.navigator.top());
    const Friend* who = top == nullptr ? nullptr : state().find(top->who());
    return who == nullptr ? std::string{} : who->name;
}

bool FriendsController::shows(const std::string& id) const {
    const auto* top = dynamic_cast<const FriendScreen*>(parts_.navigator.top());
    return top != nullptr && top->who() == id;
}

void FriendsController::open() {
    if (isOpen()) {
        return;
    }
    parts_.sounds.play(audio::Effect::Open);
    open_ = true;
    focusFirst_ = true;
    parts_.service.keep(showing());
    parts_.navigator.push(std::make_unique<FriendsScreen>(*this, parts_.chrome, parts_.images));
}

void FriendsController::close() {
    for (const gpu2d::ui::Screen* screen : parts_.navigator.screens()) {
        if (ours(screen)) {
            parts_.sounds.play(audio::Effect::Close);
            parts_.navigator.closeFrom(*screen);
            return;
        }
    }
}

void FriendsController::service() {
    if (!open_) {
        return;
    }
    if (!isOpen()) {
        open_ = false;
        parts_.pictures.forget();
        parts_.service.leave(FriendsService::Clock::now());
        return;
    }
    const gpu2d::ui::Screen* top = parts_.navigator.top();
    if (const auto* page = dynamic_cast<const FriendScreen*>(top)) {
        parts_.service.read(page->who());
    }
    if (focusFirst_ && state().live) {
        focusFirst_ =
            ours(top) && !state().friends.empty() &&
            !parts_.navigator.focus(std::string{friendCardPrefix} + state().friends.front().id);
    }
}

std::filesystem::path FriendsController::picture(const Friend& who) const {
    return who.avatar.empty() ? std::filesystem::path{} : parts_.pictures.want(who.avatar);
}

std::string FriendsController::showing() const {
    return std::string{friends::showingOf(parts_.showing())};
}

void FriendsController::showAs(const std::string& key) {
    if (key == showing()) {
        return;
    }
    parts_.keepShowing(key);
    parts_.service.show(key);
    ++revision_;
}

void FriendsController::retry() {
    focusFirst_ = true;
    parts_.service.drop();
    parts_.service.keep(showing());
}

void FriendsController::openFriend(const std::string& id) {
    if (state().find(id) == nullptr) {
        return;
    }
    const auto& all = state().conversations;
    if (const auto with = all.find(id); with == all.end() || !with->second.answered) {
        parts_.service.load(id);
    }
    parts_.navigator.push(std::make_unique<FriendScreen>(*this, parts_.chrome, parts_.images, id));
}

const library::Game* FriendsController::gameOf(const Friend& who) const {
    return who.app == 0 ? nullptr : parts_.game(who.app);
}

FriendsController::Way FriendsController::wayInto(const Friend& who) const {
    if (who.join.empty()) {
        return Way::None;
    }
    const library::Game* game = gameOf(who);
    if (game == nullptr) {
        return Way::NotOwned;
    }
    return game->installed && game->fromFumarole ? Way::Join : Way::Install;
}

void FriendsController::openGame(const std::string& id) {
    const Friend* who = state().find(id);
    if (who != nullptr && gameOf(*who) != nullptr) {
        parts_.openGame(who->app);
    }
}

void FriendsController::join(const std::string& id) {
    const Friend* who = state().find(id);
    if (who == nullptr || wayInto(*who) != Way::Join) {
        return;
    }
    // Copies: the start may close these screens and read the library again.
    const library::Game game = *gameOf(*who);
    const std::vector<std::string> words = who->join;
    parts_.join(game, words);
}

void FriendsController::write(const std::string& id) {
    const Friend* who = state().find(id);
    if (who == nullptr) {
        return;
    }
    typed_.clear();
    parts_.sounds.play(audio::Effect::Open);
    parts_.navigator.push(
        std::make_unique<ui::EntryScreen>(ui::Entry{.id = writeCardId,
                                                    .title = "Message to " + who->name,
                                                    .note = {},
                                                    .label = "Message",
                                                    .placeholder = "Say something",
                                                    .secret = false,
                                                    .mostBytes = messageMostBytes,
                                                    .text = [this]() -> const std::string& {
                                                        return typed_;
                                                    },
                                                    .changed =
                                                        [this](std::string text) {
                                                            typed_ = std::move(text);
                                                        },
                                                    .submitted =
                                                        [this, id] {
                                                            closeWriting();
                                                            parts_.service.send(id, typed_);
                                                        },
                                                    .cancelled =
                                                        [this] {
                                                            closeWriting();
                                                        }}));
    parts_.keyboard.open();
}

void FriendsController::closeWriting() {
    for (const gpu2d::ui::Screen* shown : parts_.navigator.screens()) {
        if (shown->id() == writeCardId) {
            parts_.sounds.play(audio::Effect::Close);
            parts_.navigator.closeFrom(*shown);
            return;
        }
    }
}

} // namespace opensu::app
