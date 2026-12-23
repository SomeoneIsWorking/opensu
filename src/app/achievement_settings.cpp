#include "achievement_settings.hpp"

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

#include "secrets/secret.hpp"
#include "ui/entry_screen.hpp"

namespace opensu::app {
namespace {

using ui::RowKind;
using State = RetroAchievementsAccount::State;

constexpr const char* statusId = "achievements.retro";
/// Signs in, or out: one row, which keeps the focus as that changes.
constexpr const char* signId = "achievements.retro.sign";
constexpr std::string_view nameCardId = "achievements-name";
constexpr std::string_view passwordCardId = "achievements-password";
constexpr std::size_t mostBytes = 256;

std::string statusText(const RetroAchievementsAccount::Status& status) {
    switch (status.state) {
    case State::Loading:
        return "";
    case State::SignedOut:
        return "Not signed in";
    case State::SigningIn:
        return "Signing in";
    case State::SignedIn:
        return status.user;
    }
    return "";
}

} // namespace

AchievementSettings::AchievementSettings(Parts parts)
    : parts_{std::move(parts)}, shown_{parts_.account.status()} {
}

AchievementSettings::~AchievementSettings() {
    secrets::wipe(password_);
}

ui::SettingsCategory AchievementSettings::page() const {
    const RetroAchievementsAccount::Status& status = shown_.get();
    ui::SettingsCategory page{std::string{categoryId}, "Achievements", {}};
    page.rows.push_back(ui::makeRow(statusId, RowKind::Info, "RetroAchievements",
                                    "Achievements for games on the built-in cores",
                                    statusText(status)));
    if (status.state == State::SignedIn) {
        ui::SettingsRow out = ui::makeRow(signId, RowKind::Action, "Sign out",
                                          "What you unlocked stays on RetroAchievements", "");
        out.confirm = "Games unlock nothing on RetroAchievements until you sign in again.";
        page.rows.push_back(std::move(out));
    } else if (status.state != State::Loading) {
        page.rows.push_back(ui::makeRow(signId, RowKind::Action, "Sign in",
                                        "With your account from retroachievements.org", ""));
    }
    return page;
}

bool AchievementSettings::owns(const std::string& id) {
    return id.starts_with(statusId);
}

void AchievementSettings::run(const std::string& id, int step) {
    if (step != 0 || id != signId) {
        return;
    }
    if (shown_.get().state == State::SignedOut) {
        askName();
    } else if (shown_.get().state == State::SignedIn) {
        parts_.account.signOut();
    }
}

void AchievementSettings::service() {
    for (const RetroAchievementsAccount::News& news : parts_.account.take()) {
        parts_.say(news.text, news.error);
    }
    shown_.set(parts_.account.status());
}

const gpu2d::ui::Screen* AchievementSettings::card() const {
    const std::vector<const gpu2d::ui::Screen*> open = parts_.navigator.screens();
    const auto found = std::ranges::find_if(open, [](const gpu2d::ui::Screen* screen) {
        return (screen->id() == nameCardId || screen->id() == passwordCardId) && !screen->closing();
    });
    return found == open.end() ? nullptr : *found;
}

bool AchievementSettings::typing() const {
    return card() != nullptr;
}

void AchievementSettings::closeCard() {
    if (const gpu2d::ui::Screen* open = card()) {
        parts_.navigator.closeFrom(*open);
    }
}

void AchievementSettings::askName() {
    if (typing()) {
        return;
    }
    parts_.sounds.play(audio::Effect::Open);
    parts_.navigator.push(std::make_unique<ui::EntryScreen>(
        ui::Entry{.id = std::string{nameCardId},
                  .title = "Sign in to RetroAchievements",
                  .note = "Your name on retroachievements.org.",
                  .label = "Name",
                  .placeholder = "Name",
                  .mostBytes = mostBytes,
                  .text = [this]() -> const std::string& {
                      return name_;
                  },
                  .changed =
                      [this](std::string text) {
                          name_ = std::move(text);
                      },
                  .submitted =
                      [this] {
                          closeCard();
                          if (!name_.empty()) {
                              askPassword();
                          }
                      },
                  .cancelled =
                      [this] {
                          closeCard();
                          parts_.sounds.play(audio::Effect::Close);
                      }}));
    parts_.keyboard.open();
}

void AchievementSettings::askPassword() {
    parts_.navigator.push(std::make_unique<ui::EntryScreen>(
        ui::Entry{.id = std::string{passwordCardId},
                  .title = "Sign in to RetroAchievements",
                  .note = "Password for " + name_ + ". It is sent once and not kept.",
                  .label = "Password",
                  .placeholder = "Password",
                  .secret = true,
                  .mostBytes = mostBytes,
                  .text = [this]() -> const std::string& {
                      return password_;
                  },
                  .changed =
                      [this](std::string text) {
                          secrets::wipe(password_);
                          password_ = std::move(text);
                      },
                  .submitted =
                      [this] {
                          closeCard();
                          parts_.sounds.play(audio::Effect::Close);
                          parts_.account.signIn(name_, std::exchange(password_, std::string{}));
                      },
                  .cancelled =
                      [this] {
                          closeCard();
                          parts_.sounds.play(audio::Effect::Close);
                          secrets::wipe(password_);
                      }}));
    parts_.keyboard.open();
}

} // namespace opensu::app
