// control_bridge — the hand-over between the control channel's threads and the main loop. The
// channel queues input, asks for frames and reads the published state from its threads; the loop
// takes the input, answers the frame requests and publishes the state. It owns the queues, the
// snapshot and the frame handshake, and nothing else.
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "control_channel.hpp"

namespace opensu::app {

class ControlBridge final : public ControlTarget {
  public:
    /// A key combination pressed or text typed on the keyboard.
    using Keystroke = std::variant<input::Combo, std::string>;

    /// What the channel queued since the loop last took it.
    struct Input {
        /// Presses and releases, each with the device it is from.
        std::vector<std::pair<gamepad::Event, input::Device>> buttons;
        /// In the order they were asked for.
        std::vector<Keystroke> keystrokes;
        std::vector<PointerInjection> pointer;
        /// The newest remote link cap asked for, if any.
        std::optional<std::uint64_t> linkCap;
        /// Remote play was asked to end.
        bool endRemote{false};
        /// The newest text to put on the system clipboard, if any.
        std::optional<std::string> clipboard;
    };

    /// `hidden`: this is a hidden run, which alone takes a remote link cap. `wake` ends the loop's
    /// rest when something is handed over; called on the channel's threads.
    explicit ControlBridge(bool hidden, std::function<void()> wake = {})
        : hidden_{hidden}, wake_{std::move(wake)} {
    }

    // ControlTarget. Each is callable from any thread.
    [[nodiscard]] ShellSnapshot snapshot() const override;
    void typeText(std::string text) override;
    void setClipboard(std::string text) override;
    void inject(const std::vector<gamepad::Button>& buttons, input::Device device,
                std::chrono::milliseconds hold, bool stick) override;
    void injectKey(input::Combo combo) override;
    void injectPointer(PointerInjection pointer) override;
    [[nodiscard]] bool capRemoteLink(std::uint64_t bitsPerSecond) override;
    void endRemotePlay() override;
    [[nodiscard]] bool captureFrame(FrameKind kind, FramePixels& frame) override;
    [[nodiscard]] std::optional<RecordStarted> startRecord(RecordRequest request) override;
    [[nodiscard]] std::optional<RecordTotals> stopRecord() override;
    [[nodiscard]] ControlAnswer run(ControlCommand command) override;
    void requestClose() override;
    /// Asks the loop to read the library again; `toast` is shown when it is not empty.
    void requestCatalogReload(std::string toast) override;

    // The loop's side.
    using Clock = std::chrono::steady_clock;
    /// What was queued, the button edges up to the first one not due by `now` (a held button's
    /// release, and whatever was queued after it).
    [[nodiscard]] Input takeInput(Clock::time_point now);
    [[nodiscard]] bool closeRequested() const noexcept {
        return closeRequested_.load();
    }
    /// The toast of a requested reload (empty for none), or nothing when none was requested.
    [[nodiscard]] std::optional<std::string> takeReload();
    void publish(ShellSnapshot snapshot);
    /// The kind of frame a caller waits for, or nothing.
    [[nodiscard]] std::optional<FrameKind> frameWanted() const;
    /// Hands the waiting caller its frame; empty `pixels` say it could not be drawn.
    void answerFrame(FramePixels frame);
    /// The loop ended: nobody waiting will get a frame, a record or a probe's answer.
    void abandonFrame();

    /// The probe a caller waits on, or nothing.
    [[nodiscard]] std::optional<ControlCommand> commandWanted() const;
    /// Hands the waiting caller its probe's answer.
    void answerCommand(ControlAnswer answer);

    /// A record asked for: one to begin, or the running one to end when `start` is empty.
    struct RecordCall {
        std::optional<RecordRequest> start;
    };
    /// The record call a caller waits on, or nothing.
    [[nodiscard]] std::optional<RecordCall> recordWanted() const;
    /// Answers it: what began, for a start, or what was written, for an end; nothing for refused.
    void answerRecord(std::optional<RecordStarted> started, std::optional<RecordTotals> totals);

  private:
    void wake() const;

    const bool hidden_;
    const std::function<void()> wake_;
    std::atomic<bool> closeRequested_{false};

    std::mutex reloadMutex_;
    std::optional<std::string> reload_;

    /// A button edge and when it is due.
    struct Edge {
        Clock::time_point due;
        gamepad::Event event;
        input::Device device;
    };

    std::mutex inputMutex_;
    /// The keystrokes and pointer; the buttons wait in `edges_` until due.
    Input input_;
    std::vector<Edge> edges_;

    /// The published state and the frame-request handshake.
    mutable std::mutex stateMutex_;
    ShellSnapshot published_;
    std::condition_variable frameAnswered_;
    std::optional<FrameKind> framePending_;
    FramePixels frame_;

    /// The record handshake, on `stateMutex_` beside the frame one.
    [[nodiscard]] bool awaitRecord(std::unique_lock<std::mutex>& lock);
    std::condition_variable recordAnswered_;
    std::optional<RecordCall> recordPending_;
    std::optional<RecordStarted> recordStarted_;
    std::optional<RecordTotals> recordTotals_;

    /// The probe handshake, on `stateMutex_` too.
    std::condition_variable commandAnswered_;
    std::optional<ControlCommand> commandPending_;
    std::optional<ControlAnswer> commandAnswer_;
};

} // namespace opensu::app
