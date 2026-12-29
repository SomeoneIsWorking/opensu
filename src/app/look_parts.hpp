// look_parts — the one question before a visual preset's parts download: the shader pack and the
// frame art, as far as the look needs them and they are neither here nor on their way. Asked when
// the player chooses the look, and at the launch of a game that keeps it, once: what the player
// said no to is remembered. The downloads run in `EmulatorDownloads`, whose end puts the look on
// the running game (`LayeredSettings::artChanged`). Main loop only.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "emulator_downloads.hpp"
#include "library/visual_presets.hpp"
#include "preferences.hpp"

namespace opensu::app {

class LookParts {
  public:
    using Say = std::function<void(const std::string& text, bool error)>;

    LookParts(EmulatorDownloads& downloads, Preferences& preferences,
              gpu2d::ui::Navigator& navigator, audio::SdlSoundPlayer& sounds, Say say)
        : downloads_{downloads}, preferences_{preferences}, navigator_{navigator}, sounds_{sounds},
          say_{std::move(say)} {
    }

    /// The player chose a look with these `gaps`: asks, a no given before notwithstanding.
    void chosen(const library::roms::PresetGaps& gaps);
    /// Asks before a launch with these `gaps`; `start` runs at either answer. False, with nothing
    /// asked, when there is nothing to ask for.
    [[nodiscard]] bool before(const library::roms::PresetGaps& gaps, std::function<void()> start);
    /// Puts the question up, after the screen it was asked from has closed.
    void service();
    /// The text of the question that is up; empty when none is.
    [[nodiscard]] std::string open() const;
    /// Answers the question that is up as its buttons do; false when none is.
    bool answerOpen(bool download);

  private:
    struct Question {
        library::roms::PresetGaps gaps;
        std::function<void()> start;
    };

    /// `gaps` without what is on its way or, for the shader, what an installed pack lacks.
    [[nodiscard]] library::roms::PresetGaps toFetch(library::roms::PresetGaps gaps) const;
    [[nodiscard]] std::string body(const Question& question) const;
    void answer(const Question& question, bool download);

    EmulatorDownloads& downloads_;
    Preferences& preferences_;
    gpu2d::ui::Navigator& navigator_;
    audio::SdlSoundPlayer& sounds_;
    Say say_;
    /// The question's dialog on the stack, or null.
    [[nodiscard]] const gpu2d::ui::Screen* dialog() const;

    /// The question to put up at the next `service`.
    std::optional<Question> asked_;
    /// The question put up last.
    Question shown_;
};

} // namespace opensu::app
