// core_environment — the environment commands a core may ask: directories, pixel format, core
// options, logging, input descriptors, geometry and timing changes, and the hardware-render ones
// `HardwareRender` answers. Anything else is refused.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <libretro.h>

#include "arcade_cabinet.hpp"
#include "core_options.hpp"
#include "hardware_render.hpp"

namespace opensu::retro {

/// The link core's own command, in its libretro.h and not libretro-common's.
inline constexpr unsigned getNetplayClock = 256U | RETRO_ENVIRONMENT_EXPERIMENTAL;

/// The time a netplay session's cartridges start from, as that command returns it: Unix time in
/// milliseconds at the first frame and the seconds east of UTC their faces show.
struct NetplayClock {
    std::int64_t epochMs{0};
    std::int32_t utcOffset{0};
};

class CoreEnvironment {
  public:
    /// `options` are the launch's chosen core option values.
    CoreEnvironment(const std::filesystem::path& systemDir, const std::filesystem::path& saveDir,
                    OptionValues options = {});

    /// Answers one command as libretro's environment callback does: false when refused. Null
    /// `data` asks whether the command is available and writes nothing.
    bool answer(unsigned command, void* data);

    [[nodiscard]] retro_pixel_format pixelFormat() const {
        return pixelFormat_;
    }
    /// The quarter turns counter-clockwise the core's frames are shown with (SET_ROTATION).
    [[nodiscard]] unsigned rotation() const noexcept {
        return rotation_;
    }
    [[nodiscard]] const CoreOptions& options() const {
        return options_;
    }
    [[nodiscard]] CoreOptions& options() noexcept {
        return options_;
    }
    [[nodiscard]] HardwareRender& hardware() {
        return hardware_;
    }

    /// Timing the core changed since the last call (SET_SYSTEM_AV_INFO).
    [[nodiscard]] std::optional<retro_system_timing> takeTiming();
    /// Geometry the core changed since the last call (SET_GEOMETRY or SET_SYSTEM_AV_INFO).
    [[nodiscard]] std::optional<retro_game_geometry> takeGeometry();
    /// Port 0's joypad controls as the core last named them, if it did since the last call.
    [[nodiscard]] std::optional<std::vector<InputDescriptor>> takeInputDescriptors();
    /// Whether the core's last named controls included the first pad's analog sticks.
    [[nodiscard]] bool namesSticks() const noexcept {
        return namesSticks_;
    }
    /// The ports the core lists (SET_CONTROLLER_INFO); 0 when it lists none.
    [[nodiscard]] unsigned controllerPorts() const noexcept {
        return controllerPorts_;
    }
    /// This machine is player `slot` of a netplay session on `clock`, which
    /// RETRO_ENVIRONMENT_GET_NETPLAY_CLIENT_INDEX and `getNetplayClock` answer from now on.
    void joinNetplay(unsigned slot, NetplayClock clock) noexcept {
        netplaySlot_ = slot;
        netplayClock_ = clock;
    }
    /// The console's address space as the core described it (SET_MEMORY_MAPS), good while this is
    /// unchanged; nothing when it did not.
    [[nodiscard]] std::optional<retro_memory_map> memoryMap() const noexcept;
    /// Whether going back to a state a few frames old is safe with this core, which a core's
    /// serialization quirks and a picture kept on the GPU rule out.
    [[nodiscard]] bool canRollBack() const noexcept;

  private:
    bool answerWithoutData(unsigned command);

    std::string systemDir_;
    std::string saveDir_;
    retro_pixel_format pixelFormat_{RETRO_PIXEL_FORMAT_0RGB1555};
    unsigned rotation_{0};
    std::uint64_t serializationQuirks_{0};
    CoreOptions options_;
    HardwareRender hardware_;
    std::optional<retro_system_timing> timing_;
    std::optional<retro_game_geometry> geometry_;
    std::optional<std::vector<InputDescriptor>> inputDescriptors_;
    bool namesSticks_{false};
    std::vector<retro_memory_descriptor> memory_;
    unsigned controllerPorts_{0};
    std::optional<unsigned> netplaySlot_;
    std::optional<NetplayClock> netplayClock_;
};

} // namespace opensu::retro
