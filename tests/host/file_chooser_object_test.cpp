// What the desktop portal asks openSU's file chooser object, over a connection of the test's own
// with no bus between: each kind of request as it reaches the picker, each answer as the portal
// reads it, and a request taken back, one whose program left and an odd one.
#include "file_chooser_object.hpp"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

#include <sys/socket.h>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using host::FileRequest;
using test::expect;
using Kind = FileRequest::Kind;

constexpr const char* handle = "/org/freedesktop/portal/desktop/request/1_42/token";
constexpr launch::ProcessId askingProcess = 4242;

int ok(int code) {
    if (code < 0) {
        throw std::runtime_error{std::strerror(-code)};
    }
    return code;
}

/// What came back for one call.
struct Reply {
    bool arrived{false};
    bool failed{false};
    std::uint32_t response{};
    std::vector<std::string> uris;
    std::string filter;
};

int takeReply(sd_bus_message* message, void* into, sd_bus_error* /*error*/) {
    auto& reply = *static_cast<Reply*>(into);
    reply.arrived = true;
    if (sd_bus_message_is_method_error(message, nullptr) != 0) {
        reply.failed = true;
        return 0;
    }
    if (sd_bus_message_has_signature(message, "ua{sv}") == 0) {
        return 0;
    }
    ok(sd_bus_message_read(message, "u", &reply.response));
    ok(sd_bus_message_enter_container(message, 'a', "{sv}"));
    while (ok(sd_bus_message_enter_container(message, 'e', "sv")) > 0) {
        const char* key = nullptr;
        ok(sd_bus_message_read(message, "s", &key));
        if (std::strcmp(key, "uris") == 0) {
            ok(sd_bus_message_enter_container(message, 'v', "as"));
            ok(sd_bus_message_enter_container(message, 'a', "s"));
            const char* uri = nullptr;
            while (ok(sd_bus_message_read(message, "s", &uri)) > 0) {
                reply.uris.emplace_back(uri);
            }
            ok(sd_bus_message_exit_container(message));
            ok(sd_bus_message_exit_container(message));
        } else if (std::strcmp(key, "current_filter") == 0) {
            ok(sd_bus_message_enter_container(message, 'v', "(sa(us))"));
            ok(sd_bus_message_enter_container(message, 'r', "sa(us)"));
            const char* name = nullptr;
            ok(sd_bus_message_read(message, "s", &name));
            reply.filter = name;
            ok(sd_bus_message_skip(message, "a(us)"));
            ok(sd_bus_message_exit_container(message));
            ok(sd_bus_message_exit_container(message));
        } else {
            ok(sd_bus_message_skip(message, "v"));
        }
        ok(sd_bus_message_exit_container(message));
    }
    return 0;
}

/// One end of a connection with no bus between.
host::sdbus::Bus endOn(int socket, bool server) {
    sd_bus* made = nullptr;
    ok(sd_bus_new(&made));
    host::sdbus::Bus bus{made};
    ok(sd_bus_set_fd(made, socket, socket));
    ok(sd_bus_set_anonymous(made, 1));
    if (server) {
        sd_id128_t id{};
        ok(sd_id128_randomize(&id));
        ok(sd_bus_set_server(made, 1, id));
    }
    ok(sd_bus_start(made));
    return bus;
}

/// The portal on one end and the object on the other.
class Rig {
  public:
    explicit Rig(const fs::path& data, host::FileAsker asker = host::FileAsker::Portal) {
        int sockets[2]{};
        ok(socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0, sockets));
        server_ = endOn(sockets[0], true);
        portal_ = endOn(sockets[1], false);
        object_ = std::make_unique<host::FileChooserObject>(
            server_.get(), asker, host::MimeTypes{{data}}, [this](const std::string& name) {
                asker_ = name;
                return askingProcess;
            });
    }

    /// Calls `method` with the options `options` writes.
    void call(const char* method, Reply& reply, const std::function<void(sd_bus_message*)>& options,
              const char* path = handle) {
        sd_bus_message* made = nullptr;
        ok(sd_bus_message_new_method_call(portal_.get(), &made, nullptr,
                                          "/org/freedesktop/portal/desktop",
                                          "org.freedesktop.impl.portal.FileChooser", method));
        const host::sdbus::Message message{made};
        ok(sd_bus_message_append(made, "osss", path, "", "", "Pick one"));
        ok(sd_bus_message_open_container(made, 'a', "{sv}"));
        options(made);
        ok(sd_bus_message_close_container(made));
        ok(sd_bus_call_async(portal_.get(), nullptr, made, takeReply, &reply, 0));
        settle();
    }
    /// Asks as program :1.42 of process 777 does itself, over the game bus; `response` gets the
    /// answer.
    void ask(Reply& reply, Reply& response) {
        sd_bus_slot* slot = nullptr;
        ok(sd_bus_match_signal(portal_.get(), &slot, nullptr, handle,
                               "org.freedesktop.portal.Request", "Response", takeReply, &response));
        answers_.reset(slot);
        sd_bus_message* made = nullptr;
        ok(sd_bus_message_new_method_call(portal_.get(), &made, nullptr,
                                          "/client/777/org/freedesktop/portal/desktop",
                                          "org.freedesktop.portal.FileChooser", "OpenFile"));
        const host::sdbus::Message message{made};
        ok(sd_bus_message_set_sender(made, ":1.42"));
        ok(sd_bus_message_append(made, "ssa{sv}", "", "Pick one", 2, "handle_token", "s", "token",
                                 "directory", "b", 1));
        ok(sd_bus_call_async(portal_.get(), nullptr, made, takeReply, &reply, 0));
        settle();
    }
    void close(Reply& reply) {
        ok(sd_bus_call_method_async(portal_.get(), nullptr, nullptr, handle,
                                    "org.freedesktop.impl.portal.Request", "Close", takeReply,
                                    &reply, ""));
        settle();
    }
    /// Passes messages both ways until neither end has more.
    void settle() {
        for (int quiet = 0; quiet < 3;) {
            const bool moved = ok(sd_bus_process(portal_.get(), nullptr)) > 0;
            quiet = ok(sd_bus_process(server_.get(), nullptr)) > 0 || moved ? 0 : quiet + 1;
        }
    }

    [[nodiscard]] host::FileChooserObject& object() {
        return *object_;
    }
    [[nodiscard]] const std::vector<FileRequest>& pending() const {
        return object_->pending();
    }
    [[nodiscard]] const std::string& asker() const {
        return asker_;
    }

  private:
    host::sdbus::Bus server_;
    host::sdbus::Bus portal_;
    std::string asker_;
    host::sdbus::Slot answers_;
    std::unique_ptr<host::FileChooserObject> object_;
};

void addBytes(sd_bus_message* message, const char* key, const std::string& path) {
    ok(sd_bus_message_open_container(message, 'e', "sv"));
    ok(sd_bus_message_append(message, "s", key));
    ok(sd_bus_message_open_container(message, 'v', "ay"));
    ok(sd_bus_message_append_array(message, 'y', path.c_str(), path.size() + 1));
    ok(sd_bus_message_close_container(message));
    ok(sd_bus_message_close_container(message));
}

void filesWithFilters(const fs::path& data) {
    Rig rig{data};
    Reply reply;
    rig.call("OpenFile", reply, [](sd_bus_message* message) {
        ok(sd_bus_message_append(message, "{sv}", "multiple", "b", 1));
        ok(sd_bus_message_append(message, "{sv}", "modal", "b", 1));
        ok(sd_bus_message_append(message, "{sv}", "filters", "a(sa(us))", 2, "Pictures", 1, 1U,
                                 "image/*", "Text", 1, 0U, "*.txt"));
        ok(sd_bus_message_append(message, "{sv}", "current_filter", "(sa(us))", "Text", 1, 0U,
                                 "*.txt"));
        addBytes(message, "current_folder", "/home/player/My files");
    });
    expect(rig.pending().size() == 1 && !reply.arrived, "the request waits for the player");
    const FileRequest request = rig.pending().front();
    expect(request.kind == Kind::Open && request.several && request.title == "Pick one",
           "several files, under the program's title");
    expect(request.folder == "/home/player/My files", "it starts where the program said");
    expect(rig.asker() == ":1.42" && request.process == askingProcess, "the asker is known");
    expect(request.filters.size() == 2 && request.filter == 1, "on the filter it named");
    expect(request.filters[0].accepts("/a/Beach.PNG") && !request.filters[0].accepts("/a/b.txt"),
           "a type means its file names, whatever the case");
    expect(request.filters[1].accepts("/a/b.TXT"), "a pattern ignores case");
    rig.object().choose(request.id, {.paths = {"/a/50% off.png", "/a/ü.png"}, .filter = 0});
    rig.settle();
    expect(reply.arrived && reply.response == 0 && reply.filter == "Pictures",
           "the program hears the filter it was left on");
    expect(reply.uris ==
               std::vector<std::string>{"file:///a/50%25%20off.png", "file:///a/%C3%BC.png"},
           "the files go back as addresses");
    expect(rig.pending().empty(), "an answered request is gone");
}

void foldersAndCancel(const fs::path& data) {
    Rig rig{data};
    Reply reply;
    rig.call("OpenFile", reply, [](sd_bus_message* message) {
        ok(sd_bus_message_append(message, "{sv}", "directory", "b", 1));
    });
    expect(rig.pending().size() == 1 && rig.pending().front().kind == Kind::Folder,
           "a folder is asked for");
    rig.object().cancel(rig.pending().front().id);
    rig.settle();
    expect(reply.arrived && reply.response == 1 && reply.uris.empty(), "cancel answers cancel");
}

void askedByTheProgramItself(const fs::path& data) {
    Rig rig{data, host::FileAsker::Program};
    Reply reply;
    Reply response;
    rig.ask(reply, response);
    expect(reply.arrived && !reply.failed && !response.arrived,
           "the program hears at once that its request is taken");
    expect(rig.pending().size() == 1 && rig.pending().front().kind == Kind::Folder &&
               rig.pending().front().title == "Pick one" && rig.pending().front().process == 777,
           "its request, from the process the game bus names");
    rig.object().choose(rig.pending().front().id, {.paths = {"/roms"}});
    rig.settle();
    expect(response.arrived && response.response == 0 &&
               response.uris == std::vector<std::string>{"file:///roms"},
           "the folder reaches it on the object it named");
}

void namesToSaveUnder(const fs::path& data) {
    Rig rig{data};
    Reply one;
    rig.call("SaveFile", one, [](sd_bus_message* message) {
        ok(sd_bus_message_append(message, "{sv}", "current_name", "s", "../../letter.txt"));
    });
    expect(rig.pending().front().kind == Kind::Save && rig.pending().front().name == "letter.txt",
           "a proposed name never leads out of the folder");
    Reply many;
    rig.call(
        "SaveFiles", many,
        [](sd_bus_message* message) {
            ok(sd_bus_message_open_container(message, 'e', "sv"));
            ok(sd_bus_message_append(message, "s", "files"));
            ok(sd_bus_message_open_container(message, 'v', "aay"));
            ok(sd_bus_message_open_container(message, 'a', "ay"));
            for (const char* name : {"one.txt", "/etc/two.txt", ".."}) {
                ok(sd_bus_message_append_array(message, 'y', name, std::strlen(name) + 1));
            }
            ok(sd_bus_message_close_container(message));
            ok(sd_bus_message_close_container(message));
            ok(sd_bus_message_close_container(message));
        },
        "/org/freedesktop/portal/desktop/request/1_43/token");
    expect(rig.pending().size() == 2, "the second waits behind the first");
    expect(rig.pending()[1].kind == Kind::SaveInto &&
               rig.pending()[1].names == std::vector<std::string>{"one.txt", "two.txt"},
           "several files are named without their folders");
    rig.object().left(":1.43");
    rig.settle();
    expect(rig.pending().size() == 1 && many.arrived && many.response == 2 && !one.arrived,
           "a program that left takes its own request alone");
}

void takenBack(const fs::path& data) {
    Rig rig{data};
    Reply reply;
    rig.call("OpenFile", reply, [](sd_bus_message* /*message*/) {
    });
    const std::uint64_t id = rig.pending().front().id;
    Reply closed;
    rig.close(closed);
    expect(closed.arrived && !closed.failed && rig.pending().empty(), "Close ends the request");
    expect(reply.arrived && reply.response == 2, "which says it ended");
    rig.object().choose(id, {.paths = {"/a"}});
    rig.settle();
    expect(rig.pending().empty(), "a late answer goes nowhere");
}

void optionOfTheWrongType(const fs::path& data) {
    Rig rig{data};
    Reply reply;
    rig.call("OpenFile", reply, [](sd_bus_message* message) {
        ok(sd_bus_message_append(message, "{sv}", "multiple", "s", "yes"));
        ok(sd_bus_message_append(message, "{sv}", "filters", "a(sa(us))", 0));
    });
    expect(rig.pending().size() == 1 && !rig.pending().front().several,
           "an option of the wrong type counts as not given");
}

void addressesAndAskers() {
    expect(host::askerOf(handle) == ":1.42" && host::askerOf("/elsewhere").empty(),
           "the asker is read from the request's address");
    expect(host::fileUri("/") == "file:///" && host::fileUri("/a b/c#1") == "file:///a%20b/c%231",
           "a path is spelt as an address");
}

} // namespace

int main() try {
    const fs::path data = fs::path{OPENSU_TEST_SCRATCH} / "file_chooser_object";
    fs::remove_all(data);
    fs::create_directories(data / "mime");
    std::ofstream{data / "mime" / "globs2"} << "# types\n50:image/png:*.png\n50:image/jpeg:*.jpg\n"
                                               "50:text/plain:*.txt:cs\n";
    filesWithFilters(data);
    foldersAndCancel(data);
    askedByTheProgramItself(data);
    namesToSaveUnder(data);
    takenBack(data);
    optionOfTheWrongType(data);
    addressesAndAskers();
    host::MimeTypes types{{data}};
    expect(types.patternsOf("text/plain") == std::vector<std::string>{"*.txt"} &&
               types.patternsOf("image/*").size() == 2 && types.patternsOf("audio/ogg").empty(),
           "the system's list says what a type's files are called");
    fs::remove_all(data);
    std::printf("file_chooser_object: all checks passed\n");
    return 0;
} catch (...) {
    return test::escaped();
}
