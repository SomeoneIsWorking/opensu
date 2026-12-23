// The Bluetooth session over a fake BlueZ: reads arrive off the loop, changes run one at a time and
// leave a notice, pairing trusts and connects, a refusal carries its reason, and it scans while the
// page that wants a scan shows.
#include <chrono>
#include <cstdio>
#include <thread>

#include "bluetooth_session.hpp"
#include "host_fakes.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using test::expect;

/// Polls until the read or change in flight has been taken.
void settle(app::BluetoothSession& session,
            app::BluetoothInterest interest = app::BluetoothInterest::State) {
    for (int attempt = 0; attempt < 2000; ++attempt) {
        session.poll(app::BluetoothSession::Clock::now(), interest);
        if (session.known() && session.busyWith().empty()) {
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
    expect(false, "the session settled");
}

void readsOnlyWhenWanted() {
    test::FakeBluetooth bluetooth;
    bluetooth.state = test::pairedPadAndHeadset();
    app::BluetoothSession session{bluetooth};
    session.poll(app::BluetoothSession::Clock::now(), app::BluetoothInterest::None);
    expect(!session.known(), "nothing is read while nothing shows Bluetooth");
    settle(session);
    expect(session.state().devices.size() == 2 &&
               test::need(session.state().adapter, "an adapter").powered,
           "the state arrives");
    expect(session.batteryOf("11:22") == 80 && !session.batteryOf("33:44"), "batteries by address");
}

void pairingTrustsAndConnects() {
    test::FakeBluetooth bluetooth;
    bluetooth.state = test::pairedPadAndHeadset();
    app::BluetoothSession session{bluetooth};
    settle(session);
    const host::BluetoothDevice buds = session.state().devices[1];
    std::vector<std::string> busy;
    const observe::Subscription watching =
        session.observed().subscribe([&busy](const app::BluetoothSession::Reading& now) {
            busy.push_back(now.busyWith);
        });
    expect(session.pair(buds).empty(), "pairing starts");
    expect(busy == std::vector<std::string>{"Pairing " + buds.name},
           "who watches the session is told as it starts");
    expect(!session.pair(buds).empty(), "a second change waits for the first");
    settle(session);
    expect(bluetooth.log ==
               std::vector<std::string>{"pair /d/buds", "trust /d/buds", "connect /d/buds"},
           "pair, then trust, then connect");
    expect(busy.back().empty(), "and as it ends");
    const std::optional<app::BluetoothNotice> notice = session.takeNotice();
    expect(notice && !notice->error && notice->text.find("Buds") != std::string::npos,
           "the player is told");
    expect(!session.takeNotice(), "a notice is taken once");
}

void aRefusalCarriesItsReason() {
    test::FakeBluetooth bluetooth;
    bluetooth.state = test::pairedPadAndHeadset();
    bluetooth.refusal = "Authentication Failed";
    app::BluetoothSession session{bluetooth};
    settle(session);
    expect(session.pair(session.state().devices[1]).empty(), "it starts");
    settle(session);
    const std::optional<app::BluetoothNotice> notice = session.takeNotice();
    expect(notice && notice->error &&
               notice->text.find("Authentication Failed") != std::string::npos,
           "the reason is in the notice");
}

void scansWhileThePageShows() {
    using app::BluetoothInterest;
    test::FakeBluetooth bluetooth;
    bluetooth.state = test::pairedPadAndHeadset();
    app::BluetoothSession session{bluetooth};
    settle(session);
    expect(bluetooth.log.empty() && !session.scanning(), "showing the state alone does not scan");
    settle(session, BluetoothInterest::Scan);
    expect(bluetooth.log == std::vector<std::string>{"scan"} && session.scanning(),
           "the page starts a scan, shown as soon as it is taken");
    expect(!session.takeNotice(), "a scan tells the player nothing");
    expect(session.restartScan().empty(), "a restart starts");
    settle(session, BluetoothInterest::Scan);
    expect(bluetooth.log == std::vector<std::string>{"scan", "stop", "scan"} && session.scanning(),
           "a restart ends the scan and starts another");
    bluetooth.state.scanning = false;
    for (int attempt = 0; attempt < 2000 && session.busyWith().empty(); ++attempt) {
        session.poll(app::BluetoothSession::Clock::now() + std::chrono::seconds{5},
                     BluetoothInterest::Scan);
        std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
    settle(session, BluetoothInterest::Scan);
    expect(bluetooth.log.back() == "scan" && bluetooth.log.size() == 4 && session.scanning(),
           "a scan that timed out is started again");
    expect(session.setPowered(false).empty(), "the adapter goes off");
    settle(session, BluetoothInterest::Scan);
    expect(bluetooth.log.back() == "stop" && !session.scanning(), "and the scan ends with it");
    expect(session.setPowered(true).empty(), "and on again");
    settle(session, BluetoothInterest::Scan);
    expect(bluetooth.log.back() == "scan" && session.scanning(), "which scans again");
    settle(session, BluetoothInterest::State);
    expect(bluetooth.log.back() == "stop" && !session.scanning(), "leaving the page ends it");
}

void aScanRefusalIsKeptForItsRow() {
    using app::BluetoothInterest;
    test::FakeBluetooth bluetooth;
    bluetooth.state = test::pairedPadAndHeadset();
    bluetooth.refusal = "hidden run";
    app::BluetoothSession session{bluetooth};
    settle(session, BluetoothInterest::Scan);
    settle(session, BluetoothInterest::Scan);
    expect(bluetooth.log == std::vector<std::string>{"scan"}, "a refused scan is not asked again");
    expect(session.scanRefusal() == "hidden run" && !session.takeNotice(),
           "its reason is kept, not toasted");
    settle(session, BluetoothInterest::None);
    expect(session.scanRefusal().empty(), "and forgotten when the page leaves");
}

void forgetRemoves() {
    test::FakeBluetooth bluetooth;
    bluetooth.state = test::pairedPadAndHeadset();
    app::BluetoothSession session{bluetooth};
    settle(session);
    expect(session.forget(session.state().devices[0]).empty(), "forgetting starts");
    settle(session);
    expect(session.state().devices.size() == 1, "the device is gone");
}

} // namespace

int main() try {
    readsOnlyWhenWanted();
    pairingTrustsAndConnects();
    aRefusalCarriesItsReason();
    scansWhileThePageShows();
    aScanRefusalIsKeptForItsRow();
    forgetRemoves();
    std::printf("bluetooth_session: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
