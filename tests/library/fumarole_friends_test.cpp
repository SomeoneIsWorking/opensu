// `fumarole friends session`'s lines as fumarole's docs/friends.md writes them.
#include "library/fumarole_friends.hpp"

#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "support/test_main.hpp"

namespace {

namespace friends = opensu::library::fumarole::friends;

int failures = 0;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAILED: %s\n", what);
        ++failures;
    }
}

template <typename T> std::optional<T> read(const char* line) {
    const std::optional<friends::Event> event = friends::parseEvent(line);
    if (!event || !std::holds_alternative<T>(*event)) {
        return std::nullopt;
    }
    return std::get<T>(*event);
}

void friendsAreRead() {
    const auto listed = read<friends::Listed>(
        R"({"event":"friends","friends":[
            {"id":"76561190000000001","name":"Ada","avatar":"https://example.invalid/a",
             "state":"away","playing":true,"app_id":480,"game":"Spacewar","doing":"In a lobby",
             "join":["+connect_lobby","7"],"last_seen":5},
            {"id":"76561190000000002","name":"Bo","state":"offline"}]})");
    if (!listed || listed->friends.size() != 2) {
        expect(false, "both friends are read");
        return;
    }
    const friends::Friend& ada = listed->friends[0];
    expect(ada.id == "76561190000000001" && ada.name == "Ada" &&
               ada.avatar == "https://example.invalid/a" && ada.state == friends::State::Away &&
               ada.playing && ada.app == 480 && ada.game == "Spacewar" &&
               ada.doing == "In a lobby" && ada.lastSeen == 5 &&
               ada.join == std::vector<std::string>{"+connect_lobby", "7"},
           "all of a friend is read");
    const friends::Friend& bo = listed->friends[1];
    expect(bo.state == friends::State::Offline && !bo.playing && bo.join.empty(),
           "what is missing is empty");
}

void changesAndMessagesAreRead() {
    const auto changed = read<friends::Changed>(R"({"event":"friend","id":"1","state":"busy"})");
    expect(changed && changed->who.state == friends::State::Busy, "a change");
    const auto gone = read<friends::Gone>(R"({"event":"gone","id":"1"})");
    expect(gone && gone->id == "1", "a friend who left");
    const auto recent = read<friends::Recent>(
        R"({"event":"messages","id":"1","messages":[{"id":"1","mine":true,"time":9,"ordinal":2,"text":"hi"}]})");
    expect(recent && recent->id == "1" &&
               recent->messages == std::vector<friends::Message>{{"1", true, 9, 2, "hi"}},
           "the recent messages");
    const auto came = read<friends::Arrived>(R"({"event":"message","id":"1","text":"yo"})");
    expect(came && came->message.text == "yo" && !came->message.mine, "a message that came");
    expect(read<friends::Sent>(R"({"event":"sent","id":"1","mine":true,"text":"x"})").has_value() &&
               read<friends::Shown>(R"({"event":"shown","as":"away"})").has_value(),
           "answers");
    const auto unread =
        read<friends::Unread>(R"({"event":"unread","friends":[{"id":"1","count":3}]})");
    expect(unread && unread->friends == std::vector<friends::Unread::From>{{"1", 3}},
           "what waits to be read");
    const auto seen = read<friends::Seen>(R"({"event":"seen","id":"1"})");
    expect(seen && seen->id == "1" && read<friends::Read>(R"({"event":"read"})").has_value(),
           "what was read, here and elsewhere");
    expect(!friends::parseEvent("garbage") && !friends::parseEvent(R"({"event":"other"})"),
           "anything else is nothing");
}

void theFirstShowingIsInvisible() {
    expect(friends::showingOf("") == "invisible" && friends::showingOf("nonsense") == "invisible" &&
               friends::showingOf("away") == "away",
           "nobody is told anything until the player chooses");
}

} // namespace

int main() try {
    friendsAreRead();
    changesAndMessagesAreRead();
    theFirstShowingIsInvisible();
    return failures == 0 ? 0 : 1;
} catch (...) {
    return opensu::test::escaped();
}
