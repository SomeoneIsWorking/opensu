// wifi_session — the Wi-Fi state the shell shows and the changes it asks for, off the loop, the way
// `BluetoothSession` does it for Bluetooth. NetworkManager answers in milliseconds, but a join runs
// on after it is asked for, so the session follows it at each read and says how it ended: joined,
// or why not, taking back the connection it made for a join that failed. The Devices screen's
// Wi-Fi tab and Quick settings read this one session; the tab asks for a fresh look at the networks
// while it shows.
#pragma once

#include <chrono>
#include <cstdint>
#include <future>
#include <optional>
#include <string>

#include "device/wifi.hpp"
#include "host/wifi_networks.hpp"
#include "observe/observable.hpp"

namespace opensu::app {

/// What shows Wi-Fi: nothing, its state (Quick settings), or the page listing the networks.
enum class WifiInterest : std::uint8_t { None, State, Page };

/// A change or join that finished, for the player to be told.
struct WifiNotice {
    std::string text;
    bool error{false};
};

class WifiSession {
  public:
    using Clock = std::chrono::steady_clock;

    /// How often NetworkManager is read while something shows Wi-Fi, and while a join runs.
    static constexpr std::chrono::milliseconds readInterval{2000};
    static constexpr std::chrono::milliseconds joinInterval{1000};
    /// How often the page asks the radio to look for networks.
    static constexpr std::chrono::seconds scanInterval{20};
    /// How long a join may show no sign of starting, and how long it may take in all.
    static constexpr std::chrono::seconds joinQuiet{8};
    static constexpr std::chrono::seconds joinLimit{60};

    /// What NetworkManager said last, and what it is asked for now.
    struct Reading {
        /// Whether a read has come back yet.
        bool known{false};
        host::WifiState state;
        /// `WifiSession::busyWith` and `joining`.
        std::string busyWith;
        std::string joining;

        bool operator==(const Reading&) const = default;
    };

    /// `backend` outlives the session.
    explicit WifiSession(host::WifiNetworks& backend) noexcept : backend_{&backend} {
    }
    ~WifiSession();
    WifiSession(const WifiSession&) = delete;
    WifiSession& operator=(const WifiSession&) = delete;

    /// The last read and the change under way, to watch.
    [[nodiscard]] const observe::Observable<Reading>& observed() const noexcept {
        return reading_;
    }
    /// What NetworkManager held at the last read.
    [[nodiscard]] const host::WifiState& state() const noexcept {
        return reading_.get().state;
    }
    /// Whether a read has come back yet.
    [[nodiscard]] bool known() const noexcept {
        return reading_.get().known;
    }
    /// Whether the machine has Wi-Fi NetworkManager runs, as of the last read.
    [[nodiscard]] bool available() const noexcept {
        return known() && state().unavailable.empty();
    }
    /// What the change in progress is doing ("Turning Wi-Fi off"), or empty when none is.
    [[nodiscard]] const std::string& busyWith() const noexcept {
        return busyWith_;
    }
    /// The network being joined, until the join ends; empty when none is.
    [[nodiscard]] std::string joining() const;
    /// Whether the machine is on Wi-Fi and its signal, for the status line; nothing until
    /// NetworkManager answers or where it has no Wi-Fi.
    [[nodiscard]] std::optional<device::WifiStatus> status() const;

    /// Takes the finished read or change and follows a join. Then starts the next read when
    /// anything shows Wi-Fi and one is due, with `interest` Page asking the radio to look for
    /// networks first every `scanInterval`.
    void poll(Clock::time_point now, WifiInterest interest);
    /// Reads at the next poll, whatever the interval, looking for networks when the page shows.
    void readSoon() noexcept;
    /// The finished change's outcome, once.
    [[nodiscard]] std::optional<WifiNotice> takeNotice();

    // Changes. Each starts one on the worker; nothing starts while another is in progress or a
    // join runs, and the refusal says so.
    std::string setEnabled(bool enabled);
    /// Joins `network` with `password`, empty for an open or saved one.
    std::string connect(const host::WifiNetwork& network, const std::string& password);
    std::string disconnect();
    /// Forgets every saved connection of `network`.
    std::string forget(const host::WifiNetwork& network);

  private:
    /// A join NetworkManager is working on.
    struct Join {
        std::string ssid;
        /// The connection made for it, taken back when it fails; empty for a saved network's.
        std::string added;
        Clock::time_point since;
        /// Whether a read showed the device joining it.
        bool started{false};
        /// NetworkManager's last reason for dropping it, 0 for none yet.
        unsigned reason{};
    };
    struct Outcome {
        /// Empty text for nothing to tell.
        WifiNotice notice;
        host::WifiState state;
        /// The join that was asked for, when NetworkManager took it.
        std::optional<Join> join;
    };

    /// Runs `work` on the worker, one at a time; it gives the outcome but its state.
    template <class Work> std::string start(std::string busy, Work work);
    /// How the join stands after the read that gave `state`: done, failed, or still going.
    void follow(Clock::time_point now);
    /// Puts the change and the join under way in `reading_`.
    void tell();

    host::WifiNetworks* backend_;
    observe::Observable<Reading> reading_;
    bool due_{true};
    bool scanDue_{true};
    Clock::time_point lastRead_{};
    Clock::time_point lastScan_{};
    std::string busyWith_;
    std::optional<Join> join_;
    // std::async futures: each one's destructor waits for its worker.
    std::future<host::WifiState> asked_;
    std::future<Outcome> changing_;
    std::optional<WifiNotice> notice_;
};

/// What NetworkManager's reason for dropping a join (NMDeviceStateReason) means for the player, as
/// a sentence; empty when it says nothing useful.
[[nodiscard]] std::string joinTrouble(unsigned reason);

} // namespace opensu::app
