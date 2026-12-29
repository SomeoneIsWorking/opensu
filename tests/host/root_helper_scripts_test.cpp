// The root helper's scripts, run for real against a temp root (OPENSU_SELECT_ROOT, honoured
// only for a non-root caller): the installer staged as openSU stages it, its helper and
// sudoers rule checked by the real visudo; the lights' strict colour and the five reports written
// to the Ally's configuration interface and nowhere else; the power profile and the armoury limits
// it writes; remote logins stopped and given back through systemctl and loginctl stand-ins.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <pwd.h>
#include <unistd.h>

#include "host/root_helper.hpp"
#include "launch/command.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using test::expect;

constexpr int skipped = 77;
constexpr std::size_t reportSize = 64;

std::string slurp(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << text;
}

struct Run {
    int status{-1};
    std::string output;
};

Run runSh(const std::vector<std::string>& argv) {
    const auto out = launch::runCaptured("/bin/sh", argv, launch::CaptureErrors::Merged);
    return out ? Run{out->status, out->output} : Run{};
}

fs::path freshRoot(const std::string& name) {
    const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "root-helper-scripts" / name;
    fs::remove_all(root);
    fs::create_directories(root);
    setenv("OPENSU_SELECT_ROOT", root.c_str(), 1);
    return root;
}

/// A hidraw node of ASUS's 0b05:1abe with `descriptor` as its report descriptor.
void hidraw(const fs::path& root, int number, const std::string& descriptor) {
    const fs::path dir = root / "sys/class/hidraw" / ("hidraw" + std::to_string(number));
    write(dir / "device/uevent", "DRIVER=asus_rog_ally\nHID_ID=0003:00000B05:00001ABE\n");
    write(dir / "device/report_descriptor", descriptor);
    write(root / "dev" / ("hidraw" + std::to_string(number)), "");
}

std::string report(std::initializer_list<unsigned char> bytes) {
    std::string out(reportSize, '\0');
    std::size_t at = 0;
    for (const unsigned char byte : bytes) {
        out[at++] = static_cast<char>(byte);
    }
    return out;
}

void theInstallerPlacesTheHelperAndAValidSudoersRule() {
    const fs::path root = freshRoot("installer");
    host::RootHelperPaths paths;
    paths.stage = root / "run" / "root-helper-install";
    paths.pkexec = "/usr/bin/pkexec";
    const host::RootStep step = host::stageRootStep(host::rootHelperInstallPlan(paths));
    expect(step.shown() ==
               "/usr/bin/pkexec /bin/sh " + (paths.stage / "install-root-helper.sh").string(),
           "the root step is pkexec running the staged installer through /bin/sh");
    expect(fs::is_regular_file(paths.stage / "root-install.sh"),
           "the shared steps are staged beside it");

    const std::string user = getpwuid(getuid())->pw_name;
    setenv("PKEXEC_UID", std::to_string(getuid()).c_str(), 1);
    const Run done = runSh({step.args.back()});
    expect(done.status == 0 && done.output == "opensu-install: start\nopensu-install: done\n",
           "the installer succeeds between the marker and done");
    const fs::path helper = root / "usr/local/libexec/opensu-root-helper";
    expect(slurp(helper) == slurp(fs::path{OPENSU_PACKAGING_DIR} / "opensu-root-helper.sh"),
           "the helper built into " OPENSU_DISPLAY_NAME " is installed");
    const fs::path rule = root / "etc/sudoers.d/zz-opensu-root-helper";
    expect(slurp(rule) == "# Installed by " OPENSU_DISPLAY_NAME ": " + user +
                              " may set the stick lights and the power limits, stop remote "
                              "logins, and hold Wi-Fi scans.\n" +
                              user +
                              " ALL=(root) NOPASSWD: /usr/local/libexec/opensu-root-helper\n",
           "the rule lets pkexec's user run the helper and nothing else");
    const auto checked = launch::runCaptured("/usr/sbin/visudo", {"-cf", rule.string()},
                                             launch::CaptureErrors::Merged);
    expect(checked && checked->status == 0, "the real visudo accepts the rule");
    setenv("PKEXEC_UID", "0", 1);
    expect(runSh({step.args.back()}).status == 1, "root as the user asking is refused");
}

void theHelperWritesFiveReportsToTheConfigurationInterface() {
    const fs::path root = freshRoot("helper");
    // A keyboard interface first, then the configuration one: vendor page 0xff31, report 0x5a.
    hidraw(root, 1, std::string{"\x05\x01\x09\x06\xa1\x01\x85\x01", 8});
    hidraw(root, 3, std::string{"\x06\x31\xff\x09\x76\xa1\x01\x85\x5a\xc0", 10});
    const std::string script = (fs::path{OPENSU_PACKAGING_DIR} / "opensu-root-helper.sh").string();
    const Run done = runSh({script, "ring-lights", "ff6000"});
    expect(done.status == 0, "a colour is set");
    expect(slurp(root / "dev/hidraw1").empty(), "the keyboard interface is left alone");
    expect(slurp(root / "dev/hidraw3") == report({0x5a, 'A', 'S', 'U', 'S', ' ', 'T', 'e', 'c', 'h',
                                                  '.', 'I', 'n', 'c', '.'}) +
                                              report({0x5a, 0xba, 0xc5, 0xc4, 0x03}) +
                                              report({0x5a, 0xb3, 0x00, 0x00, 0xff, 0x60, 0x00}) +
                                              report({0x5a, 0xb5}) + report({0x5a, 0xb4}),
           "start, full brightness, every zone Orange, set, apply");
    write(root / "dev/hidraw3", "");
    expect(runSh({script, "ring-lights", "000000"}).status == 0 &&
               slurp(root / "dev/hidraw3").substr(reportSize, reportSize) ==
                   report({0x5a, 0xba, 0xc5, 0xc4, 0x00}),
           "black turns the brightness off");
    write(root / "dev/hidraw3", "");
    expect(runSh({script, "ring-lights", "rainbow", "2"}).status == 0 &&
               slurp(root / "dev/hidraw3").substr(reportSize, 3 * reportSize) ==
                   report({0x5a, 0xba, 0xc5, 0xc4, 0x02}) +
                       report({0x5a, 0xb3, 0x00, 0x03, 0x00, 0x00, 0x00, 0xeb}) +
                       report({0x5a, 0xb5}),
           "rainbow 2 sets level 2 and the rainbow at medium speed");
    for (const char* level : {"0", "4", "x"}) {
        expect(runSh({script, "ring-lights", "rainbow", level}).status == 1,
               "the rainbow's level is 1 to 3");
    }
    for (const char* bad : {"FF6000", "ff600", "ff60000", "../x", "", "rainbow"}) {
        expect(runSh({script, "ring-lights", bad}).status == 1,
               "anything but six lower-case hex digits is refused");
    }
    expect(runSh({script, "ring-lights", "ff6000", "x"}).status == 1,
           "and so is a second argument");
    fs::remove_all(root / "sys/class/hidraw/hidraw3");
    const Run none = runSh({script, "ring-lights", "ff6000"});
    expect(none.status == 1 && none.output.find("no ROG Ally controller") != std::string::npos,
           "without the Ally's interface it says so");
}

/// An armoury limit at `current` within `low`..`high`, its firmware default `fallback`.
void limit(const fs::path& root, const char* name, int current, int low, int high, int fallback) {
    const fs::path dir = root / "sys/class/firmware-attributes/asus-armoury/attributes" / name;
    write(dir / "current_value", std::to_string(current) + "\n");
    write(dir / "min_value", std::to_string(low) + "\n");
    write(dir / "max_value", std::to_string(high) + "\n");
    write(dir / "default_value", std::to_string(fallback) + "\n");
}

std::string current(const fs::path& root, const char* name) {
    return slurp(root / "sys/class/firmware-attributes/asus-armoury/attributes" / name /
                 "current_value");
}

void powerSetsTheProfileAndTheArmouryLimits() {
    const fs::path root = freshRoot("power");
    // The Ally after PowerStation's bad write: 5 W everywhere.
    limit(root, "ppt_pl1_spl", 5, 7, 30, 30);
    limit(root, "ppt_pl2_sppt", 5, 15, 43, 43);
    limit(root, "ppt_pl3_fppt", 5, 15, 53, 53);
    write(root / "sys/firmware/acpi/platform_profile", "balanced\n");
    write(root / "sys/firmware/acpi/platform_profile_choices", "quiet balanced performance\n");
    const std::string script = (fs::path{OPENSU_PACKAGING_DIR} / "opensu-root-helper.sh").string();
    expect(runSh({script, "power", "performance", "30"}).status == 0, "performance is set");
    expect(slurp(root / "sys/firmware/acpi/platform_profile") == "performance\n" &&
               current(root, "ppt_pl1_spl") == "30\n" && current(root, "ppt_pl2_sppt") == "43\n" &&
               current(root, "ppt_pl3_fppt") == "53\n",
           "performance at 30 W is the firmware's own 30, 43 and 53");
    expect(runSh({script, "power", "balanced", "15"}).status == 0 &&
               current(root, "ppt_pl1_spl") == "15\n" && current(root, "ppt_pl2_sppt") == "22\n" &&
               current(root, "ppt_pl3_fppt") == "27\n",
           "balanced at 15 W keeps the defaults' proportion");
    expect(runSh({script, "power", "balanced", "15", "19"}).status == 0 &&
               current(root, "ppt_pl1_spl") == "15\n" && current(root, "ppt_pl2_sppt") == "19\n" &&
               current(root, "ppt_pl3_fppt") == "19\n",
           "its boosts go no higher than asked");
    expect(runSh({script, "power", "balanced", "20", "12"}).status == 0 &&
               current(root, "ppt_pl1_spl") == "20\n" && current(root, "ppt_pl2_sppt") == "20\n" &&
               current(root, "ppt_pl3_fppt") == "20\n",
           "and never under the sustained limit");
    expect(runSh({script, "power", "quiet", "3"}).status == 0 &&
               current(root, "ppt_pl1_spl") == "7\n" && current(root, "ppt_pl2_sppt") == "15\n" &&
               current(root, "ppt_pl3_fppt") == "15\n",
           "each limit stays within its own minimum");
    expect(runSh({script, "power", "performance", "99"}).status == 0 &&
               current(root, "ppt_pl1_spl") == "30\n" && current(root, "ppt_pl3_fppt") == "53\n",
           "and its maximum");
    for (const std::vector<std::string>& bad :
         std::vector<std::vector<std::string>>{{"power", "turbo", "30"},
                                               {"power", "performance", "0"},
                                               {"power", "performance", "30", "0"},
                                               {"power", "performance", "30", "35", "40"},
                                               {"power", "performance", "30x"},
                                               {"power", "performance", "-5"},
                                               {"power", "performance"},
                                               {"power", "../x", "30"}}) {
        std::vector<std::string> argv{script};
        argv.insert(argv.end(), bad.begin(), bad.end());
        expect(runSh(argv).status == 1, "a bad profile or watts is refused");
    }
    expect(current(root, "ppt_pl1_spl") == "30\n", "and writes nothing");
    write(root / "sys/firmware/acpi/platform_profile_choices", "balanced performance\n");
    expect(runSh({script, "power", "quiet", "10"}).status == 1,
           "a profile the platform lacks is refused");
    fs::remove_all(root / "sys/class/firmware-attributes");
    const Run none = runSh({script, "power", "performance", "30"});
    expect(none.status == 1 && none.output.find("no ASUS armoury") != std::string::npos,
           "without the armoury limits it says so");
    expect(runSh({script, "fans", "on"}).status == 1 && runSh({script}).status == 1,
           "an unknown command or none is refused");
}

/// A systemctl and loginctl that note what they are told in `calls`: sshd is on, ssh.socket is
/// not; the player is at the machine as 1000 and logged in from elsewhere too, 1001 only runs
/// things, and root is logged in from elsewhere.
void serviceStandIns(const fs::path& root) {
    const std::string note = "echo \"${0##*/} $*\" >>\"" + (root / "calls").string() + "\"\n";
    write(root / "bin/systemctl", "#!/bin/sh\ncase $1 in\nis-enabled | is-active)\n"
                                  "    [ \"$3\" = sshd.service ] && [ ! -e \"" +
                                      (root / "stopped").string() + "\" ] ;;\n*)\n    " + note +
                                      "    ;;\nesac\n");
    write(root / "bin/loginctl",
          "#!/bin/sh\ncase $1 in\n"
          "list-sessions) printf '2 1000 player seat0\\n7 1000 player -\\n9 0 root -\\n' ;;\n"
          "list-users) printf '0 root\\n970 greeter\\n1000 player\\n1001 agent\\n' ;;\n"
          "show-session)\n    case $2$3 in\n"
          "    2--property=Seat) echo seat0 ;;\n    2--property=User) echo 1000 ;;\n"
          "    2--property=Remote) echo no ;;\n    *Remote) echo yes ;;\n    esac ;;\n"
          "*)\n    " +
              note + "    ;;\nesac\n");
    for (const char* name : {"systemctl", "loginctl"}) {
        fs::permissions(root / "bin" / name, fs::perms::owner_exec, fs::perm_options::add);
    }
}

void remoteLoginsStopAndComeBack() {
    const fs::path root = freshRoot("remote-logins");
    serviceStandIns(root);
    const std::string script = (fs::path{OPENSU_PACKAGING_DIR} / "opensu-root-helper.sh").string();
    expect(runSh({script, "remote-logins", "off"}).status == 0, "remote logins are stopped");
    expect(slurp(root / "calls") == "systemctl disable --quiet --now sshd.service\n"
                                    "loginctl terminate-session 7\n"
                                    "loginctl terminate-session 9\n"
                                    "loginctl terminate-user 1001\n",
           "the server that was on stops, every login from elsewhere ends, and the account nobody "
           "is at the machine with; the player's own session stays");
    // Off again, as at each start.
    write(root / "stopped", "");
    expect(runSh({script, "remote-logins", "off"}).status == 0, "stopped twice");
    fs::remove(root / "calls");
    expect(runSh({script, "remote-logins", "on"}).status == 0 &&
               slurp(root / "calls") == "systemctl enable --quiet --now sshd.service\n",
           "only the server that was on comes back");
    fs::remove(root / "calls");
    expect(runSh({script, "remote-logins", "on"}).status == 0 && !fs::exists(root / "calls"),
           "on with nothing taken changes nothing");
    expect(runSh({script, "remote-logins"}).status == 1 &&
               runSh({script, "remote-logins", "maybe"}).status == 1,
           "anything but on or off is refused");
}

/// A wpa_supplicant whose one network has NetworkManager's rule until it is given another.
void wifiScansAreHeldAndComeBack() {
    const fs::path root = freshRoot("wifi-scans");
    const std::string rule = (root / "rule").string();
    write(root / "rule", "simple:30:-70:86400");
    write(root / "bin/systemctl", "#!/bin/sh\n[ -e '" + rule + "' ]\n");
    write(
        root / "bin/busctl",
        "#!/bin/sh\nnetwork=/fi/w1/wpa_supplicant1/Interfaces/0/Networks/3\n"
        "case $2 in\nset-property)\n    [ \"$4\" = $network ] && [ \"$9\" = bgscan ] || exit 1\n"
        "    shift 10\n    printf %s \"$1\" >'" +
            rule +
            "' ;;\n"
            "*)\n    case $6 in\n"
            "    Interfaces) echo 'ao 2 \"/fi/w1/wpa_supplicant1/Interfaces/0\" "
            "\"/fi/w1/wpa_supplicant1/Interfaces/1\"' ;;\n"
            "    CurrentNetwork)\n        case $4 in\n        */0) echo \"o \\\"$network\\\"\" ;;\n"
            "        *) echo 'o \"/\"' ;;\n        esac ;;\n"
            "    Properties) printf 'a{sv} 3 \"ssid\" s \"\\\\\"home\\\\\"\" \"bgscan\" s "
            "\"\\\\\"%s\\\\\"\" \"mode\" s \"0\"\\n' \"$(cat '" +
            rule +
            "')\" ;;\n"
            "    esac ;;\nesac\n");
    for (const char* name : {"systemctl", "busctl"}) {
        fs::permissions(root / "bin" / name, fs::perms::owner_exec, fs::perm_options::add);
    }
    fs::create_directories(root / "run");
    const std::string script = (fs::path{OPENSU_PACKAGING_DIR} / "opensu-root-helper.sh").string();
    expect(runSh({script, "wifi-scans", "off"}).status == 0 &&
               slurp(root / "rule") == "simple:86400:-120:86400",
           "the network in use looks for no other");
    expect(runSh({script, "wifi-scans", "off"}).status == 0, "held twice");
    expect(runSh({script, "wifi-scans", "on"}).status == 0 &&
               slurp(root / "rule") == "simple:30:-70:86400",
           "the rule it had comes back");
    expect(!fs::exists(root / "run/opensu-wifi-scans") &&
               runSh({script, "wifi-scans", "on"}).status == 0,
           "and nothing is left to give back");
    fs::remove(root / "rule");
    expect(runSh({script, "wifi-scans", "off"}).status == 0,
           "without wpa_supplicant nothing is done");
    expect(runSh({script, "wifi-scans"}).status == 1, "anything but on or off is refused");
}

} // namespace

int main() try {
    if (geteuid() == 0) {
        std::fprintf(stderr, "SKIP: the scripts honour the test root only for a non-root caller\n");
        return skipped;
    }
    theInstallerPlacesTheHelperAndAValidSudoersRule();
    theHelperWritesFiveReportsToTheConfigurationInterface();
    powerSetsTheProfileAndTheArmouryLimits();
    remoteLoginsStopAndComeBack();
    wifiScansAreHeldAndComeBack();
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
