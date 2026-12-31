#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <deque>
#include <mutex>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <variant>

#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <nlohmann/json.hpp>

#include "lucent/log.h"
#include "port_link.hpp"

namespace opensu::port {
namespace {

using nlohmann::json;
using Clock = std::chrono::steady_clock;

/// How long a request waits before the player is told that the game does not answer.
constexpr std::chrono::seconds patience{5};
/// No line of the contract comes near it.
constexpr std::size_t longestLine = 4U << 20U;

class Descriptor {
  public:
    explicit Descriptor(int fd = -1) noexcept : fd_{fd} {
        if (fd_ >= 0) {
            ::fcntl(fd_, F_SETFD, FD_CLOEXEC);
            ::fcntl(fd_, F_SETFL, O_NONBLOCK);
        }
    }
    ~Descriptor() {
        if (fd_ >= 0) {
            ::close(fd_);
        }
    }
    Descriptor(const Descriptor&) = delete;
    Descriptor& operator=(const Descriptor&) = delete;
    Descriptor(Descriptor&& other) noexcept : fd_{std::exchange(other.fd_, -1)} {
    }
    Descriptor& operator=(Descriptor&& other) noexcept {
        std::swap(fd_, other.fd_);
        return *this;
    }
    [[nodiscard]] int get() const noexcept {
        return fd_;
    }
    explicit operator bool() const noexcept {
        return fd_ >= 0;
    }

  private:
    int fd_;
};

/// The port left, or openSU does.
struct Over : std::runtime_error {
    Over() : std::runtime_error{"the port is gone"} {
    }
};

/// The port refused a request, with its reason.
struct Refused : std::runtime_error {
    using std::runtime_error::runtime_error;
};

std::string_view requestOf(PortLink::Act act) {
    switch (act) {
    case PortLink::Act::Save:
        return "save";
    case PortLink::Act::Load:
        return "load";
    case PortLink::Act::UndoLoad:
        return "undo_load";
    case PortLink::Act::Suspend:
        break;
    }
    return "suspend";
}

std::string_view requestOf(Go::Way way) {
    switch (way) {
    case Go::Way::Host:
        return "host";
    case Go::Way::Join:
        return "join";
    case Go::Way::Leave:
    case Go::Way::Resume:
        break;
    }
    return "leave";
}

class PosixPortLink final : public PortLink {
  public:
    PosixPortLink(std::filesystem::path path, Descriptor door, Descriptor woken, Descriptor wake,
                  Greeting greeting)
        : path_{std::move(path)}, door_{std::move(door)}, woken_{std::move(woken)},
          wake_{std::move(wake)}, greeting_{std::move(greeting)},
          thread_{[this](const std::stop_token& stop) {
              serve(stop);
          }} {
    }
    ~PosixPortLink() override {
        thread_.request_stop();
        wakeUp();
        thread_.join();
        std::error_code gone;
        std::filesystem::remove(path_, gone);
    }
    PosixPortLink(const PosixPortLink&) = delete;
    PosixPortLink& operator=(const PosixPortLink&) = delete;
    PosixPortLink(PosixPortLink&&) = delete;
    PosixPortLink& operator=(PosixPortLink&&) = delete;

    [[nodiscard]] std::optional<State> state() const override {
        const std::lock_guard lock{mutex_};
        return state_;
    }
    void set(Change change) override {
        request(std::move(change));
    }
    void act(Act act) override {
        request(act);
    }
    void setMods(ModChanges changes) override {
        request(std::move(changes));
    }
    void rereadMods() override {
        request(Reread{});
    }
    void go(Go go) override {
        request(std::move(go));
    }
    [[nodiscard]] std::vector<Outcome> takeOutcomes() override {
        const std::lock_guard lock{mutex_};
        return std::exchange(outcomes_, {});
    }

  private:
    struct Reread {};
    using Request = std::variant<Change, Act, Go, ModChanges, Reread>;

    void request(Request asked) {
        {
            const std::lock_guard lock{mutex_};
            asked_.push_back(std::move(asked));
        }
        wakeUp();
    }

    void wakeUp() const {
        const char byte = 0;
        // A full pipe wakes the thread as well.
        [[maybe_unused]] const ssize_t written = ::write(wake_.get(), &byte, 1);
    }

    /// Until something is there to read at `fd` or the thread is woken, `most` at the longest.
    void await(int fd, std::optional<Clock::time_point> until = {}) const {
        std::array<pollfd, 2> ends{{{fd, POLLIN, 0}, {woken_.get(), POLLIN, 0}}};
        int most = -1;
        if (until) {
            const auto left =
                std::chrono::ceil<std::chrono::milliseconds>(*until - Clock::now()).count();
            most = static_cast<int>(std::max<std::int64_t>(0, left));
        }
        ::poll(ends.data(), ends.size(), most);
        std::array<char, 64> bytes{};
        while (::read(woken_.get(), bytes.data(), bytes.size()) > 0) {
        }
    }

    void serve(const std::stop_token& stop) {
        // A port may start itself again, so another may connect once one has left.
        while (!stop.stop_requested()) {
            line_ = Descriptor{::accept(door_.get(), nullptr, nullptr)};
            if (!line_) {
                await(door_.get());
                continue;
            }
            read_.clear();
            try {
                talk(stop);
            } catch (const Over&) {
                lucent::debug("ports", "the port left");
            } catch (const Refused& refused) {
                lucent::warn("ports", "{} is spoken with no more: it refused to say {}", name(),
                             refused.what());
            } catch (const std::exception& error) {
                lucent::warn("ports", "{} is spoken with no more: {}", name(), error.what());
            }
            line_ = Descriptor{};
            const std::lock_guard lock{mutex_};
            state_.reset();
            for (const Request& left : std::exchange(asked_, {})) {
                tell(left, "The game has closed.");
            }
        }
    }

    [[nodiscard]] std::string name() const {
        const std::lock_guard lock{mutex_};
        return state_ ? state_->port.name : path_.filename().string();
    }

    void talk(const std::stop_token& stop) {
        const Greeting told = std::exchange(greeting_, {});
        json changes = json::array();
        for (const Change& change : told.options) {
            changes.push_back(changeJson(change));
        }
        json greeting{{"contracts", json::array({contractVersion})},
                      {"options", std::move(changes)}};
        if (!told.mods.empty()) {
            greeting["mods"] = modChangesJson(told.mods);
        }
        if (told.start) {
            greeting["start"] = startJson(*told.start);
        }
        State now;
        const json greeted = ask(stop, "hello", std::move(greeting));
        now.port = readHello(greeted);
        now.options = readOptions(ask(stop, "options"));
        now.saves = readSaves(ask(stop, "saves"));
        now.online = askOnline(stop);
        now.share = askShare(stop, now.online);
        now.mods = askMods(stop);
        if (told.start) {
            // A port from before online play knows nothing of the start.
            now.startRefused = now.online || told.start->way == Go::Way::Resume
                                   ? readStartRefusal(greeted)
                                   : now.port.name + " has no online play.";
            const std::lock_guard lock{mutex_};
            tell(*told.start, now.startRefused);
        }
        lucent::info("ports", "{} {} shows {} options", now.port.name, now.port.version,
                     now.options.size());
        {
            const std::lock_guard lock{mutex_};
            state_ = std::move(now);
        }
        while (!stop.stop_requested()) {
            for (std::optional<json> line = next(); line; line = next()) {
                noteChanged(*line);
            }
            if (resumeEnd_) {
                const std::lock_guard lock{mutex_};
                state_->resumed = resumeEnd_->empty();
                state_->startRefused = *resumeEnd_;
                tell(Go{.way = Go::Way::Resume, .code = {}}, *std::exchange(resumeEnd_, {}));
            }
            if (std::exchange(optionsChanged_, false)) {
                show(readOptions(ask(stop, "options")));
            } else if (std::exchange(savesChanged_, false)) {
                show(readSaves(ask(stop, "saves")));
            } else if (std::exchange(modsChanged_, false)) {
                show(askMods(stop));
            } else if (std::exchange(onlineChanged_, false)) {
                show(stop, askOnline(stop));
            } else if (std::optional<Request> asked = nextAsked()) {
                carryOut(stop, *asked);
            } else {
                await(line_.get());
            }
        }
    }

    /// Where its online game stands; nothing for a port without one.
    std::optional<Online> askOnline(const std::stop_token& stop) {
        try {
            return readOnline(ask(stop, "online"));
        } catch (const Refused&) {
            return std::nullopt;
        }
    }

    /// Its mods as it sees them; nothing for a port that does not tell of them.
    std::optional<std::vector<ModState>> askMods(const std::stop_token& stop) {
        try {
            return readMods(ask(stop, "mods"));
        } catch (const Refused&) {
            return std::nullopt;
        }
    }

    /// What may go to a friend with the code of `online`; asked with each, as it can be another.
    Share askShare(const std::stop_token& stop, const std::optional<Online>& online) {
        if (!online || online->code.empty()) {
            return {};
        }
        try {
            return readShare(ask(stop, "share"));
        } catch (const Refused&) {
            return {};
        }
    }

    std::optional<Request> nextAsked() {
        const std::lock_guard lock{mutex_};
        if (asked_.empty()) {
            return std::nullopt;
        }
        Request asked = std::move(asked_.front());
        asked_.pop_front();
        return asked;
    }

    void carryOut(const std::stop_token& stop, const Request& asked) {
        if (std::holds_alternative<Reread>(asked)) {
            modsChanged_ = true;
            return;
        }
        std::string refused;
        const bool answered = [&] {
            try {
                if (const auto* change = std::get_if<Change>(&asked)) {
                    bool inTime = true;
                    show(readOptions(ask(stop, "set", changeJson(*change), &asked, &inTime)));
                    return inTime;
                }
                bool inTime = true;
                if (const auto* changes = std::get_if<ModChanges>(&asked)) {
                    show(
                        readMods(ask(stop, "set_mods", modChangesJson(*changes), &asked, &inTime)));
                    return inTime;
                }
                if (const auto* go = std::get_if<Go>(&asked)) {
                    show(stop,
                         readOnline(ask(stop, requestOf(go->way),
                                        go->way == Go::Way::Join ? joinJson(*go) : json::object(),
                                        &asked, &inTime)));
                    return inTime;
                }
                show(readSaves(
                    ask(stop, requestOf(std::get<Act>(asked)), json::object(), &asked, &inTime)));
                return inTime;
            } catch (const Refused& why) {
                refused = why.what();
                savesChanged_ = savesChanged_ || std::holds_alternative<Act>(asked);
                onlineChanged_ = onlineChanged_ || std::holds_alternative<Go>(asked);
                return true;
            }
        }();
        if (answered) {
            const std::lock_guard lock{mutex_};
            tell(asked, std::move(refused));
        }
    }

    /// Under `mutex_`.
    void tell(const Request& asked, std::string refused) {
        const auto* act = std::get_if<Act>(&asked);
        if (act != nullptr && *act == Act::Suspend && refused.empty()) {
            // The port tells the end of it.
            return;
        }
        if (act != nullptr || !refused.empty()) {
            outcomes_.push_back({.act = act == nullptr ? std::nullopt : std::optional{*act},
                                 .refused = std::move(refused)});
        }
    }

    void show(std::vector<Option> options) {
        const std::lock_guard lock{mutex_};
        if (state_) {
            state_->options = std::move(options);
        }
    }
    void show(std::optional<std::vector<ModState>> mods) {
        const std::lock_guard lock{mutex_};
        if (state_) {
            state_->mods = std::move(mods);
        }
    }
    void show(Saves saves) {
        const std::lock_guard lock{mutex_};
        if (state_) {
            state_->saves = std::move(saves);
        }
    }
    void show(const std::stop_token& stop, std::optional<Online> online) {
        Share share = askShare(stop, online);
        const std::lock_guard lock{mutex_};
        if (state_) {
            state_->online = std::move(online);
            state_->share = std::move(share);
        }
    }

    /// The result of `request`. The player's own (`asked`) is told as unanswered once `patience`
    /// is over, with `inTime` false, and still waited for: a port that loads answers after it.
    json ask(const std::stop_token& stop, std::string_view request, json params = json::object(),
             const Request* asked = nullptr, bool* inTime = nullptr) {
        const std::int64_t id = ++lastId_;
        say(json{{"id", id}, {"request", request}, {"params", std::move(params)}}.dump() + "\n");
        const Clock::time_point until = Clock::now() + patience;
        while (!stop.stop_requested()) {
            const std::optional<json> line = next();
            if (!line) {
                const bool waits = inTime != nullptr && *inTime;
                if (waits && Clock::now() >= until) {
                    *inTime = false;
                    const std::lock_guard lock{mutex_};
                    tell(*asked, "The game does not answer.");
                    continue;
                }
                await(line_.get(), waits ? std::optional{until} : std::nullopt);
                continue;
            }
            if (noteChanged(*line)) {
                continue;
            }
            if (!line->is_object() || line->value("id", json{}) != json(id)) {
                throw Broken{"it answered something else than " + std::string{request}};
            }
            if (line->contains("result")) {
                return line->at("result");
            }
            const json error = line->value("error", json::object());
            throw Refused{error.is_object() ? error.value("message", std::string{"It refused."})
                                            : "It refused."};
        }
        throw Over{};
    }

    /// Whether `line` says that something of the port changed.
    bool noteChanged(const json& line) {
        if (!line.is_object() || !line.contains("changed")) {
            return false;
        }
        optionsChanged_ = optionsChanged_ || line.at("changed") == "options";
        savesChanged_ = savesChanged_ || line.at("changed") == "saves";
        onlineChanged_ = onlineChanged_ || line.at("changed") == "online";
        modsChanged_ = modsChanged_ || line.at("changed") == "mods";
        if (line.at("changed") == "suspend") {
            const std::lock_guard lock{mutex_};
            outcomes_.push_back({.act = Act::Suspend, .refused = readStartRefusal(line)});
        }
        if (line.at("changed") == "resume") {
            resumeEnd_ = readStartRefusal(line);
        }
        return true;
    }

    /// The next whole line the port wrote; nothing while there is none.
    std::optional<json> next() {
        std::array<char, 8192> bytes{};
        while (read_.find('\n') == std::string::npos) {
            const ssize_t count = ::recv(line_.get(), bytes.data(), bytes.size(), 0);
            if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) {
                return std::nullopt;
            }
            if (count <= 0) {
                throw Over{};
            }
            read_.append(bytes.data(), static_cast<std::size_t>(count));
            if (read_.size() > longestLine) {
                throw Broken{"a line of it has no end"};
            }
        }
        const std::size_t end = read_.find('\n');
        json line = json::parse(read_.begin(),
                                read_.begin() + static_cast<std::string::difference_type>(end),
                                nullptr, false);
        read_.erase(0, end + 1);
        if (line.is_discarded()) {
            throw Broken{"a line of it is not JSON"};
        }
        return line;
    }

    void say(std::string_view text) const {
#ifdef MSG_NOSIGNAL
        constexpr int flags = MSG_NOSIGNAL;
#else
        constexpr int flags = 0;
        const int on = 1;
        ::setsockopt(line_.get(), SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#endif
        while (!text.empty()) {
            const ssize_t sent = ::send(line_.get(), text.data(), text.size(), flags);
            if (sent > 0) {
                text.remove_prefix(static_cast<std::size_t>(sent));
            } else if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
                pollfd end{line_.get(), POLLOUT, 0};
                ::poll(&end, 1, 100);
            } else {
                throw Over{};
            }
        }
    }

    std::filesystem::path path_;
    Descriptor door_;
    Descriptor woken_;
    Descriptor wake_;
    // The thread's own.
    Greeting greeting_;
    Descriptor line_;
    std::string read_;
    std::int64_t lastId_{0};
    bool optionsChanged_{false};
    bool savesChanged_{false};
    bool onlineChanged_{false};
    /// Why its resume failed, empty when it did not; nothing until it ends.
    std::optional<std::string> resumeEnd_;
    bool modsChanged_{false};

    mutable std::mutex mutex_;
    std::optional<State> state_;
    std::deque<Request> asked_;
    std::vector<Outcome> outcomes_;
    std::jthread thread_;
};

} // namespace

std::unique_ptr<PortLink> PortLink::listen(const std::filesystem::path& socket, Greeting greeting) {
    const auto failed = [&socket](const char* what) {
        lucent::warn("ports", "{}: {}: {}", socket.string(), what,
                     std::generic_category().message(errno));
        return nullptr;
    };
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    const std::string path = socket.string();
    if (path.size() >= sizeof(address.sun_path)) {
        errno = ENAMETOOLONG;
        return failed("a port cannot be spoken with");
    }
    std::memcpy(static_cast<char*>(address.sun_path), path.c_str(), path.size() + 1);
    std::error_code gone;
    std::filesystem::remove(socket, gone);
    Descriptor door{::socket(AF_UNIX, SOCK_STREAM, 0)};
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): the sockets API asks for it
    const auto* at = reinterpret_cast<const sockaddr*>(&address);
    if (!door || ::bind(door.get(), at, sizeof(address)) != 0 || ::listen(door.get(), 1) != 0) {
        return failed("listen");
    }
    std::array<int, 2> pipe{-1, -1};
    if (::pipe(pipe.data()) != 0) {
        return failed("pipe");
    }
    return std::make_unique<PosixPortLink>(socket, std::move(door), Descriptor{pipe[0]},
                                           Descriptor{pipe[1]}, std::move(greeting));
}

} // namespace opensu::port
