// The themes' catalogue: what its index may say, and that a theme arrives whole or not at all and
// never over a folder the player made.
#include "theme/theme_catalogue.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>

#include <nlohmann/json.hpp>

#include "../ui/check.hpp"
#include "catalogue/installed_folders.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "support/theme_repository.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using namespace opensu::theme;
using catalogue::entriesOf;
using catalogue::Entry;
using catalogue::InstalledFolders;
using nlohmann::json;
using test::expect;
using Owner = InstalledFolders::Owner;

InstalledFolders themesIn(const fs::path& root) {
    return InstalledFolders{root, refusalOf};
}

std::string manifest(const std::string& name) {
    return test::themeManifest(name);
}

json entryOf(const std::string& id, const test::ThemeRepository::Files& files) {
    return test::ThemeRepository::entryOf(id, files);
}

const net::WebClient::Progress goOn = [](std::uint64_t, std::uint64_t) {
    return true;
};

void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << text;
}

std::string textOf(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
}

std::vector<Entry> read(const json& entry) {
    return entriesOf(json{{"revision", 1}, {"themes", {entry}}}.dump(), themeKind());
}

void anIndexIsReadStrictly() {
    const json good = entryOf("paper", {{"theme.json", manifest("Paper")}, {"faces/a.ttf", "x"}});
    const std::vector<Entry> themes = read(good);
    expect(themes.size() == 1 && themes.front().name == "Paper" &&
               themes.front().files.size() == 2 &&
               themes.front().size() == manifest("Paper").size() + 1,
           "a whole entry is a theme");
    expect(themes.front().addressOf("https://x.example/r", "faces/a.ttf") ==
               "https://x.example/r/" + test::ThemeRepository::commit() +
                   "/themes/paper/faces/a.ttf",
           "its files are read at its commit");
    for (const char* path :
         {"../theme.json", "a/../../b", "/etc/passwd", "a\\b", "C:/x", ".catalogue.json", "a/.b",
          "", "a//b", "a/./b", "THEME.JSON", "a b", "a./b"}) {
        json bad = good;
        bad["files"].push_back({{"path", path}, {"size", 1}, {"sha256", test::sha256Of("x")}});
        expect(read(bad).empty(),
               (std::string{path} + " is refused, and the theme with it").c_str());
    }
    const auto refused = [&good](const char* key, const json& value, const char* what) {
        json bad = good;
        bad[key] = value;
        expect(read(bad).empty(), what);
    };
    for (const char* id : {"../up", "a/b", "", ".hidden", "Paper"}) {
        refused("id", id, "an id that is no plain folder name is refused");
    }
    json styled = good;
    styled["styles"] = {"split", "cinema", "tiles"};
    const std::vector<Entry> withStyles = read(styled);
    expect(stylesOf(themes.front()).empty() && withStyles.size() == 1 &&
               stylesOf(withStyles.front()) ==
                   std::vector{config::InterfaceStyle::Tiles, config::InterfaceStyle::Split},
           "the styles it says, but for one unknown here");
    refused("commit", "main", "a branch is no commit");
    refused("preview", "../../x.png", "a picture outside its folder is refused");
    refused("files", json::array(), "a theme of no files is refused");
    refused("name", 3, "one without a name is refused");
    json noManifest = good;
    noManifest["files"].erase(1);
    expect(noManifest["files"][0]["path"] == "faces/a.ttf" && read(noManifest).empty(),
           "one without a theme.json is refused");
    json huge = good;
    huge["files"][0]["size"] = themeBytesMost + 1;
    expect(read(huge).empty(), "one past the size limit is refused");
    json short_ = good;
    short_["files"][0]["sha256"] = "abc";
    expect(read(short_).empty(), "one without checksums is refused");
    expect(entriesOf(json{{"themes", {good, good, 3}}}.dump(), themeKind()).size() == 1,
           "one listed twice counts once, and the rest is read past a broken entry");
    expect(entriesOf("no json", themeKind()).empty() && entriesOf("{}", themeKind()).empty(),
           "no index, no themes");
}

/// The names in `root`.
std::vector<std::string> namesIn(const fs::path& root) {
    std::vector<std::string> names;
    for (const fs::directory_entry& entry : fs::directory_iterator{root}) {
        names.push_back(entry.path().filename().string());
    }
    std::ranges::sort(names);
    return names;
}

void aThemeArrivesWholeOrNotAtAll(const fs::path& root) {
    test::ThemeRepository repository;
    const net::WebClient web;
    const InstalledFolders installed = themesIn(root);
    const std::stop_token never;
    const auto install = [&](const Entry& theme, const net::WebClient::Progress& progress = goOn) {
        return installed.install(never, web, repository.base(), theme, progress);
    };
    const std::map<std::string, std::string> first{{"theme.json", manifest("Paper")},
                                                   {"faces/a.ttf", "a face"}};
    repository.serve("paper", first);
    const Entry one = read(entryOf("paper", first)).front();
    expect(installed.find("paper").owner == Owner::Nobody, "nothing is there");
    const net::Result<bool> got = install(one);
    expect(got.ok(), ("it is installed: " + got.error()).c_str());
    const InstalledFolders::Found found = installed.find("paper");
    expect(found.owner == Owner::Catalogue && found.version == "1" && !newerThan(one, found) &&
               textOf(root / "paper" / "faces" / "a.ttf") == "a face" &&
               installed.fromCatalogue() == std::vector<std::string>{"paper"},
           "whole, and marked as the catalogue's");

    const std::map<std::string, std::string> second{{"theme.json", manifest("Paper 2")},
                                                    {"b.ttf", "another"}};
    json next = entryOf("paper", second);
    next["version"] = "2";
    const Entry two = read(next).front();
    expect(newerThan(two, found), "other files are an update");
    const auto theOldOneStays = [&](const char* what) {
        expect(namesIn(root) == std::vector<std::string>{"paper"} &&
                   installed.find("paper").version == "1" &&
                   textOf(root / "paper" / "theme.json") == manifest("Paper"),
               what);
    };
    expect(!install(two), "a file that is not there fails");
    theOldOneStays("and the old theme stays, with nothing beside it");
    repository.serve("paper", {{"theme.json", manifest("Paper 2")}, {"b.ttf", "anothor"}});
    expect(install(two).error() == "b.ttf is not the file that was published",
           "a file of another checksum is refused");
    theOldOneStays("and the old theme stays");
    repository.serve("paper", {{"b.ttf", "another and then some"}});
    expect(install(two).error() == "b.ttf is not the file that was published",
           "so is one longer than listed");
    theOldOneStays("and the old theme stays");
    repository.serve("paper", {{"b.ttf", "an"}});
    expect(!install(two), "so is one that ends early");
    theOldOneStays("and the old theme stays");
    repository.serve("paper", second);
    expect(install(two,
                   [](std::uint64_t, std::uint64_t) {
                       return false;
                   })
               .stopped(),
           "a cancelled download is stopped, not failed");
    theOldOneStays("and the old theme stays");
    std::stop_source stopped;
    stopped.request_stop();
    expect(installed.install(stopped.get_token(), web, repository.base(), two, goOn).stopped(),
           "as one that openSU's end stops");
    theOldOneStays("and the old theme stays");

    const std::map<std::string, std::string> broken{
        {"theme.json", R"({"format": 1, "name": "Paper 3", "from the future": true})"}};
    repository.serve("paper", broken);
    expect(!install(read(entryOf("paper", broken)).front()),
           "a theme the strict reader refuses is not installed");
    theOldOneStays("and the old theme stays");
    const std::map<std::string, std::string> scripted{{"theme.json", manifest("Paper 3")},
                                                      {"theme.lua", "return 3"}};
    repository.serve("paper", scripted);
    expect(!install(read(entryOf("paper", scripted)).front()),
           "nor one whose script does not open");
    theOldOneStays("and the old theme stays");

    repository.serve("paper", second);
    expect(install(two).ok() && installed.find("paper").version == "2" &&
               !fs::exists(root / "paper" / "faces") &&
               namesIn(root) == std::vector<std::string>{"paper"},
           "the update takes its place, and what it no longer has is gone");
    expect(installed.remove("paper").empty() && namesIn(root).empty(), "it is removed");
}

void thePlayersFoldersAreLeftAlone(const fs::path& root) {
    test::ThemeRepository repository;
    const net::WebClient web;
    const InstalledFolders installed = themesIn(root);
    const std::map<std::string, std::string> files{{"theme.json", manifest("Paper")}};
    repository.serve("paper", files);
    const Entry theme = read(entryOf("paper", files)).front();
    const auto install = [&] {
        return installed.install({}, web, repository.base(), theme, goOn);
    };
    write(root / "paper" / "theme.json", manifest("My paper"));
    expect(installed.find("paper").owner == Owner::Player && !install() &&
               !installed.remove("paper").empty() &&
               textOf(root / "paper" / "theme.json") == manifest("My paper"),
           "a folder the player made is neither replaced nor removed");
    fs::remove_all(root / "paper");
    expect(install().ok(), "its place is free");
    fs::copy(root / "paper", root / "mine", fs::copy_options::recursive);
    expect(installed.find("mine").owner == Owner::Player && !installed.remove("mine").empty(),
           "a copy of the catalogue's under another name is the player's");
    write(root / "paper" / "notes.txt", "mine");
    expect(installed.find("paper").owner == Owner::Player && !install() &&
               !installed.remove("paper").empty() && fs::exists(root / "paper" / "notes.txt"),
           "so is one the player added to");
    fs::remove(root / "paper" / "notes.txt");
    write(root / "paper" / "theme.json", manifest("Paqer"));
    expect(installed.find("paper").owner == Owner::Player, "or changed");
}

void aKilledRunIsTidied(const fs::path& root) {
    write(root / ".getting-a" / "theme.json", "half");
    write(root / ".leaving-b" / "theme.json", "half");
    write(root / ".before-c" / "theme.json", manifest("C"));
    write(root / ".before-d" / "theme.json", manifest("Old D"));
    write(root / "d" / "theme.json", manifest("D"));
    write(root / "mine" / "theme.json", manifest("Mine"));
    themesIn(root).settle();
    expect(namesIn(root) == std::vector<std::string>{"c", "d", "mine"} &&
               textOf(root / "d" / "theme.json") == manifest("D"),
           "what was half done goes, and a theme moved aside for one that never came is back");
}

} // namespace

int main() try {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "theme_catalogue"};
    anIndexIsReadStrictly();
    aThemeArrivesWholeOrNotAtAll(scratch.path() / "whole");
    thePlayersFoldersAreLeftAlone(scratch.path() / "player");
    aKilledRunIsTidied(scratch.path() / "killed");
    std::printf("theme catalogue: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
