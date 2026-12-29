// moment_text — a moment as the player reads it: whole on a card that compares saves, and as a
// day and a time of day in a conversation.
#pragma once

#include <chrono>
#include <string>

namespace opensu::ui {

/// "2026-04-29 18:09", in local time.
[[nodiscard]] std::string momentText(std::chrono::system_clock::time_point at);

/// The day, as seen at `now`, in local time: "Today", "Yesterday", "Mon 22 Dec", with the year when
/// it is another one.
[[nodiscard]] std::string dayText(std::chrono::system_clock::time_point at,
                                  std::chrono::system_clock::time_point now);

/// The time of day, "18:09" or "6:09 pm" as the player's system writes it, in local time.
[[nodiscard]] std::string hourText(std::chrono::system_clock::time_point at);

} // namespace opensu::ui
