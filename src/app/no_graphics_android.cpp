#include "no_graphics.hpp"

#include "activity_call.hpp"
#include "lucent/log.h"

namespace opensu::app {

void sayNoGraphics(const std::string& reason) {
    const android::ActivityCall call;
    const jmethodID say =
        call.ready() ? call.method("cannotDraw", "(Ljava/lang/String;)V") : nullptr;
    const jstring words = say != nullptr ? call.env()->NewStringUTF(reason.c_str()) : nullptr;
    if (words != nullptr) {
        call.env()->CallVoidMethod(call.activity(), say, words);
    }
    if (const std::string failure = call.takeException(); words == nullptr || !failure.empty()) {
        lucent::warn("shell", "the player is not told: {}", failure);
    }
}

} // namespace opensu::app
