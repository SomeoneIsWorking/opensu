// The Epic plugin with a made-up Epic behind it, for a run of openSU without an account:
// epic_stand_in FOLDER.
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <string_view>

#include "plugins/epic/epic_plugin.hpp"
#include "support/epic_server.hpp"

int main(int argc, char** argv) try {
    if (argc != 2 || std::string_view{argv[1]} == "--help") {
        std::cout << "Usage: epic_stand_in FOLDER\n"
                     "Answers openSU as the Epic Games plugin does, with a made-up account.\n";
        return argc == 2 ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    opensu::test::EpicServer server;
    server.takeAnySignIn();
    server.release(
        "Lantern", "1.0",
        {{"Lantern.exe", "a made-up program"}, {"Content/Keep.pak", std::string(300'000, 'k')}});
    const opensu::epic::Hosts hosts = server.hosts();
    const opensu::net::WebClient web;
    return opensu::epic::answerOpensu(hosts, web, argv[1]);
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
}
