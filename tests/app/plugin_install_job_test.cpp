// A program plugin's game through `Installs`: its questions answered by the player or from the
// library's files, its progress, a stop at a question, and the uninstall.
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "installs.hpp"
#include "library/text_fold.hpp"
#include "plugin/program/programs.hpp"
#include "plugin_install_job.hpp"
#include "secrets/crypto.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace std::chrono_literals;
using namespace opensu::app;
using opensu::library::Game;
using opensu::plugin::program::Client;
using opensu::plugin::program::Programs;
using opensu::plugin::program::Question;
using opensu::test::expect;
using opensu::test::need;
using Phase = InstallJob::Phase;
using Work = Installs::Work;

bool has(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

const auto no = [](const Game&) {
    return false;
};

class Rig {
  public:
    explicit Rig(const fs::path& dir)
        : steam_{
              opensu::steam::Client::Options{.home = dir / "home",
                                             .executablePath = {},
                                             .session = "plugin-install",
                                             .steamRoots = {},
                                             .containment = opensu::launch::chooseContainment()}},
          installs_{steam_,
                    std::string{},
                    GogInstallJob::Options{.dataDir = dir / "data"},
                    std::string{},
                    [](opensu::library::Source) {
                        return std::optional<fs::path>{};
                    },
                    no,
                    no,
                    no,
                    {},
                    {},
                    Installs::Plugins{.clientOf =
                                          [this](opensu::library::Source source) {
                                              return programs_.clientOf(source);
                                          },
                                      .files =
                                          [] {
                                              return std::vector<PluginInstallJob::LibraryFile>{};
                                          }}} {
        programs_.turnOn({.id = "example",
                          .name = "Example games",
                          .setup = {.id = "example",
                                    .program = OPENSU_EXAMPLE_PLUGIN "/example_plugin",
                                    .args = {(dir / "games").string()},
                                    .capabilities = {"library", "install", "launch"}}});
    }

    [[nodiscard]] Installs& installs() noexcept {
        return installs_;
    }
    [[nodiscard]] Programs& programs() noexcept {
        return programs_;
    }
    [[nodiscard]] Game game(const std::string& id) const {
        for (Game& game : programs_.providers().front()->list({})) {
            if (game.sourceId == id) {
                return game;
            }
        }
        opensu::test::fail("the plugin lists the game");
    }

    /// Takes the job's news until it stands at `phase`, and gives where it stands.
    InstallJob::Status reach(Phase phase) {
        const auto until = std::chrono::steady_clock::now() + 20s;
        while (std::chrono::steady_clock::now() < until) {
            static_cast<void>(installs_.take());
            if (const auto status = installs_.status(); status && status->job.phase == phase) {
                // The last report still has to be taken for the job to be over.
                static_cast<void>(installs_.take());
                return status->job;
            }
            std::this_thread::sleep_for(2ms);
        }
        opensu::test::fail("the job gets there in time");
    }

  private:
    opensu::steam::Client steam_;
    Programs programs_;
    Installs installs_;
};

void questionsAndTheirAnswers(const fs::path& dir) {
    Rig rig{dir};
    Installs& installs = rig.installs();
    expect(installs.start(rig.game("ferry")).empty(), "Ferry's install starts");
    InstallJob::Status status = rig.reach(Phase::Question);
    expect(need(status.question, "it asks").kind == Question::Kind::File, "for its file first");
    expect(!need(installs.status(), "it has a state").pausable, "a plugin's install has no pause");
    installs.answer((dir / "ferry.gba").string());
    status = rig.reach(Phase::Question);
    const Question language = need(status.question, "it asks again");
    expect(language.kind == Question::Kind::Choice && language.choices.size() == 2,
           "for the language");
    installs.answer("tr");
    rig.reach(Phase::Done);
    std::ifstream file{dir / "games" / "ferry" / "game.txt"};
    const std::string kept{std::istreambuf_iterator<char>{file}, {}};
    expect(kept == "Ferry\nLanguage: tr\nFile: ferry.gba\n", "the plugin got both answers");

    const Game installed = rig.game("ferry");
    expect(installs.removal(installed).what == "Example games uninstalls it" &&
               installs.uninstall(installed).empty(),
           "its plugin uninstalls it");
    rig.reach(Phase::Done);
    expect(!rig.game("ferry").installed, "and it is gone");
}

void stoppedAtAQuestion(const fs::path& dir) {
    Rig rig{dir};
    expect(rig.installs().start(rig.game("ferry")).empty(), "the install starts");
    rig.reach(Phase::Question);
    rig.installs().cancel();
    rig.reach(Phase::Cancelled);
    expect(!rig.game("ferry").installed &&
               !need(rig.installs().status(), "it has a state").job.question,
           "a stop at a question leaves nothing and no question");
}

void refusals(const fs::path& dir) {
    Rig rig{dir};
    const Game lantern = rig.game("lantern");
    expect(rig.installs().uninstall(lantern) == "Lantern isn't installed.",
           "a game that is not installed is not uninstalled");
    rig.programs().turnOff("example");
    expect(has(rig.installs().start(lantern), "Example games is off"),
           "a plugin turned off installs nothing");
}

#ifdef OPENSU_FAULTY_PLUGIN
/// Reports until `job` ends; the questions it asked are counted, and answered with a file.
InstallJob::Report finish(InstallJob& job, int& questions) {
    const auto until = std::chrono::steady_clock::now() + 20s;
    while (std::chrono::steady_clock::now() < until) {
        if (const auto report = job.take()) {
            if (report->question) {
                ++questions;
                job.answer("/a/file");
            }
            if (report->finished) {
                return *report;
            }
        }
        std::this_thread::sleep_for(1ms);
    }
    opensu::test::fail("the job ends in time");
}

std::shared_ptr<const Client> faulty(const std::string& fault, const fs::path& folder) {
    return std::make_shared<const Client>(
        Client::Setup{.id = "a",
                      .program = OPENSU_PYTHON,
                      .args = {OPENSU_FAULTY_PLUGIN, fault, folder.string()},
                      .capabilities = {"library", "install", "launch"},
                      .patience = {.next = 3s, .cancel = 300ms, .leave = 200ms}});
}

void aKnownFileComesFromTheLibrary(const fs::path& dir) {
    fs::create_directories(dir);
    std::ofstream{dir / "Other.gba"} << "other";
    std::ofstream{dir / "A.gba"} << "the right one";
    PluginInstallJob job;
    job.set(faulty("known-file", dir), PluginInstallJob::Task::Install,
            {{.path = dir / "Other.gba"}, {.path = dir / "missing.gba"}, {.path = dir / "A.gba"}});
    expect(job.start("a", "A"), "the install starts");
    int questions = 0;
    const InstallJob::Report end = finish(job, questions);
    expect(end.failure.empty() && questions == 0, "the player is not asked for a file openSU has");
    std::string answered;
    std::getline(std::ifstream{dir / "answer"}, answered);
    expect(answered == (dir / "A.gba").string(), "the plugin got the library's file");
}

void copiesOfTheGameComeBeforeThePlayer(const fs::path& dir) {
    fs::create_directories(dir);
    PluginInstallJob job;
    job.set(faulty("picky", dir), PluginInstallJob::Task::Install,
            {{.path = "/roms/A Port.chd", .title = "A Port", .system = "psx"},
             {.path = "/roms/A (Japan).chd", .title = "A", .system = "psx"},
             {.path = "/roms/A.sfc", .title = "A", .system = "psx"},
             {.path = "/saturn/A.chd", .title = "A", .system = "saturn"},
             {.path = "/roms/A (USA).chd", .title = "a", .system = "psx"}});
    expect(job.start("a", "A"), "the install starts");
    int questions = 0;
    const InstallJob::Report end = finish(job, questions);
    expect(end.failure.empty() && questions == 1, "the player is asked once no copy was right");
    std::ifstream file{dir / "answer"};
    const std::string answers{std::istreambuf_iterator<char>{file}, {}};
    expect(answers == "/roms/A (Japan).chd\n/roms/A (USA).chd\n/a/file\n",
           "each copy of the game on its system is given once");
}

void aPluginThatDies(const fs::path& dir) {
    fs::create_directories(dir);
    PluginInstallJob job;
    job.set(faulty("dies-installing", dir), PluginInstallJob::Task::Install, {});
    expect(job.start("a", "A"), "the install starts");
    int questions = 0;
    const InstallJob::Report end = finish(job, questions);
    expect(end.failure == "Its plugin failed: it ended in the middle of its work",
           "a plugin that dies fails the install and nothing else");
    expect(questions == 1, "after the player answered it");
}
#endif

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "plugin-installs"};
    questionsAndTheirAnswers(scratch.path() / "questions");
    stoppedAtAQuestion(scratch.path() / "stopped");
    refusals(scratch.path() / "refusals");
#ifdef OPENSU_FAULTY_PLUGIN
    aKnownFileComesFromTheLibrary(scratch.path() / "known");
    copiesOfTheGameComeBeforeThePlayer(scratch.path() / "copies");
    aPluginThatDies(scratch.path() / "dies");
#endif
    std::printf("plugin installs: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
