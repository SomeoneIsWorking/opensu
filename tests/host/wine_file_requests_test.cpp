// What a Windows game's request says on Wine's socket and what the game is told: each line of a
// request, the answers, a cancel, a game that leaves, lines that cannot be read, and the one queue
// made of two sources.
#include "wine_file_requests.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using host::FileRequest;
using host::FileRequests;
using test::expect;
using Kind = FileRequest::Kind;
using Lines = std::vector<std::string>;

/// The game's end of the socket.
class Game {
  public:
    explicit Game(const fs::path& socket) : descriptor_{::socket(AF_UNIX, SOCK_STREAM, 0)} {
        sockaddr_un address{};
        address.sun_family = AF_UNIX;
        socket.string().copy(address.sun_path, sizeof address.sun_path - 1);
        if (::connect(descriptor_, reinterpret_cast<const sockaddr*>(&address), sizeof address) !=
            0) {
            throw std::runtime_error{std::strerror(errno)};
        }
    }
    ~Game() {
        leave();
    }
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;
    Game(Game&&) = delete;
    Game& operator=(Game&&) = delete;

    void say(const Lines& lines) const {
        std::string text;
        for (const std::string& line : lines) {
            text += line + "\n";
        }
        expect(::send(descriptor_, text.data(), text.size(), MSG_NOSIGNAL) ==
                   static_cast<ssize_t>(text.size()),
               "the socket takes the request");
    }
    /// What openSU said since the last call.
    [[nodiscard]] std::string heard() const {
        std::string out(4096, '\0');
        const ssize_t got = ::recv(descriptor_, out.data(), out.size(), MSG_DONTWAIT);
        out.resize(got > 0 ? static_cast<std::size_t>(got) : 0);
        return out;
    }
    void leave() {
        if (descriptor_ >= 0) {
            ::close(descriptor_);
            descriptor_ = -1;
        }
    }

  private:
    int descriptor_;
};

/// Turns `requests` until `count` wait.
void await(FileRequests& requests, std::size_t count) {
    for (int turn = 0; turn < 2000; ++turn) {
        requests.service();
        if (requests.pending().size() == count) {
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
    throw std::runtime_error{"the requests never became " + std::to_string(count)};
}

void eachLineIsRead(const fs::path& socket) {
    const std::unique_ptr<FileRequests> requests = host::serveWineFileRequests(socket);
    expect(requests != nullptr && requests->environment(host::ProgramRuns::Here) ==
                                      Lines{"WINE_FILE_REQUESTS=" + socket.string()},
           "a game is told where to ask");
    expect((fs::status(socket).permissions() & fs::perms::all) ==
               (fs::perms::owner_read | fs::perms::owner_write),
           "only the player's programs can ask");

    const Game open{socket};
    open.say({"process=77", "request=open", "title=Pick 100%25%0Aof it", "folder=/games/a b",
              "several=1", "must-exist=1", "ask-create=1", "later=what", "filter=Saves",
              "pattern=*.sav", "pattern=slot?.dat", "extension=sav", "filter=All", "pattern=*",
              "selected=1", "end"});
    await(*requests, 1);
    const FileRequest& asked = requests->pending().front();
    expect(asked.kind == Kind::Open && asked.process == 77 && asked.title == "Pick 100% of it" &&
               asked.folder == "/games/a b",
           "who asks what, the title on one line");
    expect(asked.several && asked.mustExist && asked.asksCreate && !asked.asksReplace &&
               asked.windowsNames,
           "what the game allows");
    expect(asked.filters.size() == 2 && asked.filter == 1 && asked.filters[0].name == "Saves" &&
               asked.filters[0].extension == "sav" && asked.extension.empty(),
           "the filters, and the one it starts on");
    expect(asked.filters[0].accepts("/x/ONE.SAV") && asked.filters[0].accepts("/x/slot1.dat") &&
               !asked.filters[0].accepts("/x/slot12.dat") && asked.filters[1].accepts("/x/any"),
           "a filter's patterns, whatever the case");
    expect(open.heard() == "asking\n", "the game hears that the player is asked");
    requests->choose(asked.id, {.paths = {"/a/50%.sav", "/a/two\nlines"}, .filter = 0});
    expect(requests->pending().empty() &&
               open.heard() == "path=/a/50%25.sav\npath=/a/two%0Alines\nfilter=0\nchosen\n",
           "it gets the files");

    const Game save{socket};
    save.say({"request=save", "name=../slot", "extension=sav", "ask-replace=1", "end"});
    await(*requests, 1);
    expect(requests->pending().front().kind == Kind::Save &&
               requests->pending().front().name == "slot" &&
               requests->pending().front().extension == "sav" &&
               requests->pending().front().asksReplace && !requests->pending().front().mustExist,
           "a name to save under, without a folder in it");
    requests->cancel(requests->pending().front().id);
    expect(requests->pending().empty() && save.heard() == "asking\ncancelled\n",
           "it is told of a cancel");
}

void aGameThatLeaves(const fs::path& socket) {
    const std::unique_ptr<FileRequests> requests = host::serveWineFileRequests(socket);
    Game game{socket};
    game.say({"request=folder", "end"});
    await(*requests, 1);
    const std::uint64_t id = requests->pending().front().id;
    game.leave();
    await(*requests, 0);
    requests->choose(id, {.paths = {"/a"}});
}

void whatCannotBeRead(const fs::path& socket) {
    const std::unique_ptr<FileRequests> requests = host::serveWineFileRequests(socket);
    for (const Lines& bad : std::vector<Lines>{
             {"end"},
             {"request=printer"},
             {"hello"},
             {"request=open", "folder=not/whole"},
             {"request=open", "process=-4"},
             {"request=open", "process=me"},
             {"request=open", "pattern=*.txt"},
             {"request=open", "extension=a/b"},
             {"request=open", "name=a%00b"},
             {"request=open", "selected=4", "end"},
             {"request=open", "selected=-1"},
             Lines(5000, "title=again"),
         }) {
        const Game game{socket};
        game.say(bad);
        std::string heard;
        for (int turn = 0; turn < 2000 && heard.empty(); ++turn) {
            requests->service();
            heard = game.heard();
            std::this_thread::sleep_for(std::chrono::milliseconds{1});
        }
        expect(heard == "refused\n" && requests->pending().empty(), bad.back().c_str());
    }
    const Game good{socket};
    good.say({"request=folder", "end"});
    await(*requests, 1);
}

void oneQueueOfTwo(const fs::path& socket) {
    const fs::path other = socket.string() + "-other";
    std::vector<std::unique_ptr<FileRequests>> sources;
    sources.push_back(host::serveWineFileRequests(socket));
    sources.push_back(host::serveWineFileRequests(other));
    const std::unique_ptr<FileRequests> joined = host::joinFileRequests(std::move(sources));
    expect(joined->environment(host::ProgramRuns::Here).size() == 2, "a game is told of both");
    const Game second{other};
    second.say({"request=folder", "title=Early", "end"});
    await(*joined, 1);
    Game first{socket};
    first.say({"request=folder", "title=Late", "end"});
    await(*joined, 2);
    expect(joined->pending()[0].title == "Early" && joined->pending()[1].title == "Late" &&
               joined->pending()[0].id != joined->pending()[1].id,
           "in the order they came");
    joined->choose(joined->pending()[0].id, {.paths = {"/a"}});
    expect(second.heard() == "asking\npath=/a\nfilter=0\nchosen\n" && first.heard() == "asking\n",
           "each answer goes where its request came from");
    joined->service();
    expect(joined->pending().size() == 1, "an answered one does not come back");
    first.leave();
    await(*joined, 0);
}

} // namespace

int main() try {
    const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "wine_file_requests";
    fs::remove_all(root);
    eachLineIsRead(root / "files");
    aGameThatLeaves(root / "files");
    whatCannotBeRead(root / "files");
    oneQueueOfTwo(root / "files");
    fs::remove_all(root);
    std::printf("wine_file_requests: all checks passed\n");
    return 0;
} catch (...) {
    return test::escaped();
}
