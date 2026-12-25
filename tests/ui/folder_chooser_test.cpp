// The folder chooser over a real directory tree: its folders, the files it is asked to accept,
// going in and up, and a missing start.
#include "folder_chooser.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu::ui;
using opensu::test::expect;

void typedPathsLoseQuotesAndTakeEitherSlash(const fs::path& root) {
    const std::string written = (root / "alpha").string();
    expect(typedPath("  " + written + "\r\n") == root / "alpha", "space and line ends go");
    expect(typedPath("\"" + written + "\"") == root / "alpha", "Copy as path's quotes go");
    expect(typedPath("'" + written + "'") == root / "alpha", "single quotes go");
    expect(typedPath("\"" + written) == fs::path{"\"" + written}, "one lone quote stays");
    std::string backslashed = written;
    std::ranges::replace(backslashed, '/', '\\');
    expect(typedPath(backslashed) == root / "alpha", "backslashes name the same folder");
    std::string forward = written;
    std::ranges::replace(forward, '\\', '/');
    expect(typedPath(forward) == root / "alpha", "so do forward slashes");
#ifndef _WIN32
    expect(typedPath("Z:" + backslashed) == root / "alpha", "Wine's Z: drive is the root here");
    std::ofstream{root / "odd\\name"}.close();
    expect(typedPath((root / "odd\\name").string()) == root / "odd\\name",
           "a file that has a backslash in its name stays itself");
#endif
}

void listsFoldersOnly(const fs::path& root) {
    FolderChooser chooser;
    chooser.open(root);
    expect(chooser.current() == root && chooser.hasParent() && chooser.problem().empty(),
           "opens on the start");
    std::vector<std::string> names;
    for (const FolderEntry& entry : chooser.folders()) {
        names.push_back(entry.name);
    }
    expect(names == std::vector<std::string>{"alpha", "Beta"},
           "folders sort without case, files and dotfolders are skipped");
    expect(chooser.files().empty(), "no file is listed unless asked for");
}

void listsAcceptedFiles(const fs::path& root) {
    FolderChooser chooser;
    chooser.open(root / "file.txt", [](const fs::path& file) {
        return file.extension() == ".txt";
    });
    expect(chooser.current() == root, "a file's start opens on its folder");
    expect(chooser.files().size() == 1 && chooser.files().front().name == "file.txt" &&
               chooser.folders().size() == 2,
           "the accepted files are listed after the folders");
    chooser.enter(root / "alpha");
    expect(chooser.files().empty(), "the filter follows into a folder");
    chooser.enter(root);
    chooser.filter([](const fs::path& /*file*/) {
        return false;
    });
    expect(chooser.current() == root && chooser.files().empty() && chooser.folders().size() == 2,
           "another filter lists the same folder again");
}

void goingInAndUp(const fs::path& root) {
    FolderChooser chooser;
    chooser.open(root);
    chooser.enter(chooser.folders().front().path);
    expect(chooser.current() == root / "alpha" && chooser.folders().empty(),
           "a folder is gone into");
    expect(chooser.up() && chooser.current() == root, "up returns");
    FolderChooser top;
    top.open("/");
    expect(!top.hasParent() && !top.up() && top.current() == "/", "nothing is above the root");
}

void startBelowAMissingFolderFallsBackUp(const fs::path& root) {
    FolderChooser chooser;
    chooser.open(root / "gone" / "deeper");
    expect(chooser.current() == root, "a missing start opens on its nearest folder above");
}

} // namespace

int main() try {
    const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "folder_chooser";
    fs::remove_all(root);
    fs::create_directories(root / "alpha");
    fs::create_directories(root / "Beta");
    fs::create_directories(root / ".hidden");
    std::ofstream out{root / "file.txt"};
    out.close();
    typedPathsLoseQuotesAndTakeEitherSlash(root);
    listsFoldersOnly(root);
    listsAcceptedFiles(root);
    goingInAndUp(root);
    startBelowAMissingFolderFallsBackUp(root);
    fs::remove_all(root);
    std::printf("folder_chooser: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
