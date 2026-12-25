// yuzu's line's qt-config.ini as a launch reads it: the update check off, SDL bindings on the
// virtual pads, a Pro Controller for a player without any; INI values set in place.
#include "library/yuzu_config.hpp"

#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>

#include "library/ini_file.hpp"
#include "support/launch_writes.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using opensu::library::IniKey;
using opensu::library::iniValueIn;
using opensu::library::LaunchSetup;
using opensu::library::withIniValue;
using opensu::library::yuzuLaunchSettings;
using opensu::library::yuzuSettingsFile;
using opensu::test::expect;
using opensu::test::rewriteWritesNothing;
using opensu::test::writtenOver;

constexpr std::string_view sdlGuid = "0300cece5e0400008e02000010010000";
// Eden zeroes the name's CRC.
constexpr std::string_view guid = "030000005e0400008e02000010010000";

// Eden's own layout: player 1 on the keyboard, player 2 on an Xbox pad.
constexpr std::string_view player =
    "[Controls]\n"
    "player_0_connected\\default=true\n"
    "player_0_connected=true\n"
    "player_1_connected\\default=false\n"
    "player_1_connected=true\n"
    "player_0_button_a\\default=false\n"
    "player_0_button_a=\"engine:keyboard,code:67,toggle:0\"\n"
    "player_1_button_a\\default=false\n"
    "player_1_button_a=\"engine:sdl,guid:060000005e040000ea02000008040000,port:0,button:1\"\n"
    "player_1_lstick\\default=false\n"
    "player_1_lstick=\"engine:sdl,guid:060000005e040000ea02000008040000,axis_x:0,port:0,"
    "axis_y:1\"\n"
    "player_1_button_screenshot=[empty]\n"
    "\n"
    "[UI]\n"
    "check_for_updates\\default=true\n"
    "check_for_updates=true\n";

std::string value(std::string_view ini, const IniKey& key) {
    return iniValueIn(ini, key).value_or("<none>");
}

void testIniValue() {
    const std::string_view ini = "[A]\nk=1\n\n[B]\nk = 2\n";
    expect(value(ini, {"B", "k"}) == "2", "a value is read from its section");
    expect(withIniValue(ini, {"A", "k"}, "9") == "[A]\nk=9\n\n[B]\nk = 2\n", "a key is replaced");
    expect(withIniValue(ini, {"A", "j"}, "3") == "[A]\nk=1\nj=3\n\n[B]\nk = 2\n",
           "a new key goes after the section's last setting");
    expect(withIniValue(ini, {"C", "j"}, "3") == std::string{ini} + "[C]\nj=3\n",
           "a new section goes at the end");
    expect(withIniValue("", {"C", "j"}, "3") == "[C]\nj=3\n", "an empty file gains the section");
}

void testUpdateCheck() {
    const std::string run = yuzuLaunchSettings(player, "");
    expect(value(run, {"UI", "check_for_updates"}) == "false", "the update check is off");
    expect(value(run, {"UI", "check_for_updates\\default"}) == "false",
           "Eden reads the value, not its default");
    expect(value(run, {"Controls", "player_1_button_a"}) ==
               value(player, {"Controls", "player_1_button_a"}),
           "without virtual pads the bindings stay");
}

void testPads() {
    const std::string run = yuzuLaunchSettings(player, sdlGuid);
    expect(value(run, {"Controls", "player_1_button_a"}) ==
               "\"engine:sdl,guid:" + std::string{guid} + ",port:1,button:1\"",
           "an SDL binding plays the Nth virtual pad, its button kept");
    expect(value(run, {"Controls", "player_1_lstick"}) ==
               "\"engine:sdl,guid:" + std::string{guid} + ",axis_x:0,port:1,axis_y:1\"",
           "a stick is retargeted the same way");
    expect(value(run, {"Controls", "player_0_button_a"}) ==
               "\"engine:sdl,guid:" + std::string{guid} + ",port:0,button:1\"",
           "a keyboard player 1 gets the first virtual pad's A");
    expect(value(run, {"Controls", "player_0_button_zr"}) ==
               "\"engine:sdl,guid:" + std::string{guid} +
                   ",port:0,threshold:0.500000,axis:5,"
                   "invert:+\"",
           "ZR is the right trigger's axis");
    expect(value(run, {"Controls", "player_0_button_screenshot"}) == "[empty]",
           "a button the virtual pad lacks is left unbound");
    expect(value(run, {"Controls", "player_0_type"}) == "0", "player 1 is a Pro Controller");
    expect(value(run, {"Controls", "player_0_connected"}) == "true", "player 1 is connected");
    expect(value(run, {"Controls", "player_2_button_a"}) == "<none>",
           "a disconnected player without SDL bindings is left alone");
    expect(yuzuLaunchSettings(run, sdlGuid) == run, "a file already set stays as it is");
    const std::string fresh = yuzuLaunchSettings("", sdlGuid);
    expect(value(fresh, {"Controls", "player_0_connected"}) == "true" &&
               value(fresh, {"Controls", "player_0_button_b"}).find(",button:0") !=
                   std::string::npos,
           "a player with no settings file still plays the first virtual pad");
}

// A handheld player 1 as Eden sets it: player 1 Handheld and off, the handheld on the keyboard.
constexpr std::string_view handheldPlayer =
    "[Controls]\n"
    "player_0_type\\default=false\n"
    "player_0_type=4\n"
    "player_0_connected\\default=false\n"
    "player_0_connected=false\n"
    "player_0_button_a\\default=false\n"
    "player_0_button_a=\"engine:keyboard,code:67,toggle:0\"\n"
    "player_8_type\\default=false\n"
    "player_8_type=4\n"
    "player_8_connected\\default=false\n"
    "player_8_connected=true\n"
    "player_8_button_a\\default=false\n"
    "player_8_button_a=\"engine:keyboard,code:67,toggle:0\"\n";

void testLayout() {
    const std::string run = yuzuLaunchSettings("", sdlGuid);
    const auto button = [&](std::string_view key) {
        return value(run, {"Controls", "player_0_" + std::string{key}});
    };
    // Positional, as the Azahar rule and Eden's own xpad mapping: the button where Switch A sits.
    expect(button("button_a").ends_with(",button:1\"") &&
               button("button_b").ends_with(",button:0\""),
           "Switch A is the east button (xpad B), B the south one");
    expect(button("button_x").ends_with(",button:3\"") &&
               button("button_y").ends_with(",button:2\""),
           "Switch X is the north button (xpad Y), Y the west one");
}

void testHandheld() {
    const std::string run = yuzuLaunchSettings(handheldPlayer, sdlGuid);
    expect(value(run, {"Controls", "player_8_button_a"}) ==
               "\"engine:sdl,guid:" + std::string{guid} + ",port:0,button:1\"",
           "a connected handheld plays the first virtual pad");
    expect(value(run, {"Controls", "player_8_type"}) == "4", "the handheld stays a Handheld");
    expect(value(run, {"Controls", "player_0_connected"}) == "false" &&
               value(run, {"Controls", "player_0_button_a"}) ==
                   value(handheldPlayer, {"Controls", "player_0_button_a"}),
           "player 1 stays off while the handheld is player 1's controller");
    const std::string docked = yuzuLaunchSettings(player, sdlGuid);
    expect(value(docked, {"Controls", "player_8_button_a"}) == "<none>",
           "a disconnected handheld without SDL bindings is left alone");
    const std::string sdlHandheld =
        withIniValue(player, {"Controls", "player_8_button_b"},
                     "\"engine:sdl,guid:060000005e040000ea02000008040000,port:3,button:0\"");
    expect(value(yuzuLaunchSettings(sdlHandheld, sdlGuid), {"Controls", "player_8_button_b"}) ==
               "\"engine:sdl,guid:" + std::string{guid} + ",port:0,button:0\"",
           "the handheld's SDL bindings play the first virtual pad");
}

void testMotion() {
    const std::string bound = "\"engine:sdl,guid:" + std::string{guid} + ",port:0,motion:0\"";
    const auto motionOf = [](std::string_view ini, const char* controller) {
        return value(ini, {"Controls", controller + std::string{"_motionleft"}}) + " " +
               value(ini, {"Controls", controller + std::string{"_motionright"}});
    };
    const std::string run = yuzuLaunchSettings(player, sdlGuid, true);
    expect(motionOf(run, "player_0") == bound + " " + bound,
           "a pad with motion sensors turns player 1");
    expect(motionOf(run, "player_1") == "<none> <none>", "another player's motion is left alone");
    expect(motionOf(yuzuLaunchSettings(run, sdlGuid, false), "player_0") == "[empty] [empty]",
           "a pad without them is not read as a controller in free fall");
    expect(motionOf(yuzuLaunchSettings(handheldPlayer, sdlGuid, true), "player_8") ==
               bound + " " + bound,
           "a connected handheld turns with it");
    const std::string phone =
        withIniValue(run, {"Controls", "player_0_motionleft"}, "\"engine:cemuhookudp,motion:0\"");
    expect(value(yuzuLaunchSettings(phone, sdlGuid, true), {"Controls", "player_0_motionleft"}) ==
               "\"engine:cemuhookudp,motion:0\"",
           "a motion source set up beside a pad's bindings stays");
}

void testWrites() {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "yuzu-config"};
    const LaunchSetup setup{.emulatorId = std::string{"eden"},
                            .config = scratch.path(),
                            .data = {},
                            .padGuid = std::string{sdlGuid}};
    expect(writtenOver(setup, scratch.path() / yuzuSettingsFile, player) ==
               yuzuLaunchSettings(player, sdlGuid),
           "Eden's settings are written in place");
    expect(rewriteWritesNothing(setup), "a second launch writes nothing");
}

} // namespace

int main() try {
    testIniValue();
    testUpdateCheck();
    testPads();
    testLayout();
    testHandheld();
    testMotion();
    testWrites();
    std::printf("yuzu_config: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
