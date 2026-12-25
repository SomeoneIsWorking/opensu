// file_request_program — a program that asks for a file or folder, to see what a player gets and to
// drive openSU's answer. Its options are in `request_options.hpp` and `--help`.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <iostream>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>

#include "request_options.hpp"
#include "requests.hpp"

namespace {

using namespace opensu::file_requests;
using Clock = std::chrono::steady_clock;

/// SDL, and the window that stands for the game.
class Game {
  public:
    explicit Game(bool shown) {
        SDL_SetHint(SDL_HINT_APP_NAME, "File request program");
        if (!SDL_Init(shown ? SDL_INIT_VIDEO : SDL_INIT_EVENTS)) {
            throw std::runtime_error{SDL_GetError()};
        }
        constexpr int width = 1280;
        constexpr int height = 720;
        if (shown && !SDL_CreateWindowAndRenderer("File request program", width, height,
                                                  SDL_WINDOW_FULLSCREEN, &window_, &renderer_)) {
            throw std::runtime_error{SDL_GetError()};
        }
    }
    ~Game() {
        SDL_DestroyRenderer(renderer_);
        SDL_DestroyWindow(window_);
        SDL_Quit();
    }
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;
    Game(Game&&) = delete;
    Game& operator=(Game&&) = delete;

    [[nodiscard]] SDL_Window* window() const noexcept {
        return window_;
    }

    /// One turn: false once the window was asked to close.
    bool turn(const std::string& words) {
        for (SDL_Event event; SDL_PollEvent(&event);) {
            if (event.type == SDL_EVENT_QUIT) {
                return false;
            }
        }
        if (renderer_ != nullptr) {
            constexpr float textScale = 3.0F;
            constexpr float inset = 24.0F;
            SDL_SetRenderDrawColor(renderer_, 32, 74, 58, SDL_ALPHA_OPAQUE);
            SDL_RenderClear(renderer_);
            SDL_SetRenderDrawColor(renderer_, 236, 226, 190, SDL_ALPHA_OPAQUE);
            SDL_SetRenderScale(renderer_, textScale, textScale);
            SDL_RenderDebugText(renderer_, inset, inset, words.c_str());
            SDL_SetRenderScale(renderer_, 1.0F, 1.0F);
            SDL_RenderPresent(renderer_);
        }
        return true;
    }

  private:
    SDL_Window* window_{};
    SDL_Renderer* renderer_{};
};

const char* wordOf(Answer::Response response) {
    switch (response) {
    case Answer::Response::Chosen:
        return "chosen";
    case Answer::Response::Cancelled:
        return "cancelled";
    case Answer::Response::Withdrawn:
        return "withdrawn";
    case Answer::Response::Failed:
        break;
    }
    return "failed";
}

void print(const Answer& answer) {
    nlohmann::json line{{"request", answer.request},
                        {"response", wordOf(answer.response)},
                        {"paths", answer.paths}};
    if (answer.filter) {
        line["filter"] = *answer.filter;
    }
    if (!answer.failure.empty()) {
        line["failure"] = answer.failure;
    }
    std::cout << line.dump() << '\n' << std::flush;
}

int run(const RequestOptions& options) {
    Game game{options.window};
    const std::unique_ptr<Requests> requests = options.through == Through::Sdl
                                                   ? sdlRequests(options, game.window())
                                                   : portalRequests(options);
    game.turn("Asking");
    for (int request = 1; request <= options.times; ++request) {
        requests->ask(request);
    }
    const Clock::time_point asked = Clock::now();
    bool withdrawn = false;
    bool failed = false;
    int left = options.times;
    while (game.turn(left > 0 ? "Waiting for a file" : "Answered")) {
        if (options.exitAfter && Clock::now() - asked >= *options.exitAfter) {
            return 0;
        }
        if (options.withdrawAfter && !withdrawn && Clock::now() - asked >= *options.withdrawAfter) {
            withdrawn = true;
            requests->withdraw();
        }
        for (const Answer& answer : requests->take()) {
            print(answer);
            failed = failed || answer.response == Answer::Response::Failed;
            --left;
        }
        if (left <= 0 && !options.stay) {
            break;
        }
        constexpr std::chrono::milliseconds step{10};
        std::this_thread::sleep_for(step);
    }
    return failed ? 1 : 0;
}

} // namespace

int main(int argc, char** argv) try {
    const std::vector<std::string> args(argv + 1, argv + argc);
    const RequestOptions options = parseOptions(args);
    if (options.help) {
        std::cout << usage;
        return 0;
    }
    return run(options);
} catch (const std::exception& error) {
    std::fprintf(stderr, "file_request_program: %s\n", error.what());
    return 2;
}
