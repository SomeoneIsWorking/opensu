// What the example plugin's games start: a window in the game's colour with the text of its file,
// open until it is closed.
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>

#include <SDL3/SDL.h>

namespace opensu::sdk::example {
namespace {

constexpr float textScale = 4;
constexpr float lineHeight = 16;

/// Shows `text`, the game's title on its first line, until the window is closed; false when there
/// is no window to show it in.
bool show(const std::string& text) {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    const std::string title = text.substr(0, text.find('\n'));
    if (!SDL_Init(SDL_INIT_VIDEO) ||
        !SDL_CreateWindowAndRenderer(title.c_str(), 1280, 720, SDL_WINDOW_RESIZABLE, &window,
                                     &renderer)) {
        std::cerr << SDL_GetError() << '\n';
        return false;
    }
    SDL_SetRenderVSync(renderer, 1);
    const bool lantern = title == "Lantern";
    for (bool open = true; open;) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            open = open && event.type != SDL_EVENT_QUIT;
        }
        SDL_SetRenderScale(renderer, 1, 1);
        SDL_SetRenderDrawColor(renderer, lantern ? 90 : 16, lantern ? 52 : 74, lantern ? 16 : 98,
                               SDL_ALPHA_OPAQUE);
        SDL_RenderClear(renderer);
        SDL_SetRenderScale(renderer, textScale, textScale);
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, SDL_ALPHA_OPAQUE);
        std::istringstream lines{text};
        float top = lineHeight;
        for (std::string line; std::getline(lines, line); top += lineHeight) {
            SDL_RenderDebugText(renderer, lineHeight, top, line.c_str());
        }
        SDL_RenderPresent(renderer);
        SDL_Delay(8);
    }
    SDL_Quit();
    return true;
}

} // namespace
} // namespace opensu::sdk::example

int main(int argc, char** argv) {
    if (argc != 2 || std::string_view{argv[1]} == "--help") {
        std::cout << "Usage: example_game FILE\n"
                     "The example plugin's game: a window with the text of FILE.\n";
        return argc == 2 ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    std::ifstream file{argv[1]};
    const std::string text{std::istreambuf_iterator<char>{file}, {}};
    return opensu::sdk::example::show(text) ? EXIT_SUCCESS : EXIT_FAILURE;
}
