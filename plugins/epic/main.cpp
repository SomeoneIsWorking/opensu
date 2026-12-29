// The Epic Games plugin: answers openSU in JSON lines (docs/design/plugin-programs.md).
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string_view>

#include "epic_plugin.hpp"

namespace {

/// The plugin's folders, with legendary's where it looks for its own, and Heroic's of it.
opensu::epic::Folders foldersFor(const char* data) {
    const auto named = [](const char* name) {
        const char* value = std::getenv(name);
        return std::filesystem::path{value == nullptr ? "" : value};
    };
    const std::filesystem::path home = named("HOME");
    std::filesystem::path config = named("XDG_CONFIG_HOME");
    if (config.empty()) {
        config = home / ".config";
    }
    const std::filesystem::path own = named("LEGENDARY_CONFIG_PATH");
    const std::filesystem::path heroic{"heroic/legendaryConfig/legendary"};
    return {
        .data = data,
        .legendary = own.empty() ? config / "legendary" : own,
        .others = {{.program = "Heroic", .legendary = config / heroic},
                   {.program = "Heroic",
                    .legendary = home / ".var/app/com.heroicgameslauncher.hgl/config" / heroic}}};
}

} // namespace

int main(int argc, char** argv) try {
    if (argc != 2 || std::string_view{argv[1]} == "--help") {
        std::cout
            << "Usage: opensu-epic FOLDER\n"
               "The Epic Games plugin of openSU: answers JSON lines on stdin and stdout, and\n"
               "keeps the sign-in and what it knows of the games in FOLDER.\n";
        return argc == 2 ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    const opensu::net::WebClient web;
    const opensu::epic::Hosts hosts;
    return opensu::epic::answerOpensu(hosts, web, foldersFor(argv[1]));
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
}
