// exported_image — a generated frame's RGBA image in memory exported as a DMA-BUF, so another
// device (the shell's) samples it where it lies instead of reading it back. Between generations it
// belongs to the foreign queue family in GENERAL layout, as `gpu2d::DmabufRgba` expects; a lease
// handed out with each picture keeps it from being written again until every holder lets go.
#pragma once

#include <vulkan/vulkan.h>

#include <cstdint>
#include <memory>
#include <span>

#include "frame_gen/dmabuf_plane.hpp"
#include "frame_gen/generator_gpu.hpp"
#include "framegen/Device.h"

namespace paintedwall::frame_gen {

/// What an exported image is used for: the generator writes it, the shell samples and copies it.
inline constexpr VkImageUsageFlags exportUsage = VkImageUsageFlags{VK_IMAGE_USAGE_STORAGE_BIT} |
                                                 VkImageUsageFlags{VK_IMAGE_USAGE_SAMPLED_BIT} |
                                                 VkImageUsageFlags{VK_IMAGE_USAGE_TRANSFER_SRC_BIT};

class ExportedImage {
  public:
    /// A `width` x `height` RGBA8 storage image in one of `modifiers` (`exportModifiers`). Throws
    /// `std::runtime_error` when the device cannot make or export it.
    ExportedImage(const GeneratorDevice& gpu, std::uint32_t width, std::uint32_t height,
                  std::span<const std::uint64_t> modifiers);
    ~ExportedImage();
    ExportedImage(const ExportedImage&) = delete;
    ExportedImage& operator=(const ExportedImage&) = delete;
    ExportedImage(ExportedImage&&) = delete;
    ExportedImage& operator=(ExportedImage&&) = delete;

    [[nodiscard]] framegen::GeneratorImage_t view() const noexcept {
        return framegen::GeneratorImage_t{.view = view_, .uWidth = width_, .uHeight = height_};
    }
    [[nodiscard]] DmabufPlane plane() const noexcept {
        return plane_;
    }
    /// Whether no picture handed out still holds it.
    [[nodiscard]] bool free() const noexcept {
        return lease_.use_count() == 1;
    }
    /// What a picture of it holds until its reader is done.
    [[nodiscard]] std::shared_ptr<const void> lease() const noexcept {
        return lease_;
    }

    /// Records taking it for the generator to write: from the foreign family, or, the first time,
    /// from nothing into GENERAL.
    void take(VkCommandBuffer cmd, std::uint32_t family);
    /// Records giving it back to the foreign family once written.
    void giveBack(VkCommandBuffer cmd, std::uint32_t family) const;

  private:
    VkDevice device_;
    std::uint32_t width_;
    std::uint32_t height_;
    VkImage image_{VK_NULL_HANDLE};
    VkDeviceMemory memory_{VK_NULL_HANDLE};
    VkImageView view_{VK_NULL_HANDLE};
    /// Owns the descriptor.
    DmabufPlane plane_;
    bool taken_{false};
    std::shared_ptr<const int> lease_{std::make_shared<const int>(0)};
};

} // namespace paintedwall::frame_gen
