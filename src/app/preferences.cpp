#include "preferences.hpp"

#include <optional>
#include <string>

#include "lucent/log.h"

namespace opensu::app {

void Preferences::save() {
    adoptKeyboard();
    // The shell runs on what was chosen, written or not.
    observed_.set(values_);
    std::string error;
    if (!store_.save(values_, error)) {
        lucent::error("settings", "{}", error);
        onFailure_("cannot keep your settings: " + error);
        return;
    }
    keptKeyboard_ = values_.keyboard;
}

bool Preferences::adoptKeyboard() {
    if (values_.keyboard != keptKeyboard_) {
        return false;
    }
    const std::optional<input::KeyboardChoice> saved = settings::readKeyboardChoice(store_.file());
    if (!saved || *saved == keptKeyboard_) {
        return false;
    }
    values_.keyboard = *saved;
    keptKeyboard_ = *saved;
    observed_.set(values_);
    return true;
}

} // namespace opensu::app
