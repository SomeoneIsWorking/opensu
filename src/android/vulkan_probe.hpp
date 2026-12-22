// vulkan_probe — whether this device can draw openSU, asked before SDL starts.
#pragma once

namespace opensu::android {

/// Whether the Vulkan loader lists a device; one without any still makes an instance.
[[nodiscard]] bool findsVulkanDevice();

} // namespace opensu::android
