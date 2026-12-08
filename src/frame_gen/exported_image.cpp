#include "frame_gen/exported_image.hpp"

#include <unistd.h>

#include <stdexcept>

namespace paintedwall::frame_gen {
namespace {

constexpr VkFormat format = VK_FORMAT_R8G8B8A8_UNORM;

VkImageMemoryBarrier handOver(VkImage image, VkImageLayout from, std::uint32_t source,
                              std::uint32_t destination, VkAccessFlags written,
                              VkAccessFlags read) {
    return VkImageMemoryBarrier{.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
                                .pNext = nullptr,
                                .srcAccessMask = written,
                                .dstAccessMask = read,
                                .oldLayout = from,
                                .newLayout = VK_IMAGE_LAYOUT_GENERAL,
                                .srcQueueFamilyIndex = source,
                                .dstQueueFamilyIndex = destination,
                                .image = image,
                                .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                                                     .baseMipLevel = 0,
                                                     .levelCount = 1,
                                                     .baseArrayLayer = 0,
                                                     .layerCount = 1}};
}

} // namespace

ExportedImage::ExportedImage(const GeneratorDevice& gpu, std::uint32_t width, std::uint32_t height,
                             std::span<const std::uint64_t> modifiers)
    : device_{gpu.device()}, width_{width}, height_{height} {
    if (modifiers.empty()) {
        throw std::runtime_error{"the GPU exports no RGBA image as a DMA-BUF"};
    }
    const VkImageDrmFormatModifierListCreateInfoEXT listed{
        .sType = VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_LIST_CREATE_INFO_EXT,
        .pNext = nullptr,
        .drmFormatModifierCount = static_cast<std::uint32_t>(modifiers.size()),
        .pDrmFormatModifiers = modifiers.data()};
    const VkExternalMemoryImageCreateInfo external{
        .sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO,
        .pNext = &listed,
        .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT};
    const VkImageCreateInfo info{.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                                 .pNext = &external,
                                 .flags = 0,
                                 .imageType = VK_IMAGE_TYPE_2D,
                                 .format = format,
                                 .extent = {.width = width, .height = height, .depth = 1},
                                 .mipLevels = 1,
                                 .arrayLayers = 1,
                                 .samples = VK_SAMPLE_COUNT_1_BIT,
                                 .tiling = VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT,
                                 .usage = exportUsage,
                                 .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
                                 .queueFamilyIndexCount = 0,
                                 .pQueueFamilyIndices = nullptr,
                                 .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
    check(vkCreateImage(device_, &info, nullptr, &image_), "vkCreateImage to export");
    try {
        VkMemoryRequirements requirements{};
        vkGetImageMemoryRequirements(device_, image_, &requirements);
        const VkMemoryDedicatedAllocateInfo dedicated{
            .sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO,
            .pNext = nullptr,
            .image = image_,
            .buffer = VK_NULL_HANDLE};
        const VkExportMemoryAllocateInfo exported{
            .sType = VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO,
            .pNext = &dedicated,
            .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT};
        memory_ = gpu.allocate(requirements, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &exported);
        check(vkBindImageMemory(device_, image_, memory_, 0), "vkBindImageMemory to export");
        const VkImageSubresource memoryPlane{
            .aspectMask = VK_IMAGE_ASPECT_MEMORY_PLANE_0_BIT_EXT, .mipLevel = 0, .arrayLayer = 0};
        VkSubresourceLayout layout{};
        vkGetImageSubresourceLayout(device_, image_, &memoryPlane, &layout);
        plane_ = DmabufPlane{.fd = gpu.exportFd(memory_),
                             .offset = layout.offset,
                             .pitch = layout.rowPitch,
                             .modifier = gpu.modifierOf(image_)};
        const VkImageViewCreateInfo viewInfo{
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .image = image_,
            .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = format,
            .components = {},
            .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                                 .baseMipLevel = 0,
                                 .levelCount = 1,
                                 .baseArrayLayer = 0,
                                 .layerCount = 1}};
        check(vkCreateImageView(device_, &viewInfo, nullptr, &view_), "vkCreateImageView");
    } catch (...) {
        if (plane_.fd >= 0) {
            close(plane_.fd);
        }
        vkDestroyImage(device_, image_, nullptr);
        vkFreeMemory(device_, memory_, nullptr);
        throw;
    }
}

ExportedImage::~ExportedImage() {
    vkDestroyImageView(device_, view_, nullptr);
    vkDestroyImage(device_, image_, nullptr);
    vkFreeMemory(device_, memory_, nullptr);
    close(plane_.fd);
}

void ExportedImage::take(VkCommandBuffer cmd, std::uint32_t family) {
    // The first time it holds nothing yet; after that the foreign reader gave it back.
    const VkImageMemoryBarrier barrier =
        taken_ ? handOver(image_, VK_IMAGE_LAYOUT_GENERAL, VK_QUEUE_FAMILY_FOREIGN_EXT, family, 0,
                          VK_ACCESS_SHADER_WRITE_BIT)
               : handOver(image_, VK_IMAGE_LAYOUT_UNDEFINED, VK_QUEUE_FAMILY_IGNORED,
                          VK_QUEUE_FAMILY_IGNORED, 0, VK_ACCESS_SHADER_WRITE_BIT);
    taken_ = true;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                         VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1,
                         &barrier);
}

void ExportedImage::giveBack(VkCommandBuffer cmd, std::uint32_t family) const {
    const VkImageMemoryBarrier barrier =
        handOver(image_, VK_IMAGE_LAYOUT_GENERAL, family, VK_QUEUE_FAMILY_FOREIGN_EXT,
                 VK_ACCESS_SHADER_WRITE_BIT, 0);
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1,
                         &barrier);
}

} // namespace paintedwall::frame_gen
