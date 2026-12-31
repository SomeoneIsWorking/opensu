// The example port: a square crossing a window, with three options, quick saves and a pretended
// online game that openSU shows and does through the SDK: its host waits for ever, and a friend
// with the code gets in after a second. A `level.json` in the folder's `levels` sets the square's
// size, and goes to the friend; the port itself goes to one without it. A mod is a folder in `mods`
// whose `mod.json` sets it too (example/mods.json); the last one that is on wins. The C key is the
// port's own menu: it picks the next colour.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>

#include "port.hpp"

namespace opensu::port::example {
namespace {

constexpr int width = 1280;
constexpr int height = 720;
constexpr std::chrono::milliseconds frameTime{16};

/// The port's options and its quick save, in files of its own.
class Game {
  public:
    Game(std::filesystem::path program, std::filesystem::path folder)
        : program_{std::move(program)}, folder_{std::move(folder)} {
        std::filesystem::create_directories(folder_);
        const nlohmann::json kept = read("options.json");
        colour_ = kept.value("colour", colour_);
        speed_ = kept.value("speed", speed_);
        detail_ = kept.value("detail", detail_);
        mods();
    }

    /// What needs a restart is read here, after openSU's changes from before the start.
    void start() {
        drawsFrame_ = detail_;
    }

    [[nodiscard]] std::vector<Option> options() const {
        return {{.id = "colour",
                 .section = "Picture",
                 .name = "Colour",
                 .value = Choice{.picked = colour_,
                                 .items = {{"sea", "Sea"}, {"sand", "Sand"}, {"leaf", "Leaf"}}}},
                {.id = "detail",
                 .section = "Picture",
                 .name = "Full detail",
                 .value = Switch{detail_},
                 .description = "A frame around the square.",
                 .restart = true},
                {.id = "speed",
                 .section = "Game",
                 .name = "Speed",
                 .value = Number{
                     .value = speed_, .minimum = 50, .maximum = 200, .step = 10, .unit = "%"}}};
    }

    void set(const std::string& id, const Value& value) {
        if (id == "colour") {
            colour_ = std::get<std::string>(value);
        } else if (id == "detail") {
            detail_ = std::get<bool>(value);
        } else if (id == "speed") {
            speed_ = std::get<double>(value);
        }
        write("options.json", {{"colour", colour_}, {"speed", speed_}, {"detail", detail_}});
    }

    void nextColour() {
        set("colour", std::string{colour_ == "sea" ? "sand" : colour_ == "sand" ? "leaf" : "sea"});
    }

    [[nodiscard]] Saves saves() const {
        const nlohmann::json quick = read("quick.json");
        const bool any = quick.contains("place");
        return {.save = true,
                .load = any,
                .undoLoad = before_.has_value(),
                .suspend = true,
                .reason = any ? "Nothing was loaded yet." : "There is no quick save yet.",
                .saved = any ? std::optional{quick.value("saved", std::int64_t{0})} : std::nullopt};
    }
    void save() {
        const auto now = std::chrono::system_clock::now().time_since_epoch();
        write("quick.json",
              {{"place", place_},
               {"saved", std::chrono::duration_cast<std::chrono::seconds>(now).count()}});
    }
    void load() {
        before_ = place_;
        place_ = read("quick.json").value("place", place_);
    }
    void undoLoad() {
        place_ = std::exchange(before_, std::nullopt).value_or(place_);
    }

    void suspend() {
        suspends_ = true;
    }
    /// Writes the place down between two frames, and has the port close; whether it was asked to.
    bool suspendIfAsked() {
        if (std::exchange(suspends_, false)) {
            write("suspended.json", {{"place", place_}});
            closes_ = true;
        }
        return closes_;
    }
    void resume() {
        const nlohmann::json kept = read("suspended.json");
        if (!kept.contains("place")) {
            throw Refused{"There is nothing to resume."};
        }
        resumes_ = true;
    }
    /// Goes back there, if asked to; what came of it: why not, or empty when it did.
    std::optional<std::string> resumeIfAsked() {
        if (!std::exchange(resumes_, false)) {
            return std::nullopt;
        }
        const nlohmann::json kept = read("suspended.json");
        if (!kept["place"].is_number()) {
            return "The suspended game cannot be read.";
        }
        place_ = kept.value("place", place_);
        std::filesystem::remove(folder_ / "suspended.json");
        return "";
    }
    [[nodiscard]] bool closes() const {
        return closes_;
    }

    [[nodiscard]] Online online() const {
        return online_;
    }
    void host() {
        online_ = {.state = Online::State::Waiting, .code = std::string{invitation}, .players = 1};
    }
    void join(const std::string& code) {
        if (code != invitation) {
            throw Refused{"That is no code of this game."};
        }
        online_ = {.state = Online::State::Connecting};
        framesToFriend_ = 60;
    }
    void leave() {
        online_ = {};
    }
    [[nodiscard]] Share share() const {
        Share share{.port = {.folder = program_.parent_path().string(),
                             .files = {program_.filename().string()}},
                    .program = program_.filename().string()};
        const std::filesystem::path levels = std::filesystem::absolute(folder_ / "levels");
        if (std::filesystem::exists(levels / level)) {
            share.content = {.folder = levels.string(), .files = {std::string{level}}};
        }
        return share;
    }
    void receive(const std::filesystem::path& given) {
        std::filesystem::create_directories(folder_ / "levels");
        std::filesystem::copy_file(given / level, folder_ / "levels" / level,
                                   std::filesystem::copy_options::overwrite_existing);
        readLevel();
    }

    /// The folders in `mods`: those openSU or the player ordered first, then the others by name.
    [[nodiscard]] std::vector<Mod> mods() {
        const nlohmann::json kept = read("mod-list.json");
        const auto off = kept.value("off", std::vector<std::string>{});
        const auto order = kept.value("order", std::vector<std::string>{});
        std::vector<Mod> found;
        std::error_code none;
        for (const auto& entry : std::filesystem::directory_iterator{folder_ / "mods", none}) {
            const nlohmann::json about = read(entry.path() / "mod.json");
            Mod mod{.id = entry.path().filename().string()};
            mod.on = std::ranges::find(off, mod.id) == off.end();
            mod.problem = about.contains("square") ? "" : "Its mod.json gives no square.";
            found.push_back(std::move(mod));
        }
        std::ranges::sort(found, {}, [&order](const Mod& mod) {
            return std::pair{std::ranges::find(order, mod.id) - order.begin(), mod.id};
        });
        size_ = 80;
        readLevel();
        for (const Mod& mod : found) {
            if (mod.on) {
                size_ = read(folder_ / "mods" / mod.id / "mod.json").value("square", size_);
            }
        }
        return found;
    }
    void turnMod(const std::string& id, bool on) {
        nlohmann::json kept = read("mod-list.json");
        auto off = kept.value("off", std::vector<std::string>{});
        std::erase(off, id);
        if (!on) {
            off.push_back(id);
        }
        kept["off"] = off;
        write("mod-list.json", kept);
    }
    void orderMods(const std::vector<std::string>& ids) {
        nlohmann::json kept = read("mod-list.json");
        kept["order"] = ids;
        write("mod-list.json", kept);
    }

    /// Moves on by a frame; whether the online game did.
    bool step() {
        place_ += speed_ / 25;
        if (place_ > width) {
            place_ = 0;
        }
        if (online_.state != Online::State::Connecting || --framesToFriend_ > 0) {
            return false;
        }
        online_ = {.state = Online::State::Playing, .players = 2};
        return true;
    }

    void draw(SDL_Renderer* renderer) const {
        const bool sea = colour_ == "sea";
        const bool sand = colour_ == "sand";
        SDL_SetRenderDrawColor(renderer, sand ? 120 : 16, sea ? 74 : 92, sea ? 98 : 40,
                               SDL_ALPHA_OPAQUE);
        SDL_RenderClear(renderer);
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, SDL_ALPHA_OPAQUE);
        const SDL_FRect square{static_cast<float>(place_), height / 2.0F, size_, size_};
        SDL_RenderFillRect(renderer, &square);
        if (drawsFrame_) {
            const SDL_FRect frame{square.x - 8, square.y - 8, square.w + 16, square.h + 16};
            SDL_RenderRect(renderer, &frame);
        }
        SDL_RenderPresent(renderer);
    }

  private:
    void readLevel() {
        size_ = read("levels/level.json").value("square", size_);
    }
    /// A file of the port's folder; one with a whole path is read there.
    [[nodiscard]] nlohmann::json read(const std::filesystem::path& name) const {
        std::ifstream file{folder_ / name};
        nlohmann::json value = nlohmann::json::parse(file, nullptr, false);
        return value.is_object() ? value : nlohmann::json::object();
    }
    void write(const char* name, const nlohmann::json& value) const {
        std::ofstream{folder_ / name} << value.dump(2) << '\n';
    }

    std::filesystem::path program_;
    std::filesystem::path folder_;
    std::string colour_{"sea"};
    double speed_{100};
    float size_{80};
    bool detail_{false};
    /// What `detail_` was at the start, which is what shows until the next one.
    bool drawsFrame_{false};
    double place_{0};
    bool suspends_{false};
    bool resumes_{false};
    bool closes_{false};
    std::optional<double> before_;
    static constexpr std::string_view invitation = "CROSSING-1";
    static constexpr std::string_view level = "level.json";
    Online online_;
    int framesToFriend_{0};
};

Port portOf(Game& game) {
    return {.name = "Crossing",
            .version = "1.0",
            .options =
                [&game] {
                    return game.options();
                },
            .set =
                [&game](const std::string& id, const Value& value) {
                    game.set(id, value);
                },
            .saves =
                [&game] {
                    return game.saves();
                },
            .save =
                [&game] {
                    game.save();
                },
            .load =
                [&game] {
                    game.load();
                },
            .undoLoad =
                [&game] {
                    game.undoLoad();
                },
            .suspend =
                [&game] {
                    game.suspend();
                },
            .resume =
                [&game] {
                    game.resume();
                },
            .online =
                [&game] {
                    return game.online();
                },
            .host =
                [&game] {
                    game.host();
                },
            .join =
                [&game](const std::string& code) {
                    game.join(code);
                },
            .leave =
                [&game] {
                    game.leave();
                },
            .share =
                [&game] {
                    return game.share();
                },
            .receive =
                [&game](const std::string& folder) {
                    game.receive(folder);
                },
            .mods =
                [&game] {
                    return game.mods();
                },
            .turnMod =
                [&game](const std::string& id, bool on) {
                    game.turnMod(id, on);
                },
            .orderMods =
                [&game](const std::vector<std::string>& ids) {
                    game.orderMods(ids);
                }};
}

void playFrame(Game& game, Link& link) {
    link.poll();
    if (const std::optional<std::string> refused = game.resumeIfAsked()) {
        link.resumeDone(*refused);
    }
    if (game.suspendIfAsked()) {
        link.suspendDone();
        return;
    }
    if (game.step()) {
        link.onlineChanged();
    }
}

/// Until the window is closed; false when there is none.
bool playInWindow(Game& game, Link& link) {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    if (!SDL_Init(SDL_INIT_VIDEO) ||
        !SDL_CreateWindowAndRenderer("Crossing", width, height, SDL_WINDOW_RESIZABLE, &window,
                                     &renderer)) {
        std::cerr << SDL_GetError() << '\n';
        return false;
    }
    SDL_SetRenderVSync(renderer, 1);
    for (bool open = true; open && !game.closes();) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            open = open && event.type != SDL_EVENT_QUIT;
            if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_C) {
                game.nextColour();
                link.optionsChanged();
            }
        }
        playFrame(game, link);
        game.draw(renderer);
        SDL_Delay(8);
    }
    SDL_Quit();
    return true;
}

/// Until the program is ended or suspends itself.
void playUnseen(Game& game, Link& link) {
    while (!game.closes()) {
        playFrame(game, link);
        std::this_thread::sleep_for(frameTime);
    }
}

} // namespace
} // namespace opensu::port::example

int main(int argc, char** argv) try {
    const std::filesystem::path program = std::filesystem::canonical(argv[0]);
    const std::vector<std::string_view> given{argv + 1, argv + argc};
    const bool unseen = (given.size() == 2 && given[1] == "--no-window") ||
                        std::getenv("CROSSING_NO_WINDOW") != nullptr;
    if ((!given.empty() && given[0] == "--help") || (given.size() > 1 && !unseen)) {
        std::cout << "Usage: example_port [FOLDER] [--no-window]\n"
                     "openSU's example port. It keeps its options and its quick save in FOLDER, "
                     "\"crossing\" beside it without one.\n";
        return given[0] == "--help" ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    opensu::port::example::Game game{program, given.empty() ? program.parent_path() / "crossing"
                                                            : std::filesystem::path{given[0]}};
    opensu::port::Link link{opensu::port::example::portOf(game)};
    link.poll();
    game.start();
    if (unseen) {
        opensu::port::example::playUnseen(game, link);
        return EXIT_SUCCESS;
    }
    return opensu::port::example::playInWindow(game, link) ? EXIT_SUCCESS : EXIT_FAILURE;
} catch (const std::exception& error) {
    std::fputs(error.what(), stderr);
    return EXIT_FAILURE;
}
