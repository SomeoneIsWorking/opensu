#include "vulkan_probe.hpp"

#include <cstdint>

#include <vulkan/vulkan.h>

#include "lucent/log.h"

namespace opensu::android {

bool findsVulkanDevice() {
    VkApplicationInfo application{};
    application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    application.apiVersion = VK_API_VERSION_1_0;
    VkInstanceCreateInfo create{};
    create.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    create.pApplicationInfo = &application;
    VkInstance instance = VK_NULL_HANDLE;
    if (const VkResult made = vkCreateInstance(&create, nullptr, &instance); made != VK_SUCCESS) {
        lucent::warn("shell", "no Vulkan instance: {}", static_cast<int>(made));
        return false;
    }
    std::uint32_t count = 0;
    const VkResult listed = vkEnumeratePhysicalDevices(instance, &count, nullptr);
    vkDestroyInstance(instance, nullptr);
    lucent::info("shell", "Vulkan lists {} devices, result {}", count, static_cast<int>(listed));
    return listed == VK_SUCCESS && count > 0;
}

} // namespace opensu::android
