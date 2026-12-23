// The Wi-Fi session over a fake NetworkManager: reads arrive off the loop only while something
// shows Wi-Fi, the page asks the radio to look for networks, the status line gets the signal, a
// join is followed until it connects or fails (taking back the connection made for a failed one),
// and a refusal carries its reason.
#include <chrono>
#include <cstdio>
#include <thread>

#include "host_fakes.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"
#include "wifi_session.hpp"

namespace {

using namespace opensu;
using app::WifiInterest;
using app::WifiSession;
using test::expect;
using Clock = WifiSession::Clock;

/// Polls at `at` until the read or change in flight has been taken and nothing is busy.
void settle(WifiSession& session, Clock::time_point at = Clock::now(),
            WifiInterest interest = WifiInterest::State) {
    for (int attempt = 0; attempt < 50; ++attempt) {
        static_cast<void>(session.poll(at, interest));
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    static_cast<void>(session.poll(at, interest));
    expect(session.known() && session.busyWith().empty(), "the session settled");
}

const host::WifiNetwork& named(const WifiSession& session, const std::string& ssid) {
    for (const host::WifiNetwork& network : session.state().networks) {
        if (network.ssid == ssid) {
            return network;
        }
    }
    expect(false, "the network is listed");
    return session.state().networks.front();
}

void readsOnlyWhenWanted() {
    test::FakeWifi wifi;
    wifi.state = test::onHomeWifi();
    WifiSession session{wifi};
    static_cast<void>(session.poll(Clock::now(), WifiInterest::None));
    std::this_thread::sleep_for(std::chrono::milliseconds{5});
    static_cast<void>(session.poll(Clock::now(), WifiInterest::None));
    expect(!session.known() && !session.status(), "nothing is read while nothing shows Wi-Fi");
    settle(session);
    const std::optional<device::WifiStatus> status = session.status();
    expect(status && status->connected && status->percent == 56,
           "the status line gets NetworkManager's signal");
    expect(wifi.log.empty(), "showing the state alone does not scan");

    int told = 0;
    const observe::Subscription watch =
        session.observed().subscribe([&told](const WifiSession::Reading&) {
            ++told;
        });
    session.readSoon();
    settle(session);
    expect(told == 0, "a read that finds nothing new tells nobody");
    wifi.state.unavailable = "no Wi-Fi adapter";
    session.readSoon();
    settle(session);
    expect(told == 1, "a change is told once");
    expect(!session.available() && !session.status(), "no Wi-Fi, no status");
}

void thePageLooksForNetworks() {
    test::FakeWifi wifi;
    wifi.state = test::onHomeWifi();
    WifiSession session{wifi};
    const Clock::time_point start = Clock::now();
    settle(session, start, WifiInterest::Page);
    expect(wifi.log == std::vector<std::string>{"scan"}, "the page asks for a scan");
    settle(session, start + std::chrono::seconds{3}, WifiInterest::Page);
    expect(wifi.log.size() == 1, "not at every read");
    settle(session, start + WifiSession::scanInterval + std::chrono::seconds{1},
           WifiInterest::Page);
    expect(wifi.log.size() == 2, "again after a while");
}

void aJoinIsFollowedUntilItConnects() {
    test::FakeWifi wifi;
    wifi.state = test::onHomeWifi();
    WifiSession session{wifi};
    const Clock::time_point start = Clock::now();
    settle(session, start);
    expect(session.connect(named(session, "Attic"), "hunter22").empty(), "the join starts");
    expect(!session.connect(named(session, "Cafe"), {}).empty(),
           "a second change waits for the first");
    settle(session, start);
    expect(wifi.log == std::vector<std::string>{"connect Attic with hunter22"},
           "the password goes to NetworkManager");
    expect(session.joining() == "Attic" && !session.takeNotice(), "joining, nothing told yet");
    expect(session.connect(named(session, "Cafe"), {}) == "Still connecting to Attic.",
           "one join at a time");

    wifi.state.link = host::WifiLink::Connecting;
    wifi.state.activeSsid = "Attic";
    settle(session, start + std::chrono::seconds{2});
    expect(session.joining() == "Attic", "still joining while NetworkManager works");
    wifi.state.link = host::WifiLink::Connected;
    wifi.state.signal = 40;
    settle(session, start + std::chrono::seconds{4});
    const std::optional<app::WifiNotice> notice = session.takeNotice();
    expect(notice && !notice->error && notice->text == "Connected to Attic", "the player is told");
    expect(session.joining().empty() && test::need(session.status(), "a status").percent == 40,
           "on Attic now");
}

void aFailedJoinSaysWhyAndTakesBackItsConnection() {
    test::FakeWifi wifi;
    wifi.state = test::onHomeWifi();
    WifiSession session{wifi};
    const Clock::time_point start = Clock::now();
    settle(session, start);
    expect(session.connect(named(session, "Attic"), "wrong pass").empty(), "the join starts");
    settle(session, start);
    wifi.state.link = host::WifiLink::Connecting;
    wifi.state.activeSsid = "Attic";
    settle(session, start + std::chrono::seconds{2});
    // NetworkManager gives up (the supplicant timed out) and goes back to Home.
    wifi.state.link = host::WifiLink::Connected;
    wifi.state.activeSsid = "Home";
    wifi.state.reason = 11;
    settle(session, start + std::chrono::seconds{20});
    const std::optional<app::WifiNotice> notice = session.takeNotice();
    expect(notice && notice->error &&
               notice->text == "Couldn't connect to Attic. Check the password.",
           "the failure and its likely cause are told");
    expect(wifi.log.back() == "forget /added/Attic",
           "the connection made with the wrong password is taken back");
    expect(session.joining().empty(), "the join is over");
}

void aJoinThatNeverStartsGivesUp() {
    test::FakeWifi wifi;
    wifi.state = test::onHomeWifi();
    WifiSession session{wifi};
    const Clock::time_point start = Clock::now();
    settle(session, start);
    expect(session.connect(named(session, "Cottage"), {}).empty(), "a saved network is asked for");
    settle(session, start);
    settle(session, start + std::chrono::seconds{2}, WifiInterest::None);
    expect(session.joining() == "Cottage", "a join is followed even with nothing showing Wi-Fi");
    wifi.state.reason = 53;
    settle(session, start + WifiSession::joinQuiet + std::chrono::seconds{1}, WifiInterest::None);
    const std::optional<app::WifiNotice> notice = session.takeNotice();
    expect(notice && notice->error &&
               notice->text == "Couldn't connect to Cottage. It's out of reach.",
           "a join that never shows gives up");
    expect(wifi.log.back() == "connect Cottage", "a saved network's own connection is kept");
}

void changesAndRefusals() {
    test::FakeWifi wifi;
    wifi.state = test::onHomeWifi();
    WifiSession session{wifi};
    settle(session);
    expect(session.disconnect().empty(), "leaving starts");
    settle(session);
    expect(test::need(session.takeNotice(), "a notice").text == "Disconnected from Home" &&
               session.state().link == host::WifiLink::Disconnected,
           "left Home");
    expect(session.forget(named(session, "Cafe")) == "Cafe isn't saved.",
           "only a saved network is forgotten");
    expect(session.forget(named(session, "Home")).empty(), "forgetting starts");
    settle(session);
    expect(wifi.log.back() == "forget /nm/Settings/6" &&
               test::need(session.takeNotice(), "a notice").text == "Forgot Home",
           "every saved connection of it goes");
    wifi.refusal = "Not authorized to control networking.";
    expect(session.setEnabled(false).empty(), "turning off starts");
    settle(session);
    const std::optional<app::WifiNotice> notice = session.takeNotice();
    expect(notice && notice->error && notice->text == "Not authorized to control networking.",
           "the refusal carries the reason");
    wifi.refusal.clear();
    expect(session.setEnabled(false).empty(), "turning off");
    settle(session);
    expect(!session.state().enabled &&
               test::need(session.takeNotice(), "a notice").text == "Wi-Fi is off",
           "off");
}

void troubleWords() {
    expect(app::joinTrouble(7) == "It needs the password.", "no secrets");
    expect(app::joinTrouble(9) == "Check the password.", "the supplicant refused");
    expect(app::joinTrouble(17) == "The network gave it no address.", "no DHCP lease");
    expect(app::joinTrouble(0).empty() && app::joinTrouble(39).empty(), "nothing useful");
}

} // namespace

int main() try {
    readsOnlyWhenWanted();
    thePageLooksForNetworks();
    aJoinIsFollowedUntilItConnects();
    aFailedJoinSaysWhyAndTakesBackItsConnection();
    aJoinThatNeverStartsGivesUp();
    changesAndRefusals();
    troubleWords();
    std::printf("wifi_session: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
