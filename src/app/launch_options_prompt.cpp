#include "launch_options_prompt.hpp"

#include <memory>
#include <optional>
#include <utility>

#include "library/launch_options.hpp"
#include "ui/entry_screen.hpp"
#include "ui/message_text.hpp"

namespace opensu::app {
namespace {

constexpr const char* cardId = "launch-options";
constexpr std::size_t mostLength = 1024;

} // namespace

void LaunchOptionsPrompt::ask(const library::Game& game) {
    text_ = library::launchOptionsOf(settings_.layers(), game);
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<ui::EntryScreen>(
        ui::Entry{.id = cardId,
                  .title = "Launch options",
                  .note = "Added to " + game.title +
                          "'s command when it starts. NAME=value %command% sets a variable.",
                  .label = "Options",
                  .placeholder = "None",
                  .secret = false,
                  .mostBytes = mostLength,
                  .text = [this]() -> const std::string& {
                      return text_;
                  },
                  .changed =
                      [this](std::string text) {
                          text_ = std::move(text);
                      },
                  .submitted =
                      [this, game] {
                          keep(game);
                      },
                  .cancelled =
                      [this] {
                          close();
                      }}));
    keyboard_.open();
}

void LaunchOptionsPrompt::keep(const library::Game& game) {
    std::string refusal;
    const std::optional<library::LaunchOptions> options =
        library::readLaunchOptions(text_, refusal);
    if (!options) {
        say_("These options can't be used: " + refusal + ".", true);
        return;
    }
    const settings::Layer layer{settings::Layer::Kind::Game, game.id};
    if (*options == library::LaunchOptions{}) {
        settings_.layers().clear(layer, library::launchOptionsKey);
    } else {
        settings_.layers().set(layer, library::launchOptionsKey, text_);
    }
    settings_.save();
    close();
}

void LaunchOptionsPrompt::close() {
    for (const gpu2d::ui::Screen* screen : navigator_.screens()) {
        if (screen->id() == cardId) {
            sounds_.play(audio::Effect::Close);
            navigator_.closeFrom(*screen);
            return;
        }
    }
}

} // namespace opensu::app
