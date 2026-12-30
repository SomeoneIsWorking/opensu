#include "joypad.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <utility>

#include <SDL3/SDL_scancode.h>
#include <libretro.h>

#include "lucent/log.h"

namespace opensu::retro {
namespace {

using gamepad::Button;

constexpr std::pair<Button, unsigned> buttonIds[] = {
    {Button::A, RETRO_DEVICE_ID_JOYPAD_B},           {Button::B, RETRO_DEVICE_ID_JOYPAD_A},
    {Button::X, RETRO_DEVICE_ID_JOYPAD_Y},           {Button::Y, RETRO_DEVICE_ID_JOYPAD_X},
    {Button::L1, RETRO_DEVICE_ID_JOYPAD_L},          {Button::R1, RETRO_DEVICE_ID_JOYPAD_R},
    {Button::L2, RETRO_DEVICE_ID_JOYPAD_L2},         {Button::R2, RETRO_DEVICE_ID_JOYPAD_R2},
    {Button::L3, RETRO_DEVICE_ID_JOYPAD_L3},         {Button::R3, RETRO_DEVICE_ID_JOYPAD_R3},
    {Button::Select, RETRO_DEVICE_ID_JOYPAD_SELECT}, {Button::Start, RETRO_DEVICE_ID_JOYPAD_START},
    {Button::Up, RETRO_DEVICE_ID_JOYPAD_UP},         {Button::Down, RETRO_DEVICE_ID_JOYPAD_DOWN},
    {Button::Left, RETRO_DEVICE_ID_JOYPAD_LEFT},     {Button::Right, RETRO_DEVICE_ID_JOYPAD_RIGHT},
};

constexpr ButtonKey fixedKeys[] = {
    {SDL_SCANCODE_UP, RETRO_DEVICE_ID_JOYPAD_UP},
    {SDL_SCANCODE_DOWN, RETRO_DEVICE_ID_JOYPAD_DOWN},
    {SDL_SCANCODE_LEFT, RETRO_DEVICE_ID_JOYPAD_LEFT},
    {SDL_SCANCODE_RIGHT, RETRO_DEVICE_ID_JOYPAD_RIGHT},
    {SDL_SCANCODE_RETURN, RETRO_DEVICE_ID_JOYPAD_START},
    {SDL_SCANCODE_RSHIFT, RETRO_DEVICE_ID_JOYPAD_SELECT},
};

/// A console pad's buttons.
constexpr ButtonKey consoleLetters[] = {
    {SDL_SCANCODE_Z, RETRO_DEVICE_ID_JOYPAD_B}, {SDL_SCANCODE_X, RETRO_DEVICE_ID_JOYPAD_A},
    {SDL_SCANCODE_A, RETRO_DEVICE_ID_JOYPAD_Y}, {SDL_SCANCODE_S, RETRO_DEVICE_ID_JOYPAD_X},
    {SDL_SCANCODE_Q, RETRO_DEVICE_ID_JOYPAD_L}, {SDL_SCANCODE_W, RETRO_DEVICE_ID_JOYPAD_R},
};

/// A stick pushed this far counts as input: as far as the shell's translator takes for a direction.
constexpr float stickJoinsAt =
    gamepad::stickDirectionAt * static_cast<float>(gamepad::virtualStick.max);

bool pushed(const gamepad::Sticks& sticks) {
    return std::ranges::any_of(std::array{sticks.leftX, sticks.leftY, sticks.rightX, sticks.rightY},
                               [](std::int32_t axis) {
                                   return static_cast<float>(std::abs(axis)) >= stickJoinsAt;
                               });
}

} // namespace

Joypad::Joypad(unsigned players)
    : players_{players == 0 ? 1 : players},
      letters_{std::begin(consoleLetters), std::end(consoleLetters)} {
}

std::optional<unsigned> Joypad::idOf(Button button) {
    for (const auto& [control, id] : buttonIds) {
        if (control == button) {
            return id;
        }
    }
    return std::nullopt;
}

std::optional<Button> Joypad::buttonOf(unsigned id) {
    for (const auto& [control, controlId] : buttonIds) {
        if (controlId == id) {
            return control;
        }
    }
    return std::nullopt;
}

std::optional<unsigned> Joypad::idOfKey(int scancode) const {
    if (const auto* const fixed = std::ranges::find(fixedKeys, scancode, &ButtonKey::scancode);
        fixed != std::end(fixedKeys)) {
        return fixed->id;
    }
    const auto letter = std::ranges::find(letters_, scancode, &ButtonKey::scancode);
    return letter == letters_.end() ? std::nullopt : std::optional{letter->id};
}

void Joypad::letterKeys(std::vector<ButtonKey> keys) {
    if (keys == letters_) {
        return;
    }
    // A key held across the change would never be let go.
    keys_.fill(false);
    letters_ = std::move(keys);
}

std::optional<unsigned> Joypad::portOf(const std::string& source) const {
    if (players_ == 1) {
        return 0U;
    }
    const auto found = ports_.find(source);
    return found == ports_.end() ? std::nullopt : std::optional<unsigned>{found->second};
}

std::optional<unsigned> Joypad::join(const std::string& source) {
    if (const std::optional<unsigned> port = portOf(source)) {
        return port;
    }
    for (unsigned port = 0; port < players_; ++port) {
        if (std::ranges::none_of(ports_, [port](const auto& taken) {
                return taken.second == port;
            })) {
            ports_.emplace(source, port);
            lucent::info("retro", "{} plays port {}", source, port + 1);
            return port;
        }
    }
    return std::nullopt;
}

std::string Joypad::lastOn(unsigned port) const {
    const auto found = last_.find(port);
    return found == last_.end() ? std::string{} : found->second;
}

void Joypad::played(const std::string& source) {
    if (const std::optional<unsigned> port = portOf(source)) {
        last_.insert_or_assign(*port, source);
    }
}

void Joypad::release(const std::string& source) {
    pads_.erase(source);
}

void Joypad::apply(const gamepad::Event& event) {
    if (event.kind == gamepad::Event::Kind::Disconnected) {
        release(event.source);
        sticks_.erase(event.source);
        std::erase_if(last_, [&event](const auto& pad) {
            return pad.second == event.source;
        });
        if (ports_.erase(event.source) != 0) {
            lucent::info("retro", "{} left its port", event.source);
        }
        return;
    }
    if (event.kind != gamepad::Event::Kind::Button) {
        return;
    }
    const std::optional<unsigned> id = idOf(event.button);
    if (!id || !join(event.source)) {
        return;
    }
    auto pad = pads_.find(event.source);
    if (pad == pads_.end()) {
        pad = pads_.emplace(event.source, std::array<int, buttons>{}).first;
    }
    if (event.pressed) {
        played(event.source);
    }
    int& presses = pad->second[*id];
    presses = event.pressed ? presses + 1 : std::max(presses - 1, 0);
}

void Joypad::sticks(const std::string& source, const gamepad::Sticks& sticks) {
    // A stick at rest, or drifting near it, is no input, so a pad joins by pushing one.
    if (pushed(sticks)) {
        if (join(source)) {
            played(source);
        }
    } else if (!portOf(source)) {
        return;
    }
    sticks_.insert_or_assign(source, sticks);
}

void Joypad::hold(const std::string& source, std::span<const gamepad::Button> held) {
    release(source);
    gamepad::Event event;
    event.source = source;
    event.kind = gamepad::Event::Kind::Button;
    event.pressed = true;
    for (const gamepad::Button button : held) {
        event.button = button;
        apply(event);
    }
}

void Joypad::key(int scancode, bool down) {
    if (const std::optional<unsigned> id = idOfKey(scancode)) {
        keys_[*id] = down;
    }
}

std::uint16_t Joypad::mask(unsigned port) const {
    std::uint16_t bits = 0;
    for (std::size_t id = 0; id < buttons; ++id) {
        bool held = port == 0 && keys_[id];
        for (const auto& [source, presses] : pads_) {
            held = held || (presses[id] > 0 && portOf(source) == port);
        }
        if (held) {
            bits = static_cast<std::uint16_t>(bits | (1U << id));
        }
    }
    return bits;
}

std::int16_t Joypad::state(unsigned port, unsigned id) const {
    const std::uint16_t bits = mask(port);
    if (id == RETRO_DEVICE_ID_JOYPAD_MASK) {
        return static_cast<std::int16_t>(bits);
    }
    if (id >= buttons) {
        return 0;
    }
    return static_cast<std::int16_t>((unsigned{bits} >> id) & 1U);
}

std::int16_t Joypad::analog(unsigned port, unsigned index, unsigned id) const {
    // RETRO_DEVICE_INDEX_ANALOG_BUTTON, analogue buttons, is not reported.
    if (index > RETRO_DEVICE_INDEX_ANALOG_RIGHT || id > RETRO_DEVICE_ID_ANALOG_Y) {
        return 0;
    }
    const bool left = index == RETRO_DEVICE_INDEX_ANALOG_LEFT;
    const bool x = id == RETRO_DEVICE_ID_ANALOG_X;
    std::int32_t furthest = 0;
    for (const auto& [source, sticks] : sticks_) {
        if (portOf(source) != port) {
            continue;
        }
        const std::int32_t value =
            left ? (x ? sticks.leftX : sticks.leftY) : (x ? sticks.rightX : sticks.rightY);
        if (std::abs(value) > std::abs(furthest)) {
            furthest = value;
        }
    }
    return static_cast<std::int16_t>(std::clamp(furthest, -32768, 32767));
}

} // namespace opensu::retro
