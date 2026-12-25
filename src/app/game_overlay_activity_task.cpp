#include <SDL3/SDL_system.h>

#include "activity_call.hpp"
#include "game_overlay.hpp"
#include "lucent/log.h"

namespace opensu::app {
namespace {

using android::ActivityCall;

/// A game in the shell's own window (`WindowsHost`, `EmbeddedRunner`) plays under the shell's
/// surface, which the Activity shows and hides, and gets the input that is not the shell's. Any
/// other is under the shell's translucent Activity: the runner brings the shell forward when
/// Guide, Back or its pause button is pressed, which reads here as Guide, and goes on showing
/// through it; a game that asks for a file has the shell come by itself. Hiding the menu sends the
/// game back to the front; when the game ends the shell turns opaque and comes back in front of
/// whatever Android shows next.
class ActivityTaskOverlay final : public GameOverlay {
  public:
    [[nodiscard]] bool seesGame() const override {
        return true;
    }
    [[nodiscard]] bool gameKeepsInput() const override {
        return inWindow_;
    }
    void enter() override {
        inWindow_ = showInWindow(display::OverlayMode::Hidden);
    }
    void show(display::OverlayMode mode) override {
        if (showInWindow(mode)) {
            return;
        }
        if (mode == display::OverlayMode::Interactive) {
            comeOver();
            return;
        }
        const ActivityCall call;
        if (!call.ready()) {
            lucent::warn("shell", "the game cannot be brought back: no Activity");
            return;
        }
        const jboolean resumed =
            call.env()->CallBooleanMethod(call.activity(), call.method("resumeGame", "()Z"));
        if (const std::string failure = call.takeException(); !failure.empty()) {
            lucent::warn("shell", "the game cannot be brought back: {}", failure);
            return;
        }
        lucent::info("shell", "game brought back to the front: {}", resumed == JNI_TRUE);
    }
    void leave() override {
        if (showInWindow(display::OverlayMode::Interactive)) {
            return;
        }
        const ActivityCall call;
        if (!call.ready()) {
            lucent::warn("shell", "the shell cannot come back to the front: no Activity");
            return;
        }
        call.env()->CallVoidMethod(call.activity(), call.method("showShell", "()V"));
        if (const std::string failure = call.takeException(); !failure.empty()) {
            lucent::warn("shell", "the shell cannot come back to the front: {}", failure);
        }
    }
    void shellTouches(const ShellTouches& touches) override {
        if (touches == touches_) {
            return;
        }
        const ActivityCall call;
        if (!call.ready()) {
            lucent::warn("shell", "touches over the game stay its own: no Activity");
            return;
        }
        call.env()->CallVoidMethod(call.activity(), call.method("shellTouches", "(IIIII)V"),
                                   static_cast<jint>(touches.edge), static_cast<jint>(touches.left),
                                   static_cast<jint>(touches.top), static_cast<jint>(touches.right),
                                   static_cast<jint>(touches.bottom));
        if (const std::string failure = call.takeException(); !failure.empty()) {
            lucent::warn("shell", "touches over the game stay its own: {}", failure);
            return;
        }
        touches_ = touches;
    }
    [[nodiscard]] std::optional<bool> textIsLow() override {
        const ActivityCall call;
        if (!call.ready()) {
            return std::nullopt;
        }
        const jint half =
            call.env()->CallIntMethod(call.activity(), call.method("textHalf", "()I"));
        if (!call.takeException().empty() || half == 0) {
            return std::nullopt;
        }
        return half > 0;
    }
    std::vector<input::Action> gameKeys(const input::Shortcuts& /*shortcuts*/) override {
        const ActivityCall call;
        if (!call.ready()) {
            return {};
        }
        std::vector<input::Action> asked;
        if (taken(call, "takeMenuRequest")) {
            asked.push_back(input::Action::Guide);
        }
        if (taken(call, "takeKeyboardRequest")) {
            asked.push_back(input::Action::Keyboard);
        }
        return asked;
    }

  private:
    static bool taken(const ActivityCall& call, const char* request) {
        const jboolean asked =
            call.env()->CallBooleanMethod(call.activity(), call.method(request, "()Z"));
        return call.takeException().empty() && asked == JNI_TRUE;
    }

    /// Whether the game is in the shell's window, where `mode` is over it now.
    static bool showInWindow(display::OverlayMode mode) {
        const ActivityCall call;
        if (!call.ready()) {
            return false;
        }
        const jboolean shown = call.env()->CallBooleanMethod(
            call.activity(), call.method("showOverGame", "(I)Z"), static_cast<jint>(mode));
        if (const std::string failure = call.takeException(); !failure.empty()) {
            lucent::warn("shell", "nothing can be shown over the game: {}", failure);
            return false;
        }
        return shown == JNI_TRUE;
    }

    /// The shell in front, where the game did not bring it: a game that asks for a file.
    static void comeOver() {
        const ActivityCall call;
        if (!call.ready()) {
            lucent::warn("shell", "the shell cannot come over the game: no Activity");
            return;
        }
        call.env()->CallVoidMethod(call.activity(), call.method("comeOverGame", "()V"));
        if (const std::string failure = call.takeException(); !failure.empty()) {
            lucent::warn("shell", "the shell cannot come over the game: {}", failure);
        }
    }

    /// The running game is in the shell's window.
    bool inWindow_{false};
    ShellTouches touches_;
};

} // namespace

bool embedsGames() noexcept {
    return true;
}

std::function<bool()> windowsGamePicture() {
    return [] {
        const ActivityCall call;
        if (!call.ready()) {
            return false;
        }
        const jboolean shows =
            call.env()->CallBooleanMethod(call.activity(), call.method("gameShows", "()Z"));
        return call.takeException().empty() && shows == JNI_TRUE;
    };
}

std::filesystem::path windowsGameLog() {
    const char* const cache = SDL_GetAndroidCachePath();
    return cache == nullptr ? std::filesystem::path{}
                            : std::filesystem::path{cache} / "windows-game.log";
}

std::unique_ptr<GameOverlay> openGameOverlay(ShellWindow& /*window*/, EmbedSocket& /*embed*/) {
    return std::make_unique<ActivityTaskOverlay>();
}

} // namespace opensu::app
