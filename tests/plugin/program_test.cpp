// Program plugins through the shipping host and client: the example plugin listed, installed,
// started and uninstalled, and what a plugin that hangs, dies or talks nonsense costs.
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "plugin/plugin_host.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace std::chrono_literals;
using namespace opensu::plugin::program;
using opensu::library::Game;
using opensu::plugin::PluginHost;
using opensu::plugin::PluginInfo;
using opensu::test::expect;
using opensu::test::need;

const Stopped never = [] {
    return false;
};

bool has(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

/// The example plugin as a player adds it, its manifest changed by `edit`.
void addExample(const fs::path& plugins, const std::function<void(std::string&)>& edit = {}) {
    const fs::path dir = plugins / "example";
    fs::create_directories(plugins);
    fs::copy(OPENSU_EXAMPLE_PLUGIN, dir, fs::copy_options::recursive);
    std::string manifest;
    {
        std::ifstream in{dir / "plugin.json"};
        manifest.assign(std::istreambuf_iterator<char>{in}, {});
    }
    if (edit) {
        edit(manifest);
        std::ofstream{dir / "plugin.json"} << manifest;
    }
}

void replace(std::string& text, const std::string& what, const std::string& with) {
    const std::size_t at = text.find(what);
    expect(at != std::string::npos, "the example's manifest has the text the test changes");
    text.replace(at, what.size(), with);
}

PluginHost::Locations locations(const fs::path& root) {
    return {.bundled = {},
            .user = root / "plugins",
            .tokens = {},
            .limits = {},
            .programData = root / "data",
            .programLogs = root / "logs"};
}

/// The plugins' one listing, as the catalog reads it.
std::vector<Game> listed(const Programs& programs) {
    const auto providers = programs.providers();
    expect(providers.size() == 1, "one plugin lists games");
    return providers.front()->list({});
}

void theExampleFromListToUninstall(const fs::path& root) {
    addExample(root / "plugins");
    Programs programs;
    PluginHost host{locations(root), programs};
    expect(host.plugins().size() == 1 && host.plugins().front().state == PluginInfo::State::Off &&
               programs.providers().empty(),
           "a plugin that was added is read and stays off");
    host.start("example");
    expect(host.plugins().front().state == PluginInfo::State::Running, "it is on once started");

    std::vector<Game> games = listed(programs);
    expect(games.size() == 2 && games[0].title == "Lantern" && games[1].title == "Ferry",
           "its two games are listed");
    expect(opensu::library::key(games[0].source) == "plugin-example" &&
               opensu::library::label(games[0].source) == "Example games" &&
               games[0].id == "plugin-example:lantern" && games[1].versionOf == "Ferry",
           "they carry the plugin's source and what they are versions of");
    expect(!games[0].installed && games[0].launch.empty(), "neither is installed or starts");

    const auto provider = std::move(programs.providers().front());
    static_cast<void>(provider->list({}));
    expect(provider->listAgainIn() == 1h, "it is listed again when the plugin says");

    const auto client = programs.clientOf(games[0].source);
    expect(client != nullptr, "the source leads to the plugin");
    int told = 0;
    const Hooks counting{.progress = [&told](const Progress& progress) {
        expect(progress.total == 20, "a step of the whole");
        ++told;
    }};
    expect(client->install("lantern", counting, never).installed && told == 20,
           "Lantern installs, telling how far it is");

    std::vector<Question> asked;
    const Hooks answering{.answer = [&asked](const Question& question) {
        asked.push_back(question);
        return std::optional<std::string>{question.kind == Question::Kind::File ? "/a/ferry.gba"
                                                                                : "tr"};
    }};
    expect(client->install("ferry", answering, never).installed, "Ferry installs");
    expect(asked.size() == 2 && asked[0].extensions == std::vector<std::string>{"gba"} &&
               asked[1].choices.size() == 2 &&
               asked[1].choices[1].label == "T\xC3\xBCrk\xC3\xA7"
                                            "e",
           "it asked for its file, then the language");

    games = listed(programs);
    expect(games[0].installed && games[1].installed && !games[1].launch.empty(),
           "a new listing shows both installed and able to start");
    const opensu::library::AskedCommand command = games[1].launch.ask(never);
    expect(fs::path{command.program}.stem() == "example_game" && command.args.size() == 1 &&
               fs::is_regular_file(command.args.front()) &&
               command.processHint == command.program + " " + command.args.front(),
           "the plugin says what starts Ferry");

    expect(!client->uninstall("ferry", {}, never).installed && !listed(programs)[1].installed,
           "Ferry uninstalls");
    host.stop("example");
    expect(programs.providers().empty() && programs.clientOf(games[0].source) == nullptr &&
               opensu::library::label(games[0].source) == "Example games",
           "turned off it lists nothing, and games listed before still name their source");
}

void stoppingAnInstall(const fs::path& root) {
    addExample(root / "plugins");
    Programs programs;
    PluginHost host{locations(root), programs};
    host.start("example");
    const auto client = programs.clientOf(need(programs.sourceOf("example"), "a source"));
    bool stop = false;
    const Hooks hooks{.progress = [&stop](const Progress& progress) {
        stop = progress.done > 2;
    }};
    bool cancelled = false;
    try {
        static_cast<void>(client->install("lantern", hooks, [&stop] {
            return stop;
        }));
    } catch (const Cancelled&) {
        cancelled = true;
    }
    expect(cancelled && !listed(programs)[0].installed, "a stopped install leaves nothing");
    std::string refused;
    try {
        static_cast<void>(client->install("nothing", {}, never));
    } catch (const Refused& error) {
        refused = error.what();
    }
    expect(refused == "There is no such game.", "a refusal comes in the plugin's words");
}

void manifestsThatCannotRun(const fs::path& root) {
    const auto stateWith = [&root](const std::string& name,
                                   const std::function<void(std::string&)>& edit) {
        const fs::path dir = root / name;
        addExample(dir / "plugins", edit);
        Programs programs;
        PluginHost host{locations(dir), programs};
        host.start("example");
        expect(programs.providers().empty(), "a plugin that cannot run lists nothing");
        return host.plugins().front();
    };
    PluginInfo info = stateWith("newer", [](std::string& manifest) {
        replace(manifest, "\"contract\": 1", "\"contract\": 7");
    });
    expect(info.state == PluginInfo::State::Refused && has(info.problem, "version 7"),
           "a contract openSU does not speak is refused");
    info = stateWith("elsewhere", [](std::string& manifest) {
        replace(manifest, "\"linux\"", "\"elsewhere\"");
        replace(manifest, "\"macos\"", "\"nowhere\"");
        replace(manifest, "\"windows\"", "\"anywhere\"");
    });
    expect(info.state == PluginInfo::State::Refused && has(info.problem, "this system"),
           "a plugin for other systems only is refused");
    info = stateWith("needy", [](std::string& manifest) {
        replace(manifest, "\"access\"", "\"needs\": [[\"browser\", \"heroic\"]], \"access\"");
    });
    expect(info.state == PluginInfo::State::Stopped && has(info.problem, "browser or heroic"),
           "a plugin that needs another says which");
}

/// Why `question` is refused; empty when it is not.
std::string questionFault(const nlohmann::json& question) {
    try {
        static_cast<void>(readQuestion(question));
    } catch (const Broken& error) {
        return error.what();
    }
    return {};
}

void pagesToOpen() {
    nlohmann::json page{{"kind", "page"},
                        {"text", "Sign in."},
                        {"address", "https://example.invalid/in"},
                        {"end", "https://example.invalid/done"},
                        {"content", true}};
    const Question question = readQuestion(page);
    expect(question.kind == Question::Kind::Page && question.content &&
               question.address == "https://example.invalid/in" &&
               question.end == "https://example.invalid/done",
           "a page is read");
    page["address"] = "http://127.0.0.1:81/in";
    expect(questionFault(page).empty(), "a server of this machine's own may be one");
    for (const char* address : {"http://example.invalid", "file:///etc/passwd", "--profile",
                                "http://127.0.0.1.example.invalid/"}) {
        page["address"] = address;
        expect(has(questionFault(page), "address"), "no other address is opened");
    }
}

#ifdef OPENSU_FAULTY_PLUGIN
Client faulty(const std::string& fault, const fs::path& folder) {
    return Client{{.id = "a",
                   .program = OPENSU_PYTHON,
                   .args = {OPENSU_FAULTY_PLUGIN, fault, folder.string()},
                   .capabilities = {"library", "install", "launch"},
                   .patience = {.next = 3s, .cancel = 300ms, .leave = 200ms}}};
}

/// Why a listing of the plugin with `fault` fails; empty when it does not.
std::string listFault(const std::string& fault, const fs::path& folder) {
    try {
        static_cast<void>(faulty(fault, folder).list(never));
    } catch (const Broken& error) {
        return error.what();
    }
    return {};
}

void faultsEndOnlyTheirCall(const fs::path& folder) {
    fs::create_directories(folder);
    expect(listFault("none", folder).empty(), "a sound plugin lists");
    for (const auto& [fault, told] :
         std::vector<std::pair<std::string, std::string>>{{"chatter", "not in the plugin contract"},
                                                          {"wrong-contract", "version 2"},
                                                          {"silent", "stopped answering"},
                                                          {"ends", "ended in the middle"},
                                                          {"same-ids", "two games"},
                                                          {"again-in-words", "again_after"},
                                                          {"no-title", "title"},
                                                          {"path-id", "game id"}}) {
        const std::string why = listFault(fault, folder);
        std::printf("%s: %s\n", fault.c_str(), why.c_str());
        expect(has(why, told), "the fault is named");
    }
    const auto began = std::chrono::steady_clock::now();
    expect(listFault("lingers", folder).empty(), "one that does not leave has answered");
    expect(std::chrono::steady_clock::now() - began < 5s, "and is not waited for");
    expect(Client{{.id = "a", .program = "/nowhere/plugin"}}.can("library") == false,
           "a plugin does what its manifest says");
    bool missing = false;
    try {
        static_cast<void>(Client{{.id = "a", .program = "/nowhere/plugin"}}.list(never));
    } catch (const Broken&) {
        missing = true;
    }
    expect(missing, "a program that is gone fails its call");
}

void cancellingOneThatHangs(const fs::path& folder) {
    fs::create_directories(folder);
    const auto began = std::chrono::steady_clock::now();
    bool cancelled = false;
    try {
        static_cast<void>(faulty("silent", folder).install("a", {}, [began] {
            return std::chrono::steady_clock::now() - began > 200ms;
        }));
    } catch (const Cancelled&) {
        cancelled = true;
    }
    expect(cancelled && std::chrono::steady_clock::now() - began < 2s,
           "a stop does not wait for a plugin that hangs");
}
#endif

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "program-plugins"};
    theExampleFromListToUninstall(scratch.path() / "example");
    stoppingAnInstall(scratch.path() / "stopping");
    pagesToOpen();
    manifestsThatCannotRun(scratch.path() / "manifests");
#ifdef OPENSU_FAULTY_PLUGIN
    faultsEndOnlyTheirCall(scratch.path() / "faulty");
    cancellingOneThatHangs(scratch.path() / "hanging");
#endif
    std::printf("program plugins: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
