#include "effect.hpp"

namespace paintedwall::audio {

std::string_view shippedFile(Effect effect) noexcept {
    switch (effect) {
    case Effect::Open:
        return "open.ogg";
    case Effect::Close:
        return "close.ogg";
    case Effect::OpenContextMenu:
        return "context-menu.ogg";
    case Effect::Navigation:
        return "navigation.ogg";
    case Effect::OpenAppRom:
        return "launch.ogg";
    case Effect::EnterConsolesApps:
        return "enter.ogg";
    case Effect::ExitConsolesApps:
        return "exit.ogg";
    case Effect::DominoOne:
        return "section-1.ogg";
    case Effect::DominoTwo:
        return "section-2.ogg";
    case Effect::DominoThreeToFive:
        return "section-3-5.ogg";
    case Effect::DominoSixToEleven:
        return "section-6-11.ogg";
    case Effect::DominoTwelvePlus:
        return "section-12-plus.ogg";
    }
    return {};
}

namespace {

int rank(Effect effect) noexcept {
    switch (effect) {
    case Effect::Navigation:
        return 0;
    case Effect::Close:
        return 1;
    case Effect::ExitConsolesApps:
        return 2;
    case Effect::DominoOne:
    case Effect::DominoTwo:
    case Effect::DominoThreeToFive:
    case Effect::DominoSixToEleven:
    case Effect::DominoTwelvePlus:
        return 3;
    case Effect::EnterConsolesApps:
        return 4;
    case Effect::OpenContextMenu:
        return 5;
    case Effect::Open:
        return 6;
    case Effect::OpenAppRom:
        return 7;
    }
    return 0;
}

} // namespace

Effect prevailing(Effect first, Effect second) noexcept {
    return rank(second) > rank(first) ? second : first;
}

std::string_view iisuFile(Effect effect) noexcept {
    switch (effect) {
    case Effect::Open:
        return "Open.wav";
    case Effect::Close:
        return "Close.wav";
    case Effect::OpenContextMenu:
        return "Open ContextMenu.wav";
    case Effect::Navigation:
        return "Navigation.wav";
    case Effect::OpenAppRom:
        return "Open AppRom.wav";
    case Effect::EnterConsolesApps:
        return "Enter ConsolesApps.wav";
    case Effect::ExitConsolesApps:
        return "Exit ConsolesApps.wav";
    case Effect::DominoOne:
        return "domino_icons_1.ogg";
    case Effect::DominoTwo:
        return "domino_icons_2.ogg";
    case Effect::DominoThreeToFive:
        return "domino_icons_0_5.ogg";
    case Effect::DominoSixToEleven:
        return "domino_icons_6_11.ogg";
    case Effect::DominoTwelvePlus:
        return "domino_icons_12_plus.ogg";
    }
    return {};
}

std::optional<Effect> dominoFor(std::size_t tiles) noexcept {
    if (tiles == 0) {
        return std::nullopt;
    }
    if (tiles == 1) {
        return Effect::DominoOne;
    }
    if (tiles == 2) {
        return Effect::DominoTwo;
    }
    if (tiles <= 5) {
        return Effect::DominoThreeToFive;
    }
    return tiles <= 11 ? Effect::DominoSixToEleven : Effect::DominoTwelvePlus;
}

std::chrono::milliseconds debounceOf(Effect effect) noexcept {
    switch (effect) {
    case Effect::EnterConsolesApps:
    case Effect::ExitConsolesApps:
    case Effect::DominoOne:
    case Effect::DominoTwo:
    case Effect::DominoThreeToFive:
    case Effect::DominoSixToEleven:
    case Effect::DominoTwelvePlus:
        return std::chrono::milliseconds{91};
    case Effect::Open:
    case Effect::Close:
    case Effect::OpenContextMenu:
    case Effect::Navigation:
    case Effect::OpenAppRom:
        break;
    }
    return std::chrono::milliseconds{0};
}

} // namespace paintedwall::audio
