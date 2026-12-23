#include "core_environment.hpp"

#include <cstdarg>
#include <cstdio>
#include <string_view>
#include <utility>
#include <vector>

#include "lucent/log.h"

namespace opensu::retro {
namespace {

/// The core's log lines, through Lucent's "core" channel.
void logLine(retro_log_level level, const char* format, ...) {
    va_list arguments;
    va_start(arguments, format);
    va_list measuring;
    va_copy(measuring, arguments);
    const int length = std::vsnprintf(nullptr, 0, format, measuring);
    va_end(measuring);
    std::vector<char> text(length > 0 ? static_cast<std::size_t>(length) + 1 : 1, '\0');
    if (length > 0) {
        std::vsnprintf(text.data(), text.size(), format, arguments);
    }
    va_end(arguments);
    std::string_view line{text.data()};
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
        line.remove_suffix(1);
    }
    switch (level) {
    case RETRO_LOG_DEBUG:
        lucent::debug("core", "{}", line);
        break;
    case RETRO_LOG_INFO:
        lucent::info("core", "{}", line);
        break;
    case RETRO_LOG_WARN:
        lucent::warn("core", "{}", line);
        break;
    default:
        lucent::error("core", "{}", line);
        break;
    }
}

bool refuse(unsigned command) {
    lucent::debug("retro", "refused environment command {}", command);
    return false;
}

} // namespace

CoreEnvironment::CoreEnvironment(const std::filesystem::path& systemDir,
                                 const std::filesystem::path& saveDir, OptionValues options)
    : systemDir_{systemDir.string()}, saveDir_{saveDir.string()}, options_{std::move(options)} {
}

bool CoreEnvironment::answerWithoutData(unsigned command) {
    lucent::debug("retro", "environment command {} without data", command);
    switch (command) {
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
    case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
    case RETRO_ENVIRONMENT_SET_MEMORY_MAPS:
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:
    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
    case RETRO_ENVIRONMENT_GET_SAVESTATE_CONTEXT:
    case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS:
    case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS_2:
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:
    case RETRO_ENVIRONMENT_GET_VARIABLE:
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
    case RETRO_ENVIRONMENT_SET_GEOMETRY:
    case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER:
    case RETRO_ENVIRONMENT_SET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE:
    case RETRO_ENVIRONMENT_GET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_SUPPORT:
        return true;
    // For these true says the data was taken, and there is none.
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
    case RETRO_ENVIRONMENT_SET_HW_RENDER:
        return false;
    case RETRO_ENVIRONMENT_SET_VARIABLES:
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS:
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_INTL:
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2_INTL:
        options_.clear();
        return true;
    case RETRO_ENVIRONMENT_SET_ROTATION:
        return !hardware_.requested();
    case RETRO_ENVIRONMENT_GET_NETPLAY_CLIENT_INDEX:
        return netplaySlot_.has_value();
    case getNetplayClock:
        return netplayClock_.has_value();
    case RETRO_ENVIRONMENT_GET_HW_RENDER_INTERFACE: {
        const retro_hw_render_interface* unused = nullptr;
        return hardware_.renderInterface(&unused);
    }
    default:
        return refuse(command);
    }
}

bool CoreEnvironment::answer(unsigned command, void* data) {
    if (data == nullptr) {
        return answerWithoutData(command);
    }
    switch (command) {
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
        *static_cast<const char**>(data) = systemDir_.c_str();
        return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *static_cast<const char**>(data) = saveDir_.c_str();
        return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
        const auto format = *static_cast<const retro_pixel_format*>(data);
        if (format != RETRO_PIXEL_FORMAT_0RGB1555 && format != RETRO_PIXEL_FORMAT_XRGB8888 &&
            format != RETRO_PIXEL_FORMAT_RGB565) {
            return false;
        }
        pixelFormat_ = format;
        return true;
    }
    case RETRO_ENVIRONMENT_SET_ROTATION: {
        // A core's own image is drawn as it stands; only pixels are turned.
        const unsigned quarterTurns = *static_cast<const unsigned*>(data);
        if (quarterTurns > 3 || hardware_.requested()) {
            return refuse(command);
        }
        rotation_ = quarterTurns;
        return true;
    }
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        static_cast<retro_log_callback*>(data)->log = logLine;
        return true;
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS: {
        std::vector<InputDescriptor> named;
        bool sticks = false;
        for (const auto* descriptor = static_cast<const retro_input_descriptor*>(data);
             descriptor->description != nullptr; ++descriptor) {
            if (descriptor->port == 0 && descriptor->device == RETRO_DEVICE_JOYPAD) {
                named.push_back({descriptor->id, descriptor->description});
            }
            sticks =
                sticks || (descriptor->port == 0 && descriptor->device == RETRO_DEVICE_ANALOG &&
                           descriptor->index != RETRO_DEVICE_INDEX_ANALOG_BUTTON);
        }
        namesSticks_ = sticks;
        inputDescriptors_ = std::move(named);
        return true;
    }
    case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
        controllerPorts_ = 0;
        for (const auto* port = static_cast<const retro_controller_info*>(data);
             port->types != nullptr; ++port) {
            ++controllerPorts_;
        }
        return true;
    case RETRO_ENVIRONMENT_SET_MEMORY_MAPS: {
        const auto& map = *static_cast<const retro_memory_map*>(data);
        memory_.assign(map.descriptors, map.descriptors + map.num_descriptors);
        for (retro_memory_descriptor& part : memory_) {
            // The name is only the core's to read, and only during this call.
            part.addrspace = nullptr;
        }
        return true;
    }
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:
        *static_cast<bool*>(data) = true;
        return true;
    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
        return true;
    case RETRO_ENVIRONMENT_GET_NETPLAY_CLIENT_INDEX:
        if (!netplaySlot_) {
            return false;
        }
        *static_cast<unsigned*>(data) = *netplaySlot_;
        return true;
    case RETRO_ENVIRONMENT_GET_SAVESTATE_CONTEXT:
        // A session's states may cross to another machine and binary.
        *static_cast<int*>(data) = netplaySlot_ ? RETRO_SAVESTATE_CONTEXT_ROLLBACK_NETPLAY
                                                : RETRO_SAVESTATE_CONTEXT_NORMAL;
        return true;
    case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS:
    case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS_2: {
        auto* quirks = static_cast<std::uint64_t*>(data);
        // This frontend cannot give a state a size of its own choosing.
        *quirks &= ~static_cast<std::uint64_t>(RETRO_SERIALIZATION_QUIRK_FRONT_VARIABLE_SIZE);
        serializationQuirks_ = *quirks;
        return true;
    }
    case getNetplayClock:
        if (!netplayClock_) {
            return false;
        }
        *static_cast<NetplayClock*>(data) = *netplayClock_;
        return true;
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:
        *static_cast<unsigned*>(data) = 2;
        return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES:
        options_.defineVariables(static_cast<const retro_variable*>(data));
        return true;
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS:
        options_.defineDefinitions(static_cast<const retro_core_option_definition*>(data));
        return true;
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_INTL:
        options_.defineDefinitions(static_cast<const retro_core_options_intl*>(data)->us);
        return true;
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:
        options_.defineV2(*static_cast<const retro_core_options_v2*>(data));
        return true;
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2_INTL:
        options_.defineV2(*static_cast<const retro_core_options_v2_intl*>(data)->us);
        return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        auto* variable = static_cast<retro_variable*>(data);
        variable->value = variable->key != nullptr ? options_.value(variable->key) : nullptr;
        return variable->value != nullptr;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
        *static_cast<bool*>(data) = options_.takeUpdated();
        return true;
    case RETRO_ENVIRONMENT_SET_GEOMETRY:
        geometry_ = *static_cast<const retro_game_geometry*>(data);
        return true;
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: {
        const auto& info = *static_cast<const retro_system_av_info*>(data);
        timing_ = info.timing;
        geometry_ = info.geometry;
        return true;
    }
    case RETRO_ENVIRONMENT_SET_HW_RENDER:
        return hardware_.setRender(*static_cast<const retro_hw_render_callback*>(data));
    case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER:
        *static_cast<unsigned*>(data) = RETRO_HW_CONTEXT_VULKAN;
        return true;
    case RETRO_ENVIRONMENT_SET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE:
        return hardware_.setNegotiation(
            *static_cast<const retro_hw_render_context_negotiation_interface*>(data));
    case RETRO_ENVIRONMENT_GET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_SUPPORT:
        HardwareRender::negotiationSupport(
            *static_cast<retro_hw_render_context_negotiation_interface*>(data));
        return true;
    case RETRO_ENVIRONMENT_GET_HW_RENDER_INTERFACE:
        return hardware_.renderInterface(static_cast<const retro_hw_render_interface**>(data));
    default:
        return refuse(command);
    }
}

std::optional<retro_memory_map> CoreEnvironment::memoryMap() const noexcept {
    if (memory_.empty()) {
        return std::nullopt;
    }
    return retro_memory_map{memory_.data(), static_cast<unsigned>(memory_.size())};
}

bool CoreEnvironment::canRollBack() const noexcept {
    constexpr std::uint64_t ruledOut =
        RETRO_SERIALIZATION_QUIRK_INCOMPLETE | RETRO_SERIALIZATION_QUIRK_MUST_INITIALIZE |
        RETRO_SERIALIZATION_QUIRK_CORE_VARIABLE_SIZE | RETRO_SERIALIZATION_QUIRK_SINGLE_SESSION |
        RETRO_SERIALIZATION_QUIRK_ENDIAN_DEPENDENT | RETRO_SERIALIZATION_QUIRK_PLATFORM_DEPENDENT;
    return (serializationQuirks_ & ruledOut) == 0 && !hardware_.requested();
}

std::optional<retro_system_timing> CoreEnvironment::takeTiming() {
    return std::exchange(timing_, std::nullopt);
}

std::optional<std::vector<InputDescriptor>> CoreEnvironment::takeInputDescriptors() {
    return std::exchange(inputDescriptors_, std::nullopt);
}

std::optional<retro_game_geometry> CoreEnvironment::takeGeometry() {
    return std::exchange(geometry_, std::nullopt);
}

} // namespace opensu::retro
