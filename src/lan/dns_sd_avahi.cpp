#include "dns_sd.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <future>
#include <map>
#include <mutex>
#include <optional>
#include <stop_token>
#include <thread>
#include <utility>

#include <poll.h>
#include <sys/eventfd.h>
#include <systemd/sd-bus.h>
#include <unistd.h>

#include "host/sd_bus.hpp"
#include "lucent/log.h"
#include "peer_book.hpp"

namespace opensu::lan {
namespace {

using host::sdbus::Bus;
using host::sdbus::BusError;
using host::sdbus::Message;
using host::sdbus::Slot;

constexpr const char* avahiName = "org.freedesktop.Avahi";
constexpr const char* serverPath = "/";
constexpr const char* serverInterface = "org.freedesktop.Avahi.Server";
constexpr const char* groupInterface = "org.freedesktop.Avahi.EntryGroup";
constexpr const char* browserInterface = "org.freedesktop.Avahi.ServiceBrowser";
constexpr const char* collisionError = "org.freedesktop.Avahi.CollisionError";
// avahi-common/address.h and defs.h.
constexpr std::int32_t anyInterface = -1;
constexpr std::int32_t ipv4 = 0;
constexpr std::int32_t groupCollision = 3;
constexpr std::int32_t groupFailure = 4;
constexpr std::size_t hostNameBytes = 256;
// Avahi gives up on a service whose answer was lost, so it is asked again, ever more rarely while
// nothing answers.
constexpr auto firstRetry = std::chrono::seconds{5};
constexpr auto longestRetry = std::chrono::minutes{5};

/// The TXT entries a service carries.
std::map<std::string, std::string, std::less<>> readTxt(sd_bus_message* message) {
    std::map<std::string, std::string, std::less<>> entries;
    if (sd_bus_message_enter_container(message, SD_BUS_TYPE_ARRAY, "ay") <= 0) {
        return entries;
    }
    while (sd_bus_message_at_end(message, 0) == 0) {
        const void* data = nullptr;
        std::size_t size = 0;
        if (sd_bus_message_read_array(message, 'y', &data, &size) < 0) {
            break;
        }
        const std::string_view entry{static_cast<const char*>(data), size};
        const std::size_t equals = entry.find('=');
        if (equals != std::string_view::npos) {
            entries.emplace(std::string{entry.substr(0, equals)},
                            std::string{entry.substr(equals + 1)});
        }
    }
    sd_bus_message_exit_container(message);
    return entries;
}

int browseSignal(sd_bus_message* message, void* discovery, sd_bus_error* error);
int groupSignal(sd_bus_message* message, void* discovery, sd_bus_error* error);
int resolved(sd_bus_message* message, void* discovery, sd_bus_error* error);

class AvahiDiscovery final : public ServiceDiscovery {
  public:
    explicit AvahiDiscovery(Announcement self)
        : self_{std::move(self)}, wake_{eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK)}, name_{self_.name} {
    }

    ~AvahiDiscovery() override {
        worker_.request_stop();
        wakeUp();
        if (worker_.joinable()) {
            worker_.join();
        }
        if (wake_ >= 0) {
            ::close(wake_);
        }
    }

    AvahiDiscovery(const AvahiDiscovery&) = delete;
    AvahiDiscovery& operator=(const AvahiDiscovery&) = delete;
    AvahiDiscovery(AvahiDiscovery&&) = delete;
    AvahiDiscovery& operator=(AvahiDiscovery&&) = delete;

    /// Announces and browses on the worker; false with `error` when it could not.
    bool start(std::string& error) {
        if (wake_ < 0) {
            error = std::string{"eventfd failed: "} + std::strerror(errno);
            return false;
        }
        std::promise<std::string> started;
        std::future<std::string> answer = started.get_future();
        worker_ = std::jthread{[this, &started](const std::stop_token& stop) {
            run(stop, started);
        }};
        error = answer.get();
        return error.empty();
    }

    std::vector<Sighting> sightings() const override {
        const std::lock_guard lock{mutex_};
        std::vector<Sighting> out;
        for (const auto& [key, sighting] : seen_) {
            if (std::ranges::find(out, sighting.id, &Sighting::id) == out.end()) {
                out.push_back(sighting);
            }
        }
        return out;
    }

    std::string announcedName() const override {
        const std::lock_guard lock{mutex_};
        return name_;
    }

    int browsed(sd_bus_message* message) {
        if (!fromAvahi(message)) {
            return 0;
        }
        const std::string_view member = sd_bus_message_get_member(message);
        if (member == "Failure") {
            const char* why = nullptr;
            static_cast<void>(sd_bus_message_read(message, "s", &why));
            lucent::warn("lan",
                         "Avahi stopped looking for " OPENSU_DISPLAY_NAME "s"
                         ": {}",
                         why != nullptr ? why : "");
            return 0;
        }
        if (member != "ItemNew" && member != "ItemRemove") {
            return 0;
        }
        std::int32_t interface = 0;
        std::int32_t protocol = 0;
        const char* name = nullptr;
        const char* type = nullptr;
        const char* domain = nullptr;
        std::uint32_t flags = 0;
        if (sd_bus_message_read(message, "iisssu", &interface, &protocol, &name, &type, &domain,
                                &flags) < 0) {
            return 0;
        }
        if (member == "ItemRemove") {
            unresolved_.erase(keyOf(interface, name));
            {
                const std::lock_guard lock{mutex_};
                seen_.erase(keyOf(interface, name));
            }
            if (self_.name == name && announcedName() != self_.name) {
                takeBackName();
            }
            return 0;
        }
        lucent::info("lan", "Avahi lists {} on interface {}", name, interface);
        const auto [listed, added] =
            unresolved_.insert_or_assign(keyOf(interface, name), Listed{.interface = interface,
                                                                        .protocol = protocol,
                                                                        .name = name,
                                                                        .type = type,
                                                                        .domain = domain});
        retryAfter_ = firstRetry;
        ask(listed->second);
        return 0;
    }

    int resolve(sd_bus_message* reply) {
        if (sd_bus_message_is_method_error(reply, nullptr) != 0) {
            const sd_bus_error* why = sd_bus_message_get_error(reply);
            lucent::warn("lan", "one " OPENSU_DISPLAY_NAME " Avahi lists did not resolve: {}",
                         why != nullptr && why->message != nullptr ? why->message : "");
            if (!retryAt_ && !unresolved_.empty()) {
                retryAt_ = std::chrono::steady_clock::now() + retryAfter_;
                retryAfter_ =
                    std::min<std::chrono::steady_clock::duration>(retryAfter_ * 2, longestRetry);
            }
            return 0;
        }
        std::int32_t interface = 0;
        std::int32_t protocol = 0;
        const char* name = nullptr;
        const char* type = nullptr;
        const char* domain = nullptr;
        const char* host = nullptr;
        std::int32_t addressProtocol = 0;
        const char* address = nullptr;
        std::uint16_t port = 0;
        if (sd_bus_message_read(reply, "iissssisq", &interface, &protocol, &name, &type, &domain,
                                &host, &addressProtocol, &address, &port) < 0) {
            return 0;
        }
        unresolved_.erase(keyOf(interface, name));
        const auto txt = readTxt(reply);
        const auto id = txt.find("id");
        const auto shown = txt.find("name");
        const auto version = txt.find("v");
        if (id == txt.end() || !isPeerId(id->second) || id->second == self_.id ||
            version == txt.end() || version->second != protocolVersion || addressProtocol != ipv4) {
            return 0;
        }
        Sighting sighting{.id = id->second,
                          .name = shownName(shown != txt.end() ? shown->second : name),
                          .address = address,
                          .port = port};
        lucent::info("lan", "found {} at {}:{}", sighting.name, sighting.address, sighting.port);
        const std::lock_guard lock{mutex_};
        seen_.insert_or_assign(keyOf(interface, name), std::move(sighting));
        return 0;
    }

    int groupChanged(sd_bus_message* message) {
        if (!fromAvahi(message)) {
            return 0;
        }
        std::int32_t state = 0;
        const char* why = nullptr;
        if (sd_bus_message_read(message, "is", &state, &why) < 0) {
            return 0;
        }
        if (state == groupCollision) {
            renameAfterCollision();
        } else if (state == groupFailure) {
            lucent::warn("lan", "Avahi could not announce this " OPENSU_DISPLAY_NAME ": {}",
                         why != nullptr ? why : "");
        }
        return 0;
    }

  private:
    /// A service Avahi lists, as it is asked about.
    struct Listed {
        std::int32_t interface;
        std::int32_t protocol;
        std::string name;
        std::string type;
        std::string domain;
    };

    void ask(const Listed& listed) {
        const int code = sd_bus_call_method_async(
            bus_.get(), nullptr, avahiName, serverPath, serverInterface, "ResolveService", resolved,
            this, "iisssiu", listed.interface, listed.protocol, listed.name.c_str(),
            listed.type.c_str(), listed.domain.c_str(), ipv4, std::uint32_t{0});
        if (code < 0) {
            lucent::warn("lan", "Avahi cannot be asked where {} is: {}", listed.name,
                         std::strerror(-code));
        }
    }

    /// Asks again about what did not resolve, once that is due.
    void retry() {
        if (!retryAt_ || std::chrono::steady_clock::now() < *retryAt_) {
            return;
        }
        retryAt_.reset();
        for (const auto& [key, listed] : unresolved_) {
            ask(listed);
        }
    }

    /// How long the worker may wait for the bus, in milliseconds; -1 for as long as it takes.
    [[nodiscard]] int waitFor() const {
        const int bus = host::sdbus::pollTimeout(bus_.get());
        if (!retryAt_) {
            return bus;
        }
        const auto left = std::chrono::ceil<std::chrono::milliseconds>(
            *retryAt_ - std::chrono::steady_clock::now());
        const int due = static_cast<int>(std::max<std::int64_t>(left.count(), 0));
        return bus < 0 ? due : std::min(bus, due);
    }

    static std::string keyOf(std::int32_t interface, const char* name) {
        return std::to_string(interface) + "/" + name;
    }

    void wakeUp() const noexcept {
        const std::uint64_t one = 1;
        static_cast<void>(::write(wake_, &one, sizeof one));
    }

    [[nodiscard]] bool fromAvahi(sd_bus_message* message) const {
        const char* sender = sd_bus_message_get_sender(message);
        return sender != nullptr && avahi_ == sender;
    }

    void run(const std::stop_token& stop, std::promise<std::string>& started) {
        if (std::string failed = connect(); !failed.empty()) {
            started.set_value(std::move(failed));
            return;
        }
        started.set_value({});
        while (!stop.stop_requested()) {
            std::array<pollfd, 2> watch{
                pollfd{.fd = sd_bus_get_fd(bus_.get()),
                       .events = static_cast<short>(sd_bus_get_events(bus_.get())),
                       .revents = 0},
                pollfd{.fd = wake_, .events = POLLIN, .revents = 0}};
            if (poll(watch.data(), watch.size(), waitFor()) < 0 && errno != EINTR) {
                lucent::warn("lan", "discovery stopped: poll failed: {}", std::strerror(errno));
                break;
            }
            std::uint64_t woken = 0;
            static_cast<void>(::read(wake_, &woken, sizeof woken));
            retry();
            int processed = 0;
            while ((processed = sd_bus_process(bus_.get(), nullptr)) > 0) {
            }
            if (processed < 0) {
                lucent::warn("lan", "discovery stopped: the system bus failed: {}",
                             std::strerror(-processed));
                break;
            }
        }
        // Avahi drops a client's announcement and browser when its connection closes.
        bus_.reset();
    }

    /// Reaches Avahi, announces this openSU and starts browsing; the reason when it could
    /// not.
    std::string connect() {
        sd_bus* opened = nullptr;
        if (const int code = sd_bus_open_system(&opened); code < 0) {
            return std::string{"the system bus cannot be reached: "} + std::strerror(-code);
        }
        bus_.reset(opened);
        if (!findAvahi()) {
            return "Avahi is not running; start avahi-daemon to find other " OPENSU_DISPLAY_NAME
                   "s";
        }
        sd_bus_slot* slot = nullptr;
        if (const int code = sd_bus_match_signal(bus_.get(), &slot, nullptr, nullptr,
                                                 browserInterface, nullptr, browseSignal, this);
            code < 0) {
            return std::string{"Avahi's answers cannot be listened for: "} + std::strerror(-code);
        }
        browseSlot_.reset(slot);
        if (const int code = sd_bus_match_signal(bus_.get(), &slot, nullptr, nullptr,
                                                 groupInterface, "StateChanged", groupSignal, this);
            code < 0) {
            return std::string{"Avahi's answers cannot be listened for: "} + std::strerror(-code);
        }
        groupSlot_.reset(slot);
        BusError error;
        sd_bus_message* reply = nullptr;
        int code = sd_bus_call_method(bus_.get(), avahiName, serverPath, serverInterface,
                                      "EntryGroupNew", error.get(), &reply, "");
        Message owned{reply};
        const char* path = nullptr;
        if (code < 0 || sd_bus_message_read(reply, "o", &path) < 0) {
            return "Avahi cannot announce this " OPENSU_DISPLAY_NAME ": " + error.text(code);
        }
        group_ = path;
        if (std::string failed = announce(); !failed.empty()) {
            return failed;
        }
        BusError browseError;
        code = sd_bus_call_method(bus_.get(), avahiName, serverPath, serverInterface,
                                  "ServiceBrowserNew", browseError.get(), nullptr, "iissu",
                                  anyInterface, ipv4, std::string{serviceType}.c_str(), "",
                                  std::uint32_t{0});
        if (code < 0) {
            return "Avahi cannot look for other " OPENSU_DISPLAY_NAME "s"
                   ": " +
                   browseError.text(code);
        }
        lucent::info("lan", "announced as {} ({}) on port {}", name_, serviceType, self_.port);
        return {};
    }

    /// Avahi's unique bus name, the only sender listened to.
    bool findAvahi() {
        BusError error;
        sd_bus_message* reply = nullptr;
        const int code = sd_bus_call_method(bus_.get(), "org.freedesktop.DBus",
                                            "/org/freedesktop/DBus", "org.freedesktop.DBus",
                                            "GetNameOwner", error.get(), &reply, "s", avahiName);
        const Message owned{reply};
        const char* owner = nullptr;
        if (code < 0 || sd_bus_message_read(reply, "s", &owner) < 0) {
            lucent::warn("lan", "Avahi is not on the system bus: {}", error.text(code));
            return false;
        }
        avahi_ = owner;
        return true;
    }

    /// Adds the service and commits it, under the name now chosen or, while another service of
    /// this machine's Avahi holds that one, Avahi's next.
    std::string announce() {
        for (;;) {
            BusError error;
            const int code = addService(error);
            if (code >= 0) {
                break;
            }
            if (sd_bus_error_has_name(error.get(), collisionError) == 0) {
                return "Avahi cannot announce this " OPENSU_DISPLAY_NAME ": " + error.text(code);
            }
            if (std::string failed = takeNextName(); !failed.empty()) {
                return failed;
            }
        }
        BusError commitError;
        const int code = sd_bus_call_method(bus_.get(), avahiName, group_.c_str(), groupInterface,
                                            "Commit", commitError.get(), nullptr, "");
        if (code < 0) {
            return "Avahi cannot announce this " OPENSU_DISPLAY_NAME ": " + commitError.text(code);
        }
        return {};
    }

    /// `AddService` under the name now chosen; negative with `error` when it was refused.
    int addService(BusError& error) {
        sd_bus_message* raw = nullptr;
        int code = sd_bus_message_new_method_call(bus_.get(), &raw, avahiName, group_.c_str(),
                                                  groupInterface, "AddService");
        const Message call{raw};
        if (code < 0) {
            return code;
        }
        const std::string name = announcedName();
        const std::array<std::string, 3> txt{"id=" + self_.id, "name=" + self_.name,
                                             "v=" + std::string{protocolVersion}};
        code = sd_bus_message_append(call.get(), "iiussssq", anyInterface, ipv4, std::uint32_t{0},
                                     name.c_str(), std::string{serviceType}.c_str(), "", "",
                                     self_.port);
        if (code >= 0) {
            code = sd_bus_message_open_container(call.get(), SD_BUS_TYPE_ARRAY, "ay");
        }
        for (const std::string& entry : txt) {
            if (code >= 0) {
                code = sd_bus_message_append_array(call.get(), 'y', entry.data(), entry.size());
            }
        }
        if (code >= 0) {
            code = sd_bus_message_close_container(call.get());
        }
        if (code >= 0) {
            code = sd_bus_call(bus_.get(), call.get(), 0, error.get(), nullptr);
        }
        return code;
    }

    /// The name now chosen is taken: Avahi's next one ("name #2") is chosen. Why not, when not.
    std::string takeNextName() {
        BusError error;
        sd_bus_message* reply = nullptr;
        const std::string was = announcedName();
        const int code =
            sd_bus_call_method(bus_.get(), avahiName, serverPath, serverInterface,
                               "GetAlternativeServiceName", error.get(), &reply, "s", was.c_str());
        const Message owned{reply};
        const char* next = nullptr;
        if (code < 0 || sd_bus_message_read(reply, "s", &next) < 0) {
            return was + " is taken on the LAN and Avahi has no other name: " + error.text(code);
        }
        lucent::info("lan", "{} is taken on the LAN; announcing as {}", was, next);
        const std::lock_guard lock{mutex_};
        name_ = next;
        return {};
    }

    /// Another machine on the LAN has the name.
    void renameAfterCollision() {
        if (const std::string failed = takeNextName(); !failed.empty()) {
            lucent::warn("lan", "{}", failed);
            return;
        }
        BusError error;
        const int code = sd_bus_call_method(bus_.get(), avahiName, group_.c_str(), groupInterface,
                                            "Reset", error.get(), nullptr, "");
        if (code < 0) {
            lucent::warn("lan", "Avahi cannot rename this " OPENSU_DISPLAY_NAME ": {}",
                         error.text(code));
            return;
        }
        if (const std::string failed = announce(); !failed.empty()) {
            lucent::warn("lan", "{}", failed);
        }
    }

    /// The service that took this one's own name left: announced under it again.
    void takeBackName() {
        BusError error;
        const int code = sd_bus_call_method(bus_.get(), avahiName, group_.c_str(), groupInterface,
                                            "Reset", error.get(), nullptr, "");
        if (code < 0) {
            lucent::warn("lan", "Avahi cannot rename this " OPENSU_DISPLAY_NAME ": {}",
                         error.text(code));
            return;
        }
        {
            const std::lock_guard lock{mutex_};
            name_ = self_.name;
        }
        lucent::info("lan", "{} is free on the LAN again; announcing as it", self_.name);
        if (const std::string failed = announce(); !failed.empty()) {
            lucent::warn("lan", "{}", failed);
        }
    }

    Announcement self_;
    int wake_;
    // Worker only.
    Bus bus_;
    Slot browseSlot_;
    Slot groupSlot_;
    std::string avahi_;
    std::string group_;
    /// What Avahi lists and has not resolved, by interface and instance name, asked about again
    /// at `retryAt_`, and how long the wait after that one is.
    std::map<std::string, Listed> unresolved_;
    std::optional<std::chrono::steady_clock::time_point> retryAt_;
    std::chrono::steady_clock::duration retryAfter_{firstRetry};
    // Shared with every thread, under `mutex_`.
    mutable std::mutex mutex_;
    std::string name_;
    /// Each resolved service by its interface and instance name.
    std::map<std::string, Sighting> seen_;
    // Last, so it stops before the members it uses go.
    std::jthread worker_;
};

int browseSignal(sd_bus_message* message, void* discovery, sd_bus_error* /*error*/) {
    return static_cast<AvahiDiscovery*>(discovery)->browsed(message);
}

int groupSignal(sd_bus_message* message, void* discovery, sd_bus_error* /*error*/) {
    return static_cast<AvahiDiscovery*>(discovery)->groupChanged(message);
}

int resolved(sd_bus_message* message, void* discovery, sd_bus_error* /*error*/) {
    return static_cast<AvahiDiscovery*>(discovery)->resolve(message);
}

} // namespace

std::string machineName() {
    std::array<char, hostNameBytes> name{};
    if (gethostname(name.data(), name.size() - 1) != 0 || name.front() == '\0') {
        return OPENSU_DISPLAY_NAME;
    }
    return name.data();
}

std::unique_ptr<ServiceDiscovery> startDiscovery(const Announcement& self, std::string& error) {
    auto discovery = std::make_unique<AvahiDiscovery>(self);
    if (!discovery->start(error)) {
        return nullptr;
    }
    return discovery;
}

} // namespace opensu::lan
