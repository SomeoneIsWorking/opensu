#include "mapping_store.hpp"

#include <array>
#include <fstream>
#include <iterator>
#include <optional>
#include <variant>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "lucent/log.h"

namespace opensu::settings {
namespace {

using json = nlohmann::json;
using gamepad::Button;

constexpr const char* globalKey = "global";
constexpr const char* systemsKey = "systems";
constexpr const char* emulatorsKey = "emulators";
constexpr const char* gamesKey = "games";

/// The section each kind of layer but the global one keeps its mappings in, by id.
struct Section {
    const char* key;
    Layer::Kind kind;
};
constexpr std::array<Section, 3> sections{{
    {systemsKey, Layer::Kind::System},
    {emulatorsKey, Layer::Kind::Emulator},
    {gamesKey, Layer::Kind::Game},
}};
constexpr const char* steamInputKey = "steamInput";
constexpr const char* buttonsKey = "buttons";
constexpr const char* chordsKey = "chords";
constexpr const char* modifierKey = "modifier";
constexpr const char* triggerKey = "trigger";
constexpr const char* actionKey = "action";
constexpr const char* keyKey = "key";
constexpr const char* gyroMouseKey = "gyroMouse";
constexpr const char* speedKey = "speed";
constexpr const char* mouseKey = "mouse";
constexpr const char* sticksKey = "sticks";
/// A stick set to itself, over the mouse a layer under it makes it.
constexpr const char* stickItself = "stick";

json buttonsJson(const input::PadOutput& output) {
    json list = json::array();
    for (const Button button : output) {
        list.push_back(std::string{gamepad::name(button)});
    }
    return list;
}

json mapJson(const input::ButtonMap& map) {
    json buttons = json::object();
    for (const auto& [button, output] : map.buttons()) {
        json& kept = buttons[std::string{gamepad::name(button)}];
        if (const auto* combo = std::get_if<input::Combo>(&output)) {
            kept = json{{keyKey, input::describe(*combo)}};
        } else if (const auto* gyro = std::get_if<input::GyroMouse>(&output)) {
            kept = json{{gyroMouseKey, json{{speedKey, gyro->speed}}}};
        } else if (const auto* click = std::get_if<input::MouseButton>(&output)) {
            kept = json{{mouseKey, std::string{input::spelling(*click)}}};
        } else if (const auto* action = std::get_if<input::Action>(&output)) {
            kept = json{{actionKey, std::string{input::spelling(*action)}}};
        } else {
            kept = buttonsJson(std::get<input::PadOutput>(output));
        }
    }
    json chords = json::array();
    for (const input::ChordMapping& mapping : map.chords()) {
        json chord{{modifierKey, std::string{gamepad::name(mapping.chord.modifier)}},
                   {triggerKey, std::string{gamepad::name(mapping.chord.trigger)}}};
        if (const auto* action = std::get_if<input::Action>(&mapping.output)) {
            chord[actionKey] = std::string{input::spelling(*action)};
        } else if (const auto* combo = std::get_if<input::Combo>(&mapping.output)) {
            chord[keyKey] = input::describe(*combo);
        } else if (const auto* click = std::get_if<input::MouseButton>(&mapping.output)) {
            chord[mouseKey] = std::string{input::spelling(*click)};
        } else {
            chord[buttonsKey] = buttonsJson(std::get<input::PadOutput>(mapping.output));
        }
        chords.push_back(std::move(chord));
    }
    json kept{{buttonsKey, std::move(buttons)}, {chordsKey, std::move(chords)}};
    for (const auto& [stick, output] : map.sticks()) {
        kept[sticksKey][std::string{gamepad::name(stick)}] =
            output ? json{{mouseKey, json{{speedKey, output->speed}}}} : json(stickItself);
    }
    return kept;
}

/// Reads one mapping, each entry on its own: a damaged one is reported and left out.
class MapReader {
  public:
    MapReader(std::string file, std::string where)
        : file_{std::move(file)}, where_{std::move(where)} {
    }

    [[nodiscard]] std::optional<input::ButtonMap> read(const json& value) const {
        if (!value.is_object()) {
            warn("not a mapping");
            return std::nullopt;
        }
        input::ButtonMap map;
        const json given = value.value(buttonsKey, json::object());
        if (!given.is_object()) {
            warn("buttons not an object");
        }
        const json buttons = given.is_object() ? given : json::object();
        for (const auto& [name, output] : buttons.items()) {
            const Button button = gamepad::buttonNamed(name);
            const std::optional<input::ButtonOutput> sends = buttonOutput(output);
            if (button == Button::None || !sends) {
                warn("button " + name +
                     (button == Button::None ? " is not a button"
                                             : " does not send a list of buttons, a key, a mouse "
                                               "button, an action or the gyro mouse"));
                continue;
            }
            keep(map.setButton(button, *sends), "button " + name);
        }
        readSticks(value.value(sticksKey, json::object()), map);
        const json chords = value.value(chordsKey, json::array());
        for (const json& chord : chords.is_array() ? chords : json::array()) {
            readChord(chord, map);
        }
        return map;
    }

  private:
    [[nodiscard]] static std::optional<input::Combo> combo(const json& value) {
        const auto key = value.find(keyKey);
        return key != value.end() && key->is_string() ? input::comboNamed(key->get<std::string>())
                                                      : std::nullopt;
    }

    [[nodiscard]] static std::optional<input::ButtonOutput> buttonOutput(const json& value) {
        if (value.is_object()) {
            if (const auto gyro = value.find(gyroMouseKey); gyro != value.end()) {
                const std::optional<int> speed = speedOf(*gyro);
                return speed ? std::optional<input::ButtonOutput>{input::GyroMouse{*speed}}
                             : std::nullopt;
            }
            if (const auto mouse = value.find(mouseKey); mouse != value.end()) {
                const std::optional<input::MouseButton> click =
                    mouse->is_string() ? input::mouseButtonNamed(mouse->get<std::string>())
                                       : std::nullopt;
                return click ? std::optional<input::ButtonOutput>{*click} : std::nullopt;
            }
            if (const auto action = value.find(actionKey); action != value.end()) {
                const std::optional<input::Action> performs =
                    action->is_string() ? input::actionOf(action->get<std::string>())
                                        : std::nullopt;
                return performs ? std::optional<input::ButtonOutput>{*performs} : std::nullopt;
            }
            return combo(value);
        }
        return padOutput(value);
    }

    /// The speed of the mouse `value` describes, 100 percent when it names none; nothing when
    /// damaged.
    [[nodiscard]] static std::optional<int> speedOf(const json& value) {
        if (!value.is_object()) {
            return std::nullopt;
        }
        const auto speed = value.find(speedKey);
        if (speed == value.end()) {
            return 100;
        }
        if (!speed->is_number_integer()) {
            return std::nullopt;
        }
        return speed->get<int>();
    }

    void readSticks(const json& sticks, input::ButtonMap& map) const {
        if (!sticks.is_object()) {
            warn("sticks not an object");
            return;
        }
        for (const auto& [name, output] : sticks.items()) {
            const std::optional<gamepad::Stick> stick = gamepad::stickNamed(name);
            if (!stick) {
                warn("stick " + name + " is not a stick");
                continue;
            }
            if (output == stickItself) {
                keep(map.setStick(*stick, std::nullopt), "stick " + name);
                continue;
            }
            const std::optional<int> speed = output.is_object() && output.contains(mouseKey)
                                                 ? speedOf(output[mouseKey])
                                                 : std::nullopt;
            if (!speed) {
                warn("stick " + name + " is neither itself nor the mouse");
                continue;
            }
            keep(map.setStick(*stick, input::StickMouse{*speed}), "stick " + name);
        }
    }

    [[nodiscard]] static std::optional<input::PadOutput> padOutput(const json& value) {
        if (!value.is_array()) {
            return std::nullopt;
        }
        input::PadOutput output;
        for (const json& item : value) {
            const Button button =
                item.is_string() ? gamepad::buttonNamed(item.get<std::string>()) : Button::None;
            if (button == Button::None) {
                return std::nullopt;
            }
            output.insert(button);
        }
        return output;
    }

    void readChord(const json& chord, input::ButtonMap& map) const {
        const auto named = [&chord](const char* key) {
            const auto found = chord.find(key);
            return found != chord.end() && found->is_string()
                       ? gamepad::buttonNamed(found->get<std::string>())
                       : Button::None;
        };
        if (!chord.is_object()) {
            warn("a chord is not an object");
            return;
        }
        const input::PadChord pair{named(modifierKey), named(triggerKey)};
        const std::string what = "chord " + input::describe(pair);
        if (const auto action = chord.find(actionKey); action != chord.end()) {
            const std::optional<input::Action> performs =
                action->is_string() ? input::actionOf(action->get<std::string>()) : std::nullopt;
            if (!performs) {
                warn(what + " has no such action");
                return;
            }
            keep(map.setChord(pair, *performs), what);
            return;
        }
        if (chord.contains(keyKey)) {
            const std::optional<input::Combo> presses = combo(chord);
            if (!presses) {
                warn(what + " has no such key");
                return;
            }
            keep(map.setChord(pair, *presses), what);
            return;
        }
        if (const auto mouse = chord.find(mouseKey); mouse != chord.end()) {
            const std::optional<input::MouseButton> clicks =
                mouse->is_string() ? input::mouseButtonNamed(mouse->get<std::string>())
                                   : std::nullopt;
            if (!clicks) {
                warn(what + " has no such mouse button");
                return;
            }
            keep(map.setChord(pair, *clicks), what);
            return;
        }
        const auto buttons = chord.find(buttonsKey);
        const std::optional<input::PadOutput> sends =
            buttons != chord.end() ? padOutput(*buttons) : std::nullopt;
        if (!sends) {
            warn(what + " needs a list of buttons, a key, a mouse button or an action");
            return;
        }
        keep(map.setChord(pair, *sends), what);
    }

    void keep(const std::string& refused, const std::string& what) const {
        if (!refused.empty()) {
            warn(what + ": " + refused);
        }
    }

    void warn(const std::string& why) const {
        lucent::warn("settings", "{}: {}: {}; left out", file_, where_, why);
    }

    std::string file_;
    std::string where_;
};

} // namespace

input::MappingScopes MappingStore::load() const {
    input::MappingScopes scopes;
    std::ifstream in{file_, std::ios::binary};
    if (!in) {
        return scopes;
    }
    const std::string text{std::istreambuf_iterator<char>{in}, {}};
    const json document = json::parse(text, nullptr, false);
    const std::string file = file_.string();
    if (!document.is_object()) {
        lucent::warn("settings", "{} is not a mappings file; no mapping applies", file);
        return scopes;
    }
    if (const auto global = document.find(globalKey); global != document.end()) {
        if (std::optional<input::ButtonMap> map = MapReader{file, globalKey}.read(*global)) {
            scopes.set(Layer{}, std::move(*map));
        }
    }
    for (const auto& [key, kind] : sections) {
        const json entries = document.value(key, json::object());
        if (!entries.is_object()) {
            lucent::warn("settings", "{}: {} is not an object; left out", file, key);
            continue;
        }
        for (const auto& [id, value] : entries.items()) {
            if (std::optional<input::ButtonMap> map =
                    MapReader{file, std::string{key} + "." + id}.read(value)) {
                scopes.set(Layer{kind, id}, std::move(*map));
            }
        }
    }
    const json steam = document.value(steamInputKey, json::object());
    if (steam.is_object()) {
        if (const auto global = steam.find(globalKey); global != steam.end()) {
            if (global->is_boolean()) {
                scopes.setSteamInputGlobal(global->get<bool>());
            } else {
                lucent::warn("settings", "{}: steamInput.global is not true or false", file);
            }
        }
        const json games = steam.value(gamesKey, json::object());
        for (const auto& [id, on] : games.items()) {
            if (on.is_boolean()) {
                scopes.setSteamInput(id, on.get<bool>());
            } else {
                lucent::warn("settings", "{}: steamInput for {} is not true or false", file, id);
            }
        }
    } else {
        lucent::warn("settings", "{}: steamInput is not an object; Steam Input stays off", file);
    }
    return scopes;
}

bool MappingStore::save(const input::MappingScopes& scopes, std::string& error) const {
    json document = json::object();
    for (const Section& section : sections) {
        document[section.key] = json::object();
    }
    for (const auto& [layer, map] : scopes.maps()) {
        if (layer.kind == Layer::Kind::Global) {
            document[globalKey] = mapJson(map);
            continue;
        }
        for (const Section& section : sections) {
            if (section.kind == layer.kind) {
                document[section.key][layer.id] = mapJson(map);
            }
        }
    }
    json steamGames = json::object();
    for (const auto& [id, on] : scopes.steamInputGames()) {
        steamGames[id] = on;
    }
    document[steamInputKey] =
        json{{globalKey, scopes.steamInputGlobal()}, {gamesKey, std::move(steamGames)}};
    return fileio::writeWhole(file_, document.dump(2) + "\n", error);
}

} // namespace opensu::settings
