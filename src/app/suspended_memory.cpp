#include "suspended_memory.hpp"

#include <algorithm>
#include <filesystem>
#include <stop_token>
#include <utility>

#include "launch/group_memory.hpp"
#include "lucent/log.h"
#include "ui/size_text.hpp"

namespace opensu::app {

void SuspendedMemory::follow(const std::vector<Game>& suspended, Clock::time_point now) {
    std::erase_if(waiting_, [&suspended](const auto& waiting) {
        return std::ranges::find(suspended, waiting.first, &Game::id) == suspended.end();
    });
    for (const Game& game : suspended) {
        Waiting& waiting =
            waiting_.try_emplace(game.id, Waiting{.since = now, .mover = {}}).first->second;
        if (waiting.moved || now - waiting.since < patience) {
            continue;
        }
        waiting.moved = true;
        std::filesystem::path group = folder_(game.id);
        if (group.empty()) {
            continue;
        }
        waiting.mover = std::jthread{[game, group = std::move(group)](const std::stop_token& stop) {
            const launch::MovedOut out = launch::moveOut(group, stop);
            lucent::info("launch", "{}'s memory is moved out while it waits: {} held, {} left{}",
                         game.title, ui::sizeText(out.before), ui::sizeText(out.after),
                         out.swapShort           ? ", swap is short"
                         : stop.stop_requested() ? ", stopped as it goes on"
                                                 : "");
        }};
    }
}

} // namespace opensu::app
