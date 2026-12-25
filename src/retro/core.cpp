#include "core.hpp"

#include <fstream>
#include <iterator>
#include <system_error>

#include "lucent/log.h"

namespace opensu::retro {
namespace {

// libretro's callbacks carry no context, so the trampolines reach the one loaded core here.
Core* active = nullptr;

bool environmentTrampoline(unsigned command, void* data) {
    return active->environment(command, data);
}

void videoTrampoline(const void* data, unsigned width, unsigned height, std::size_t pitch) {
    active->video(data, width, height, pitch);
}

void sampleTrampoline(std::int16_t left, std::int16_t right) {
    const std::int16_t frame[] = {left, right};
    active->audio(frame);
}

std::size_t batchTrampoline(const std::int16_t* data, std::size_t frames) {
    active->audio({data, frames * 2});
    return frames;
}

void pollTrampoline() {
}

std::int16_t inputTrampoline(unsigned port, unsigned device, unsigned index, unsigned id) {
    return active->input({.port = port, .device = device, .index = index, .id = id});
}

bool rumbleTrampoline(unsigned port, retro_rumble_effect motor, std::uint16_t strength) {
    return active->rumble(port, motor, strength);
}

template <class Function> void bind(const SharedLibrary& library, const char* name, Function& out) {
    const SDL_FunctionPointer found = library.symbol(name);
    if (found == nullptr) {
        throw CoreError{std::string{"the core has no "} + name};
    }
    out = reinterpret_cast<Function>(found);
}

} // namespace

Core::Core(const std::filesystem::path& library, CoreHost host) : host_{host} {
    if (active != nullptr) {
        throw CoreError{"another core is already loaded"};
    }
    std::string reason;
    library_ = SharedLibrary::open(library, reason);
    if (library_ == nullptr) {
        throw CoreError{"cannot open " + library.string() + ": " + reason};
    }
    bind(*library_, "retro_init", api_.init);
    bind(*library_, "retro_deinit", api_.deinit);
    bind(*library_, "retro_api_version", api_.apiVersion);
    bind(*library_, "retro_get_system_info", api_.getSystemInfo);
    bind(*library_, "retro_get_system_av_info", api_.getSystemAvInfo);
    bind(*library_, "retro_set_environment", api_.setEnvironment);
    bind(*library_, "retro_set_video_refresh", api_.setVideoRefresh);
    bind(*library_, "retro_set_audio_sample", api_.setAudioSample);
    bind(*library_, "retro_set_audio_sample_batch", api_.setAudioSampleBatch);
    bind(*library_, "retro_set_input_poll", api_.setInputPoll);
    bind(*library_, "retro_set_input_state", api_.setInputState);
    bind(*library_, "retro_set_controller_port_device", api_.setControllerPortDevice);
    bind(*library_, "retro_load_game", api_.loadGame);
    bind(*library_, "retro_unload_game", api_.unloadGame);
    bind(*library_, "retro_run", api_.run);
    bind(*library_, "retro_reset", api_.reset);
    bind(*library_, "retro_serialize_size", api_.serializeSize);
    bind(*library_, "retro_serialize", api_.serialize);
    bind(*library_, "retro_unserialize", api_.unserialize);
    bind(*library_, "retro_get_memory_data", api_.getMemoryData);
    bind(*library_, "retro_get_memory_size", api_.getMemorySize);
    if (api_.apiVersion() != RETRO_API_VERSION) {
        throw CoreError{"the core speaks libretro API " + std::to_string(api_.apiVersion()) +
                        ", not " + std::to_string(RETRO_API_VERSION)};
    }
    active = this;
    retro_system_info info{};
    api_.getSystemInfo(&info);
    name_ = info.library_name != nullptr ? info.library_name : library.stem().string();
    version_ = info.library_version != nullptr ? info.library_version : "";
    lucent::info("retro", "core {} {}", name_, version_);
    api_.setEnvironment(environmentTrampoline);
    api_.init();
    initialised_ = true;
    // After init, as RetroArch does: Mesen keeps its video callback in an object init makes.
    api_.setVideoRefresh(videoTrampoline);
    api_.setAudioSample(sampleTrampoline);
    api_.setAudioSampleBatch(batchTrampoline);
    api_.setInputPoll(pollTrampoline);
    api_.setInputState(inputTrampoline);
}

Core::~Core() {
    close();
}

void Core::unloadGame() {
    if (loaded_) {
        api_.unloadGame();
        loaded_ = false;
    }
}

void Core::close() {
    unloadGame();
    if (initialised_) {
        api_.deinit();
        initialised_ = false;
    }
    library_.reset();
    active = nullptr;
}

void Core::loadGame(const std::filesystem::path& rom) {
    retro_system_info info{};
    api_.getSystemInfo(&info);
    contentPath_ = rom.string();
    retro_game_info game{};
    game.path = contentPath_.c_str();
    if (!info.need_fullpath) {
        std::ifstream in{rom, std::ios::binary};
        if (!in) {
            throw CoreError{"cannot read " + contentPath_};
        }
        content_.assign(std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{});
        game.data = content_.data();
        game.size = content_.size();
    } else {
        std::error_code error;
        if (!std::filesystem::is_regular_file(rom, error)) {
            throw CoreError{"no game at " + contentPath_};
        }
    }
    if (!api_.loadGame(&game)) {
        throw CoreError{name_ + " cannot load " + contentPath_};
    }
    loaded_ = true;
    // FB Alpha 2012 names its controls only once every port it lists has a device.
    const unsigned ports = std::max(host_.environment.controllerPorts(), 1U);
    for (unsigned port = 0; port < ports; ++port) {
        api_.setControllerPortDevice(port, RETRO_DEVICE_JOYPAD);
    }
    api_.getSystemAvInfo(&avInfo_);
    lucent::info("retro", "{}x{} at {:.3f} fps, audio {:.0f} Hz", avInfo_.geometry.base_width,
                 avInfo_.geometry.base_height, avInfo_.timing.fps, avInfo_.timing.sample_rate);
}

void Core::run() {
    api_.run();
}

void Core::runQuiet() {
    quiet_ = true;
    api_.run();
    quiet_ = false;
}

void Core::reset() {
    api_.reset();
}

std::vector<std::byte> Core::serialize() {
    std::vector<std::byte> state(api_.serializeSize());
    if (state.empty() || !api_.serialize(state.data(), state.size())) {
        return {};
    }
    return state;
}

std::size_t Core::serializeSize() const {
    return api_.serializeSize();
}

bool Core::serializeInto(std::span<std::byte> state) {
    return api_.serialize(state.data(), state.size());
}

bool Core::unserialize(std::span<const std::byte> state) {
    // FB Alpha 2012 refuses a state until it has been asked its size.
    api_.serializeSize();
    return !state.empty() && api_.unserialize(state.data(), state.size());
}

std::span<std::byte> Core::memory(unsigned id) const {
    void* data = api_.getMemoryData(id);
    const std::size_t size = api_.getMemorySize(id);
    if (data == nullptr || size == 0) {
        return {};
    }
    return {static_cast<std::byte*>(data), size};
}

std::span<std::byte> Core::saveRam() {
    return memory(RETRO_MEMORY_SAVE_RAM);
}

std::span<std::byte> Core::systemRam() {
    return memory(RETRO_MEMORY_SYSTEM_RAM);
}

bool Core::environment(unsigned command, void* data) {
    if (command == RETRO_ENVIRONMENT_GET_RUMBLE_INTERFACE && host_.rumble != nullptr) {
        if (data != nullptr) {
            static_cast<retro_rumble_interface*>(data)->set_rumble_state = rumbleTrampoline;
        }
        return true;
    }
    return host_.environment.answer(command, data);
}

bool Core::rumble(unsigned port, retro_rumble_effect motor, std::uint16_t strength) {
    return quiet_ || host_.rumble->ask(port, motor, strength);
}

void Core::video(const void* data, unsigned width, unsigned height, std::size_t pitch) {
    if (quiet_) {
        return;
    }
    if (data == RETRO_HW_FRAME_BUFFER_VALID) {
        host_.environment.hardware().frameReady(width, height);
        return;
    }
    host_.video.take(data, width, height, pitch, host_.environment.pixelFormat(),
                     host_.environment.rotation());
}

std::span<std::byte> Core::memoryOfLoaded(unsigned id) {
    return active != nullptr ? active->memory(id) : std::span<std::byte>{};
}

void Core::audio(std::span<const std::int16_t> interleaved) {
    if (!quiet_) {
        host_.audio.push(interleaved);
    }
}

std::int16_t Core::input(const InputQuery& query) const {
    switch (query.device & RETRO_DEVICE_MASK) {
    case RETRO_DEVICE_JOYPAD:
        return host_.input.state(query.port, query.id);
    case RETRO_DEVICE_ANALOG:
        return host_.input.analog(query.port, query.index, query.id);
    case RETRO_DEVICE_POINTER:
        // One screen, the first player's.
        return host_.pointer != nullptr && query.port == 0
                   ? host_.pointer->state(query.index, query.id)
                   : 0;
    default:
        return 0;
    }
}

} // namespace opensu::retro
