#include <memory>
#include <string>
#include <string_view>

#include <android/keycodes.h>

#include "activity_call.hpp"
#include "game_typing.hpp"
#include "lucent/log.h"

namespace opensu::app {
namespace {

using android::ActivityCall;

int codeOf(GameKey key) noexcept {
    switch (key) {
    case GameKey::Backspace:
        return AKEYCODE_DEL;
    case GameKey::Enter:
        return AKEYCODE_ENTER;
    case GameKey::Escape:
        return AKEYCODE_ESCAPE;
    case GameKey::Tab:
        return AKEYCODE_TAB;
    case GameKey::Left:
        return AKEYCODE_DPAD_LEFT;
    case GameKey::Right:
        return AKEYCODE_DPAD_RIGHT;
    case GameKey::Up:
        return AKEYCODE_DPAD_UP;
    case GameKey::Down:
        return AKEYCODE_DPAD_DOWN;
    }
    return AKEYCODE_UNKNOWN;
}

/// Types into the Windows game in the shell's window through the Activity, which passes its keys
/// on as it does a keyboard's.
class ActivityGameTyping final : public GameTyping {
  public:
    bool type(std::string_view text) override {
        const ActivityCall call;
        if (!call.ready()) {
            return false;
        }
        const std::string typed{text};
        call.env()->CallVoidMethod(call.activity(),
                                   call.method("typeIntoGame", "(Ljava/lang/String;)V"),
                                   call.env()->NewStringUTF(typed.c_str()));
        return told(call);
    }
    void press(GameKey key) override {
        const ActivityCall call;
        if (call.ready()) {
            call.env()->CallVoidMethod(call.activity(), call.method("pressInGame", "(I)V"),
                                       static_cast<jint>(codeOf(key)));
            static_cast<void>(told(call));
        }
    }

  private:
    static bool told(const ActivityCall& call) {
        const std::string failure = call.takeException();
        if (!failure.empty()) {
            lucent::warn("keyboard", "the game was not typed into: {}", failure);
        }
        return failure.empty();
    }
};

} // namespace

bool typesIntoGames(bool /*onGamescope*/, const EmbedSocket& /*embed*/) noexcept {
    const ActivityCall call;
    if (!call.ready()) {
        return false;
    }
    const jboolean types =
        call.env()->CallBooleanMethod(call.activity(), call.method("typesIntoGame", "()Z"));
    return call.takeException().empty() && types == JNI_TRUE;
}

std::unique_ptr<GameTyping> openGameTyping(const display::GameDisplaySource& /*stage*/,
                                           EmbedSocket& /*embed*/) {
    return std::make_unique<ActivityGameTyping>();
}

} // namespace opensu::app
