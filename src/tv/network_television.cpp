#include "network_television.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <deque>
#include <mutex>
#include <optional>
#include <pthread.h>
#include <sstream>
#include <stop_token>
#include <thread>
#include <utility>

#include <nlohmann/json.hpp>

#include "android_tv.hpp"
#include "launch/command.hpp"
#include "lucent/log.h"

namespace opensu::tv {
namespace {

using Clock = std::chrono::steady_clock;
using json = nlohmann::json;

/// How long a connection stays open after the last press.
constexpr std::chrono::seconds staysOpen{20};
/// How long it listens for the TV before looking for the next press.
constexpr std::chrono::milliseconds listens{40};
/// A TV that was asleep shows an input only once it is up.
constexpr std::chrono::seconds wakesWithin{6};
constexpr int hdmiPorts = 4;

struct Paired {
    FoundTv tv;
    Identity identity;
    std::string peer;
};

std::optional<Paired> pairedIn(const std::string& text) {
    const json kept = json::parse(text, nullptr, false);
    if (!kept.is_object()) {
        return std::nullopt;
    }
    const auto field = [&kept](const char* name) {
        const auto found = kept.find(name);
        return found != kept.end() && found->is_string() ? found->get<std::string>()
                                                         : std::string{};
    };
    Paired paired{.tv = {.name = field("name"), .address = field("address")},
                  .identity = {.key = field("key"), .certificate = field("certificate")},
                  .peer = field("tv")};
    return paired.identity.key.empty() || paired.tv.address.empty() ? std::nullopt
                                                                    : std::optional{paired};
}

std::string textOf(const Paired& paired) {
    return json{{"name", paired.tv.name},
                {"address", paired.tv.address},
                {"key", paired.identity.key},
                {"certificate", paired.identity.certificate},
                {"tv", paired.peer}}
        .dump();
}

/// Avahi's `\032` for a space, and the like.
std::string unescaped(std::string_view text) {
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        int code = 0;
        if (text[i] == '\\' && i + 3 < text.size() &&
            std::from_chars(text.data() + i + 1, text.data() + i + 4, code).ptr ==
                text.data() + i + 4) {
            out.push_back(static_cast<char>(code));
            i += 3;
        } else if (text[i] == '\\' && i + 1 < text.size()) {
            out.push_back(text[++i]);
        } else {
            out.push_back(text[i]);
        }
    }
    return out;
}

class NetworkTelevision final : public Television {
  public:
    explicit NetworkTelevision(NetworkTelevisionParts parts) : parts_{std::move(parts)} {
        worker_ = std::jthread{[this](const std::stop_token& stop) {
            run(stop);
        }};
    }

    ~NetworkTelevision() override {
        worker_.request_stop();
        woken_.notify_all();
    }

    NetworkTelevision(const NetworkTelevision&) = delete;
    NetworkTelevision& operator=(const NetworkTelevision&) = delete;
    NetworkTelevision(NetworkTelevision&&) = delete;
    NetworkTelevision& operator=(NetworkTelevision&&) = delete;

    State state() const override {
        const std::lock_guard lock{mutex_};
        return state_;
    }

    void search() override {
        {
            const std::lock_guard lock{mutex_};
            if (std::exchange(state_.searching, true)) {
                return;
            }
        }
        post([this] {
            std::vector<FoundTv> found = parts_.find();
            const std::lock_guard lock{mutex_};
            state_.found = std::move(found);
            state_.searching = false;
        });
    }

    void pair(const FoundTv& tv) override {
        setPairing(Pairing::Asking);
        post([this, tv] {
            startPairing(tv);
        });
    }

    void code(const std::string& typed) override {
        setPairing(Pairing::Trying);
        post([this, typed] {
            finishPairing(typed);
        });
    }

    void stopPairing() override {
        setPairing(Pairing::None);
        post([this] {
            pairing_.reset();
        });
    }

    void forget() override {
        post([this] {
            remote_.reset();
            paired_.reset();
            parts_.kept.write({});
            const std::lock_guard lock{mutex_};
            state_.paired.reset();
        });
    }

    void showInput(int port) override {
        post([this, port] {
            if (port < 1 || port > hdmiPorts || !reach()) {
                return;
            }
            if (!remote_->on()) {
                static_cast<void>(press(keys::wake));
                const Clock::time_point deadline = Clock::now() + wakesWithin;
                while (remote_ && !remote_->on() && Clock::now() < deadline) {
                    if (!remote_->serve(listens)) {
                        remote_.reset();
                    }
                }
            }
            if (press(keys::firstHdmi + port - 1)) {
                lucent::info("tv", "{} is asked to show HDMI {}", paired_->tv.name, port);
            }
        });
    }

    void press(VolumeKey key) override {
        post([this, key] {
            static_cast<void>(press(key == VolumeKey::Up     ? keys::volumeUp
                                    : key == VolumeKey::Down ? keys::volumeDown
                                                             : keys::mute));
        });
    }

  private:
    void post(std::function<void()> task) {
        {
            const std::lock_guard lock{mutex_};
            tasks_.push_back(std::move(task));
        }
        woken_.notify_all();
    }

    void setPairing(Pairing now) {
        const std::lock_guard lock{mutex_};
        state_.pairing = now;
    }

    void refuse(const std::string& why) {
        lucent::warn("tv", "{}", why);
        const std::lock_guard lock{mutex_};
        state_.problem = why;
        ++state_.problems;
    }

    // The worker's own, below.

    void run(const std::stop_token& stop) {
        // A TV that leaves makes a write fail and not end openSU.
        sigset_t pipe;
        sigemptyset(&pipe);
        sigaddset(&pipe, SIGPIPE);
        pthread_sigmask(SIG_BLOCK, &pipe, nullptr);
        paired_ = pairedIn(parts_.kept.read());
        if (paired_) {
            const std::lock_guard lock{mutex_};
            state_.paired = paired_->tv;
        }
        while (!stop.stop_requested()) {
            if (const std::function<void()> task = next(stop)) {
                task();
            }
            if (remote_ && (Clock::now() - used_ > staysOpen || !remote_->serve(listens))) {
                remote_.reset();
            }
        }
    }

    /// The next task; none when it is to listen to the TV instead, or to stop.
    std::function<void()> next(const std::stop_token& stop) {
        std::unique_lock lock{mutex_};
        if (!remote_) {
            woken_.wait(lock, stop, [this] {
                return !tasks_.empty();
            });
        }
        if (tasks_.empty()) {
            return {};
        }
        std::function<void()> task = std::move(tasks_.front());
        tasks_.pop_front();
        return task;
    }

    void startPairing(const FoundTv& tv) {
        std::string error;
        pairing_.reset();
        identity_ = makeIdentity();
        pairing_ = TvPairing::start(tv.address, parts_.pairingPort, identity_, error);
        pairingWith_ = tv;
        if (!pairing_) {
            refuse(tv.name + " could not be connected: " + error);
        }
        const std::lock_guard lock{mutex_};
        // The player may have gone back while it was asked.
        if (state_.pairing == Pairing::Asking) {
            state_.pairing = pairing_ ? Pairing::WaitsForCode : Pairing::None;
        }
    }

    void finishPairing(const std::string& typed) {
        std::string error = "it stopped waiting for the code";
        const bool taken = pairing_ && pairing_->finish(typed, error);
        if (taken) {
            pairing_.reset();
            paired_ = Paired{.tv = pairingWith_, .identity = identity_, .peer = {}};
            remote_ = TvRemote::connect(paired_->tv.address, parts_.remotePort, paired_->identity,
                                        paired_->peer, error);
            used_ = Clock::now();
            parts_.kept.write(textOf(*paired_));
            lucent::info("tv", "connected to {}", paired_->tv.name);
            const std::lock_guard lock{mutex_};
            state_.paired = paired_->tv;
            state_.pairing = Pairing::None;
            return;
        }
        refuse(pairingWith_.name + " could not be connected: " + error);
        const bool waits = pairing_ && pairing_->open();
        if (!waits) {
            pairing_.reset();
        }
        setPairing(waits ? Pairing::WaitsForCode : Pairing::None);
    }

    /// Has the paired TV connected, looking for its new address when it is not at the last one.
    bool reach() {
        if (remote_) {
            return true;
        }
        if (!paired_) {
            return false;
        }
        Paired& paired = *paired_;
        std::string error;
        remote_ = connectAt(paired, paired.tv.address, error);
        if (!remote_) {
            const std::vector<FoundTv> found = parts_.find();
            const auto moved = std::ranges::find(found, paired.tv.name, &FoundTv::name);
            if (moved != found.end() && moved->address != paired.tv.address) {
                remote_ = connectAt(paired, moved->address, error);
            }
        }
        if (!remote_) {
            refuse(paired.tv.name + " can't be reached: " + error);
        }
        return remote_ != nullptr;
    }

    std::unique_ptr<TvRemote> connectAt(Paired& paired, const std::string& address,
                                        std::string& error) {
        std::string peer = paired.peer;
        std::unique_ptr<TvRemote> remote =
            TvRemote::connect(address, parts_.remotePort, paired.identity, peer, error);
        if (remote && (peer != paired.peer || address != paired.tv.address)) {
            paired.peer = peer;
            paired.tv.address = address;
            parts_.kept.write(textOf(paired));
            const std::lock_guard lock{mutex_};
            state_.paired = paired.tv;
        }
        used_ = Clock::now();
        return remote;
    }

    bool press(int key) {
        // A connection the TV dropped shows only on use.
        for (int tries = 0; tries < 2; ++tries) {
            if (!reach()) {
                return false;
            }
            if (remote_->press(key)) {
                used_ = Clock::now();
                return true;
            }
            remote_.reset();
        }
        return false;
    }

    NetworkTelevisionParts parts_;
    // The worker's.
    std::optional<Paired> paired_;
    std::unique_ptr<TvRemote> remote_;
    Clock::time_point used_{};
    std::unique_ptr<TvPairing> pairing_;
    FoundTv pairingWith_;
    Identity identity_;
    // Shared, under `mutex_`.
    mutable std::mutex mutex_;
    std::condition_variable_any woken_;
    std::deque<std::function<void()>> tasks_;
    State state_;
    // Last, so it stops before what it uses goes.
    std::jthread worker_;
};

} // namespace

std::vector<FoundTv> tvsIn(const std::string& browsed) {
    // =;interface;IPv4;name;type;domain;host;address;port;txt
    constexpr std::size_t protocolField = 2;
    constexpr std::size_t nameField = 3;
    constexpr std::size_t addressField = 7;
    std::vector<FoundTv> found;
    std::istringstream lines{browsed};
    for (std::string line; std::getline(lines, line);) {
        if (!line.starts_with("=;")) {
            continue;
        }
        std::vector<std::string> fields;
        std::istringstream split{line};
        for (std::string field; fields.size() <= addressField && std::getline(split, field, ';');) {
            fields.push_back(field);
        }
        // An IPv6 answer may still name the IPv4 address.
        if (fields.size() <= addressField || fields[protocolField] != "IPv4") {
            continue;
        }
        FoundTv tv{.name = unescaped(fields[nameField]), .address = fields[addressField]};
        if (std::ranges::find(found, tv.name, &FoundTv::name) == found.end()) {
            found.push_back(std::move(tv));
        }
    }
    return found;
}

std::unique_ptr<Television> makeNetworkTelevision(NetworkTelevisionParts parts) {
    return std::make_unique<NetworkTelevision>(std::move(parts));
}

std::unique_ptr<Television> makeNetworkTelevision(Kept kept) {
    return makeNetworkTelevision(
        {.kept = std::move(kept),
         .find =
             [] {
                 const std::optional<launch::Captured> out =
                     launch::runCaptured("avahi-browse", {"-rpt", "_androidtvremote2._tcp"});
                 if (!out || out->status != 0) {
                     lucent::warn("tv", "avahi-browse found no TV: {}",
                                  out ? out->output : "it did not run");
                     return std::vector<FoundTv>{};
                 }
                 return tvsIn(out->output);
             },
         .remotePort = remotePort,
         .pairingPort = pairingPort});
}

} // namespace opensu::tv
