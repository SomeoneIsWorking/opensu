#include "control_bridge.hpp"

#include <algorithm>
#include <chrono>

#include "gamepad/direction_repeat.hpp"

namespace opensu::app {

ShellSnapshot ControlBridge::snapshot() const {
    const std::lock_guard lock{stateMutex_};
    return published_;
}

void ControlBridge::publish(ShellSnapshot snapshot) {
    const std::lock_guard lock{stateMutex_};
    published_ = std::move(snapshot);
}

void ControlBridge::wake() const {
    if (wake_) {
        wake_();
    }
}

void ControlBridge::inject(const std::vector<gamepad::Button>& buttons, input::Device device,
                           std::chrono::milliseconds hold, bool stick) {
    const auto edge = [stick](gamepad::Button button, bool pressed) {
        return gamepad::Event{.kind = gamepad::Event::Kind::Button,
                              .button = button,
                              .pressed = pressed,
                              .stick = stick && gamepad::DirectionRepeat::repeats(button)};
    };
    const Clock::time_point now = Clock::now();
    const std::lock_guard lock{inputMutex_};
    for (const gamepad::Button button : buttons) {
        edges_.push_back(Edge{now, edge(button, true), device});
    }
    for (auto button = buttons.rbegin(); button != buttons.rend(); ++button) {
        edges_.push_back(Edge{now + hold, edge(*button, false), device});
    }
    wake();
}

void ControlBridge::injectKey(input::Combo combo) {
    const std::lock_guard lock{inputMutex_};
    input_.keystrokes.emplace_back(combo);
    wake();
}

void ControlBridge::injectPointer(PointerInjection pointer) {
    const std::lock_guard lock{inputMutex_};
    input_.pointer.push_back(pointer);
    wake();
}

bool ControlBridge::capRemoteLink(std::uint64_t bitsPerSecond) {
    if (!hidden_) {
        return false;
    }
    const std::lock_guard lock{inputMutex_};
    input_.linkCap = bitsPerSecond;
    wake();
    return true;
}

void ControlBridge::endRemotePlay() {
    const std::lock_guard lock{inputMutex_};
    input_.endRemote = true;
    wake();
}

void ControlBridge::typeText(std::string text) {
    const std::lock_guard lock{inputMutex_};
    input_.keystrokes.emplace_back(std::move(text));
    wake();
}

void ControlBridge::setClipboard(std::string text) {
    const std::lock_guard lock{inputMutex_};
    input_.clipboard = std::move(text);
    wake();
}

ControlBridge::Input ControlBridge::takeInput(Clock::time_point now) {
    const std::lock_guard lock{inputMutex_};
    Input taken = std::exchange(input_, {});
    // Edges leave in the order they were queued, so none overtakes a held button's release; a
    // release waits for a frame after its press, so whatever reads the pad's state sees it down.
    std::vector<gamepad::Button> pressed;
    const auto waiting = std::ranges::find_if(edges_, [now, &pressed](const Edge& edge) {
        if (edge.due > now) {
            return true;
        }
        if (edge.event.pressed) {
            pressed.push_back(edge.event.button);
            return false;
        }
        return std::ranges::find(pressed, edge.event.button) != pressed.end();
    });
    for (auto edge = edges_.begin(); edge != waiting; ++edge) {
        taken.buttons.emplace_back(edge->event, edge->device);
    }
    edges_.erase(edges_.begin(), waiting);
    return taken;
}

void ControlBridge::requestClose() {
    closeRequested_.store(true);
    wake();
}

void ControlBridge::requestCatalogReload(std::string toast) {
    const std::lock_guard lock{reloadMutex_};
    reload_ = std::move(toast);
    wake();
}

std::optional<std::string> ControlBridge::takeReload() {
    const std::lock_guard lock{reloadMutex_};
    return std::exchange(reload_, std::nullopt);
}

bool ControlBridge::captureFrame(FrameKind kind, FramePixels& frame) {
    std::unique_lock lock{stateMutex_};
    if (framePending_) {
        // One frame request at a time: two callers racing for the context would
        // interleave, and the second would get the first's answer.
        return false;
    }
    framePending_ = kind;
    frame_ = {};
    wake();
    // The loop answers within a frame or two. The bound stops a caller hanging
    // forever if the loop has already exited.
    frameAnswered_.wait_for(lock, std::chrono::seconds{5}, [this] {
        return !framePending_;
    });
    if (framePending_) {
        // Timed out, so the request is abandoned rather than left set.
        framePending_.reset();
        return false;
    }
    frame = std::exchange(frame_, {});
    return !frame.pixels.empty();
}

std::optional<FrameKind> ControlBridge::frameWanted() const {
    const std::lock_guard lock{stateMutex_};
    return framePending_;
}

void ControlBridge::answerFrame(FramePixels frame) {
    const std::lock_guard lock{stateMutex_};
    frame_ = std::move(frame);
    framePending_.reset();
    frameAnswered_.notify_all();
}

void ControlBridge::abandonFrame() {
    const std::lock_guard lock{stateMutex_};
    framePending_.reset();
    frameAnswered_.notify_all();
    recordPending_.reset();
    recordAnswered_.notify_all();
    commandPending_.reset();
    commandAnswered_.notify_all();
}

ControlAnswer ControlBridge::run(ControlCommand command) {
    std::unique_lock lock{stateMutex_};
    if (commandPending_) {
        return {.status = 503, .body = "another probe is waiting for the shell"};
    }
    commandPending_ = std::move(command);
    commandAnswer_.reset();
    wake();
    // A launch only starts within the frame; nothing a probe does waits for a game.
    commandAnswered_.wait_for(lock, std::chrono::seconds{5}, [this] {
        return !commandPending_;
    });
    if (commandPending_ || !commandAnswer_) {
        commandPending_.reset();
        return {.status = 503, .body = "the shell did not answer"};
    }
    return *std::exchange(commandAnswer_, std::nullopt);
}

std::optional<ControlCommand> ControlBridge::commandWanted() const {
    const std::lock_guard lock{stateMutex_};
    return commandPending_;
}

void ControlBridge::answerCommand(ControlAnswer answer) {
    const std::lock_guard lock{stateMutex_};
    commandAnswer_ = std::move(answer);
    commandPending_.reset();
    commandAnswered_.notify_all();
}

bool ControlBridge::awaitRecord(std::unique_lock<std::mutex>& lock) {
    recordStarted_.reset();
    recordTotals_.reset();
    wake();
    // Ending a record waits for its writer to empty its queue into the reader.
    recordAnswered_.wait_for(lock, std::chrono::seconds{20}, [this] {
        return !recordPending_;
    });
    if (recordPending_) {
        recordPending_.reset();
        return false;
    }
    return true;
}

std::optional<RecordStarted> ControlBridge::startRecord(RecordRequest request) {
    std::unique_lock lock{stateMutex_};
    if (recordPending_) {
        return std::nullopt;
    }
    recordPending_ = RecordCall{std::move(request)};
    return awaitRecord(lock) ? std::exchange(recordStarted_, std::nullopt) : std::nullopt;
}

std::optional<RecordTotals> ControlBridge::stopRecord() {
    std::unique_lock lock{stateMutex_};
    if (recordPending_) {
        return std::nullopt;
    }
    recordPending_ = RecordCall{};
    return awaitRecord(lock) ? std::exchange(recordTotals_, std::nullopt) : std::nullopt;
}

std::optional<ControlBridge::RecordCall> ControlBridge::recordWanted() const {
    const std::lock_guard lock{stateMutex_};
    return recordPending_;
}

void ControlBridge::answerRecord(std::optional<RecordStarted> started,
                                 std::optional<RecordTotals> totals) {
    const std::lock_guard lock{stateMutex_};
    recordStarted_ = started;
    recordTotals_ = std::move(totals);
    recordPending_.reset();
    recordAnswered_.notify_all();
}

} // namespace opensu::app
