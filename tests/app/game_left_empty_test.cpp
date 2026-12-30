// What a hosted game nobody plays any more does (`GameLeftEmpty`).
#include "app/game_left_empty.hpp"

#include <cstdio>
#include <cstdlib>

namespace {

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

} // namespace

int main() {
    using opensu::app::GameLeftEmpty;
    {
        const GameLeftEmpty game;
        expect(game.waits(true, 1) && !game.closes(true, 1, false),
               "a guest's game waits for the guest who left");
        expect(!game.waits(true, 0) && game.closes(true, 0, false),
               "one whose guests were all removed closes");
    }
    {
        GameLeftEmpty game;
        game.left(false, false);
        expect(!game.waits(false, 0) && !game.closes(false, 0, false),
               "the player here still plays their own game");
        game.left(true, false);
        expect(game.waits(false, 0) && !game.closes(false, 0, false),
               "a taken-over game waits once its player left");
        expect(game.closes(false, 0, true), "and closes when it cannot be suspended");
    }
    {
        GameLeftEmpty game;
        game.left(true, true);
        expect(game.waits(false, 0) && !game.closes(false, 0, true),
               "a taken-over game whose device dropped waits, and is never closed for that");
    }
    std::printf("game_left_empty: all checks passed\n");
    return 0;
}
