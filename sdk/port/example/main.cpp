// The example port: a square crossing a window, with three options, quick saves and a pretended
// online game that openSU shows and does through the SDK: its host waits for ever, and a friend
// with the code gets in after a second. The C key is the port's own menu: it picks the next colour.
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
    explicit Game(std::filesystem::path folder) : folder_{std::move(folder)} {
        std::filesystem::create_directories(folder_);
        const nlohmann::json kept = read("options.json");
        colour_ = kept.value("colour", colour_);
        speed_ = kept.value("speed", speed_);
        detail_ = kept.value("detail", detail_);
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
        const SDL_FRect square{static_cast<float>(place_), height / 2.0F, 80, 80};
        SDL_RenderFillRect(renderer, &square);
        if (drawsFrame_) {
            const SDL_FRect frame{square.x - 8, square.y - 8, square.w + 16, square.h + 16};
            SDL_RenderRect(renderer, &frame);
        }
        SDL_RenderPresent(renderer);
    }

  private:
    [[nodiscard]] nlohmann::json read(const char* name) const {
        std::ifstream file{folder_ / name};
        nlohmann::json value = nlohmann::json::parse(file, nullptr, false);
        return value.is_object() ? value : nlohmann::json::object();
    }
    void write(const char* name, const nlohmann::json& value) const {
        std::ofstream{folder_ / name} << value.dump(2) << '\n';
    }

    std::filesystem::path folder_;
    std::string colour_{"sea"};
    double speed_{100};
    bool detail_{false};
    /// What `detail_` was at the start, which is what shows until the next one.
    bool drawsFrame_{false};
    double place_{0};
    std::optional<double> before_;
    static constexpr std::string_view invitation = "CROSSING-1";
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
                }};
}

void playFrame(Game& game, Link& link) {
    link.poll();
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
    for (bool open = true; open;) {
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

/// Until the program is ended.
[[noreturn]] void playUnseen(Game& game, Link& link) {
    while (true) {
        playFrame(game, link);
        std::this_thread::sleep_for(frameTime);
    }
}

} // namespace
} // namespace opensu::port::example

int main(int argc, char** argv) try {
    const std::vector<std::string_view> given{argv + 1, argv + argc};
    const bool unseen = given.size() == 2 && given[1] == "--no-window";
    if (given.empty() || given[0] == "--help" || (given.size() > 1 && !unseen)) {
        std::cout << "Usage: example_port FOLDER [--no-window]\n"
                     "openSU's example port. It keeps its options and its quick save in FOLDER.\n";
        return !given.empty() && given[0] == "--help" ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    opensu::port::example::Game game{given[0]};
    opensu::port::Link link{opensu::port::example::portOf(game)};
    link.poll();
    game.start();
    if (unseen) {
        opensu::port::example::playUnseen(game, link);
    }
    return opensu::port::example::playInWindow(game, link) ? EXIT_SUCCESS : EXIT_FAILURE;
} catch (const std::exception& error) {
    std::fputs(error.what(), stderr);
    return EXIT_FAILURE;
}
