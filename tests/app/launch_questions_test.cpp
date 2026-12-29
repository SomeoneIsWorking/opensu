// A launch's question passed to the openSU the game is started for, and its answer back: a host and
// a guest side, the LAN between them a pair of calls.
#include "launch_questions.hpp"
#include "support/test_main.hpp"

#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>

namespace {

using opensu::app::LaunchMailbox;
using opensu::app::LaunchQuestions;
using opensu::lan::Peer;
namespace wire = opensu::lan::wire;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

LaunchMailbox::Question asked() {
    return {
        .gameId = "steam:1",
        .title = "A game",
        .asked = {.request = "route",
                  .text = "How should A game start?",
                  .answers = {{.label = "Play", .value = "0"}, {.label = "Settings", .value = "1"}},
                  .keeps = true}};
}

struct Pair {
    LaunchMailbox hostBox;
    LaunchMailbox guestBox;
    std::string refusal;
    LaunchQuestions host;
    LaunchQuestions guest;

    Pair()
        : host{hostBox,
               {.pass =
                    [this](const std::string&, const wire::LaunchQuestion& question,
                           const std::function<void(std::string)>& refused) {
                        if (const auto why = guest.passed(
                                {.id = "host", .name = "Host"},
                                wire::readLaunchQuestion(wire::write(question)).value())) {
                            refused(*why);
                        }
                        return true;
                    },
                .answer = {},
                .say = {}}},
          guest{guestBox,
                {.pass = {},
                 .answer =
                     [this](const std::string&, const wire::LaunchAnswer& answer,
                            const std::function<void(std::string)>&) {
                         refusal =
                             host.answeredThere({.id = "guest", .name = "Guest"},
                                                wire::readLaunchAnswer(wire::write(answer)).value())
                                 .value_or("");
                         return true;
                     },
                 .say = {}}} {
    }
};

void answeredByTheGuest() {
    Pair pair;
    expect(!pair.hostBox.ask(asked()), "the launch waits");
    pair.host.service("", "");
    expect(pair.host.next() == asked(), "with no player elsewhere the question is asked here");
    pair.guest.service("", "host");
    pair.host.service("guest", "");
    expect(!pair.host.next(), "a question passed on is not asked here");
    expect(pair.guest.next() == asked(), "the player who started the game is asked");
    pair.guest.answer("steam:1", {.value = "1", .keep = true});
    expect(pair.refusal.empty() && !pair.guest.next(), "the answer is taken once");
    const auto reply = pair.hostBox.ask(asked());
    expect(reply && reply->value == "1" && reply->keep, "the launch goes on with it and keeps it");
}

void cancelledByTheGuest() {
    Pair pair;
    static_cast<void>(pair.hostBox.ask(asked()));
    pair.guest.service("", "host");
    pair.host.service("guest", "");
    pair.guest.answer("steam:1", {});
    const auto reply = pair.hostBox.ask(asked());
    expect(reply && !reply->value, "Cancel there cancels the launch");
}

void askedHereWhenItCannotBePassed() {
    Pair pair;
    static_cast<void>(pair.hostBox.ask(asked()));
    // The guest streams nothing yet.
    pair.host.service("guest", "");
    pair.host.service("guest", "");
    expect(pair.host.next() == asked(), "a refused question is asked here");

    Pair left;
    static_cast<void>(left.hostBox.ask(asked()));
    left.guest.service("", "host");
    left.host.service("guest", "");
    left.host.service("", "");
    left.guest.service("", "");
    expect(left.host.next() == asked() && !left.guest.next(),
           "the question comes back when its player leaves");
}

void strangersAnswerNothing() {
    Pair pair;
    static_cast<void>(pair.hostBox.ask(asked()));
    pair.guest.service("", "host");
    pair.host.service("guest", "");
    expect(pair.host
               .answeredThere({.id = "other", .name = "Other"},
                              {.game = "steam:1", .request = "route", .value = "0"})
               .has_value(),
           "only the openSU asked may answer");
    expect(pair.host
               .answeredThere({.id = "guest", .name = "Guest"},
                              {.game = "steam:1", .request = "route", .value = "7"})
               .has_value(),
           "only an answer that was offered is taken");
    expect(!pair.hostBox.ask(asked()), "the launch still waits");
}

} // namespace

int main() try {
    answeredByTheGuest();
    cancelledByTheGuest();
    askedHereWhenItCannotBePassed();
    strangersAnswerNothing();
    std::puts("launch questions: all checks passed");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
