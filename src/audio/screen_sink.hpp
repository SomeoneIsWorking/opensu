// screen_sink — which PipeWire sink plays on a screen: the HDMI/DP port, on the audio function of
// the screen's own GPU, whose ELD names the screen as its EDID does, and the sink playing to that
// port. Pure over `pactl -f json list cards` and `list sinks`, so it is tested on captured text.
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::audio {

/// A screen as its sound is found: the name its EDID gives it and its GPU's PCI address.
struct ScreenIdentity {
    /// `display::monitorNameOf` of its EDID ("58UHD_LCD_TV").
    std::string monitorName;
    /// The GPU driving its connector ("0000:09:00.0").
    std::string gpu;

    bool operator==(const ScreenIdentity&) const = default;
};

/// The screen's sound port and, while the port carries sound, its sink.
struct ScreenSink {
    /// The card and port naming the screen (`alsa_card.pci-0000_09_00.1`, `hdmi-output-0`).
    std::string card;
    std::string port;
    /// The sink playing to that port (`alsa_output.pci-0000_09_00.1.hdmi-stereo`) and its
    /// description, which is SDL's device name; both empty when the port has no sound now (the
    /// screen fully off, or the card's profile `off`).
    std::string sink;
    std::string description;

    [[nodiscard]] bool playing() const noexcept {
        return !sink.empty();
    }
    bool operator==(const ScreenSink&) const = default;
};

/// A sink as `pactl` lists it: its name and its description, which is SDL's device name.
struct NamedSink {
    std::string sink;
    std::string description;

    bool operator==(const NamedSink&) const = default;
};

/// The sinks in `sinks` (`pactl -f json list sinks`); none when the text is not such a list.
[[nodiscard]] std::vector<NamedSink> sinksOf(std::string_view sinks);

/// The sound of `screen` in `cards` and `sinks` (`pactl -f json list cards`, `list sinks`); none
/// when no port of its GPU's audio names it, or the text is not such a list.
[[nodiscard]] std::optional<ScreenSink>
screenSinkOf(const ScreenIdentity& screen, std::string_view cards, std::string_view sinks);

} // namespace opensu::audio
