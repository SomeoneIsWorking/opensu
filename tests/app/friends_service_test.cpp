// The friends session's owner, with a shell script for fumarole that answers as it does.
#include "app/friends_service.hpp"
#include "app/message_notices.hpp"
#include "app/preferences.hpp"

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
using Choice = opensu::settings::MessageNoticesChoice;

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
    '["unread"]') echo '{"event":"unread","friends":[{"id":"3","count":2},{"id":"9","count":1}]}';;
    '["read"'*) echo '{"event":"read"}'
      [ -e "$here/lose" ] && rm "$here/lose" && exit 1;;
    '["show"'*) echo '{"event":"shown","as":"away"}';;
  esac
done
)";

struct World {
    fs::path dir;
    std::vector<std::string> came;
    /// Hears each message too.
    std::function<void(const FriendsService::Friend&, const std::string&)> also;
    FriendsService service;
    FriendsService::Clock::time_point now{FriendsService::Clock::now()};

    World(const fs::path& root, const std::string& name)
        : dir{root / name},
          service{(dir / "fumarole").string(),
                  [this](const FriendsService::Friend& from, const std::string& text) {
                      came.push_back(from.name + ": " + text);
                      if (also) {
                          also(from, text);
                      }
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
    world.until(
        [&world] {
            return world.asked().back() == R"(["read","2","9"])";
        },
        "and the account's other devices are told up to which message");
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

void whatWaitsIsAskedOfSteam(const fs::path& root) {
    World world{root, "unread"};
    world.service.keep("");
    world.until(
        [&world] {
            return world.state().conversations.contains("3");
        },
        "what was sent before is known");
    expect(world.state().conversations.at("3").unread == 2 &&
               !world.state().conversations.contains("9"),
           "a friend's, and nobody else's");
    world.service.read("3");
    expect(world.state().conversations.at("3").unread == 2,
           "messages that are not here yet are not read");
}

void aNotifyingSessionComesBack(const fs::path& root) {
    World world{root, "again"};
    std::ofstream{world.dir / "lose"} << "";
    world.service.stay(true, "", world.now);
    world.until(
        [&world] {
            return !world.came.empty();
        },
        "messages come with no screen open");
    world.service.leave(world.now);
    world.service.service(world.now + FriendsService::lingers);
    expect(world.state().live, "closing the screens ends nothing");
    world.service.read("2");
    world.until(
        [&world] {
            return !world.state().live;
        },
        "the connection is lost");
    world.service.stay(true, "", world.now);
    expect(!world.state().asking, "it is not hammered");
    world.service.stay(true, "", world.now + FriendsService::retryFirst);
    world.until(
        [&world] {
            return world.state().live;
        },
        "and comes back by itself");
    world.service.stay(false, "", world.now);
    expect(!world.state().live && world.state().error.empty(), "turned off, it ends at once");
}

/// A friend's message as a card says it, read and told with `settings`; empty for no card.
struct Told {
    World world;
    opensu::app::Preferences preferences;
    bool watched{false};
    std::vector<std::string> cards;
    std::vector<std::string> dropped;
    opensu::app::MessageNotices notices;

    Told(const fs::path& root, const std::string& name, Choice choice)
        : world{root, name}, preferences{opensu::settings::Store{root / name / "settings.json"},
                                         [](const std::string&) {
                                         }},
          notices{preferences,
                  world.service,
                  {.show =
                       [this](const opensu::ui::Notice& notice) {
                           cards.push_back(notice.title + "|" + notice.text);
                       },
                   .drop =
                       [this](const std::string& subject) {
                           dropped.push_back(subject);
                       },
                   .reads =
                       [](const std::string&) {
                           return false;
                       },
                   .watched =
                       [this] {
                           return watched;
                       },
                   .picture =
                       [](const std::string&) {
                           return fs::path{};
                       },
                   .loading =
                       [](const std::string&) {
                           return false;
                       }}} {
        preferences.values().messageNotices = choice;
        world.also = [this](const FriendsService::Friend& from, const std::string& text) {
            notices.came(from, text);
        };
    }
    void hear() {
        world.service.stay(true, "", world.now);
        world.until(
            [this] {
                return !world.came.empty();
            },
            "a message came");
        notices.service();
    }
};

void aMessageIsTold(const fs::path& root) {
    Told text{root, "text", Choice::Text};
    text.hear();
    expect(text.cards == std::vector<std::string>{"Bo|hello"}, "who wrote, and what");
    expect(text.notices.newest().has_value(), "it waits for the player");
    text.world.service.read("2");
    text.notices.service();
    expect(!text.notices.newest() && text.dropped == std::vector<std::string>{"message/2"},
           "once read, wherever, nothing waits");

    Told name{root, "name", Choice::Name};
    name.hear();
    expect(name.cards == std::vector<std::string>{"Bo|"}, "a name alone when only that is wanted");

    Told off{root, "off", Choice::Off};
    off.hear();
    expect(off.cards.empty() && !off.notices.newest(), "nothing when it is off");

    Told quiet{root, "quiet", Choice::Text};
    quiet.preferences.values().doNotDisturb = true;
    quiet.hear();
    expect(quiet.cards.empty() && quiet.notices.newest().has_value(),
           "do not disturb shows nothing, and the message waits");

    Told watched{root, "watched", Choice::Text};
    watched.watched = true;
    watched.hear();
    expect(watched.cards.empty() && watched.notices.newest() &&
               watched.notices.newest()->text.empty(),
           "a guest watching sees neither card nor words");

    Told silenced{root, "silenced", Choice::Text};
    silenced.notices.silence("2", true);
    silenced.hear();
    expect(silenced.cards.empty() && !silenced.notices.newest(), "a silenced friend is not heard");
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
    whatWaitsIsAskedOfSteam(scratch.path());
    aNotifyingSessionComesBack(scratch.path());
    aMessageIsTold(scratch.path());
    aRefusalIsInThePlayersWords(scratch.path());
    return failures == 0 ? 0 : 1;
} catch (...) {
    return opensu::test::escaped();
}
