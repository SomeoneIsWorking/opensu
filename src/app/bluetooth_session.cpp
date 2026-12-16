#include "bluetooth_session.hpp"

#include <algorithm>
#include <cctype>
#include <type_traits>
#include <utility>

#include "ui/message_text.hpp"

namespace opensu::app {
namespace {

bool ready(const auto& future) {
    return future.valid() && future.wait_for(std::chrono::seconds{0}) == std::future_status::ready;
}

std::string lowered(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return text;
}

} // namespace

BluetoothSession::~BluetoothSession() = default;

bool BluetoothSession::poll(Clock::time_point now, BluetoothInterest interest) {
    bool changed = false;
    if (ready(changing_)) {
        Outcome done = changing_.get();
        if (!done.notice.text.empty()) {
            notice_ = std::move(done.notice);
        }
        if (done.scanRefusal) {
            scanRefusal_ = std::move(*done.scanRefusal);
        }
        busyWith_.clear();
        state_ = std::move(done.state);
        known_ = true;
        lastRead_ = now;
        changed = true;
    }
    if (ready(reading_)) {
        host::BluetoothState next = reading_.get();
        changed = changed || !known_ || next != state_;
        state_ = std::move(next);
        known_ = true;
    }
    if (interest != BluetoothInterest::Scan && !changing_.valid() && !scanRefusal_.empty()) {
        // Asked again when the page comes back.
        scanRefusal_.clear();
        changed = true;
    }
    const bool scanWanted = interest == BluetoothInterest::Scan && scanRefusal_.empty() &&
                            state_.adapter && state_.adapter->powered;
    if (known_ && !reading_.valid() && !changing_.valid() && scanWanted != scanning()) {
        static_cast<void>(scan(scanWanted, false));
        return true;
    }
    const auto interval = scanning() ? scanInterval : readInterval;
    if (interest != BluetoothInterest::None && !reading_.valid() && !changing_.valid() &&
        (due_ || now - lastRead_ >= interval)) {
        due_ = false;
        lastRead_ = now;
        reading_ = std::async(std::launch::async, [backend = backend_] {
            return backend->read();
        });
    }
    return changed;
}

std::optional<BluetoothNotice> BluetoothSession::takeNotice() {
    return std::exchange(notice_, std::nullopt);
}

std::optional<int> BluetoothSession::batteryOf(const std::string& address) const {
    const std::string wanted = lowered(address);
    for (const host::BluetoothDevice& device : state_.devices) {
        if (device.battery && lowered(device.address) == wanted) {
            return device.battery;
        }
    }
    return std::nullopt;
}

const host::BluetoothDevice* BluetoothSession::deviceOf(const std::string& address) const {
    const std::string wanted = lowered(address);
    const auto found = std::ranges::find_if(state_.devices, [&wanted](const auto& device) {
        return lowered(device.address) == wanted;
    });
    return found == state_.devices.end() ? nullptr : &*found;
}

template <class Work> std::string BluetoothSession::start(std::string busy, Work work) {
    if (changing_.valid()) {
        return busyWith_ + " isn't finished yet.";
    }
    if (reading_.valid()) {
        // A read in flight is about to be stale; wait for it, it takes milliseconds.
        reading_.wait();
        reading_ = {};
    }
    busyWith_ = std::move(busy);
    changing_ = std::async(std::launch::async, [backend = backend_, work = std::move(work)] {
        Outcome outcome;
        if constexpr (std::is_same_v<std::invoke_result_t<const Work&, host::Bluetooth&>,
                                     std::string>) {
            outcome.scanRefusal = work(*backend);
        } else {
            outcome.notice = work(*backend);
        }
        outcome.state = backend->read();
        return outcome;
    });
    return {};
}

std::string BluetoothSession::setPowered(bool powered) {
    return start(powered ? "Turning Bluetooth on" : "Turning Bluetooth off",
                 [powered](host::Bluetooth& backend) {
                     const std::string refused = backend.setPowered(powered);
                     return refused.empty()
                                ? BluetoothNotice{powered ? "Bluetooth is on" : "Bluetooth is off",
                                                  false}
                                : BluetoothNotice{refused, true};
                 });
}

std::string BluetoothSession::restartScan() {
    return scan(true, true);
}

std::string BluetoothSession::scan(bool wanted, bool restart) {
    const char* busy = restart  ? "Restarting the scan"
                       : wanted ? "Starting a scan"
                                : "Ending the scan";
    std::string refused = start(busy, [wanted, restart](host::Bluetooth& backend) {
        std::string why;
        if (restart || !wanted) {
            why = backend.stopDiscovery();
        }
        if (why.empty() && wanted) {
            why = backend.startDiscovery();
        }
        return why;
    });
    if (refused.empty()) {
        scanRefusal_.clear();
    }
    return refused;
}

std::string BluetoothSession::pair(const host::BluetoothDevice& device) {
    return start("Pairing " + device.name, [device = device](host::Bluetooth& backend) {
        if (const std::string refused = backend.pair(device.path); !refused.empty()) {
            return BluetoothNotice{device.name + ": " + refused, true};
        }
        // A trusted device reconnects on its own; either step failing leaves it paired.
        std::string trouble;
        if (const std::string refused = backend.setTrusted(device.path, true); !refused.empty()) {
            trouble = "It couldn't be trusted. " + ui::sentence(refused);
        }
        if (const std::string refused = backend.connect(device.path); !refused.empty()) {
            trouble += (trouble.empty() ? "" : " ") + std::string{"It couldn't connect. "} +
                       ui::sentence(refused);
        }
        return trouble.empty() ? BluetoothNotice{"Paired and connected " + device.name + ".", false}
                               : BluetoothNotice{"Paired " + device.name + ". " + trouble, true};
    });
}

std::string BluetoothSession::connect(const host::BluetoothDevice& device) {
    return start("Connecting " + device.name, [device = device](host::Bluetooth& backend) {
        const std::string refused = backend.connect(device.path);
        return refused.empty() ? BluetoothNotice{"Connected " + device.name, false}
                               : BluetoothNotice{device.name + ": " + refused, true};
    });
}

std::string BluetoothSession::disconnect(const host::BluetoothDevice& device) {
    return start("Disconnecting " + device.name, [device = device](host::Bluetooth& backend) {
        const std::string refused = backend.disconnect(device.path);
        return refused.empty() ? BluetoothNotice{"Disconnected " + device.name, false}
                               : BluetoothNotice{device.name + ": " + refused, true};
    });
}

std::string BluetoothSession::forget(const host::BluetoothDevice& device) {
    return start("Forgetting " + device.name, [device = device](host::Bluetooth& backend) {
        const std::string refused = backend.remove(device.path);
        return refused.empty() ? BluetoothNotice{"Forgot " + device.name, false}
                               : BluetoothNotice{device.name + ": " + refused, true};
    });
}

} // namespace opensu::app
