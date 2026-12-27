// generator_gpu — the Vulkan device frame generation runs on, outside any window: an instance, the
// first GPU with what the generators need (a discrete one before others), a compute queue whose
// submissions a timeline semaphore numbers (`framegen::IQueue`), RGBA8 images in GENERAL layout,
// host-mapped buffers to upload real frames and read generated ones back, and, where the driver
// has the extensions, DMA-BUF import for a hardware decoder's pictures (`importsDmabuf`).
#pragma once

#include <vulkan/vulkan.h>

#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "frame_gen/gpu_spans.hpp"
#include "framegen/Device.h"
#include "framegen/LosslessGenerator.h"

namespace opensu::frame_gen {

/// Throws `std::runtime_error` naming `what` unless `result` is VK_SUCCESS.
void check(VkResult result, const char* what);

class GeneratorDevice final : public framegen::IQueue {
  public:
    /// Throws when no GPU has Vulkan 1.1 with timeline semaphores, storage images of any format
    /// and a compute queue.
    GeneratorDevice();
    ~GeneratorDevice() override;
    GeneratorDevice(const GeneratorDevice&) = delete;
    GeneratorDevice& operator=(const GeneratorDevice&) = delete;
    GeneratorDevice(GeneratorDevice&&) = delete;
    GeneratorDevice& operator=(GeneratorDevice&&) = delete;

    /// The device as the framegen library takes it, its lines logged through Lucent.
    [[nodiscard]] framegen::DeviceDesc_t desc();
    [[nodiscard]] VkDevice device() const noexcept {
        return device_;
    }
    [[nodiscard]] const std::string& name() const noexcept {
        return name_;
    }
    /// Whether the GPU is part of the processor, sharing its power and heat.
    [[nodiscard]] bool integrated() const noexcept {
        return integrated_;
    }
    [[nodiscard]] std::uint32_t family() const noexcept {
        return family_;
    }
    /// Whether images can be made over DMA-BUFs with DRM format modifiers.
    [[nodiscard]] bool importsDmabuf() const noexcept {
        return dmabuf_;
    }
    /// The memory types `fd`, a DMA-BUF, can be imported as; 0 when it cannot.
    [[nodiscard]] std::uint32_t dmabufMemoryTypes(int fd) const;

    /// Memory of `properties` for `requirements`, bound by the caller; `next` chains onto the
    /// allocation (an export, a dedicated image).
    [[nodiscard]] VkDeviceMemory allocate(const VkMemoryRequirements& requirements,
                                          VkMemoryPropertyFlags properties,
                                          const void* next = nullptr) const;

    /// The DRM format modifiers a single-plane image of `format` for `usage` can be exported as a
    /// DMA-BUF in; none without `importsDmabuf`.
    [[nodiscard]] std::vector<std::uint64_t> exportModifiers(VkFormat format,
                                                             VkImageUsageFlags usage) const;
    /// A new descriptor of `memory`, made exportable as a DMA-BUF; the caller closes it.
    [[nodiscard]] int exportFd(VkDeviceMemory memory) const;
    /// The DRM format modifier the driver chose for `image`.
    [[nodiscard]] std::uint64_t modifierOf(VkImage image) const;

    VkCommandBuffer Begin() override;
    std::uint64_t Submit(VkCommandBuffer cmd) override;
    std::uint64_t Completed() override;
    void Wait(std::uint64_t seqNo) override;
    /// Whether submission `seqNo` finished within `timeoutNs`; safe from any thread, as it reads
    /// no spans.
    [[nodiscard]] bool reached(std::uint64_t seqNo, std::uint64_t timeoutNs);

    /// Waits for everything submitted.
    [[nodiscard]] VkResult idle() noexcept;

    /// Measures the generators' recorded work from here on (`spans`).
    void measure(Measure what);
    /// The spans measured, or nothing when not measuring.
    [[nodiscard]] GpuSpans* spans() const noexcept {
        return spans_.get();
    }
    std::optional<std::uint32_t> BeginTiming(VkCommandBuffer cmd) override;
    void EndTiming(VkCommandBuffer cmd, std::uint32_t slot, const std::string& key) override;
    void TimingSubmitted(std::uint64_t seqNo) override;

  private:
    void choose();
    std::string lacks(VkPhysicalDevice candidate, const VkPhysicalDeviceProperties& properties);
    void makeDevice();
    void release() noexcept;

    VkInstance instance_{VK_NULL_HANDLE};
    VkPhysicalDevice physical_{VK_NULL_HANDLE};
    std::string name_;
    bool integrated_{false};
    std::uint32_t family_{0};
    bool float16_{false};
    /// Vulkan 1.2 or later; before it timeline semaphores and FP16 are extensions.
    bool core12_{false};
    bool core13_{false};
    bool dmabuf_{false};
    PFN_vkGetMemoryFdPropertiesKHR memoryFdProperties_{nullptr};
    PFN_vkGetMemoryFdKHR memoryFd_{nullptr};
    PFN_vkGetImageDrmFormatModifierPropertiesEXT imageModifier_{nullptr};
    std::vector<const char*> extensions_;
    PFN_vkWaitSemaphores waitSemaphores_{nullptr};
    PFN_vkGetSemaphoreCounterValue getSemaphoreCounterValue_{nullptr};
    VkDevice device_{VK_NULL_HANDLE};
    VkQueue queue_{VK_NULL_HANDLE};
    VkCommandPool pool_{VK_NULL_HANDLE};
    VkSemaphore timeline_{VK_NULL_HANDLE};
    std::uint64_t submittedSeq_{0};
    /// Command buffers submitted, oldest first, each with its submission's number.
    std::deque<std::pair<std::uint64_t, VkCommandBuffer>> submitted_;
    std::unique_ptr<GpuSpans> spans_;
};

/// An image a generator reads or writes, RGBA8 unless a generator's own intermediate, in GENERAL
/// layout from its first use.
class GeneratorImage {
  public:
    GeneratorImage(const GeneratorDevice& gpu, std::uint32_t width, std::uint32_t height,
                   VkFormat format = VK_FORMAT_R8G8B8A8_UNORM);
    ~GeneratorImage();
    GeneratorImage(const GeneratorImage&) = delete;
    GeneratorImage& operator=(const GeneratorImage&) = delete;
    GeneratorImage(GeneratorImage&&) = delete;
    GeneratorImage& operator=(GeneratorImage&&) = delete;

    [[nodiscard]] framegen::GeneratorImage_t view() const noexcept {
        return framegen::GeneratorImage_t{.view = view_, .uWidth = width_, .uHeight = height_};
    }
    [[nodiscard]] VkImage image() const noexcept {
        return image_;
    }
    /// The image's size in memory, its texels packed.
    [[nodiscard]] std::uint64_t bytes() const noexcept {
        return bytes_;
    }

    /// Records the move into GENERAL, the contents left undefined.
    void toGeneral(VkCommandBuffer cmd) const;

  private:
    VkDevice device_;
    std::uint32_t width_;
    std::uint32_t height_;
    std::uint64_t bytes_;
    VkImage image_{VK_NULL_HANDLE};
    VkDeviceMemory memory_{VK_NULL_HANDLE};
    VkImageView view_{VK_NULL_HANDLE};
};

/// A buffer the CPU writes a real frame into or reads a generated one from, mapped for its life.
class HostBuffer {
  public:
    HostBuffer(const GeneratorDevice& gpu, VkDeviceSize bytes, VkBufferUsageFlags usage);
    ~HostBuffer();
    HostBuffer(const HostBuffer&) = delete;
    HostBuffer& operator=(const HostBuffer&) = delete;
    HostBuffer(HostBuffer&&) = delete;
    HostBuffer& operator=(HostBuffer&&) = delete;

    [[nodiscard]] VkBuffer buffer() const noexcept {
        return buffer_;
    }
    [[nodiscard]] std::span<std::uint8_t> bytes() const noexcept {
        return {static_cast<std::uint8_t*>(mapped_), static_cast<std::size_t>(bytes_)};
    }

  private:
    VkDevice device_;
    VkDeviceSize bytes_;
    VkBuffer buffer_{VK_NULL_HANDLE};
    VkDeviceMemory memory_{VK_NULL_HANDLE};
    void* mapped_{nullptr};
};

/// A copy of a whole `width` by `height` image to or from a tightly packed buffer.
[[nodiscard]] VkBufferImageCopy wholeImage(std::uint32_t width, std::uint32_t height);

/// Makes `written` at `from` visible to `read` at `to`.
void memoryBarrier(VkCommandBuffer cmd, VkPipelineStageFlags from, VkAccessFlags written,
                   VkPipelineStageFlags to, VkAccessFlags read);

} // namespace opensu::frame_gen
