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
/// Each signs in its own way and turns into Sign out once that signed the player in, so the focus
/// stays on it.
constexpr const char* signId = "achievements.retro.sign";
constexpr const char* keyId = "achievements.retro.key";
constexpr std::string_view nameCardId = "achievements-name";
constexpr std::string_view secretCardId = "achievements-secret";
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
    secrets::wipe(secret_);
}

ui::SettingsCategory AchievementSettings::page() const {
    const RetroAchievementsAccount::Status& status = shown_.get();
    ui::SettingsCategory page{std::string{categoryId}, "Achievements", {}};
    page.rows.push_back(ui::makeRow(statusId, RowKind::Info, "RetroAchievements",
                                    "Achievements for ROMs", statusText(status)));
    if (status.state == State::Loading) {
        return page;
    }
    const auto signOut = [](const char* id, std::string text) {
        ui::SettingsRow out = ui::makeRow(id, RowKind::Action, "Sign out",
                                          "What you unlocked stays on RetroAchievements", "");
        out.confirm = std::move(text);
        return out;
    };
    if (status.kind == Kind::Token) {
        page.rows.push_back(
            signOut(signId, "Games unlock nothing on RetroAchievements until you sign in again."));
        return page;
    }
    page.rows.push_back(ui::makeRow(signId, RowKind::Action, "Sign in with password",
                                    "Shows your achievements and unlocks them as you play", ""));
    page.rows.push_back(
        status.kind == Kind::WebKey
            ? signOut(keyId, "Achievements stop being updated until you sign in again.")
            : ui::makeRow(keyId, RowKind::Action, "Sign in with web API key",
                          "Shows your achievements; unlocking them as you play needs the password",
                          ""));
    return page;
}

bool AchievementSettings::owns(const std::string& id) {
    return id.starts_with(statusId);
}

void AchievementSettings::run(const std::string& id, int step) {
    const RetroAchievementsAccount::Status& status = shown_.get();
    if (step != 0 || (id != signId && id != keyId) || status.state == State::Loading ||
        status.state == State::SigningIn) {
        return;
    }
    const Kind kind = id == keyId ? Kind::WebKey : Kind::Token;
    if (status.kind == kind) {
        parts_.account.signOut();
    } else {
        askName(kind);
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
        return (screen->id() == nameCardId || screen->id() == secretCardId) && !screen->closing();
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

void AchievementSettings::askName(Kind kind) {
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
                      [this, kind] {
                          closeCard();
                          if (!name_.empty()) {
                              askSecret(kind);
                          }
                      },
                  .cancelled =
                      [this] {
                          closeCard();
                          parts_.sounds.play(audio::Effect::Close);
                      }}));
    parts_.keyboard.open();
}

void AchievementSettings::askSecret(Kind kind) {
    const bool key = kind == Kind::WebKey;
    const std::string label = key ? "Web API key" : "Password";
    parts_.navigator.push(std::make_unique<ui::EntryScreen>(
        ui::Entry{.id = std::string{secretCardId},
                  .title = "Sign in to RetroAchievements",
                  .note = key ? "The key from Settings on retroachievements.org, under Keys."
                              : "Password for " + name_ + ". It is sent once and not kept.",
                  .label = label,
                  .placeholder = label,
                  .secret = true,
                  .mostBytes = mostBytes,
                  .text = [this]() -> const std::string& {
                      return secret_;
                  },
                  .changed =
                      [this](std::string text) {
                          secrets::wipe(secret_);
                          secret_ = std::move(text);
                      },
                  .submitted =
                      [this, key] {
                          closeCard();
                          parts_.sounds.play(audio::Effect::Close);
                          std::string given = std::exchange(secret_, std::string{});
                          if (key) {
                              parts_.account.signInWithKey(name_, std::move(given));
                          } else {
                              parts_.account.signIn(name_, std::move(given));
                          }
                      },
                  .cancelled =
                      [this] {
                          closeCard();
                          parts_.sounds.play(audio::Effect::Close);
                          secrets::wipe(secret_);
                      }}));
    parts_.keyboard.open();
}

} // namespace opensu::app
