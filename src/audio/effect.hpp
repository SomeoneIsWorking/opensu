// effect — the UI sounds Painted Wall plays at iiSU's events: which file each is in Painted Wall's
// set and in iiSU's release, and how often it may repeat. Pure, so tests link it alone.
#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace paintedwall::audio {

/// The sound effects of iiSU's `yp8` that paintedwall has an event for (input-sound.md 3.2, 3.4).
/// MenuNavigate, KeyClick, MessageSend, FriendsTab and the count-less `domino_icons.ogg` have no
/// paintedwall event: the last is unreachable in iiSU too (`xp8.a` is never called with a count of
/// 0).
enum class Effect : std::uint8_t {
    Open,
    Close,
    OpenContextMenu,
    Navigation,
    OpenAppRom,
    EnterConsolesApps,
    ExitConsolesApps,
    DominoOne,
    DominoTwo,
    DominoThreeToFive,
    DominoSixToEleven,
    DominoTwelvePlus,
};

inline constexpr std::array allEffects{
    Effect::Open,
    Effect::Close,
    Effect::OpenContextMenu,
    Effect::Navigation,
    Effect::OpenAppRom,
    Effect::EnterConsolesApps,
    Effect::ExitConsolesApps,
    Effect::DominoOne,
    Effect::DominoTwo,
    Effect::DominoThreeToFive,
    Effect::DominoSixToEleven,
    Effect::DominoTwelvePlus,
};

/// Where Painted Wall's own sets are installed, under the assets directory: one folder per set
/// (`settings::key(SoundSet)`), each holding every effect's file.
inline constexpr std::string_view shippedDirectory = "sounds";

/// The effect's Ogg Vorbis file in each of Painted Wall's sets (`assets/sounds/<set>/`).
[[nodiscard]] std::string_view shippedFile(Effect effect) noexcept;

/// The effect's file in iiSU's release APK, under `assets/` (`xp8.I`): a WAV, or an OGG for a
/// domino cue.
[[nodiscard]] std::string_view iisuFile(Effect effect) noexcept;

/// The domino cue for a section change that shows `tiles` tiles at once (`xp8.a`), or nothing for
/// none.
[[nodiscard]] std::optional<Effect> dominoFor(std::size_t tiles) noexcept;

/// Which of two effects asked for by the same input is the one heard: what the input led to over
/// the press itself, and an opening over a closing.
[[nodiscard]] Effect prevailing(Effect first, Effect second) noexcept;

/// How soon after itself the effect is dropped (`xp8.java:1559-1586`); zero for none.
[[nodiscard]] std::chrono::milliseconds debounceOf(Effect effect) noexcept;

} // namespace paintedwall::audio
