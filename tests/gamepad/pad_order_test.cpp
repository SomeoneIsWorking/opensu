// The pads' player numbers: the player's order, then connection order, a handheld's own last.
#include "pad_order.hpp"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "check.hpp"
#include "pad_source.hpp"
#include "support/test_main.hpp"

using namespace opensu::gamepad;
using opensu::test::expect;

namespace {

PadInfo pad(const std::string& key, const std::string& id, bool own = false) {
    PadInfo info;
    info.calibration = key;
    info.id = id;
    info.ownControls = own;
    return info;
}

/// The ids of `pads` as they stand in `order`.
std::vector<std::string> ids(const PadOrder& order, std::vector<PadInfo> pads) {
    std::ranges::stable_sort(pads, {}, [&order](const PadInfo& each) {
        return standing(order, each);
    });
    std::vector<std::string> out;
    out.reserve(pads.size());
    for (const PadInfo& each : pads) {
        out.push_back(each.id);
    }
    return out;
}

using Ids = std::vector<std::string>;

void aHandheldsOwnComeLast() {
    expect(ids({}, {pad("Ally", "own", true), pad("Clutch", "1"), pad("Sense", "2")}) ==
               Ids{"1", "2", "own"},
           "the others stand as they connected, the handheld's own after them");
}

void aMoveIsKept() {
    const std::vector<PadInfo> shown{pad("Clutch", "1"), pad("Sense", "2"),
                                     pad("Ally", "own", true)};
    const PadOrder order = movedUp({}, shown, "own");
    expect(ids(order, shown) == Ids{"1", "own", "2"}, "a pad moves one place");
    expect(ids(order, {pad("Ally", "own", true), pad("Sense", "7"), pad("New", "8"),
                       pad("Clutch", "9")}) == Ids{"9", "own", "7", "8"},
           "it holds once they connect again elsewhere, a new pad after them");
    expect(movedUp(order, shown, "1") == order, "player 1 has nowhere to go");
}

void aPadTakesAnyNumber() {
    const std::vector<PadInfo> shown{pad("A", "1"), pad("B", "2"), pad("C", "3")};
    expect(ids(placedAt({}, shown, "1", 3), shown) == Ids{"2", "3", "1"}, "the first goes last");
    expect(ids(placedAt({}, shown, "3", 1), shown) == Ids{"3", "1", "2"}, "the last goes first");
}

void twoOfAMakeMove() {
    const std::vector<PadInfo> shown{pad("Xbox", "3"), pad("Xbox", "5")};
    expect(ids(movedUp({}, shown, "5"), shown) == Ids{"5", "3"},
           "two alike are told by their node");
}

void anAbsentPadKeepsItsPlace() {
    const PadOrder order{
        {.key = "Clutch", .id = "1"}, {.key = "Sense", .id = "2"}, {.key = "Edge", .id = "3"}};
    const PadOrder moved = movedUp(order, std::vector{pad("Sense", "2"), pad("Edge", "3")}, "3");
    expect(moved == PadOrder{{.key = "Clutch", .id = "1"},
                             {.key = "Edge", .id = "3"},
                             {.key = "Sense", .id = "2"}},
           "the one away is still player 1 when it returns");
}

/// An Xbox pad starts a game on a handheld, the other two after it; so does the handheld itself.
void theOneThatStartsTheGameLeads() {
    const auto led = [](const PadPlace& lead, std::vector<PadInfo> pads) {
        std::vector<std::string> out;
        for (const PadInfo& each : inPlayerOrder(std::move(pads), {}, lead)) {
            out.push_back(each.id);
        }
        return out;
    };
    const std::vector<PadInfo> pads{pad("ally", "0", true), pad("xbox", "1"), pad("xbox", "2")};
    expect(led({.key = "xbox", .id = "2"}, pads) == Ids{"2", "1", "0"},
           "the pad that started the game is player 1, not another of its make");
    expect(led({.key = "ally", .id = "0"}, pads) == Ids{"0", "1", "2"},
           "the handheld's own controls are player 1 when they start the game");
    expect(led({.key = "xbox", .id = "9"}, {pad("ally", "0", true), pad("xbox", "3")}) ==
               Ids{"3", "0"},
           "it is player 1 again when it comes back at another node");
}

} // namespace

int main() try {
    aHandheldsOwnComeLast();
    aMoveIsKept();
    aPadTakesAnyNumber();
    twoOfAMakeMove();
    anAbsentPadKeepsItsPlace();
    theOneThatStartsTheGameLeads();
    std::printf("pad_order: all checks passed\n");
    return 0;
} catch (const std::exception& error) {
    std::fprintf(stderr, "pad_order: %s\n", error.what());
    return 1;
}
