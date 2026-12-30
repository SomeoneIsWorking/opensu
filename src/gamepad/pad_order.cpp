#include "pad_order.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

#include "pad_source.hpp"

namespace opensu::gamepad {
namespace {

PadOrder::const_iterator placeOf(const PadOrder& order, const PadInfo& pad) {
    const auto exact = std::ranges::find(order, PadPlace{.key = pad.calibration, .id = pad.id});
    return exact != order.end() ? exact : std::ranges::find(order, pad.calibration, &PadPlace::key);
}

} // namespace

std::size_t standing(const PadOrder& order, const PadInfo& pad) {
    if (const auto place = placeOf(order, pad); place != order.end()) {
        return static_cast<std::size_t>(std::distance(order.begin(), place));
    }
    return order.size() + (pad.ownControls ? 1 : 0);
}

std::vector<PadInfo> inPlayerOrder(std::vector<PadInfo> pads, const PadOrder& order,
                                   const std::optional<PadPlace>& lead) {
    std::ranges::stable_sort(pads, {}, [&order](const PadInfo& pad) {
        return standing(order, pad);
    });
    if (lead) {
        auto first = std::ranges::find_if(pads, [&lead](const PadInfo& pad) {
            return pad.id == lead->id && pad.calibration == lead->key;
        });
        if (first == pads.end()) {
            // It may have come back at another node.
            first = std::ranges::find(pads, lead->key, &PadInfo::calibration);
        }
        if (first != pads.end()) {
            std::rotate(pads.begin(), first, std::next(first));
        }
    }
    return pads;
}

PadOrder movedUp(const PadOrder& order, std::span<const PadInfo> connected, const std::string& id) {
    PadOrder now;
    for (const PadInfo& pad : connected) {
        now.push_back(PadPlace{.key = pad.calibration, .id = pad.id});
    }
    const auto moving = std::ranges::find(now, id, &PadPlace::id);
    if (moving == now.end() || moving == now.begin()) {
        return order;
    }
    std::iter_swap(moving, std::prev(moving));
    // The connected pads' places in `order`, filled again in their new sequence.
    PadOrder moved;
    auto next = now.begin();
    for (const PadPlace& place : order) {
        const bool here = std::ranges::any_of(connected, [&order, &place](const PadInfo& pad) {
            const auto its = placeOf(order, pad);
            return its != order.end() && *its == place;
        });
        if (!here) {
            moved.push_back(place);
        } else if (next != now.end()) {
            moved.push_back(std::move(*next++));
        }
    }
    std::move(next, now.end(), std::back_inserter(moved));
    return moved;
}

PadOrder placedAt(PadOrder order, std::vector<PadInfo> connected, const std::string& id,
                  std::size_t player) {
    const auto found = std::ranges::find(connected, id, &PadInfo::id);
    if (found == connected.end()) {
        return order;
    }
    auto at = static_cast<std::size_t>(std::distance(connected.begin(), found));
    const std::size_t target = std::clamp<std::size_t>(player, 1, connected.size()) - 1;
    while (at != target) {
        // Later is reached by the next pad passing it.
        const std::size_t passing = at < target ? at + 1 : at;
        order = movedUp(order, connected, connected[passing].id);
        std::swap(connected[passing], connected[passing - 1]);
        at = at < target ? at + 1 : at - 1;
    }
    return order;
}

} // namespace opensu::gamepad
