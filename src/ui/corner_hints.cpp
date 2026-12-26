#include "corner_hints.hpp"

namespace opensu::ui {
namespace {

const char* acceptLabel(const HintContext& context) {
    if (context.install) {
        return "Install";
    }
    if (context.play) {
        return "Play";
    }
    return context.details ? "Details" : "Select";
}

} // namespace

std::vector<Prompt> startPrompts(const HintContext& context) {
    std::vector<Prompt> prompts;
    // iiSU mw5.h: ("B", "Back"), ("-", "Details").
    if (context.clearSearch) {
        prompts.push_back(Prompt{"B", "Clear search", gamepad::Button::B});
    } else if (context.back) {
        prompts.push_back(Prompt{"B", "Back", gamepad::Button::B});
    }
    if (context.remote) {
        return prompts;
    }
    if (context.search) {
        prompts.push_back(context.pad ? Prompt{"Y", "Search", gamepad::Button::Y}
                                      : Prompt{"SEARCH", "Search", gamepad::Button::Search});
    }
    // A keyboard shows the button's key on its cap.
    if (context.flatten) {
        prompts.push_back(Prompt{"X", context.flat ? "Folders" : "Flat", gamepad::Button::X});
    }
    if (context.layout) {
        prompts.push_back(Prompt{"-", "Layout", gamepad::Button::Select});
    }
    return prompts;
}

std::vector<Prompt> endPrompts(const HintContext& context) {
    std::vector<Prompt> prompts;
    // iiSU mw5.k: ("A", "Select"), ("+", "Menu").
    if (context.select) {
        prompts.push_back(Prompt{"A", acceptLabel(context), gamepad::Button::A});
    }
    if (context.remote) {
        if (context.menu || context.search || context.layout || context.flatten) {
            prompts.push_back(Prompt{"A", remoteRest});
        }
        return prompts;
    }
    if (context.menu) {
        prompts.push_back(Prompt{"+", "Menu", gamepad::Button::Start});
    }
    return prompts;
}

} // namespace opensu::ui
