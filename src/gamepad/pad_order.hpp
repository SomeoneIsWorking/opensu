// pad_order — which pad is player 1, 2 and so on: the one that started the game, then the pads the
// player put in order, then
// the others in the order they connected, a handheld's own controls after them, so a controller
// picked up on a handheld is player 1.
#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace opensu::gamepad {

struct PadInfo;

/// A pad's place in the player's order: the pad by its `PadInfo::calibration` key, and the node it
/// was on, which tells two of one make apart while both stay connected.
struct PadPlace {
    std::string key;
    std::string id;

    bool operator==(const PadPlace&) const = default;
};

/// The pads the player put in order, player 1 first.
using PadOrder = std::vector<PadPlace>;

/// How far down the pad stands in `order`; pads that compare equal keep the order they connected
/// in.
[[nodiscard]] std::size_t standing(const PadOrder& order, const PadInfo& pad);

/// `pads`, in the order they connected in, as the players hold them: `lead`, the pad that started
/// the game, first when it is connected, the others in `order`.
[[nodiscard]] std::vector<PadInfo> inPlayerOrder(std::vector<PadInfo> pads, const PadOrder& order,
                                                 const std::optional<PadPlace>& lead);

/// `order` with the pad `id` one player number earlier among `connected`, which stand in the order
/// in force. Pads that are not connected keep their places.
[[nodiscard]] PadOrder movedUp(const PadOrder& order, std::span<const PadInfo> connected,
                               const std::string& id);

/// `order` with the pad `id` made player `player` (from 1) among `connected`, which stand in the
/// order in force; the others keep their sequence.
[[nodiscard]] PadOrder placedAt(PadOrder order, std::vector<PadInfo> connected,
                                const std::string& id, std::size_t player);

} // namespace opensu::gamepad
