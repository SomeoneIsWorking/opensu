// The Epic Games plugin: answers openSU in JSON lines (docs/design/plugin-programs.md).
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string_view>

#include "epic_plugin.hpp"
#include "own_folders.hpp"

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
    return opensu::epic::answerOpensu(hosts, web, opensu::epic::foldersFor(argv[1]));
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
}
