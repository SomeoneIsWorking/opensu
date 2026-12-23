// A Linux versioned install in a scratch root: which executables belong to one, an AppImage
// unpacked as the next version and staged without touching `current`, the version installed
// refused, a failed unpack staging nothing, and the start that promotes the staged folder,
// keeps the previous one and removes older versions, nothing else.
#include "service_menu.hpp"
#include "versioned_install.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using test::expect;

/// A stand-in AppImage: `--appimage-extract` writes squashfs-root/usr/bin/opensu, or fails.
fs::path fakeAppImage(const fs::path& dir, const std::string& name, bool unpacks) {
    const fs::path file = dir / name;
    std::ofstream{file} << "#!/bin/sh\n"
                        << (unpacks ? "mkdir -p squashfs-root/usr/bin && "
                                      "echo new > squashfs-root/usr/bin/opensu\n"
                                    : "exit 3\n");
    fs::permissions(file, fs::perms::owner_all);
    return file;
}

void version(const fs::path& root, const std::string& name) {
    fs::create_directories(root / name / "bin");
    std::ofstream{root / name / "bin" / "opensu"} << name;
}

std::string target(const fs::path& link) {
    std::error_code ec;
    return fs::read_symlink(link, ec).string();
}

} // namespace

int main() try {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "versioned_install"};
    const fs::path root = scratch.path() / "lib" / "opensu";
    version(root, "0.0");
    fs::create_directories(root / "dri-freeworld");
    version(root, "0.1");
    fs::create_directory_symlink("0.1", root / "current");

    expect(!update::VersionedInstall::of(scratch.path() / "build" / "src" / "opensu"),
           "a build tree's executable is no versioned install");
    const std::optional<update::VersionedInstall> found =
        update::VersionedInstall::of(root / "0.1" / "bin" / "opensu");
    expect(found.has_value(), "an executable in a version's bin is one");
    if (!found) {
        return 1;
    }
    const update::VersionedInstall& install = *found;
    expect(install.root() == root, "its root holds the versions");
    expect(install.command() == scratch.path() / "bin" / "opensu",
           "its command is the prefix's, which starts the current version");

    const fs::path good = fakeAppImage(scratch.path(), "openSU-0.2-x86_64.AppImage", true);
    const fs::path bad = fakeAppImage(scratch.path(), "broken.AppImage", false);
    expect(install.stage(good, "0.1") == "0.1 is the version installed",
           "the version installed is not staged again");
    expect(!install.stage(bad, "v0.2").empty() && !fs::exists(root / "next") &&
               !fs::exists(root / "0.2"),
           "a failed unpack stages nothing");
    expect(install.stage(good, "v0.2").empty(), "the AppImage is staged");
    expect(fs::is_regular_file(root / "0.2" / "bin" / "opensu") && target(root / "next") == "0.2" &&
               target(root / "current") == "0.1" && !fs::exists(root / ".staging"),
           "the unpacked tree is the next version; current stays until the next start");

    const std::optional<fs::path> promoted = install.promote();
    expect(promoted == root / "0.2" / "bin" / "opensu", "the start runs the staged version");
    expect(target(root / "current") == "0.2" && !fs::exists(root / "next"),
           "current is the staged version");
    expect(fs::exists(root / "0.1") && !fs::exists(root / "0.0"),
           "the previous version is kept and older ones removed");
    expect(fs::exists(root / "dri-freeworld"), "a folder that is no version stays");
    expect(!install.promote(), "nothing is staged after the start");

    const fs::path home = scratch.path() / "share home";
    const fs::path shipped = root / "0.2" / "share" / "kio" / "servicemenus";
    fs::create_directories(shipped);
    std::ofstream{shipped / "opensu-add.desktop"} << "[X]\nExec=opensu --add %f\n";
    const fs::path menu = home / "kio" / "servicemenus" / "opensu-add.desktop";
    const auto placed = [&menu] {
        std::ifstream in{menu};
        return std::string{std::istreambuf_iterator<char>{in}, {}};
    };
    const fs::path running = root / "0.2" / "bin" / "opensu";
    update::placeServiceMenu(running, running, home);
    expect(placed() == "[X]\nExec=" + install.command().string() + " --add %f\n",
           "an install that updated itself has the file manager's menu, by the lasting command");
    expect((fs::status(menu).permissions() & fs::perms::owner_exec) != fs::perms::none,
           "executable, as Dolphin asks");
    update::placeServiceMenu(running, "/my apps/openSU.AppImage", home);
    expect(placed() == "[X]\nExec=\"/my apps/openSU.AppImage\" --add %f\n",
           "an AppImage's names its file, quoted where it has a space");
    fs::remove(menu);
    update::placeServiceMenu(scratch.path() / "bin" / "opensu", scratch.path() / "bin" / "opensu",
                             home);
    expect(!fs::exists(menu), "any other openSU places none");

    expect(update::versionFolder("v1.2.3") == "1.2.3" && update::versionFolder("current").empty() &&
               update::versionFolder("../x").empty() && update::versionFolder(".x").empty(),
           "a release names a plain folder");

    std::puts("versioned_install: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
