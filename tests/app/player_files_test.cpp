// The player's files as the shell keeps them: a hidden run's settings, game settings, mappings, own
// games and chosen covers change for the run and leave the player's files as they were; an
// ordinary run writes them in place; a hidden run that died has its folder removed by the next.
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>

#include "artwork/cover_overrides.hpp"
#include "config/config.hpp"
#include "fileio/atomic_write.hpp"
#include "game_settings.hpp"
#include "launch/process_id.hpp"
#include "launch/procfs.hpp"
#include "library/emulator_choice.hpp"
#include "library/own_games.hpp"
#include "player_files.hpp"
#include "preferences.hpp"
#include "settings/mapping_store.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using test::expect;
namespace fs = std::filesystem;

std::optional<std::string> bytesOf(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    if (!in) {
        return std::nullopt;
    }
    return std::string{std::istreambuf_iterator<char>{in}, {}};
}

struct Home {
    test::ScratchDir scratch;
    fs::path config{scratch.path() / "config"};
    fs::path data{scratch.path() / "data"};
    fs::path saves{data / "saves"};
    fs::path state{scratch.path() / "state"};
    fs::path copies{scratch.path() / "runtime" / "hidden"};
    fs::path fitted{scratch.path() / "cache" / "fitted"};

    explicit Home(const std::string& name) : scratch{OPENSU_TEST_SCRATCH, name} {
        const app::PlayerFiles inPlace{
            {.config = config, .data = data, .state = state, .saves = saves}};
        settings::Settings values;
        values.iconSize = 7;
        std::string error;
        expect(settings::Store{inPlace.settingsFile()}.save(values, error), "settings written");
        settings::SettingLayers layers;
        layers.set(settings::Layer{settings::Layer::Kind::Global, ""}, library::emulatorKey,
                   "snes9x");
        expect(settings::GameSettingsStore{inPlace.gameSettingsFile()}.save(layers, error),
               "game settings written");
        input::MappingScopes scopes;
        scopes.setSteamInputGlobal(true);
        expect(settings::MappingStore{inPlace.mappingsFile()}.save(scopes, error),
               "mappings written");
        library::own::Records{inPlace.ownGamesFile()}.add(
            {.id = {}, .title = "Mine", .file = data / "mine"});
        expect(artwork::CoverOverrides{inPlace.chosenCoversDir(), fitted}.choose("own:1", "cover",
                                                                                 error),
               "a chosen cover kept");
        expect(fileio::writeWhole(saves / "gba" / "game.srm", "ram", error), "a save kept");
        expect(fileio::writeWhole(inPlace.saveVersionsFile(), R"({"games":[]})", error),
               "the shared saves' record kept");
    }

    [[nodiscard]] std::vector<std::optional<std::string>> files() const {
        const app::PlayerFiles inPlace{
            {.config = config, .data = data, .state = state, .saves = saves}};
        return {bytesOf(inPlace.settingsFile()),
                bytesOf(inPlace.gameSettingsFile()),
                bytesOf(inPlace.mappingsFile()),
                bytesOf(inPlace.ownGamesFile()),
                bytesOf(inPlace.chosenCoversDir() / "own%3A1"),
                bytesOf(inPlace.chosenCoversDir() / "steam%3A220"),
                bytesOf(saves / "gba" / "game.srm"),
                bytesOf(inPlace.saveVersionsFile())};
    }
};

void ignore(const std::string&) {
}

void hiddenRunsKeepThePlayersFiles() {
    const Home home{"player-files-hidden"};
    const auto before = home.files();
    {
        const app::PlayerFiles files{
            {.config = home.config, .data = home.data, .state = home.state, .saves = home.saves},
            home.copies};
        app::Preferences preferences{settings::Store{files.settingsFile()}, ignore};
        expect(preferences.values().iconSize == 7, "a hidden run reads the player's settings");
        preferences.values().iconSize = 11;
        preferences.values().lastPlayed.record("own:1", std::chrono::system_clock::now());
        preferences.save();
        expect(settings::Store{files.settingsFile()}.load().iconSize == 11,
               "the run reads back what it saved");

        app::GameSettings gameSettings{settings::GameSettingsStore{files.gameSettingsFile()},
                                       files.settingsFile(), ignore};
        gameSettings.layers().set(settings::Layer{settings::Layer::Kind::Global, ""},
                                  library::emulatorKey, "bsnes");
        gameSettings.save();

        const settings::MappingStore mappings{files.mappingsFile()};
        input::MappingScopes scopes = mappings.load();
        expect(scopes.steamInputGlobal(), "a hidden run reads the player's mappings");
        scopes.setSteamInputGlobal(false);
        std::string error;
        expect(mappings.save(scopes, error) && !mappings.load().steamInputGlobal(),
               "the run reads back its mappings");

        const library::own::Records records{files.ownGamesFile()};
        records.add({.id = {}, .title = "Added", .file = home.data / "added"});
        expect(records.all().size() == 2, "the run sees the game it added");

        const artwork::CoverOverrides covers{files.chosenCoversDir(), home.fitted};
        expect(!covers.shown("own:1", artwork::CoverShape::Square).empty(),
               "the player's chosen cover shows");
        expect(covers.choose("steam:220", "new", error) &&
                   !covers.shown("steam:220", artwork::CoverShape::Square).empty(),
               "a cover chosen in the run shows");
        config::Config config;
        config.savesDir = home.saves;
        const fs::path runSaves = files.savingIn(config).savesDir / "gba" / "game.srm";
        expect(bytesOf(runSaves) == "ram", "the runner finds the player's save");
        expect(fileio::writeWhole(runSaves, "played", error), "the runner saves in the run");
        expect(bytesOf(files.saveVersionsFile()) == R"({"games":[]})",
               "the run reads the shared saves' record");
        expect(fileio::writeWhole(files.saveVersionsFile(), "synced", error),
               "and records its syncs in its copy");
        expect(files.stateDir().string().starts_with(home.copies.string()),
               "and keeps the backups it makes of them in its own folder");
        expect(fs::exists(home.copies), "the copies are kept while the run lasts");
    }
    expect(home.files() == before, "the player's files are as they were");
    expect(!fs::exists(home.copies), "the copies go with the run");
}

void ordinaryRunsWriteInPlace() {
    const Home home{"player-files-ordinary"};
    {
        const app::PlayerFiles files{
            {.config = home.config, .data = home.data, .state = home.state, .saves = home.saves}};
        app::Preferences preferences{settings::Store{files.settingsFile()}, ignore};
        preferences.values().iconSize = 11;
        preferences.save();
        expect(files.stateDir() == home.state,
               "an ordinary run backs saves up in the player's state dir");
    }
    expect(settings::Store{home.config / settings::settingsFile}.load().iconSize == 11,
           "an ordinary run keeps its change in the player's settings");
}

void theInputMethodsKeyboardIsTakenOver() {
    const Home home{"player-files-keyboard"};
    const fs::path file = home.config / settings::settingsFile;
    app::Preferences preferences{settings::Store{file}, ignore};
    std::string error;
    const input::KeyboardChoice theirs{.style = input::KeyboardStyle::Regular, .size = 150};
    expect(settings::writeKeyboardChoice(file, theirs, error), "the input method keeps a choice");
    preferences.values().iconSize = 11;
    preferences.save();
    const settings::Settings saved = settings::Store{file}.load();
    expect(saved.keyboard == theirs && saved.iconSize == 11 &&
               preferences.values().keyboard == theirs,
           "a save of something else keeps it");
    expect(!preferences.adoptKeyboard(), "nothing is newer after that");

    const input::KeyboardChoice ours{.size = 120};
    preferences.values().keyboard = ours;
    expect(!preferences.adoptKeyboard(), "one chosen here is not replaced before it is saved");
    preferences.save();
    expect(settings::readKeyboardChoice(file) == ours, "and is saved");
}

void deadHiddenRunsFoldersGo() {
    const test::ScratchDir runtime{OPENSU_TEST_SCRATCH, "player-files-left"};
    // 999999999 is above any pid_max, so no openSU runs as it; this process does.
    const fs::path left = runtime.path() / "hidden-999999999";
    const fs::path own = runtime.path() / ("hidden-" + std::to_string(launch::ownProcessId()));
    const fs::path other = runtime.path() / "opensu-999999999";
    for (const fs::path& folder : {left, own, other}) {
        fs::create_directories(folder / "config");
    }
    const int expected = launch::procfs::available() ? 1 : 0;
    expect(app::PlayerFiles::removeLeftCopies(runtime.path()) == expected,
           "one folder was left by a dead hidden run, where processes can be told apart");
    expect(fs::exists(left) != launch::procfs::available(), "a dead hidden run's folder goes");
    expect(fs::exists(own) && fs::exists(other), "a live run's folder and others stay");
}

} // namespace

int main() try {
    hiddenRunsKeepThePlayersFiles();
    ordinaryRunsWriteInPlace();
    theInputMethodsKeyboardIsTakenOver();
    deadHiddenRunsFoldersGo();
    std::printf("player_files: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
