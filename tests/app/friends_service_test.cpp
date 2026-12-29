// The friends session's owner, with a shell script for fumarole that answers as it does.
#include "app/friends_service.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "library/fumarole_installs.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::app::FriendsService;

int failures = 0;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAILED: %s\n", what);
        ++failures;
    }
}

constexpr const char* fumarole = R"(#!/bin/sh
here=$(dirname "$0")
echo "$*" >> "$here/asked"
[ -e "$here/refuse" ] && exit 75
while IFS= read -r line; do
  echo "$line" >> "$here/asked"
  case "$line" in
    '["list"]') echo '{"event":"friends","friends":[{"id":"1","name":"zed","state":"offline"},{"id":"2","name":"Bo","state":"online"},{"id":"3","name":"ada","state":"online"}]}'
      echo '{"event":"friend","id":"1","name":"zed","state":"online","playing":true,"app_id":7,"game":"G"}'
      echo '{"event":"message","id":"2","mine":false,"time":5,"ordinal":0,"text":"hello"}';;
    '["messages","2"]') echo '{"event":"messages","id":"2","messages":[{"id":"2","mine":true,"time":1,"ordinal":0,"text":"old"},{"id":"2","time":5,"ordinal":0,"text":"hello"}]}';;
    '["messages"'*) echo '{"event":"error","message":"Steam gave no messages"}';;
    '["send","3"'*) echo '{"event":"error","message":"no"}';;
    '["send"'*) echo '{"event":"sent","id":"2","mine":true,"time":9,"ordinal":0,"text":"hi"}';;
    '["show"'*) echo '{"event":"shown","as":"away"}';;
  esac
done
)";

struct World {
    fs::path dir;
    std::vector<std::string> came;
    FriendsService service;
    FriendsService::Clock::time_point now{FriendsService::Clock::now()};

    World(const fs::path& root, const std::string& name)
        : dir{root / name},
          service{(dir / "fumarole").string(),
                  [this](const FriendsService::Friend& from, const std::string& text) {
                      came.push_back(from.name + ": " + text);
                  }} {
        fs::create_directories(dir);
        std::ofstream{dir / "fumarole"} << fumarole;
        fs::permissions(dir / "fumarole", fs::perms::owner_all);
    }
    const FriendsService::State& state() const {
        return service.state().get();
    }
    void until(const std::function<bool()>& done, const char* what) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds{20};
        while (!done() && std::chrono::steady_clock::now() < end) {
            service.service(now);
            std::this_thread::sleep_for(std::chrono::milliseconds{5});
        }
        expect(done(), what);
    }
    std::vector<std::string> asked() const {
        std::ifstream in{dir / "asked"};
        std::vector<std::string> all;
        for (std::string line; std::getline(in, line);) {
            all.push_back(line);
        }
        return all;
    }
};

void theListFollowsSteam(const fs::path& root) {
    World world{root, "list"};
    world.service.keep("");
    expect(world.state().asking, "Steam is asked");
    world.until(
        [&world] {
            return !world.came.empty();
        },
        "the list and what follows it came");
    const std::vector<FriendsService::Friend>& all = world.state().friends;
    expect(world.state().live && all.size() == 3 && all[0].name == "zed" && all[1].name == "ada" &&
               all[2].name == "Bo",
           "the one now in a game first, then by name");
    expect(world.asked().front() == "friends session --as invisible",
           "shown to nobody until chosen");
    expect(world.came == std::vector<std::string>{"Bo: hello"} &&
               world.state().conversations.at("2").unread == 1,
           "a message is told and waits to be read");
}

void aConversation(const fs::path& root) {
    World world{root, "talk"};
    world.service.keep("online");
    world.until(
        [&world] {
            return !world.came.empty();
        },
        "a message came");
    world.service.load("2");
    world.service.load("3");
    world.service.show("away");
    world.service.send("2", "hi");
    world.until(
        [&world] {
            return world.state().conversations.at("2").messages.size() == 3;
        },
        "the recent messages and the one sent");
    const FriendsService::Conversation& with = world.state().conversations.at("2");
    expect(with.messages[0].text == "hi" && with.messages[1].text == "hello" &&
               with.messages[2].text == "old" && with.outgoing.empty() && !with.loading,
           "newest first, each once, and none still on its way");
    expect(world.state().conversations.at("3").error == "Steam did not send the messages.",
           "a failure is said where it belongs");
    world.service.read("2");
    expect(world.state().conversations.at("2").unread == 0, "read");
}

void aMessageSteamDidNotTake(const fs::path& root) {
    World world{root, "lost"};
    world.service.keep("");
    world.until(
        [&world] {
            return world.state().live;
        },
        "the list is here");
    world.service.send("3", "lost");
    const auto lost = [&world] {
        return world.state().conversations.at("3").outgoing.at(0);
    };
    world.until(
        [&lost] {
            return lost().failed;
        },
        "it says so");
    expect(lost().text == "lost", "its words are still there");
    world.service.resend("3", lost().key);
    expect(world.state().conversations.at("3").outgoing.size() == 1 && !lost().failed,
           "and go out again, once");
}

void theSessionStaysAWhile(const fs::path& root) {
    World world{root, "stay"};
    world.service.keep("");
    world.until(
        [&world] {
            return world.state().live;
        },
        "the list is here");
    world.service.leave(world.now);
    world.now += FriendsService::lingers - std::chrono::minutes{1};
    world.service.service(world.now);
    world.service.keep("");
    world.service.service(world.now + FriendsService::lingers);
    expect(world.state().live, "going back keeps the session");
    world.service.leave(world.now);
    world.service.service(world.now + FriendsService::lingers);
    expect(!world.state().live && world.state().error.empty(), "later it ends without a word");
    std::size_t starts = 0;
    for (const std::string& line : world.asked()) {
        starts += line.starts_with("friends session") ? 1 : 0;
    }
    expect(starts == 1, "one sign-in");
}

void aRefusalIsInThePlayersWords(const fs::path& root) {
    World world{root, "refused"};
    std::ofstream{world.dir / "refuse"} << "";
    world.service.keep("");
    world.until(
        [&world] {
            return !world.state().error.empty();
        },
        "the session ended");
    expect(world.state().error == opensu::library::fumarole::signInsRefusedWords &&
               !world.state().asking,
           "Steam's refusal");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "friends"};
    theListFollowsSteam(scratch.path());
    aConversation(scratch.path());
    aMessageSteamDidNotTake(scratch.path());
    theSessionStaysAWhile(scratch.path());
    aRefusalIsInThePlayersWords(scratch.path());
    return failures == 0 ? 0 : 1;
} catch (...) {
    return opensu::test::escaped();
}
