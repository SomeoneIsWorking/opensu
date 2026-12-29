#include "look_parts.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>

#include "gpu2d/ui/screen.hpp"
#include "library/shader_pack.hpp"
#include "ui/message_text.hpp"
#include "ui/size_text.hpp"

namespace opensu::app {
namespace {

using library::roms::overlayArtId;
using library::roms::PresetGaps;
using library::roms::shaderPackId;

/// The downloads that fill `gaps`, the small one first.
std::vector<std::string> downloadsFor(const PresetGaps& gaps) {
    std::vector<std::string> ids;
    if (gaps.frame) {
        ids.emplace_back(overlayArtId);
    }
    if (gaps.shader) {
        ids.emplace_back(shaderPackId);
    }
    return ids;
}

/// The question, told apart from other dialogs on the stack.
class LookDialog final : public gpu2d::ui::Dialog {
  public:
    using Dialog::Dialog;
};

} // namespace

const gpu2d::ui::Screen* LookParts::dialog() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    const auto found = std::ranges::find_if(open, [](const gpu2d::ui::Screen* screen) {
        return dynamic_cast<const LookDialog*>(screen) != nullptr;
    });
    return found == open.end() ? nullptr : *found;
}

std::string LookParts::open() const {
    return dialog() == nullptr ? std::string{} : body(shown_);
}

bool LookParts::answerOpen(bool download) {
    const gpu2d::ui::Screen* up = dialog();
    if (up == nullptr) {
        return false;
    }
    navigator_.closeFrom(*up);
    answer(Question{shown_}, download);
    return true;
}

PresetGaps LookParts::toFetch(PresetGaps gaps) const {
    const auto comes = [this](std::string_view id) {
        const std::optional<EmulatorDownloads::Progress> running = downloads_.progress();
        return (running && running->id == id) ||
               std::ranges::find(downloads_.waiting(), id) != downloads_.waiting().end();
    };
    gaps.shader = gaps.shader && !downloads_.shaderPack().installed() && !comes(shaderPackId);
    gaps.frame = gaps.frame && !comes(overlayArtId);
    return gaps;
}

void LookParts::chosen(const PresetGaps& gaps) {
    PresetGaps wanted = toFetch(gaps);
    if (!wanted.any()) {
        return;
    }
    if (asked_) {
        wanted.shader = wanted.shader || asked_->gaps.shader;
        wanted.frame = wanted.frame || asked_->gaps.frame;
        asked_->gaps = wanted;
        return;
    }
    asked_ = Question{.gaps = wanted, .start = {}};
}

bool LookParts::before(const PresetGaps& gaps, std::function<void()> start) {
    PresetGaps wanted = toFetch(gaps);
    const auto declined = [this](std::string_view id) {
        const std::vector<std::string>& kept = preferences_.values().declinedLookParts;
        return std::ranges::find(kept, id) != kept.end();
    };
    wanted.shader = wanted.shader && !declined(shaderPackId);
    wanted.frame = wanted.frame && !declined(overlayArtId);
    if (!wanted.any()) {
        return false;
    }
    asked_ = Question{.gaps = wanted, .start = std::move(start)};
    return true;
}

std::string LookParts::body(const Question& question) const {
    std::uint64_t art = 0;
    for (const library::roms::PresetArt& image : downloads_.presets().missing()) {
        art += image.size;
    }
    const std::string shader =
        "the shader pack (about " + ui::sizeText(library::roms::shaderPackBytes) + ")";
    const std::string frame = "the frame art (" + ui::sizeText(art) + ")";
    const PresetGaps& gaps = question.gaps;
    const bool both = gaps.shader && gaps.frame;
    std::string text = "The visual preset needs " +
                       (both          ? shader + " and " + frame
                        : gaps.shader ? shader
                                      : frame) +
                       (both ? ", which aren't downloaded. Without them"
                             : ", which isn't downloaded. Without it") +
                       " the game shows " +
                       (both          ? "with a simpler filter and no frame."
                        : gaps.shader ? "with a simpler filter."
                                      : "no frame.");
    if (question.start) {
        text += " The game starts either way.";
    }
    return text;
}

void LookParts::answer(const Question& question, bool download) {
    std::vector<std::string>& declined = preferences_.values().declinedLookParts;
    const std::vector<std::string> before = declined;
    bool coming = false;
    for (const std::string& id : downloadsFor(question.gaps)) {
        std::erase(declined, id);
        if (!download) {
            declined.push_back(id);
        } else if (const std::string refused = downloads_.start(id); !refused.empty()) {
            say_("Couldn't download " + downloads_.nameOf(id) + ". " + ui::sentence(refused), true);
        } else {
            coming = true;
        }
    }
    if (declined != before) {
        preferences_.save();
    }
    if (coming) {
        say_("Downloading. The look changes by itself once it's here.", false);
    }
    if (question.start) {
        question.start();
    }
}

void LookParts::service() {
    if (!asked_) {
        return;
    }
    shown_ = std::move(*asked_);
    asked_.reset();
    if (const gpu2d::ui::Screen* up = dialog()) {
        navigator_.closeFrom(*up);
    }
    std::vector<gpu2d::ui::Dialog::Choice> choices{
        gpu2d::ui::Dialog::Choice{"Download",
                                  [this] {
                                      answer(Question{shown_}, true);
                                  },
                                  gpu2d::ui::ButtonKind::Primary},
        gpu2d::ui::Dialog::Choice{"Not now",
                                  [this] {
                                      answer(Question{shown_}, false);
                                  },
                                  gpu2d::ui::ButtonKind::Normal, true}};
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<LookDialog>("Download the rest of this look?", body(shown_),
                                                 std::move(choices)));
}

} // namespace opensu::app
