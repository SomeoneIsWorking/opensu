#include "frame_gen/nv12_input.hpp"

#include <unistd.h>

#include <bit>
#include <stdexcept>

namespace paintedwall::frame_gen {
namespace {

constexpr std::uint32_t code[] = {
#include "nv12_rgba.comp.inc"
};
constexpr std::uint32_t groupSide = 8;

Owned<VkSampler, vkDestroySampler> sampler(VkDevice device, VkFilter filter) {
    const VkSamplerCreateInfo info{.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
                                   .pNext = nullptr,
                                   .flags = 0,
                                   .magFilter = filter,
                                   .minFilter = filter,
                                   .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
                                   .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                                   .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                                   .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                                   .mipLodBias = 0.0F,
                                   .anisotropyEnable = VK_FALSE,
                                   .maxAnisotropy = 1.0F,
                                   .compareEnable = VK_FALSE,
                                   .compareOp = VK_COMPARE_OP_ALWAYS,
                                   .minLod = 0.0F,
                                   .maxLod = 0.0F,
                                   .borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK,
                                   .unnormalizedCoordinates = VK_FALSE};
    VkSampler made = VK_NULL_HANDLE;
    check(vkCreateSampler(device, &info, nullptr, &made), "vkCreateSampler");
    return {device, made};
}

/// The planes taken from the decoder's queue family before the pass, or given back after it.
void handOver(VkCommandBuffer cmd, std::uint32_t family, bool in,
              std::initializer_list<VkImage> images) {
    std::vector<VkImageMemoryBarrier> barriers;
    for (const VkImage image : images) {
        barriers.push_back(VkImageMemoryBarrier{
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            .pNext = nullptr,
            .srcAccessMask = in ? VkAccessFlags{0} : VkAccessFlags{VK_ACCESS_SHADER_READ_BIT},
            .dstAccessMask = in ? VkAccessFlags{VK_ACCESS_SHADER_READ_BIT} : VkAccessFlags{0},
            .oldLayout =
                in ? VK_IMAGE_LAYOUT_PREINITIALIZED : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            .newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            .srcQueueFamilyIndex = in ? VK_QUEUE_FAMILY_FOREIGN_EXT : family,
            .dstQueueFamilyIndex = in ? family : VK_QUEUE_FAMILY_FOREIGN_EXT,
            .image = image,
            .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                                 .baseMipLevel = 0,
                                 .levelCount = 1,
                                 .baseArrayLayer = 0,
                                 .layerCount = 1}});
    }
    vkCmdPipelineBarrier(
        cmd, in ? VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT : VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
        in ? VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT : VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0,
        nullptr, 0, nullptr, static_cast<std::uint32_t>(barriers.size()), barriers.data());
}

} // namespace

ImportedPlane::ImportedPlane(const GeneratorDevice& gpu, const DmabufPlane& plane, VkFormat format,
                             std::uint32_t width, std::uint32_t height)
    : device_{gpu.device()} {
    const VkSubresourceLayout layout{.offset = plane.offset,
                                     .size = 0,
                                     .rowPitch = plane.pitch,
                                     .arrayPitch = 0,
                                     .depthPitch = 0};
    const VkImageDrmFormatModifierExplicitCreateInfoEXT modifier{
        .sType = VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_EXPLICIT_CREATE_INFO_EXT,
        .pNext = nullptr,
        .drmFormatModifier = plane.modifier,
        .drmFormatModifierPlaneCount = 1,
        .pPlaneLayouts = &layout};
    const VkExternalMemoryImageCreateInfo external{
        .sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO,
        .pNext = &modifier,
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
                                 .usage = VK_IMAGE_USAGE_SAMPLED_BIT,
                                 .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
                                 .queueFamilyIndexCount = 0,
                                 .pQueueFamilyIndices = nullptr,
                                 .initialLayout = VK_IMAGE_LAYOUT_PREINITIALIZED};
    check(vkCreateImage(device_, &info, nullptr, &image_), "vkCreateImage of a DMA-BUF");
    try {
        VkMemoryRequirements requirements{};
        vkGetImageMemoryRequirements(device_, image_, &requirements);
        const std::uint32_t types = gpu.dmabufMemoryTypes(plane.fd) & requirements.memoryTypeBits;
        if (types == 0) {
            throw std::runtime_error{"the GPU takes no memory of this DMA-BUF"};
        }
        // Vulkan owns the copy once the import succeeds.
        const int fd = dup(plane.fd);
        if (fd < 0) {
            throw std::runtime_error{"a DMA-BUF's descriptor cannot be copied"};
        }
        const VkImportMemoryFdInfoKHR imported{.sType = VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR,
                                               .pNext = nullptr,
                                               .handleType =
                                                   VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT,
                                               .fd = fd};
        const VkMemoryDedicatedAllocateInfo dedicated{
            .sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO,
            .pNext = &imported,
            .image = image_,
            .buffer = VK_NULL_HANDLE};
        const VkMemoryAllocateInfo allocation{
            .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
            .pNext = &dedicated,
            .allocationSize = requirements.size,
            .memoryTypeIndex = static_cast<std::uint32_t>(std::countr_zero(types))};
        if (const VkResult made = vkAllocateMemory(device_, &allocation, nullptr, &memory_);
            made != VK_SUCCESS) {
            close(fd);
            check(made, "vkAllocateMemory of a DMA-BUF");
        }
        check(vkBindImageMemory(device_, image_, memory_, 0), "vkBindImageMemory of a DMA-BUF");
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
        vkFreeMemory(device_, memory_, nullptr);
        vkDestroyImage(device_, image_, nullptr);
        throw;
    }
}

ImportedPlane::~ImportedPlane() {
    vkDestroyImageView(device_, view_, nullptr);
    vkDestroyImage(device_, image_, nullptr);
    vkFreeMemory(device_, memory_, nullptr);
}

Nv12Input::Nv12Input(GeneratorDevice& gpu, std::size_t slots)
    : gpu_{gpu}, planes_{setLayout(gpu.device(), VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2)},
      image_{setLayout(gpu.device(), VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1)},
      nearest_{sampler(gpu.device(), VK_FILTER_NEAREST)},
      linear_{sampler(gpu.device(), VK_FILTER_LINEAR)}, targets_{gpu.device(), image_.get()},
      held_(slots) {
    if (!gpu.importsDmabuf()) {
        throw std::runtime_error{"the GPU does not import DMA-BUFs"};
    }
    const std::array<VkDescriptorSetLayout, 2> sets{planes_.get(), image_.get()};
    pass_ =
        computePass(gpu.device(), code, sets, sizeof(float) * 12, nullptr, groupSide * groupSide);
    const VkDescriptorPoolSize size{.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                    .descriptorCount = static_cast<std::uint32_t>(slots * 2)};
    const VkDescriptorPoolCreateInfo poolInfo{.sType =
                                                  VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
                                              .pNext = nullptr,
                                              .flags = 0,
                                              .maxSets = static_cast<std::uint32_t>(slots),
                                              .poolSizeCount = 1,
                                              .pPoolSizes = &size};
    VkDescriptorPool pool = VK_NULL_HANDLE;
    check(vkCreateDescriptorPool(gpu.device(), &poolInfo, nullptr, &pool),
          "vkCreateDescriptorPool");
    pool_ = Pool{gpu.device(), pool};
    for (Held& held : held_) {
        const VkDescriptorSetLayout layout = planes_.get();
        const VkDescriptorSetAllocateInfo allocation{
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
            .pNext = nullptr,
            .descriptorPool = pool_.get(),
            .descriptorSetCount = 1,
            .pSetLayouts = &layout};
        check(vkAllocateDescriptorSets(gpu.device(), &allocation, &held.set),
              "vkAllocateDescriptorSets");
    }
}

Nv12Input::~Nv12Input() {
    static_cast<void>(gpu_.idle());
}

void Nv12Input::record(VkCommandBuffer cmd, std::size_t slot, const Nv12Picture& picture,
                       const GeneratorImage& target) {
    Held& held = held_.at(slot);
    held.luma = std::make_unique<ImportedPlane>(gpu_, picture.luma, VK_FORMAT_R8_UNORM,
                                                picture.width, picture.height);
    held.chroma = std::make_unique<ImportedPlane>(gpu_, picture.chroma, VK_FORMAT_R8G8_UNORM,
                                                  picture.width / 2, picture.height / 2);
    held.owner = picture.owner;
    const VkDescriptorSet output = targets_.set(target.view().view);
    if (output == VK_NULL_HANDLE) {
        throw std::runtime_error{"no descriptor set for a real frame's image"};
    }
    const std::array<VkDescriptorImageInfo, 2> images{
        VkDescriptorImageInfo{.sampler = nearest_.get(),
                              .imageView = held.luma->view(),
                              .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
        VkDescriptorImageInfo{.sampler = linear_.get(),
                              .imageView = held.chroma->view(),
                              .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
    std::array<VkWriteDescriptorSet, 2> writes{};
    for (std::uint32_t i = 0; i < 2; ++i) {
        writes.at(i) =
            VkWriteDescriptorSet{.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                                 .pNext = nullptr,
                                 .dstSet = held.set,
                                 .dstBinding = i,
                                 .dstArrayElement = 0,
                                 .descriptorCount = 1,
                                 .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                 .pImageInfo = &images.at(i),
                                 .pBufferInfo = nullptr,
                                 .pTexelBufferView = nullptr};
    }
    vkUpdateDescriptorSets(gpu_.device(), 2, writes.data(), 0, nullptr);
    handOver(cmd, gpu_.family(), true, {held.luma->image(), held.chroma->image()});
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pass_.pipeline.get());
    const std::array<VkDescriptorSet, 2> sets{held.set, output};
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pass_.layout.get(), 0, 2,
                            sets.data(), 0, nullptr);
    std::array<float, 12> push{};
    for (std::size_t i = 0; i < 4; ++i) {
        push.at(i) = picture.red.at(i);
        push.at(4 + i) = picture.green.at(i);
        push.at(8 + i) = picture.blue.at(i);
    }
    vkCmdPushConstants(cmd, pass_.layout.get(), VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push),
                       push.data());
    vkCmdDispatch(cmd, (picture.width + groupSide - 1) / groupSide,
                  (picture.height + groupSide - 1) / groupSide, 1);
    handOver(cmd, gpu_.family(), false, {held.luma->image(), held.chroma->image()});
    computeBarrier(cmd);
}

void Nv12Input::clear() {
    for (Held& held : held_) {
        held.luma.reset();
        held.chroma.reset();
        held.owner.reset();
    }
    targets_.clear();
}

} // namespace paintedwall::frame_gen
