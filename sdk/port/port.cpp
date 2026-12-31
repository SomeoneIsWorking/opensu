#include "port.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <utility>

#include <nlohmann/json.hpp>

#ifndef _WIN32
#include <array>
#include <cerrno>
#include <cstring>

#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

namespace opensu::port {
namespace {

using Json = nlohmann::json;

constexpr std::chrono::milliseconds firstLineWait{500};

/// Ends a request with an error of the contract.
struct Fault : std::runtime_error {
    Fault(std::string_view named, const std::string& message)
        : std::runtime_error{message}, code{named} {
    }
    std::string_view code;
};

template <typename... Parts> struct Overloaded : Parts... {
    using Parts::operator()...;
};
template <typename... Parts> Overloaded(Parts...) -> Overloaded<Parts...>;

Json lineOf(const Option& option) {
    Json line{{"id", option.id}, {"section", option.section}, {"name", option.name}};
    if (!option.description.empty()) {
        line["description"] = option.description;
    }
    if (option.restart) {
        line["restart"] = true;
    }
    std::visit(Overloaded{[&line](const Switch& value) {
                              line["kind"] = "switch";
                              line["value"] = value.on;
                          },
                          [&line](const Choice& value) {
                              line["kind"] = "choice";
                              line["value"] = value.picked;
                              line["choices"] = Json::array();
                              for (const Choice::Item& item : value.items) {
                                  line["choices"].push_back(
                                      {{"id", item.id}, {"label", item.label}});
                              }
                          },
                          [&line](const Number& value) {
                              line["kind"] = "number";
                              line["value"] = value.value;
                              line["minimum"] = value.minimum;
                              line["maximum"] = value.maximum;
                              line["step"] = value.step;
                              if (!value.unit.empty()) {
                                  line["unit"] = value.unit;
                              }
                          }},
               option.value);
    return line;
}

/// `value` as the row takes it; nothing when it does not.
std::optional<Value> allowed(const Option& option, const Json& value) {
    return std::visit(Overloaded{[&value](const Switch&) -> std::optional<Value> {
                                     return value.is_boolean()
                                                ? std::optional<Value>{value.get<bool>()}
                                                : std::nullopt;
                                 },
                                 [&value](const Choice& choice) -> std::optional<Value> {
                                     if (!value.is_string()) {
                                         return std::nullopt;
                                     }
                                     const auto picked = value.get<std::string>();
                                     const bool listed =
                                         std::any_of(choice.items.begin(), choice.items.end(),
                                                     [&picked](const Choice::Item& item) {
                                                         return item.id == picked;
                                                     });
                                     return listed ? std::optional<Value>{picked} : std::nullopt;
                                 },
                                 [&value](const Number& number) -> std::optional<Value> {
                                     if (!value.is_number()) {
                                         return std::nullopt;
                                     }
                                     const auto wanted = value.get<double>();
                                     return wanted >= number.minimum && wanted <= number.maximum
                                                ? std::optional<Value>{wanted}
                                                : std::nullopt;
                                 }},
                      option.value);
}

Json optionsOf(const Port& port) {
    Json rows = Json::array();
    if (port.options) {
        for (const Option& option : port.options()) {
            rows.push_back(lineOf(option));
        }
    }
    return {{"options", std::move(rows)}};
}

void set(const Port& port, const Json& change) {
    const std::string id = change.is_object() && change.contains("id") && change["id"].is_string()
                               ? change["id"].get<std::string>()
                               : std::string{};
    if (id.empty() || !change.contains("value")) {
        throw Fault{"bad_params", "The change names no option or no value."};
    }
    const std::vector<Option> rows = port.options ? port.options() : std::vector<Option>{};
    const auto row = std::find_if(rows.begin(), rows.end(), [&id](const Option& option) {
        return option.id == id;
    });
    if (row == rows.end() || !port.set) {
        throw Fault{"bad_params", "There is no option " + id + "."};
    }
    const std::optional<Value> value = allowed(*row, change["value"]);
    if (!value) {
        throw Fault{"bad_params", row->name + " does not take that value."};
    }
    port.set(id, *value);
}

Json savesOf(const Port& port) {
    const Saves saves = port.saves ? port.saves() : Saves{};
    Json line{{"save", saves.save && port.save != nullptr},
              {"load", saves.load && port.load != nullptr},
              {"undo_load", saves.undoLoad && port.undoLoad != nullptr},
              {"suspend", saves.suspend && port.suspend && port.resume}};
    if (!saves.reason.empty()) {
        line["reason"] = saves.reason;
    }
    if (saves.saved) {
        line["saved"] = *saves.saved;
    }
    return line;
}

Json act(const Port& port, const std::function<void()>& action, const char* able) {
    const Json now = savesOf(port);
    if (!now[able].get<bool>()) {
        throw Fault{"failed", now.value("reason", std::string{"That is not possible right now."})};
    }
    action();
    return savesOf(port);
}

std::string_view nameOf(Online::State state) {
    switch (state) {
    case Online::State::Idle:
        return "idle";
    case Online::State::Waiting:
        return "waiting";
    case Online::State::Connecting:
        return "connecting";
    case Online::State::Playing:
        return "playing";
    case Online::State::Ended:
        break;
    }
    return "ended";
}

Json onlineOf(const Port& port) {
    const Online online = port.online();
    Json line{{"state", nameOf(online.state)}, {"players", online.players}};
    if (!online.code.empty()) {
        line["code"] = online.code;
    }
    if (!online.failure.empty()) {
        line["failure"] = online.failure;
        line["retry"] = online.retry;
    }
    return line;
}

Json shareOf(const Port& port) {
    const Share share = port.share();
    Json line = Json::object();
    if (!share.content.files.empty()) {
        line["content"] = {{"folder", share.content.folder}, {"files", share.content.files}};
    }
    if (!share.port.files.empty()) {
        line["port"] = {
            {"folder", share.port.folder}, {"files", share.port.files}, {"program", share.program}};
    }
    return line;
}

/// `join` with the code of `params`, the files that came with it taken first.
void join(const Port& port, const Json& params) {
    const auto code = params.find("code");
    if (code == params.end() || !code->is_string() || code->get<std::string>().empty()) {
        throw Fault{"bad_params", "There is no code to join with."};
    }
    const auto given = params.find("given");
    if (given != params.end() && given->is_string() && port.receive) {
        port.receive(given->get<std::string>());
    }
    port.join(code->get<std::string>());
}

bool playsOnline(const Port& port) {
    return port.online && port.host && port.join && port.leave;
}

/// Goes where openSU started the port to go: into an online game, or to where it was suspended;
/// why not, or empty.
std::string start(const Port& port, const Json& wanted) {
    try {
        const std::string play = wanted.is_object() ? wanted.value("play", "") : "";
        if (play == "resume" && port.resume) {
            port.resume();
        } else if (play != "resume" && !playsOnline(port)) {
            return port.name + " has no online play.";
        } else if (play == "host") {
            port.host();
        } else if (play == "join") {
            join(port, wanted);
        } else {
            return port.name + " cannot start that way.";
        }
    } catch (const std::exception& error) {
        return error.what();
    }
    return {};
}

Json modsOf(const Port& port) {
    Json mods = Json::array();
    for (const Mod& mod : port.mods()) {
        Json line{{"id", mod.id}, {"on", mod.on}};
        if (!mod.problem.empty()) {
            line["problem"] = mod.problem;
        }
        mods.push_back(std::move(line));
    }
    return {{"mods", std::move(mods)}};
}

bool tellsOfMods(const Port& port) {
    return port.mods && port.turnMod;
}

/// A mod the port does not see is left out: it was removed meanwhile.
void setMods(const Port& port, const Json& changes) {
    const std::vector<Mod> mods = port.mods();
    const auto seen = [&mods](const std::string& id) {
        return std::any_of(mods.begin(), mods.end(), [&id](const Mod& mod) {
            return mod.id == id;
        });
    };
    const auto on = changes.find("on");
    if (on != changes.end() && on->is_object()) {
        for (const auto& [id, turned] : on->items()) {
            if (turned.is_boolean() && seen(id)) {
                port.turnMod(id, turned.get<bool>());
            }
        }
    }
    const auto order = changes.find("order");
    if (order != changes.end() && order->is_array() && port.orderMods) {
        std::vector<std::string> ids;
        for (const Json& id : *order) {
            if (id.is_string() && seen(id.get<std::string>())) {
                ids.push_back(id.get<std::string>());
            }
        }
        port.orderMods(ids);
    }
}

/// Changes made while the port was closed; one it no longer takes is left out, and `options` shows
/// openSU what holds.
Json greet(const Port& port, const Json& params) {
    const auto changes = params.find("options");
    if (changes != params.end() && changes->is_array()) {
        for (const Json& change : *changes) {
            try {
                set(port, change);
            } catch (const Fault&) {
                continue;
            } catch (const Refused&) {
                continue;
            }
        }
    }
    const auto mods = params.find("mods");
    if (mods != params.end() && mods->is_object() && tellsOfMods(port)) {
        try {
            setMods(port, *mods);
        } catch (const Refused&) {
            // `mods` shows openSU what holds.
        }
    }
    Json greeted{{"contract", contractVersion}, {"name", port.name}, {"version", port.version}};
    if (const auto wanted = params.find("start"); wanted != params.end()) {
        if (std::string refused = start(port, *wanted); !refused.empty()) {
            greeted["refused"] = std::move(refused);
        }
    }
    return greeted;
}

/// What came of `request` when it is one about online play and the port has that.
std::optional<Json> onlineAnswer(const Port& port, const std::string& request, const Json& params) {
    if (!playsOnline(port)) {
        return std::nullopt;
    }
    if (request == "share" && port.share) {
        return shareOf(port);
    }
    if (request == "host") {
        port.host();
    } else if (request == "join") {
        join(port, params);
    } else if (request == "leave") {
        port.leave();
    } else if (request != "online") {
        return std::nullopt;
    }
    return onlineOf(port);
}

Json answerTo(const Port& port, const std::string& request, const Json& params) {
    if (request == "hello") {
        return greet(port, params);
    }
    if (request == "options") {
        return optionsOf(port);
    }
    if (request == "set") {
        set(port, params);
        return optionsOf(port);
    }
    if (request == "saves") {
        return savesOf(port);
    }
    if (request == "save") {
        return act(port, port.save, "save");
    }
    if (request == "load") {
        return act(port, port.load, "load");
    }
    if (request == "undo_load") {
        return act(port, port.undoLoad, "undo_load");
    }
    if (request == "suspend") {
        return act(port, port.suspend, "suspend");
    }
    if (request == "mods" && tellsOfMods(port)) {
        return modsOf(port);
    }
    if (request == "set_mods" && tellsOfMods(port)) {
        setMods(port, params);
        return modsOf(port);
    }
    if (std::optional<Json> online = onlineAnswer(port, request, params)) {
        return std::move(*online);
    }
    throw Fault{"unknown_request", "This port does not know " + request + "."};
}

std::optional<Json> answer(const Port& port, const Json& line) {
    if (!line.is_object() || !line.contains("id") || !line["id"].is_number_integer() ||
        !line.contains("request") || !line["request"].is_string()) {
        return std::nullopt;
    }
    const Json& id = line["id"];
    const auto fault = [&id](std::string_view code, const std::string& message) {
        return Json{{"id", id}, {"error", {{"code", code}, {"message", message}}}};
    };
    try {
        const auto params = line.find("params");
        return Json{
            {"id", id},
            {"result",
             answerTo(port, line["request"].get<std::string>(),
                      params != line.end() && params->is_object() ? *params : Json::object())}};
    } catch (const Fault& error) {
        return fault(error.code, error.what());
    } catch (const std::exception& error) {
        return fault("failed", error.what());
    }
}

} // namespace

#ifdef _WIN32

class Link::Wire {
  public:
    static std::unique_ptr<Wire> open() {
        return nullptr;
    }
    std::deque<std::string> taken() {
        return {};
    }
    void write(const std::string&) {
    }
    void waitForLine() {
    }
};

#else

/// The socket, read and written by a thread of its own, so the game never waits for openSU.
class Link::Wire {
  public:
    /// Nothing when openSU did not start the port, or is gone.
    static std::unique_ptr<Wire> open() {
        const char* path = std::getenv(socketVariable);
        sockaddr_un address{};
        if (path == nullptr || *path == '\0' || std::strlen(path) >= sizeof(address.sun_path)) {
            return nullptr;
        }
        address.sun_family = AF_UNIX;
        std::memcpy(static_cast<char*>(address.sun_path), path, std::strlen(path) + 1);
        const int socket = ::socket(AF_UNIX, SOCK_STREAM, 0);
        if (socket < 0) {
            return nullptr;
        }
        std::array<int, 2> wake{-1, -1};
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): the sockets API asks for it
        if (::connect(socket, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0 ||
            ::pipe(wake.data()) != 0) {
            ::close(socket);
            return nullptr;
        }
        for (const int end : {socket, wake[0], wake[1]}) {
            ::fcntl(end, F_SETFD, FD_CLOEXEC);
            ::fcntl(end, F_SETFL, O_NONBLOCK);
        }
#ifdef SO_NOSIGPIPE
        const int on = 1;
        ::setsockopt(socket, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#endif
        return std::unique_ptr<Wire>{new Wire{socket, wake}};
    }

    ~Wire() {
        {
            const std::lock_guard lock{mutex_};
            leaving_ = true;
        }
        wakeUp();
        thread_.join();
        for (const int end : {socket_, wake_[0], wake_[1]}) {
            ::close(end);
        }
    }
    Wire(const Wire&) = delete;
    Wire& operator=(const Wire&) = delete;
    Wire(Wire&&) = delete;
    Wire& operator=(Wire&&) = delete;

    std::deque<std::string> taken() {
        const std::lock_guard lock{mutex_};
        return std::exchange(lines_, {});
    }

    void write(const std::string& line) {
        {
            const std::lock_guard lock{mutex_};
            if (over_) {
                return;
            }
            toWrite_ += line;
            toWrite_ += '\n';
        }
        wakeUp();
    }

    void waitForLine() {
        std::unique_lock lock{mutex_};
        arrived_.wait_for(lock, firstLineWait, [this] {
            return over_ || !lines_.empty();
        });
    }

  private:
    Wire(int socket, std::array<int, 2> wake)
        : socket_{socket}, wake_{wake}, thread_{[this] {
              work();
          }} {
    }

    void wakeUp() const {
        const char byte = 0;
        // A full pipe wakes the thread as well.
        [[maybe_unused]] const ssize_t written = ::write(wake_[1], &byte, 1);
    }

    /// Until openSU closes the socket or the port leaves.
    void work() {
        while (true) {
            bool writing = false;
            {
                const std::lock_guard lock{mutex_};
                if (leaving_) {
                    // The answers of the last frame still go out, as far as they fit.
                    send();
                    return;
                }
                writing = !toWrite_.empty();
            }
            std::array<pollfd, 2> ends{
                {{socket_, static_cast<short>(writing ? POLLIN | POLLOUT : POLLIN), 0},
                 {wake_[0], POLLIN, 0}}};
            if (::poll(ends.data(), ends.size(), -1) < 0 && errno != EINTR) {
                break;
            }
            drainWake();
            const std::lock_guard lock{mutex_};
            if (!send() || !receive()) {
                break;
            }
        }
        const std::lock_guard lock{mutex_};
        over_ = true;
        toWrite_.clear();
        arrived_.notify_all();
    }

    void drainWake() const {
        std::array<char, 64> bytes{};
        while (::read(wake_[0], bytes.data(), bytes.size()) > 0) {
        }
    }

    static bool later() {
        return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
    }

    /// False once the socket is closed.
    bool send() {
#ifdef MSG_NOSIGNAL
        constexpr int flags = MSG_NOSIGNAL;
#else
        constexpr int flags = 0;
#endif
        while (!toWrite_.empty()) {
            const ssize_t sent = ::send(socket_, toWrite_.data(), toWrite_.size(), flags);
            if (sent <= 0) {
                return sent < 0 && later();
            }
            toWrite_.erase(0, static_cast<std::size_t>(sent));
        }
        return true;
    }

    /// False once the socket is closed.
    bool receive() {
        std::array<char, 4096> bytes{};
        while (true) {
            const ssize_t count = ::recv(socket_, bytes.data(), bytes.size(), 0);
            if (count <= 0) {
                return count < 0 && later();
            }
            read_.append(bytes.data(), static_cast<std::size_t>(count));
            for (std::size_t end = read_.find('\n'); end != std::string::npos;
                 end = read_.find('\n')) {
                lines_.push_back(read_.substr(0, end));
                read_.erase(0, end + 1);
            }
            arrived_.notify_all();
        }
    }

    int socket_;
    std::array<int, 2> wake_;
    std::mutex mutex_;
    std::condition_variable arrived_;
    std::string read_;
    std::string toWrite_;
    std::deque<std::string> lines_;
    bool leaving_{false};
    bool over_{false};
    std::thread thread_;
};

#endif

Link::Link(Port port) : port_{std::move(port)}, wire_{Wire::open()} {
    if (wire_) {
        wire_->waitForLine();
    }
}

Link::~Link() = default;

void Link::poll() {
    if (!wire_) {
        return;
    }
    for (const std::string& line : wire_->taken()) {
        if (const std::optional<Json> answered = answer(port_, Json::parse(line, nullptr, false))) {
            wire_->write(answered->dump(-1, ' ', false, Json::error_handler_t::replace));
        }
    }
}

void Link::optionsChanged() {
    changed("options");
}

void Link::savesChanged() {
    changed("saves");
}

void Link::onlineChanged() {
    changed("online");
}

void Link::modsChanged() {
    changed("mods");
}

void Link::suspendDone(const std::string& refused) {
    ended("suspend", refused);
}

void Link::resumeDone(const std::string& refused) {
    ended("resume", refused);
}

void Link::ended(const char* what, const std::string& refused) {
    Json line{{"changed", what}};
    if (!refused.empty()) {
        line["refused"] = refused;
    }
    if (wire_) {
        wire_->write(line.dump());
    }
}

void Link::changed(const char* what) {
    if (wire_) {
        wire_->write(Json{{"changed", what}}.dump());
    }
}

} // namespace opensu::port
