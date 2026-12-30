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

} // namespace opensu::gamepad
