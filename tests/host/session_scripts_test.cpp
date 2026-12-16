// The root-run scripts, run for real against a temp root (OPENSU_SELECT_ROOT, honoured only
// for a non-root caller): the selector's strict arguments and the files it writes, in the autologin
// and the no-autologin setups under SDDM and plasmalogin, and the installer staged as openSU
// stages it, with its files and sudoers rule checked by the real visudo.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <pwd.h>
#include <unistd.h>

#include "host/session_mode.hpp"
#include "launch/command.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using test::expect;

constexpr int skipped = 77;
constexpr const char* entryPath = "/usr/local/share/wayland-sessions/opensu.desktop";

struct Run {
    int status{-1};
    std::string output;
};

std::string slurp(const fs::path& file) {
    std::ifstream in{file};
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file} << text;
}

/// A fresh machine root and the scripts run against it.
struct Machine {
    explicit Machine(const std::string& name)
        : root{fs::path{OPENSU_TEST_SCRATCH} / "session-scripts" / name} {
        fs::remove_all(root);
        fs::create_directories(root);
        setenv("OPENSU_SELECT_ROOT", root.c_str(), 1);
        user = getpwuid(getuid())->pw_name;
        setenv("SUDO_USER", user.c_str(), 1);
    }

    [[nodiscard]] Run run(const std::string& script, const std::vector<std::string>& args) const {
        std::vector<std::string> argv{(fs::path{OPENSU_PACKAGING_DIR} / script).string()};
        argv.insert(argv.end(), args.begin(), args.end());
        const auto out = launch::runCaptured("/bin/sh", argv, launch::CaptureErrors::Merged);
        return out ? Run{out->status, out->output} : Run{};
    }
    [[nodiscard]] Run select(const std::vector<std::string>& args) const {
        return run("opensu-session-select.sh", args);
    }
    [[nodiscard]] fs::path at(const std::string& path) const {
        return root / path.substr(1);
    }
    void installEntry() const {
        write(at(entryPath), "[Desktop Entry]\nExec=/x/bin/opensu --session\n");
    }
    /// This machine's setup: kde_settings.conf autologin into steam-picker.
    void autologin(const std::string& autologinUser) const {
        write(at("/etc/sddm.conf.d/kde_settings.conf"),
              "[Autologin]\nRelogin=true\nSession=steam-picker\nUser=" + autologinUser +
                  "\n\n[Theme]\nCurrent=breeze\n");
    }

    fs::path root;
    std::string user;
};

void theSelectorTakesOnlyTheTwoFixedArguments() {
    const Machine machine{"arguments"};
    machine.installEntry();
    machine.autologin(machine.user);
    for (const std::vector<std::string>& bad :
         std::vector<std::vector<std::string>>{{},
                                               {"OPENSU"},
                                               {"plasma"},
                                               {""},
                                               {"opensu;id"},
                                               {"opensu restore"},
                                               {"opensu", "restore"},
                                               {"-h"},
                                               {"../opensu"}}) {
        const Run run = machine.select(bad);
        expect(run.status == 1, "a free-form or missing argument is refused");
    }
    expect(!fs::exists(machine.at("/etc/sddm.conf.d/zz-opensu-session.conf")),
           "and nothing was written");
    setenv("SUDO_USER", "", 1);
    expect(machine.select({"opensu"}).status == 1, "without sudo's user it refuses");
    for (const char* name : {"root", "a b", "x;y", "1abc", "$(id)"}) {
        setenv("SUDO_USER", name, 1);
        expect(machine.select({"opensu"}).status == 1,
               "a user name outside the pattern is refused");
    }
    setenv("SUDO_USER", machine.user.c_str(), 1);
    unsetenv("OPENSU_SELECT_ROOT");
    expect(machine.select({"opensu"}).status == 1, "a non-root caller needs the test root");
    setenv("OPENSU_SELECT_ROOT", machine.root.c_str(), 1);
}

void withAutologinTheDropInSetsTheSessionAndRestoreRemovesIt() {
    const Machine machine{"autologin"};
    machine.installEntry();
    machine.autologin(machine.user);
    const fs::path dropIn = machine.at("/etc/sddm.conf.d/zz-opensu-session.conf");
    const fs::path memory = machine.at("/var/lib/opensu/previous-session");

    const Run first = machine.select({"opensu"});
    expect(first.status == 0, "selecting " OPENSU_DISPLAY_NAME " succeeds");
    expect(slurp(dropIn) == "# Written by opensu-session-select; \"restore\" undoes it.\n"
                            "[Autologin]\nSession=opensu\n",
           "the drop-in sets only the autologin session");
    expect(slurp(memory) == "autologin=steam-picker\nlast=\n",
           "the previous autologin session is remembered");
    expect(!fs::exists(machine.at("/var/lib/sddm/state.conf")),
           "the remembered last session is not touched when autologin is on");

    write(machine.at("/etc/sddm.conf.d/kde_settings.conf"),
          "[Autologin]\nSession=changed-later\nUser=" + machine.user + "\n");
    expect(machine.select({"opensu"}).status == 0, "selecting twice succeeds");
    expect(slurp(memory) == "autologin=steam-picker\nlast=\n", "only the first time is remembered");

    expect(machine.select({"restore"}).status == 0, "restore succeeds");
    expect(!fs::exists(dropIn) && !fs::exists(memory),
           "restore removes the drop-in and the memory");
    expect(machine.select({"restore"}).status == 0, "restoring twice is fine");
}

void autologinForAnotherUserOrFromTheMainFileIsRefused() {
    const Machine other{"autologin-other"};
    other.installEntry();
    other.autologin("somebody");
    const Run run = other.select({"opensu"});
    expect(run.status == 1 && run.output.find("another user") != std::string::npos,
           "autologin for someone else is not changed");
    expect(!fs::exists(other.at("/etc/sddm.conf.d/zz-opensu-session.conf")), "nothing was written");

    const Machine main{"autologin-main"};
    main.installEntry();
    main.autologin(main.user);
    write(main.at("/etc/sddm.conf"), "[Autologin]\nSession=plasma\n");
    const Run beaten = main.select({"opensu"});
    expect(beaten.status == 1 && beaten.output.find("/etc/sddm.conf") != std::string::npos,
           "a Session= in /etc/sddm.conf, which beats drop-ins, is refused");

    const Machine missing{"entry-missing"};
    missing.autologin(missing.user);
    expect(missing.select({"opensu"}).status == 1, "without the session entry it refuses");
}

void withoutAutologinTheRememberedLastSessionIsSetAndPutBack() {
    const Machine machine{"last-session"};
    machine.installEntry();
    const fs::path state = machine.at("/var/lib/sddm/state.conf");
    write(state,
          "[Last]\nUser=" + machine.user +
              "\nSession=/usr/share/wayland-sessions/plasma.desktop\n\n[Other]\nSession=keep\n");

    expect(machine.select({"opensu"}).status == 0, "selecting " OPENSU_DISPLAY_NAME " succeeds");
    expect(slurp(state) == "[Last]\nUser=" + machine.user + "\nSession=" + entryPath +
                               "\n\n[Other]\nSession=keep\n",
           "SDDM's last session is " OPENSU_DISPLAY_NAME "'s entry, and nothing else changed");
    expect(!fs::exists(machine.at("/etc/sddm.conf.d/zz-opensu-session.conf")),
           "no drop-in without autologin");
    expect(slurp(machine.at("/var/lib/opensu/previous-session")) ==
               "autologin=\nlast=/usr/share/wayland-sessions/plasma.desktop\n",
           "the previous last session is remembered");

    expect(machine.select({"restore"}).status == 0, "restore succeeds");
    expect(slurp(state) == "[Last]\nUser=" + machine.user +
                               "\nSession=/usr/share/wayland-sessions/plasma.desktop\n\n"
                               "[Other]\nSession=keep\n",
           "the last session is put back");

    const Machine fresh{"last-session-fresh"};
    fresh.installEntry();
    expect(fresh.select({"opensu"}).status == 0, "selecting works with no state file");
    expect(slurp(fresh.at("/var/lib/sddm/state.conf")) ==
               std::string{"[Last]\nSession="} + entryPath + "\n",
           "the state file is created");
    expect(fresh.select({"restore"}).status == 0, "restore succeeds");
    expect(slurp(fresh.at("/var/lib/sddm/state.conf")) == "[Last]\n",
           "and the key it added is gone");
}

void restoreLeavesALastSessionThePlayerChoseAlone() {
    const Machine machine{"last-session-chosen"};
    machine.installEntry();
    expect(machine.select({"opensu"}).status == 0, "selecting " OPENSU_DISPLAY_NAME " succeeds");
    write(machine.at("/var/lib/sddm/state.conf"),
          "[Last]\nSession=/usr/share/xsessions/other.desktop\n");
    expect(machine.select({"restore"}).status == 0, "restore succeeds");
    expect(slurp(machine.at("/var/lib/sddm/state.conf")) ==
               "[Last]\nSession=/usr/share/xsessions/other.desktop\n",
           "a session chosen at the login screen since is not overwritten");
}

/// opensu-os: plasmalogin runs, with SDDM's autologin kept from the previous install beside it.
void underPlasmaloginItsDropInSetsTheSessionAndRestoreEmptiesIt() {
    const Machine machine{"plasmalogin"};
    machine.installEntry();
    machine.autologin("somebody");
    const fs::path link = machine.at("/etc/systemd/system/display-manager.service");
    fs::create_directories(link.parent_path());
    fs::create_symlink("/usr/lib/systemd/system/plasmalogin.service", link);
    write(machine.at("/etc/plasmalogin.conf"), "[Autologin]\n#Relogin=false\n");
    write(machine.at("/etc/plasmalogin.conf.d/opensu-os-autologin.conf"),
          "[Autologin]\nUser=" + machine.user + "\nSession=plasma\n");
    const fs::path dropIn = machine.at("/etc/plasmalogin.conf.d/zz-opensu-session.conf");

    expect(machine.select({"opensu"}).status == 0,
           "selecting " OPENSU_DISPLAY_NAME " succeeds; SDDM's other user is not read");
    expect(slurp(dropIn) == "# Written by opensu-session-select; \"restore\" undoes it.\n"
                            "[Autologin]\nSession=opensu\n",
           "plasmalogin's drop-in sets only the autologin session");
    expect(!fs::exists(machine.at("/etc/sddm.conf.d/zz-opensu-session.conf")),
           "SDDM's files are left alone");
    expect(slurp(machine.at("/var/lib/opensu/previous-session")) == "autologin=plasma\nlast=\n",
           "plasmalogin's autologin session is remembered");
    expect(machine.select({"restore"}).status == 0, "restore succeeds");
    expect(slurp(dropIn) == "# Written by opensu-session-select; \"opensu\" fills it.\n",
           "restore empties plasmalogin's drop-in, which it lists only when it starts");
    expect(machine.select({"opensu"}).status == 0 &&
               slurp(dropIn).find("Session=opensu\n") != std::string::npos,
           "and the next switch fills it again");
    expect(machine.select({"restore"}).status == 0, "and restore empties it again");

    write(machine.at("/etc/plasmalogin.conf"), "[Autologin]\nSession=plasma\n");
    const Run beaten = machine.select({"opensu"});
    expect(beaten.status == 1 && beaten.output.find("/etc/plasmalogin.conf ") != std::string::npos,
           "a Session= in /etc/plasmalogin.conf, which beats drop-ins, is refused");

    const Machine greeted{"plasmalogin-greeted"};
    greeted.installEntry();
    const fs::path greetedLink = greeted.at("/etc/systemd/system/display-manager.service");
    fs::create_directories(greetedLink.parent_path());
    fs::create_symlink("/usr/lib/systemd/system/plasmalogin.service", greetedLink);
    const Run refused = greeted.select({"opensu"});
    expect(refused.status == 1 && refused.output.find("login screen") != std::string::npos,
           "without plasmalogin autologin it refuses");
    expect(!fs::exists(greeted.at("/var/lib/opensu/previous-session")) &&
               !fs::exists(greeted.at("/var/lib/sddm/state.conf")),
           "and writes nothing");
}

void theInstallerPlacesTheThreeFilesAndAValidSudoersRule() {
    const Machine machine{"installer"};
    host::SessionPaths paths;
    paths.program = machine.root / "my games" / "OpenSU.AppImage";
    paths.stage = machine.root / "run" / "session-install";
    paths.pkexec = "/usr/bin/pkexec";
    const host::RootStep step = host::stageRootStep(host::installPlan(paths));
    expect(step.shown() ==
               "/usr/bin/pkexec /bin/sh " + (paths.stage / "install-session.sh").string(),
           "the root step is pkexec running the staged installer through /bin/sh");
    expect((fs::status(paths.stage).permissions() &
            (fs::perms::group_all | fs::perms::others_all)) == fs::perms::none,
           "the staged files are the user's alone");
    const std::string entry = slurp(paths.stage / "opensu.desktop");
    expect(entry.find("\nExec=\"" + paths.program.string() + "\" --session\n") != std::string::npos,
           "the entry starts this " OPENSU_DISPLAY_NAME ", its path quoted for the space");

    const auto run = [&] {
        const auto out =
            launch::runCaptured("/bin/sh", {step.args.back()}, launch::CaptureErrors::Merged);
        return out ? Run{out->status, out->output} : Run{};
    };
    setenv("PKEXEC_UID", std::to_string(getuid()).c_str(), 1);
    const Run done = run();
    expect(done.status == 0, "the installer succeeds");
    expect(done.output.starts_with("opensu-install: start\n") &&
               done.output.ends_with("opensu-install: done\n"),
           "it opens with the marker and ends done");
    expect(slurp(machine.at("/usr/local/share/wayland-sessions/opensu.desktop")) == entry,
           "the session entry is installed where SDDM reads it");
    expect(slurp(machine.at("/usr/local/share/applications/opensu-switch-to-session.desktop")) ==
               slurp(paths.stage / "opensu-switch-to-session.desktop"),
           "the desktop's Switch to " OPENSU_DISPLAY_NAME " entry is installed");
    expect(slurp(paths.stage / "opensu-switch-to-session.desktop")
                   .find("\nExec=\"" + paths.program.string() + "\" --switch-to-session\n") !=
               std::string::npos,
           "and it switches this " OPENSU_DISPLAY_NAME);
    expect(slurp(machine.at("/usr/local/libexec/opensu-session-select")) ==
               slurp(fs::path{OPENSU_PACKAGING_DIR} / "opensu-session-select.sh"),
           "the selector built into " OPENSU_DISPLAY_NAME " is installed");
    expect((fs::status(machine.at("/usr/local/libexec/opensu-session-select")).permissions() &
            fs::perms::others_write) == fs::perms::none,
           "and nobody else can write it");
    const fs::path rule = machine.at("/etc/sudoers.d/zz-opensu-session-select");
    const std::string selector = "/usr/local/libexec/opensu-session-select";
    expect(slurp(rule) == "# Installed by " OPENSU_DISPLAY_NAME ": " + machine.user +
                              " may switch the login session between " OPENSU_DISPLAY_NAME
                              " and the desktop.\n" +
                              machine.user + " ALL=(root) NOPASSWD: " + selector + " opensu, " +
                              selector + " restore\n",
           "the sudoers rule names pkexec's user and the selector with each fixed argument");
    expect(fs::status(rule).permissions() == (fs::perms::owner_read | fs::perms::group_read),
           "it is mode 0440");
    const auto checked = launch::runCaptured("/usr/sbin/visudo", {"-cf", rule.string()},
                                             launch::CaptureErrors::Merged);
    expect(checked && checked->status == 0, "the real visudo accepts the rule");
    expect(!fs::exists(machine.at("/etc/sudoers.d/.zz-opensu-session-select.new")),
           "no staging file is left");
    const fs::path emptyDropIn = machine.at("/etc/plasmalogin.conf.d/zz-opensu-session.conf");
    expect(!fs::exists(emptyDropIn), "under SDDM no plasmalogin drop-in is placed");
    const fs::path manager = machine.at("/etc/systemd/system/display-manager.service");
    fs::create_directories(manager.parent_path());
    fs::create_symlink("/usr/lib/systemd/system/plasmalogin.service", manager);
    expect(run().status == 0 &&
               slurp(emptyDropIn) == "# Written by opensu-session-select; \"opensu\" fills it.\n",
           "under plasmalogin an empty drop-in is placed, for plasmalogin to list when it starts");
    fs::remove(manager);

    setenv("PKEXEC_UID", "0", 1);
    expect(run().status == 1, "root as the user asking is refused");
    setenv("PKEXEC_UID", "12x", 1);
    expect(run().status == 1, "a uid that is no number is refused");
    unsetenv("PKEXEC_UID");
    expect(run().status == 1, "without pkexec's user it refuses");
    setenv("PKEXEC_UID", std::to_string(getuid()).c_str(), 1);
    fs::remove(paths.stage / "opensu.desktop");
    const Run missing = run();
    expect(missing.status == 1 &&
               missing.output.find("opensu.desktop is missing") != std::string::npos,
           "without the staged entry it says which file is missing");
}

} // namespace

int main() try {
    if (geteuid() == 0) {
        std::fprintf(stderr, "SKIP: the scripts honour the test root only for a non-root caller\n");
        return skipped;
    }
    theSelectorTakesOnlyTheTwoFixedArguments();
    withAutologinTheDropInSetsTheSessionAndRestoreRemovesIt();
    autologinForAnotherUserOrFromTheMainFileIsRefused();
    withoutAutologinTheRememberedLastSessionIsSetAndPutBack();
    restoreLeavesALastSessionThePlayerChoseAlone();
    underPlasmaloginItsDropInSetsTheSessionAndRestoreEmptiesIt();
    theInstallerPlacesTheThreeFilesAndAValidSudoersRule();
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
