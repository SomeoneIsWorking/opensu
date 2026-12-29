// The Epic plugin with a made-up Epic behind it, for a run of openSU without an account:
// epic_stand_in FOLDER.
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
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
    server.keepCloudIn(std::filesystem::path{argv[1]} / "cloud");
    // Each request is a run of its own, so an order is kept for the next.
    const std::filesystem::path ordered = std::filesystem::path{argv[1]} / "ordered";
    if (std::filesystem::exists(ordered)) {
        server.giveMoor();
    }
    server.onOrder([&ordered] {
        std::ofstream{ordered} << "The Long Moor\n";
    });
    server.release(
        "Lantern", "1.0",
        {{"Lantern.exe", "a made-up program"}, {"Content/Keep.pak", std::string(300'000, 'k')}});
    server.release("LanternDlc", "1.0", {{"Content/Cellar.pak", std::string(90'000, 'c')}});
    const opensu::epic::Hosts hosts = server.hosts();
    const opensu::net::WebClient web;
    return opensu::epic::answerOpensu(
        hosts, web,
        {.data = argv[1],
         .legendary = std::filesystem::path{argv[1]} / "legendary",
         .others = {
             {.program = "Heroic", .legendary = std::filesystem::path{argv[1]} / "heroic"}}});
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
}
