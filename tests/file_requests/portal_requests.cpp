#include "requests.hpp"

#include <algorithm>
#include <cstring>
#include <sstream>
#include <stdexcept>
#include <utility>

#include <systemd/sd-bus.h>
#include <unistd.h>

#include "host/sd_bus.hpp"

namespace opensu::file_requests {
namespace {

using host::sdbus::Bus;
using host::sdbus::BusError;
using host::sdbus::Message;
using host::sdbus::Slot;

constexpr const char* portalName = "org.freedesktop.portal.Desktop";
constexpr const char* portalPath = "/org/freedesktop/portal/desktop";
constexpr const char* chooserInterface = "org.freedesktop.portal.FileChooser";
constexpr const char* requestInterface = "org.freedesktop.portal.Request";

/// The portal's answers to a request.
constexpr std::uint32_t responseChosen = 0;
constexpr std::uint32_t responseCancelled = 1;

void check(int code, const char* what) {
    if (code < 0) {
        throw std::runtime_error{std::string{what} + ": " + std::strerror(-code)};
    }
}

void appendPath(sd_bus_message* message, const char* key, const std::string& path) {
    check(sd_bus_message_open_container(message, 'e', "sv"), key);
    check(sd_bus_message_append(message, "s", key), key);
    check(sd_bus_message_open_container(message, 'v', "ay"), key);
    check(sd_bus_message_append_array(message, 'y', path.c_str(), path.size() + 1), key);
    check(sd_bus_message_close_container(message), key);
    check(sd_bus_message_close_container(message), key);
}

const char* methodOf(Kind kind) {
    switch (kind) {
    case Kind::Save:
        return "SaveFile";
    case Kind::SaveFiles:
        return "SaveFiles";
    case Kind::Open:
    case Kind::Folder:
        break;
    }
    return "OpenFile";
}

class PortalRequests final : public Requests {
  public:
    explicit PortalRequests(const RequestOptions& options) : options_{options} {
        sd_bus* opened = nullptr;
        check(sd_bus_open_user(&opened), "the session bus cannot be reached");
        bus_.reset(opened);
    }

    void ask(int request) override {
        const std::string token = "opensu_test_" + std::to_string(request);
        auto call = std::make_unique<Call>();
        call->owner = this;
        call->request = request;
        call->path = pathOf(token);
        sd_bus_slot* slot = nullptr;
        check(sd_bus_match_signal(bus_.get(), &slot, portalName, call->path.c_str(),
                                  requestInterface, "Response", answered, call.get()),
              "cannot wait for the answer");
        call->slot.reset(slot);

        sd_bus_message* made = nullptr;
        check(sd_bus_message_new_method_call(bus_.get(), &made, portalName, portalPath,
                                             chooserInterface, methodOf(options_.kind)),
              "cannot make the call");
        const Message message{made};
        check(sd_bus_message_append(made, "ss", "", options_.title.c_str()), "title");
        appendOptions(made, token);
        BusError error;
        const int code = sd_bus_call(bus_.get(), made, 0, error.get(), nullptr);
        if (code < 0) {
            answers_.push_back({.request = request,
                                .response = Answer::Response::Failed,
                                .paths = {},
                                .filter = {},
                                .failure = error.text(code)});
            return;
        }
        calls_.push_back(std::move(call));
    }

    std::vector<Answer> take() override {
        while (sd_bus_process(bus_.get(), nullptr) > 0) {
        }
        return std::exchange(answers_, {});
    }

    void withdraw() override {
        for (const std::unique_ptr<Call>& call : calls_) {
            if (call->over) {
                continue;
            }
            BusError error;
            const int code =
                sd_bus_call_method(bus_.get(), portalName, call->path.c_str(), requestInterface,
                                   "Close", error.get(), nullptr, "");
            call->over = true;
            answers_.push_back(
                {.request = call->request,
                 .response = code < 0 ? Answer::Response::Failed : Answer::Response::Withdrawn,
                 .paths = {},
                 .filter = {},
                 .failure = code < 0 ? error.text(code) : std::string{}});
        }
    }

  private:
    struct Call {
        PortalRequests* owner{};
        int request{};
        std::string path;
        Slot slot;
        bool over{false};
    };

    /// The request object the portal makes for `token`.
    [[nodiscard]] std::string pathOf(const std::string& token) const {
        const char* unique = nullptr;
        check(sd_bus_get_unique_name(bus_.get(), &unique), "no name on the bus");
        std::string sender{unique + 1};
        std::ranges::replace(sender, '.', '_');
        return std::string{portalPath} + "/request/" + sender + "/" + token;
    }

    void appendOptions(sd_bus_message* message, const std::string& token) const {
        check(sd_bus_message_open_container(message, 'a', "{sv}"), "options");
        check(sd_bus_message_append(message, "{sv}", "handle_token", "s", token.c_str()), "token");
        if (!options_.accept.empty()) {
            check(sd_bus_message_append(message, "{sv}", "accept_label", "s",
                                        options_.accept.c_str()),
                  "accept_label");
        }
        if (options_.multiple) {
            check(sd_bus_message_append(message, "{sv}", "multiple", "b", 1), "multiple");
        }
        if (options_.kind == Kind::Folder) {
            check(sd_bus_message_append(message, "{sv}", "directory", "b", 1), "directory");
        }
        if (!options_.start.empty()) {
            appendPath(message, "current_folder", options_.start);
        }
        if (options_.kind == Kind::Save && !options_.names.empty()) {
            check(sd_bus_message_append(message, "{sv}", "current_name", "s",
                                        options_.names.front().c_str()),
                  "current_name");
        }
        if (options_.kind == Kind::SaveFiles) {
            appendNames(message);
        } else if (!options_.filters.empty()) {
            appendFilters(message);
        }
        check(sd_bus_message_close_container(message), "options");
    }

    void appendNames(sd_bus_message* message) const {
        check(sd_bus_message_open_container(message, 'e', "sv"), "files");
        check(sd_bus_message_append(message, "s", "files"), "files");
        check(sd_bus_message_open_container(message, 'v', "aay"), "files");
        check(sd_bus_message_open_container(message, 'a', "ay"), "files");
        for (const std::string& name : options_.names) {
            check(sd_bus_message_append_array(message, 'y', name.c_str(), name.size() + 1),
                  "files");
        }
        check(sd_bus_message_close_container(message), "files");
        check(sd_bus_message_close_container(message), "files");
        check(sd_bus_message_close_container(message), "files");
    }

    void appendFilters(sd_bus_message* message) const {
        check(sd_bus_message_open_container(message, 'e', "sv"), "filters");
        check(sd_bus_message_append(message, "s", "filters"), "filters");
        check(sd_bus_message_open_container(message, 'v', "a(sa(us))"), "filters");
        check(sd_bus_message_open_container(message, 'a', "(sa(us))"), "filters");
        for (const Filter& filter : options_.filters) {
            check(sd_bus_message_open_container(message, 'r', "sa(us)"), "filters");
            check(sd_bus_message_append(message, "s", filter.name.c_str()), "filters");
            check(sd_bus_message_open_container(message, 'a', "(us)"), "filters");
            std::istringstream endings{filter.endings};
            for (std::string ending; std::getline(endings, ending, ';');) {
                const std::string glob = ending == "*" ? ending : "*." + ending;
                check(sd_bus_message_append(message, "(us)", 0U, glob.c_str()), "filters");
            }
            check(sd_bus_message_close_container(message), "filters");
            check(sd_bus_message_close_container(message), "filters");
        }
        check(sd_bus_message_close_container(message), "filters");
        check(sd_bus_message_close_container(message), "filters");
        check(sd_bus_message_close_container(message), "filters");
    }

    static int answered(sd_bus_message* message, void* userdata, sd_bus_error* /*error*/) {
        Call& call = *static_cast<Call*>(userdata);
        if (call.over) {
            return 0;
        }
        call.over = true;
        Answer answer{.request = call.request, .paths = {}, .filter = {}, .failure = {}};
        std::uint32_t response = 0;
        if (sd_bus_message_read(message, "u", &response) < 0) {
            answer.failure = "unreadable answer";
        } else if (response == responseChosen) {
            answer.response = Answer::Response::Chosen;
            readResults(message, answer);
        } else if (response == responseCancelled) {
            answer.response = Answer::Response::Cancelled;
        } else {
            answer.failure = "the portal ended the request (" + std::to_string(response) + ")";
        }
        call.owner->answers_.push_back(std::move(answer));
        return 0;
    }

    static void readResults(sd_bus_message* message, Answer& answer) {
        if (sd_bus_message_enter_container(message, 'a', "{sv}") <= 0) {
            return;
        }
        while (sd_bus_message_enter_container(message, 'e', "sv") > 0) {
            const char* key = nullptr;
            check(sd_bus_message_read(message, "s", &key), "results");
            if (std::string_view{key} == "uris") {
                check(sd_bus_message_enter_container(message, 'v', "as"), "uris");
                check(sd_bus_message_enter_container(message, 'a', "s"), "uris");
                for (const char* uri = nullptr; sd_bus_message_read(message, "s", &uri) > 0;) {
                    answer.paths.emplace_back(uri);
                }
                check(sd_bus_message_exit_container(message), "uris");
                check(sd_bus_message_exit_container(message), "uris");
            } else if (std::string_view{key} == "current_filter") {
                const char* name = nullptr;
                check(sd_bus_message_enter_container(message, 'v', "(sa(us))"), "filter");
                check(sd_bus_message_enter_container(message, 'r', "sa(us)"), "filter");
                check(sd_bus_message_read(message, "s", &name), "filter");
                answer.filter = name;
                check(sd_bus_message_skip(message, "a(us)"), "filter");
                check(sd_bus_message_exit_container(message), "filter");
                check(sd_bus_message_exit_container(message), "filter");
            } else {
                check(sd_bus_message_skip(message, "v"), "results");
            }
            check(sd_bus_message_exit_container(message), "results");
        }
    }

    const RequestOptions& options_;
    std::vector<Answer> answers_;
    Bus bus_;
    /// After the bus, whose slots they hold.
    std::vector<std::unique_ptr<Call>> calls_;
};

} // namespace

std::unique_ptr<Requests> portalRequests(const RequestOptions& options) {
    return std::make_unique<PortalRequests>(options);
}

} // namespace opensu::file_requests
