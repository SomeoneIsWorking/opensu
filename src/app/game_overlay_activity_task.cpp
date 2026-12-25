#include "activity_call.hpp"
#include "game_overlay.hpp"
#include "lucent/log.h"

namespace opensu::app {
namespace {

using android::ActivityCall;

/// The shell's translucent Activity over the runner's: the runner brings the shell forward when
/// Guide, Back or its pause button is pressed, which reads here as Guide, and goes on showing
/// through it; a game that asks for a file has the shell come by itself. Hiding the menu sends the
/// game back to the front; when the game ends the shell turns opaque and comes back in front of
/// whatever Android shows next.
class ActivityTaskOverlay final : public GameOverlay {
  public:
    [[nodiscard]] bool seesGame() const override {
        return true;
    }
    void enter() override {
    }
    void show(display::OverlayMode mode) override {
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
    void touchEdge(int pixels) override {
        if (pixels == edge_) {
            return;
        }
        const ActivityCall call;
        if (!call.ready()) {
            lucent::warn("shell", "the left edge stays the Back gesture's: no Activity");
            return;
        }
        call.env()->CallVoidMethod(call.activity(), call.method("touchEdge", "(I)V"),
                                   static_cast<jint>(pixels));
        if (const std::string failure = call.takeException(); !failure.empty()) {
            lucent::warn("shell", "the left edge stays the Back gesture's: {}", failure);
            return;
        }
        edge_ = pixels;
    }
    std::vector<input::Action> gameKeys(const input::Shortcuts& /*shortcuts*/) override {
        const ActivityCall call;
        if (!call.ready()) {
            return {};
        }
        const jboolean requested =
            call.env()->CallBooleanMethod(call.activity(), call.method("takeMenuRequest", "()Z"));
        if (!call.takeException().empty() || requested != JNI_TRUE) {
            return {};
        }
        return {input::Action::Guide};
    }

  private:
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

    int edge_{0};
};

} // namespace

bool embedsGames() noexcept {
    return true;
}

std::unique_ptr<GameOverlay> openGameOverlay(ShellWindow& /*window*/, EmbedSocket& /*embed*/) {
    return std::make_unique<ActivityTaskOverlay>();
}

} // namespace opensu::app
