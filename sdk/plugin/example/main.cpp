// The example plugin: two games that are a text file each, with every kind of answer the contract
// has. `Lantern` installs with progress; `Ferry` asks for a file and which language to use first.
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <utility>

#include "plugin.hpp"

namespace opensu::sdk::example {
namespace {

using nlohmann::json;
namespace fs = std::filesystem;

constexpr int steps = 20;
constexpr std::chrono::milliseconds stepTakes{100};

class Games {
  public:
    Games(const fs::path& folder, fs::path player) : folder_{folder}, player_{std::move(player)} {
    }

    [[nodiscard]] json list() const {
        return {{"games", json::array({game("lantern"), game("ferry")})}, {"again_after", 3600}};
    }

    [[nodiscard]] json install(const Request& request) const {
        const std::string id = known(request);
        std::string content = "Lantern";
        if (id == "ferry") {
            content = ferrySetup(request);
        }
        for (int step = 0; step < steps; ++step) {
            request.checkpoint();
            request.progress("Copying", static_cast<std::uint64_t>(step), steps);
            std::this_thread::sleep_for(stepTakes);
        }
        fs::create_directories(folder_ / id);
        std::ofstream{file(id)} << content << '\n';
        return {{"game", game(id)}};
    }

    [[nodiscard]] json uninstall(const Request& request) const {
        const std::string id = known(request);
        fs::remove(file(id));
        return {{"game", game(id)}};
    }

    [[nodiscard]] json launch(const Request& request) const {
        const std::string id = known(request);
        if (!fs::exists(file(id))) {
            throw RequestError{RequestError::Code::Failed, "The game is not installed."};
        }
        return {{"program", player_.string()},
                {"args", json::array({file(id).string()})},
                {"folder", (folder_ / id).string()}};
    }

  private:
    [[nodiscard]] fs::path file(const std::string& id) const {
        return folder_ / id / "game.txt";
    }

    [[nodiscard]] json game(const std::string& id) const {
        json game{{"id", id},
                  {"title", id == "ferry" ? "Ferry" : "Lantern"},
                  {"installed", fs::exists(file(id))},
                  {"version", "1.0"}};
        if (id == "ferry") {
            game["version_of"] = {{"title", "Ferry"}, {"system", "gba"}};
        }
        return game;
    }

    static std::string known(const Request& request) {
        std::string id = request.text("game");
        if (id != "lantern" && id != "ferry") {
            throw RequestError{RequestError::Code::BadParams, "There is no such game."};
        }
        return id;
    }

    static std::string ferrySetup(const Request& request) {
        const std::optional<std::string> rom = request.ask(
            {.text = "Ferry needs your copy of the game.", .extensions = {"gba"}, .sha256 = {}});
        if (!rom) {
            throw RequestError{RequestError::Code::Cancelled, "Ferry needs a file to install."};
        }
        const std::optional<std::string> language = request.ask(
            "Which language?", {{.id = "en", .label = "English"}, {.id = "tr", .label = "Türkçe"}});
        return "Ferry\nLanguage: " + language.value_or("en") +
               "\nFile: " + fs::path{*rom}.filename().string();
    }

    fs::path folder_;
    /// The program that shows a game.
    fs::path player_;
};

} // namespace
} // namespace opensu::sdk::example

int main(int argc, char** argv) {
    using opensu::sdk::Plugin;
    using opensu::sdk::Request;
    if (argc != 2 || std::string_view{argv[1]} == "--help") {
        std::cout << "Usage: example_plugin FOLDER\n"
                     "openSU's example plugin: keeps its games in FOLDER and answers JSON lines.\n";
        return argc == 2 ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    // Beside this program, and named as one of its system's.
    const std::filesystem::path own = std::filesystem::absolute(argv[0]);
    const opensu::sdk::example::Games games{
        argv[1], (own.parent_path() / "example_game").replace_extension(own.extension())};
    Plugin plugin{"example", "1.0", {"library", "install", "launch"}};
    plugin.on("list", [&](const Request&) {
        return games.list();
    });
    plugin.on("install", [&](const Request& request) {
        return games.install(request);
    });
    plugin.on("update", [&](const Request& request) {
        return games.install(request);
    });
    plugin.on("uninstall", [&](const Request& request) {
        return games.uninstall(request);
    });
    plugin.on("launch", [&](const Request& request) {
        return games.launch(request);
    });
    return plugin.run();
}
