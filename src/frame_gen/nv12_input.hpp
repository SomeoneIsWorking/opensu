// nv12_input — a hardware decoder's picture, NV12 in DMA-BUFs, into a generator's RGBA image on the
// GPU (`shaders/nv12_rgba.comp`): each plane imported for the one pass that reads it, with no copy
// through the CPU. Needs `GeneratorDevice::importsDmabuf`.
#pragma once

#include <vulkan/vulkan.h>

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "frame_gen/compute_pass.hpp"
#include "frame_gen/generator_gpu.hpp"

namespace paintedwall::frame_gen {

/// One plane of a picture in a DMA-BUF; the fd is borrowed.
struct DmabufPlane {
    int fd{-1};
    std::uint64_t offset{0};
    std::uint64_t pitch{0};
    std::uint64_t modifier{0};
};

/// A `width` x `height` picture: luma one byte a sample, then chroma at half the size each way, Cb
/// then Cr; RGB is each of `red`, `green` and `blue` dotted with (Y, Cb, Cr, 1). `owner` keeps the
/// buffers open and unchanged until the pass that reads them has finished.
struct Nv12Picture {
    DmabufPlane luma;
    DmabufPlane chroma;
    std::uint32_t width{0};
    std::uint32_t height{0};
    std::array<float, 4> red{};
    std::array<float, 4> green{};
    std::array<float, 4> blue{};
    std::shared_ptr<const void> owner;
};

/// One plane of a picture imported as a sampled image; lives until the pass reading it finishes.
class ImportedPlane {
  public:
    /// Throws `std::runtime_error` when the device does not take the plane.
    ImportedPlane(const GeneratorDevice& gpu, const DmabufPlane& plane, VkFormat format,
                  std::uint32_t width, std::uint32_t height);
    ~ImportedPlane();
    ImportedPlane(const ImportedPlane&) = delete;
    ImportedPlane& operator=(const ImportedPlane&) = delete;
    ImportedPlane(ImportedPlane&&) = delete;
    ImportedPlane& operator=(ImportedPlane&&) = delete;

    [[nodiscard]] VkImage image() const noexcept {
        return image_;
    }
    [[nodiscard]] VkImageView view() const noexcept {
        return view_;
    }

  private:
    VkDevice device_;
    VkImage image_{VK_NULL_HANDLE};
    VkDeviceMemory memory_{VK_NULL_HANDLE};
    VkImageView view_{VK_NULL_HANDLE};
};

class Nv12Input {
  public:
    /// `slots` pictures in flight at most, each by its slot; throws when the pass cannot be made.
    Nv12Input(GeneratorDevice& gpu, std::size_t slots);
    ~Nv12Input();
    Nv12Input(const Nv12Input&) = delete;
    Nv12Input& operator=(const Nv12Input&) = delete;
    Nv12Input(Nv12Input&&) = delete;
    Nv12Input& operator=(Nv12Input&&) = delete;

    /// Records `picture` into `target`, of its size, in slot `slot`, whose previous picture's pass
    /// must have finished; the slot keeps the picture until it is used again. Throws
    /// `std::runtime_error` when a plane cannot be imported.
    void record(VkCommandBuffer cmd, std::size_t slot, const Nv12Picture& picture,
                const GeneratorImage& target);
    /// Lets every slot's picture go; nothing may still read them.
    void clear();

  private:
    struct Held {
        std::unique_ptr<ImportedPlane> luma;
        std::unique_ptr<ImportedPlane> chroma;
        std::shared_ptr<const void> owner;
        VkDescriptorSet set{VK_NULL_HANDLE};
    };

    GeneratorDevice& gpu_;
    SetLayout planes_;
    SetLayout image_;
    Pass pass_;
    Owned<VkSampler, vkDestroySampler> nearest_;
    Owned<VkSampler, vkDestroySampler> linear_;
    Pool pool_;
    ViewSets targets_;
    std::vector<Held> held_;
};

} // namespace paintedwall::frame_gen
