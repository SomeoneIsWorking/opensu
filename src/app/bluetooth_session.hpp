// bluetooth_session — the Bluetooth state the shell shows and the changes it asks for, off the
// loop. BlueZ answers a read in milliseconds but a pairing takes up to half a minute, so reads and
// changes run on a worker, one at a time, and the loop takes what they found. The Devices screen
// reads this one session, and it scans while that screen's Bluetooth tab shows.
#pragma once

#include <chrono>
#include <cstdint>
#include <future>
#include <optional>
#include <string>

#include "host/bluetooth.hpp"
#include "observe/observable.hpp"

namespace opensu::app {

/// What shows Bluetooth: nothing, its state (Quick settings' switch), or the page that scans.
enum class BluetoothInterest : std::uint8_t { None, State, Scan };

/// A change that finished, for the player to be told.
struct BluetoothNotice {
    std::string text;
    bool error{false};
};

class BluetoothSession {
  public:
    using Clock = std::chrono::steady_clock;

    /// How often BlueZ is read while something shows its state, and while a scan runs.
    static constexpr std::chrono::milliseconds readInterval{2000};
    static constexpr std::chrono::milliseconds scanInterval{1000};

    /// What BlueZ said last, and what it is asked for now.
    struct Reading {
        /// Whether a read has come back yet.
        bool known{false};
        host::BluetoothState state;
        /// `BluetoothSession::busyWith` and `scanRefusal`.
        std::string busyWith;
        std::string scanRefusal;

        bool operator==(const Reading&) const = default;
    };

    /// `backend` outlives the session.
    explicit BluetoothSession(host::Bluetooth& backend) noexcept : backend_{&backend} {
    }
    ~BluetoothSession();
    BluetoothSession(const BluetoothSession&) = delete;
    BluetoothSession& operator=(const BluetoothSession&) = delete;

    /// The last read and the change under way, to watch.
    [[nodiscard]] const observe::Observable<Reading>& observed() const noexcept {
        return reading_;
    }
    /// What BlueZ held at the last read.
    [[nodiscard]] const host::BluetoothState& state() const noexcept {
        return reading_.get().state;
    }
    /// Whether a read has come back yet.
    [[nodiscard]] bool known() const noexcept {
        return reading_.get().known;
    }
    /// What the change in progress is doing ("Pairing Joy-Con (R)"), or empty when none is.
    [[nodiscard]] const std::string& busyWith() const noexcept {
        return busyWith_;
    }
    /// Whether the session's scan runs, as of the last read or change.
    [[nodiscard]] bool scanning() const noexcept {
        return state().scanning;
    }
    /// Why the scan could not start, until the page leaves or the scan is restarted.
    [[nodiscard]] const std::string& scanRefusal() const noexcept {
        return scanRefusal_;
    }

    /// Takes the finished read or change. With `interest` Scan and the adapter on, starts a scan
    /// when none runs (a held one ends after 60 s); otherwise ends the one that runs. Then starts
    /// the next read when anything shows Bluetooth and one is due.
    void poll(Clock::time_point now, BluetoothInterest interest);
    /// Reads at the next poll, whatever the interval.
    void readSoon() noexcept {
        due_ = true;
    }
    /// The finished change's outcome, once.
    [[nodiscard]] std::optional<BluetoothNotice> takeNotice();
    /// The battery BlueZ reports for the device with `address` (any case), if it does.
    [[nodiscard]] std::optional<int> batteryOf(const std::string& address) const;
    /// The device with `address` (any case) as of the last read, or null.
    [[nodiscard]] const host::BluetoothDevice* deviceOf(const std::string& address) const;

    // Changes. Each starts one on the worker; nothing starts while another is in progress, and
    // the refusal says so.
    std::string setPowered(bool powered);
    /// Ends the scan and starts another, for one that is stuck.
    std::string restartScan();
    /// Pairs with the device, trusts it and connects.
    std::string pair(const host::BluetoothDevice& device);
    std::string connect(const host::BluetoothDevice& device);
    std::string disconnect(const host::BluetoothDevice& device);
    std::string forget(const host::BluetoothDevice& device);

  private:
    struct Outcome {
        /// Empty text for nothing to tell.
        BluetoothNotice notice;
        host::BluetoothState state;
        /// A scan change's refusal, empty when it went through; kept off the toasts and shown on
        /// the scan row.
        std::optional<std::string> scanRefusal;
    };

    /// Runs `work` on the worker, one at a time. It gives the notice, or for a scan change only
    /// the refusal.
    template <class Work> std::string start(std::string busy, Work work);
    /// Starts or ends the scan as `wanted`, `restart` ending it first.
    std::string scan(bool wanted, bool restart);
    /// Puts the change under way and the scan's refusal in `reading_`.
    void tell();

    host::Bluetooth* backend_;
    observe::Observable<Reading> reading_;
    bool due_{true};
    Clock::time_point lastRead_{};
    std::string busyWith_;
    // std::async futures: each one's destructor waits for its worker.
    std::future<host::BluetoothState> asked_;
    std::future<Outcome> changing_;
    std::optional<BluetoothNotice> notice_;
    std::string scanRefusal_;
};

} // namespace opensu::app
