#include "layered_settings.hpp"

#include <algorithm>

#include "library/emulator_choice.hpp"
#include "library/rom_systems.hpp"
#include "remote_frame_gen.hpp"
#include "retro_launch.hpp"
#include "settings/core_option_settings.hpp"
#include "settings/framegen_settings.hpp"
#include "settings/pad_shown_setting.hpp"
#include "settings/rumble_settings.hpp"
#include "settings/scaling_settings.hpp"
#include "settings/shader_parameter_settings.hpp"
#include "settings/sound_settings.hpp"
#include "settings/video_settings.hpp"
#include "stream/game_streams.hpp"

namespace opensu::app {
namespace {

constexpr std::chrono::milliseconds shownRetry{250};

using settings::Layer;

/// Whether `entry` is a built-in core.
bool builtIn(const library::roms::EmulatorCatalog& catalog, const std::string& id) {
    const library::roms::EmulatorEntry* entry = catalog.find(id);
    return entry != nullptr && entry->builtIn();
}

} // namespace

LayeredSettings::LayeredSettings(Sources sources, Hooks hooks)
    : gameSettings_{sources.gameSettings}, found_{std::move(sources.found)},
      shaders_{sources.shaders}, presets_{sources.presets}, presentation_{sources.presentation},
      retro_{sources.retro}, coreOptions_{std::move(sources.coreOptions)},
      soundOutputs_{std::move(sources.soundOutputs)}, hooks_{std::move(hooks)} {
}

EditorContext LayeredSettings::forGame(const library::Game& game) const {
    EditorContext context{library::layerKeysOf(game), {Layer{}}, game.id, game.title};
    if (context.keys.libretro) {
        context.scopes.push_back(Layer{Layer::Kind::Libretro, {}});
    }
    if (!context.keys.system.empty()) {
        context.scopes.push_back(Layer{Layer::Kind::System, context.keys.system});
    }
    if (!context.keys.emulator.empty() && builtIn(found_().catalog(), context.keys.emulator)) {
        context.scopes.push_back(Layer{Layer::Kind::Emulator, context.keys.emulator});
    }
    context.scopes.push_back(Layer{Layer::Kind::Game, library::dataId(game)});
    return context;
}

EditorContext LayeredSettings::forGlobal() const {
    return EditorContext{{}, {Layer{}}, {}, {}};
}

EditorContext LayeredSettings::forStreaming() const {
    return EditorContext{{}, {Layer{}}, {}, {}, true};
}

EditorContext LayeredSettings::forLibretro() const {
    return EditorContext{
        settings::LayerKeys{.libretro = true}, {Layer{}, Layer{Layer::Kind::Libretro, {}}}, {}, {}};
}

EditorContext LayeredSettings::forSystem(const std::string& system) const {
    return EditorContext{settings::LayerKeys{.system = system},
                         {Layer{}, Layer{Layer::Kind::System, system}},
                         {},
                         {}};
}

EditorContext LayeredSettings::forCore(const std::string& core) const {
    // A built-in core's games are the runner's, so Libretro's settings stand under its own.
    const bool runner = builtIn(found_().catalog(), core);
    EditorContext context{
        settings::LayerKeys{.emulator = core, .libretro = runner}, {Layer{}}, {}, {}};
    if (runner) {
        context.scopes.push_back(Layer{Layer::Kind::Libretro, {}});
    }
    context.scopes.push_back(Layer{Layer::Kind::Emulator, core});
    return context;
}

std::optional<library::Game> LayeredSettings::gameOf(const EditorContext& context) const {
    if (context.gameId.empty()) {
        return std::nullopt;
    }
    if (const library::Game* running = hooks_.running();
        running != nullptr && running->id == context.gameId) {
        return *running;
    }
    return hooks_.game(context.gameId);
}

std::vector<settings::CoreOptionDefinition>
LayeredSettings::coreOptionsOf(const std::string& core) const {
    const library::Game* running = hooks_.running();
    if (running != nullptr && library::layerKeysOf(*running).emulator == core) {
        std::vector<settings::CoreOptionDefinition> options = retro_.optionDefinitions();
        if (!options.empty()) {
            auto& kept = coreOptionsKnown_[core];
            if (kept != options) {
                coreOptions_.remember(core, options);
                kept = options;
            }
            return options;
        }
    }
    const auto kept = coreOptionsKnown_.find(core);
    if (kept != coreOptionsKnown_.end()) {
        return kept->second;
    }
    return coreOptionsKnown_.emplace(core, coreOptions_.known(core)).first->second;
}

std::string LayeredSettings::automaticLabel(const std::string& system) const {
    const std::string found = found_().chosenName(system);
    if (found.empty()) {
        return "Automatic";
    }
    const library::roms::EmulatorEntry* entry = found_().catalog().findByName(found);
    return "Automatic: " + (entry != nullptr ? std::string{entry->shortName()} : found);
}

std::optional<settings::Setting>
LayeredSettings::emulatorPickOf(const EditorContext& context) const {
    if (const std::optional<library::Game> game = gameOf(context)) {
        if (game->source != library::Source::Rom || game->emulatorOptions.size() < 2) {
            return std::nullopt;
        }
        std::vector<std::string> names;
        for (const library::EmulatorOption& option : game->emulatorOptions) {
            names.push_back(option.name);
        }
        return library::emulatorPickSetting(names, automaticLabel(game->sourceId));
    }
    if (context.keys.system.empty()) {
        return std::nullopt;
    }
    std::vector<std::string> names;
    for (const library::roms::EmulatorEntry& entry : found_().catalog().entries()) {
        if (entry.serves(context.keys.system)) {
            names.push_back(entry.name);
        }
    }
    return library::emulatorPickSetting(names, automaticLabel(context.keys.system));
}

std::optional<settings::Setting>
LayeredSettings::soundOutputOf(const EditorContext& context) const {
    std::vector<settings::SettingChoice> outputs;
    if (soundOutputs_) {
        for (const audio::NamedSink& sink : soundOutputs_()) {
            outputs.push_back({.key = sink.sink, .label = sink.description});
        }
    }
    const std::string kept = settings::resolveSoundOutput(gameSettings_.layers(), context.keys);
    if (!kept.empty() &&
        std::ranges::find(outputs, kept, &settings::SettingChoice::key) == outputs.end()) {
        outputs.push_back({.key = kept, .label = kept + " (not connected)"});
    }
    return outputs.empty() ? std::nullopt
                           : std::optional{settings::soundOutputSetting(std::move(outputs))};
}

settings::Schema LayeredSettings::schemaOf(const EditorContext& context) const {
    settings::Schema schema;
    if (context.streaming) {
        settings::declareRemoteStream(schema);
        settings::declareScaling(schema, std::nullopt, settings::Upscaler::Guest);
        settings::declareTouch(schema);
        return schema;
    }
    const library::roms::EmulatorCatalog& catalog = found_().catalog();
    const std::optional<library::Game> game = gameOf(context);
    const bool video = game ? builtInOf(*game, catalog) != nullptr
                            : catalog.playsCores() && (context.keys.emulator.empty() ||
                                                       builtIn(catalog, context.keys.emulator));
    if (video) {
        settings::declareVideo(schema);
        const std::filesystem::path shader =
            layeredLook(gameSettings_.layers(), context.keys, shaders_.root(), presets_)
                .shaderPreset;
        if (!shader.empty()) {
            settings::declareShaderParameters(schema, parametersOf(shader));
        }
    }
    if (!video && game && !game->hostId.empty()) {
        settings::declareTouch(schema);
    }
    // A game on another openSU rumbles the pads there.
    if (!game || game->hostId.empty()) {
        settings::declareRumble(schema);
        // Steam's own games read its kept pads, and an emulator draws the buttons of its console.
        if (game && game->source != library::Source::Rom && !library::startsThroughSteam(*game) &&
            stream::GameStreams::supported()) {
            settings::declarePadShown(schema);
        }
        if (std::optional<settings::Setting> output = soundOutputOf(context)) {
            schema.add(std::move(*output));
        }
        if (stream::GameStreams::supported()) {
            settings::declareGameSound(schema);
        }
    }
    if (game && !game->hostId.empty()) {
        if (RemoteFrameGen::built()) {
            settings::declareFrameGen(schema);
        }
        // What the stream gives up first holds with no generator too.
        settings::declareRemoteStream(schema);
        settings::declareScaling(schema, std::nullopt, settings::Upscaler::Guest);
    } else if (GamePresentation::supported()) {
        settings::declareFrameGen(schema);
        settings::declareScaling(schema, presentation_.screen(), settings::Upscaler::Gamescope);
    } else if (video && RemoteFrameGen::built()) {
        // Outside Gamescope only the runner's own generator runs.
        settings::declareFrameGen(schema);
    }
    // Above the core options: the core picked here decides which of them show.
    if (std::optional<settings::Setting> pick = emulatorPickOf(context)) {
        schema.add(std::move(*pick));
    }
    if (video && !context.keys.emulator.empty()) {
        settings::declareCoreOptions(schema, coreOptionsOf(context.keys.emulator));
    }
    return schema;
}

std::vector<settings::ScopedValue> LayeredSettings::rows(const settings::Schema& schema,
                                                         const EditorContext& context,
                                                         const Layer& scope) const {
    return settings::scopedValues(schema, gameSettings_.layers(), context.keys, scope);
}

bool LayeredSettings::offers(const library::Game& game) const {
    const EditorContext context = forGame(game);
    const settings::Schema schema = schemaOf(context);
    return !rows(schema, context, context.scopes.back()).empty();
}

std::string LayeredSettings::sectionsOf(const library::Game& game) const {
    const EditorContext context = forGame(game);
    const settings::Schema schema = schemaOf(context);
    std::string joined;
    std::string last;
    for (const settings::ScopedValue& row : rows(schema, context, context.scopes.back())) {
        if (row.setting->section != last) {
            last = row.setting->section;
            joined += (joined.empty() ? "" : ", ") + last;
        }
    }
    return joined;
}

std::vector<std::string> LayeredSettings::changed(const library::Game& game) const {
    const EditorContext context = forGame(game);
    const settings::Schema schema = schemaOf(context);
    std::vector<std::string> labels;
    for (const settings::ScopedValue& row : rows(schema, context, context.scopes.back())) {
        if (row.own) {
            labels.push_back(row.setting->label);
        }
    }
    return labels;
}

std::size_t LayeredSettings::kept(const EditorContext& context) const {
    const settings::Schema schema = schemaOf(context);
    return settings::keptCount(rows(schema, context, context.scopes.back()));
}

std::string LayeredSettings::scopeName(const Layer& scope) const {
    return layerName(scope, found_().catalog());
}

std::optional<PresentationSummary>
LayeredSettings::summaryOf(std::string_view section, const EditorContext& context,
                           const settings::SettingLookup& applies, const std::string& where) const {
    if (section == settings::frameGenSection) {
        if (const std::optional<library::Game> game = gameOf(context);
            game && !game->hostId.empty()) {
            const settings::FrameGenSettings resolved = settings::resolveFrameGen(applies, where);
            return PresentationSummary{
                .id = "framegen.summary",
                .line = settings::frameGenSummary(resolved),
                .note = resolved.generator == settings::FrameGenGenerator::OpenSU
                            ? std::string{"Generated here, by " OPENSU_DISPLAY_NAME}
                            : "Generated here, with the Lossless Scaling shaders of " +
                                  game->hostName + "'s Steam install"};
        }
        return presentation_.frameGenSummary(applies, where);
    }
    if (section == settings::scalingSection) {
        if (const std::optional<library::Game> game = gameOf(context);
            context.streaming || (game && !game->hostId.empty())) {
            return PresentationSummary{
                .id = "scaling.summary",
                .line = settings::scalingSummary(
                    settings::resolveScaling(applies, where, settings::Upscaler::Guest),
                    std::nullopt, settings::Upscaler::Guest),
                .note = "This screen enlarges the host's picture"};
        }
        return presentation_.scalingSummary(applies, where);
    }
    if (section == settings::videoSection) {
        return gapSummary(applies(settings::presetKey.key), context.keys.system);
    }
    return std::nullopt;
}

void LayeredSettings::set(const EditorContext& context, const Layer& scope, const std::string& key,
                          const std::string& value) {
    settings::SettingLayers& layers = gameSettings_.layers();
    // Custom starts from what the preset it replaces did.
    if (key == settings::frameGenKeys.front().key && value == "custom") {
        const settings::Schema schema = schemaOf(context);
        const std::string before = settings::scopeLookup(schema, layers, context.keys, scope)(key);
        for (const auto& [detail, seeded] : settings::frameGenPresetValues(before)) {
            if (layers.at(scope, detail) == nullptr) {
                layers.set(scope, detail, std::string{seeded});
            }
        }
    }
    layers.set(scope, key, value);
    removed_.erase({scope, key});
    changed(key);
    if (key == settings::presetKey.key) {
        tellGaps(context.keys);
    }
}

void LayeredSettings::remove(const Layer& scope, const std::string& key) {
    settings::SettingLayers& layers = gameSettings_.layers();
    const std::string* own = layers.at(scope, key);
    if (own == nullptr) {
        return;
    }
    removed_[{scope, key}] = *own;
    layers.clear(scope, key);
    changed(key);
}

const std::string* LayeredSettings::removed(const Layer& scope, const std::string& key) const {
    const auto found = removed_.find({scope, key});
    return found == removed_.end() ? nullptr : &found->second;
}

void LayeredSettings::restore(const Layer& scope, const std::string& key) {
    const auto found = removed_.find({scope, key});
    if (found == removed_.end()) {
        return;
    }
    gameSettings_.layers().set(scope, key, found->second);
    removed_.erase(found);
    changed(key);
}

void LayeredSettings::keepScreenTurn(const library::Game& game) {
    const std::optional<bool> turned = retro_.screenTurned();
    if (!turned) {
        return;
    }
    const settings::ChoiceKey& key = settings::turnedKey();
    const std::string value = settings::turnedValue(*turned);
    const settings::LayerKeys keys = library::layerKeysOf(game);
    if (gameSettings_.layers().resolve(keys, key.key, std::string{key.defaultKey()}).value !=
        value) {
        set(forGame(game), Layer{Layer::Kind::Game, keys.game}, std::string{key.key}, value);
    }
}

std::size_t LayeredSettings::clear(const Layer& scope) {
    const bool picked = gameSettings_.layers().at(scope, library::emulatorKey) != nullptr;
    const std::size_t cleared = gameSettings_.clear(scope);
    changed(picked ? std::string{library::emulatorKey} : std::string{});
    return cleared;
}

void LayeredSettings::changed(const std::string& key) {
    gameSettings_.save();
    if (key == library::emulatorKey) {
        hooks_.picksChanged();
    }
    applyToRunning();
    if (const library::Game* running = hooks_.running();
        key == settings::presetKey.key && running != nullptr && retro_.status()) {
        tellGaps(library::layerKeysOf(*running));
    }
    presentation_.changed();
    hooks_.changed();
}

void LayeredSettings::sendVideo(const library::Game& running) {
    const std::optional<settings::VideoSettings> video =
        retroVideoOf(running, gameSettings_.layers(), found_().catalog(), shaders_.root(), presets_,
                     presentation_.runnerLossless());
    if (!video) {
        return;
    }
    if (const std::string refused = retro_.setVideo(*video); !refused.empty()) {
        hooks_.say(refused, true);
    }
}

library::roms::PresetGaps LayeredSettings::gapsOf(std::string_view choice,
                                                  std::string_view system) const {
    const library::roms::VisualPreset* preset = presets_.chosen(choice, system);
    return preset == nullptr ? library::roms::PresetGaps{}
                             : presets_.gapsOf(*preset, shaders_.root());
}

library::roms::PresetGaps LayeredSettings::gapsOf(const library::Game& game) const {
    if (builtInOf(game, found_().catalog()) == nullptr) {
        return {};
    }
    const settings::LayerKeys keys = library::layerKeysOf(game);
    return gapsOf(settings::resolvePreset(gameSettings_.layers(), keys), keys.system);
}

std::optional<PresentationSummary> LayeredSettings::gapSummary(std::string_view choice,
                                                               std::string_view system) const {
    const library::roms::PresetGaps gaps = gapsOf(choice, system);
    if (!gaps.any()) {
        return std::nullopt;
    }
    std::string standIn = "The game shows without it.";
    if (gaps.shader) {
        const auto filter = static_cast<std::size_t>(presets_.chosen(choice, system)->filter);
        standIn = "The " + std::string{settings::filterChoices.at(filter).label} +
                  " filter stands in" + (gaps.frame ? ", without a frame." : ".");
    }
    return PresentationSummary{.id = "video.missing",
                               .line = gaps.shader && gaps.frame
                                           ? "This look's shader and frame are not downloaded"
                                       : gaps.shader ? "This look's shader is not downloaded"
                                                     : "This look's frame is not downloaded",
                               .note = standIn + " Choose the look again to download it"};
}

void LayeredSettings::tellGaps(const settings::LayerKeys& keys) const {
    const library::roms::PresetGaps gaps =
        gapsOf(settings::resolvePreset(gameSettings_.layers(), keys), keys.system);
    if (gaps.any()) {
        hooks_.looksIncomplete(gaps);
    }
}

const std::vector<settings::ShaderParameter>&
LayeredSettings::parametersOf(const std::filesystem::path& shader) const {
    std::error_code error;
    const std::filesystem::file_time_type written = std::filesystem::last_write_time(shader, error);
    if (!readShader_ || readShader_->preset != shader || readShader_->written != written) {
        readShader_ = ReadShader{shader, written, settings::shaderParameters(shader)};
    }
    return readShader_->parameters;
}

void LayeredSettings::artChanged() {
    readShader_.reset();
    ++artRevision_;
    artToShow_ = true;
}

void LayeredSettings::service() {
    if (!artToShow_) {
        return;
    }
    const library::Game* running = hooks_.running();
    if (running == nullptr) {
        return;
    }
    if (builtInOf(*running, found_().catalog()) == nullptr) {
        artToShow_ = false;
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (now < askShownAt_) {
        return;
    }
    askShownAt_ = now + shownRetry;
    // One still starting takes it with its first picture.
    if (const std::optional<RetroSession::Status> status = retro_.status();
        status && status->shown) {
        artToShow_ = false;
        sendVideo(*running);
    }
}

void LayeredSettings::applyToRunning() {
    const library::Game* running = hooks_.running();
    if (running == nullptr || !retro_.status()) {
        return;
    }
    sendVideo(*running);
    const settings::SettingLayers& layers = gameSettings_.layers();
    const std::map<std::string, std::string> wanted =
        settings::resolveCoreOptions(layers, library::layerKeysOf(*running));
    for (const RetroSession::CoreOption& option : retro_.options()) {
        const auto kept = wanted.find(option.definition.key);
        const std::string& value = kept != wanted.end() ? kept->second : option.definition.fallback;
        if (value == option.value) {
            continue;
        }
        if (const std::string refused = retro_.setOption(option.definition.key, value);
            !refused.empty()) {
            hooks_.say(refused, true);
        }
    }
}

} // namespace opensu::app
