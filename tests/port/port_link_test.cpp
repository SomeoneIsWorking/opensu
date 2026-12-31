// openSU's end of the port socket against the SDK's example port, a program of its own.
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "port/messages.hpp"
#include "port/port_link.hpp"
#include "support/running_port.hpp"
#include "support/scratch_dir.hpp"

namespace {

namespace fs = std::filesystem;
namespace port = opensu::port;
using opensu::test::expect;
using opensu::test::RunningPort;
using opensu::test::waitUntil;
using port::PortLink;

PortLink::State stateOf(const PortLink& link) {
    return opensu::test::need(link.state(), "the port is there");
}

port::Value valueOf(const PortLink& link, const std::string& id) {
    const PortLink::State state = stateOf(link);
    const auto row = std::ranges::find(state.options, id, &port::Option::id);
    expect(row != state.options.end(), ("it has the option " + id).c_str());
    return port::valueOf(*row);
}

std::vector<PortLink::Outcome> outcomesOf(PortLink& link) {
    std::vector<PortLink::Outcome> outcomes;
    waitUntil("the port answers", [&] {
        outcomes = link.takeOutcomes();
        return !outcomes.empty();
    });
    return outcomes;
}

void aPortIsSpokenWith(const fs::path& dir) {
    const fs::path socket = dir / "port.sock";
    const std::unique_ptr<PortLink> link =
        PortLink::listen(socket, {.options = {{.id = "colour", .value = std::string{"leaf"}},
                                              {.id = "gone", .value = true}}});
    expect(link != nullptr && !link->state(), "nobody is there before the game starts");
    std::optional<RunningPort> game{std::in_place, dir / "data", socket};
    waitUntil("the port is greeted", [&] {
        return link->state().has_value();
    });
    expect(stateOf(*link).port == port::Hello{.name = "Crossing", .version = "1.0"},
           "it says who it is");
    expect(valueOf(*link, "colour") == port::Value{std::string{"leaf"}},
           "what was changed while it was closed holds, and an option it lacks does no harm");
    link->set({.id = "speed", .value = 150.0});
    waitUntil("an option is set", [&] {
        return valueOf(*link, "speed") == port::Value{150.0};
    });
    link->set({.id = "speed", .value = 5000.0});
    std::vector<PortLink::Outcome> outcomes = outcomesOf(*link);
    expect(outcomes.size() == 1 && !outcomes[0].act && !outcomes[0].refused.empty(),
           "a value it does not take is told, and only that");

    expect(stateOf(*link).saves.save && !stateOf(*link).saves.load, "nothing to load yet");
    link->act(PortLink::Act::Load);
    expect(outcomesOf(*link)[0].refused == "There is no quick save yet.",
           "the port says why it cannot");
    link->act(PortLink::Act::Save);
    outcomes = outcomesOf(*link);
    expect(outcomes[0].act == PortLink::Act::Save && outcomes[0].refused.empty(), "it saves");
    expect(stateOf(*link).saves.load && stateOf(*link).saves.saved.has_value(),
           "and can load that from now on");
    link->act(PortLink::Act::Load);
    expect(outcomesOf(*link)[0].refused.empty() && stateOf(*link).saves.undoLoad,
           "it loads, and that can be undone");

    expect(stateOf(*link).saves.suspend, "it can suspend itself");
    link->act(PortLink::Act::Suspend);
    expect(outcomesOf(*link)[0].act == PortLink::Act::Suspend, "and tells when it did");
    waitUntil("it closes by itself", [&] {
        return !link->state();
    });
    game.reset();
    waitUntil("it leaves", [&] {
        return !link->state();
    });
    game.emplace(dir / "data", socket);
    waitUntil("one that starts itself again is greeted again", [&] {
        return link->state().has_value();
    });
    expect(valueOf(*link, "speed") == port::Value{150.0}, "and kept its options itself");
}

/// The port's online game once it is at `state`.
port::Online onlineOf(const PortLink& link, port::Online::State state) {
    port::Online online;
    waitUntil("the online game moves on", [&] {
        const std::optional<PortLink::State> now = link.state();
        online = now && now->online ? *now->online : port::Online{};
        return now && now->online && online.state == state;
    });
    return online;
}

void aPortPlaysOnline(const fs::path& dir) {
    using State = port::Online::State;
    using Way = port::Go::Way;
    const fs::path socket = dir / "online.sock";
    std::string code;
    {
        const std::unique_ptr<PortLink> link =
            PortLink::listen(socket, {.start = port::Go{.way = Way::Host, .code = {}}});
        const RunningPort game{dir / "host", socket};
        const port::Online hosting = onlineOf(*link, State::Waiting);
        expect(!hosting.code.empty() && hosting.players == 1,
               "started to host, it waits for a friend and gives the code for one");
        code = hosting.code;
        link->go({.way = Way::Leave, .code = {}});
        expect(onlineOf(*link, State::Idle).code.empty(), "left, there is no code to give");
        link->go({.way = Way::Join, .code = "nonsense"});
        expect(outcomesOf(*link)[0].refused == "That is no code of this game.",
               "a code it does not know is refused in the port's words");
    }
    const std::unique_ptr<PortLink> link =
        PortLink::listen(socket, {.start = port::Go{.way = Way::Join, .code = code}});
    std::optional<RunningPort> game{std::in_place, dir / "join", socket};
    expect(onlineOf(*link, State::Playing).players == 2,
           "started to join, it gets in, and says so when it does");
    game.reset();

    const std::unique_ptr<PortLink> wrong = PortLink::listen(
        dir / "wrong.sock", {.start = port::Go{.way = Way::Join, .code = "nonsense"}});
    game.emplace(dir / "wrong", dir / "wrong.sock");
    expect(outcomesOf(*wrong)[0].refused == "That is no code of this game.",
           "a start it cannot do is told too");
}

void linesThatDoNotHold() {
    const auto broken = [](const char* text) {
        try {
            static_cast<void>(port::readOptions(nlohmann::json::parse(text)));
        } catch (const port::Broken&) {
            return true;
        }
        return false;
    };
    expect(broken(R"({})") && broken(R"({"options": [{"id": "a"}]})") &&
               broken(R"({"options": [{"id": "a", "section": "S", "name": "A", "kind": "dial",
                         "value": 1}]})"),
           "rows with something missing or of an unknown kind are refused");
    const std::vector<port::Option> options =
        port::readOptions(nlohmann::json::parse(R"({"options": [
            {"id": "a", "section": "S", "name": "A", "kind": "choice", "value": "x", "new": 1,
             "choices": [{"id": "x", "label": "X"}, {"id": "y", "label": "Y"}]}]})"));
    expect(port::readOptions(port::optionsJson(options)) == options, "rows are kept as they are");
    port::Option row = options[0];
    expect(!port::assign(row, std::string{"z"}) && port::assign(row, std::string{"y"}) &&
               port::valueOf(row) == port::Value{std::string{"y"}},
           "a row takes its own choices only");
}

} // namespace

int main() try {
    linesThatDoNotHold();
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "port_link"};
    aPortIsSpokenWith(scratch.path());
    aPortPlaysOnline(scratch.path());
    std::cout << "port_link: all passed\n";
    return EXIT_SUCCESS;
} catch (const std::exception& failed) {
    std::cerr << "FAIL: " << failed.what() << '\n';
    return EXIT_FAILURE;
}
