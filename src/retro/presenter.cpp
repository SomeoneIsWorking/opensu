#include "presenter.hpp"

#include <algorithm>
#include <span>
#include <stdexcept>
#include <string>

#include "hosted_runner_window.hpp"
#include "lucent/log.h"
#include "sdl_runner_window.hpp"

namespace paintedwall::retro {
namespace {

/// The swapchain format with the frame's bytes passed through unconverted, else the first offered.
VkSurfaceFormatKHR chooseFormat(VkPhysicalDevice device, VkSurfaceKHR surface) {
    std::uint32_t count = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &count, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(count);
    vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &count, formats.data());
    if (formats.empty()) {
        throw VulkanError{"the window offers no surface formats"};
    }
    for (const VkSurfaceFormatKHR& format : formats) {
        if ((format.format == VK_FORMAT_B8G8R8A8_UNORM ||
             format.format == VK_FORMAT_R8G8B8A8_UNORM) &&
            format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            return format;
        }
    }
    return formats.front();
}

/// Frames are paced by the runner's clock, so presenting should not wait for vblank.
VkPresentModeKHR choosePresentMode(VkPhysicalDevice device, VkSurfaceKHR surface) {
    std::uint32_t count = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &count, nullptr);
    std::vector<VkPresentModeKHR> modes(count);
    vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &count, modes.data());
    for (const VkPresentModeKHR wanted :
         {VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR}) {
        if (std::ranges::find(modes, wanted) != modes.end()) {
            return wanted;
        }
    }
    return VK_PRESENT_MODE_FIFO_KHR;
}

} // namespace

Presenter::Presenter(const PresenterOptions& options) : options_{options} {
    try {
        open();
    } catch (...) {
        release();
        throw;
    }
}

Presenter::~Presenter() {
    release();
}

void Presenter::open() {
    if (options_.hosted) {
        window_ = openHostedWindow();
    } else {
        window_ = std::make_unique<SdlRunnerWindow>(SdlRunnerWindow::Options{
            .hidden = options_.hidden,
            .fullscreen = options_.fullscreen,
            .width = options_.width,
            .height = options_.height,
            .scale = options_.scale,
        });
    }
    instance_ = std::make_unique<VulkanInstance>(window_->surfaceExtensions(), options_.validation,
                                                 options_.negotiation);
    // A hidden run draws offscreen, but the core's device is made for the window's surface too.
    surface_ = window_->paintedWallrface(instance_->handle());
    device_ = std::make_unique<VulkanDevice>(*instance_, surface_, options_.negotiation);
    vk_ = device_->handle();
    if (!options_.hidden) {
        format_ = chooseFormat(device_->physical(), surface_).format;
    }
    compositor_ = std::make_unique<FrameCompositor>(
        instance_->handle(), *device_, format_,
        options_.hidden ? VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL : VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
        options_.video, options_.librashader);

    VkCommandPoolCreateInfo pool{};
    pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool.queueFamilyIndex = device_->queueFamily();
    check(vkCreateCommandPool(vk_, &pool, nullptr, &commandPool_), "vkCreateCommandPool");
    slots_.resize(std::clamp<std::size_t>(options_.inFlight, 1, framesInFlight));
    for (Slot& slot : slots_) {
        VkCommandBufferAllocateInfo allocate{};
        allocate.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocate.commandPool = commandPool_;
        allocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocate.commandBufferCount = 1;
        check(vkAllocateCommandBuffers(vk_, &allocate, &slot.commands), "vkAllocateCommandBuffers");
        VkFenceCreateInfo fence{};
        fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        check(vkCreateFence(vk_, &fence, nullptr, &slot.done), "vkCreateFence");
        VkSemaphoreCreateInfo semaphore{};
        semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        check(vkCreateSemaphore(vk_, &semaphore, nullptr, &slot.acquired), "vkCreateSemaphore");
    }
    lucent::info("retro", "frame slots on the GPU: {}", slots_.size());

    if (options_.hidden) {
        createOffscreen();
    } else {
        createSwapchain();
    }
}

void Presenter::release() {
    if (vk_ != VK_NULL_HANDLE) {
        device_->waitIdle();
        destroyTargets();
        // Without the swapchain extension (hidden) the loader has no entry point to call.
        if (swapchain_ != VK_NULL_HANDLE) {
            vkDestroySwapchainKHR(vk_, swapchain_, nullptr);
        }
        for (const Slot& slot : slots_) {
            vkDestroySemaphore(vk_, slot.acquired, nullptr);
            vkDestroyFence(vk_, slot.done, nullptr);
        }
        slots_.clear();
        vkDestroyCommandPool(vk_, commandPool_, nullptr);
        overlay_.reset();
        compositor_.reset();
        vk_ = VK_NULL_HANDLE;
    }
    device_.reset();
    if (surface_ != VK_NULL_HANDLE) {
        window_->destroySurface(instance_->handle(), surface_);
        surface_ = VK_NULL_HANDLE;
    }
    instance_.reset();
    window_.reset();
}

WindowInput Presenter::poll() {
    WindowInput input = window_->poll();
    stale_ = stale_ || input.resized;
    if (input.surfaceLost) {
        dropSurface();
    }
    return input;
}

void Presenter::createOffscreen() {
    extent_ = {static_cast<std::uint32_t>(options_.width),
               static_cast<std::uint32_t>(options_.height)};
    const VkImageCreateInfo create = imageInfo(
        format_, extent_, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    // One per slot, as a swapchain has an image for each frame in flight.
    for (std::size_t made = 0; made < slots_.size(); ++made) {
        Target& target = targets_.emplace_back();
        check(vkCreateImage(vk_, &create, nullptr, &target.image), "vkCreateImage");
        VkMemoryRequirements needs{};
        vkGetImageMemoryRequirements(vk_, target.image, &needs);
        target.memory = device_->allocate(needs, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        check(vkBindImageMemory(vk_, target.image, target.memory, 0), "vkBindImageMemory");
        target.view = device_->makeView(target.image, format_);
        target.framebuffer = makeFramebuffer(target.view);
    }
}

VkFramebuffer Presenter::makeFramebuffer(VkImageView view) const {
    VkFramebufferCreateInfo create{};
    create.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    create.renderPass = compositor_->renderPass();
    create.attachmentCount = 1;
    create.pAttachments = &view;
    create.width = extent_.width;
    create.height = extent_.height;
    create.layers = 1;
    VkFramebuffer framebuffer = VK_NULL_HANDLE;
    check(vkCreateFramebuffer(vk_, &create, nullptr, &framebuffer), "vkCreateFramebuffer");
    return framebuffer;
}

void Presenter::createSwapchain() {
    stale_ = false;
    VkSurfaceCapabilitiesKHR capabilities;
    const VkResult read =
        vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device_->physical(), surface_, &capabilities);
    if (read == VK_ERROR_SURFACE_LOST_KHR) {
        dropSurface();
        return;
    }
    check(read, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
    // A display turned from its natural orientation (Android landscape) asks for frames drawn
    // turned; they are drawn upright and the system turns them, which it reports as suboptimal.
    VkSurfaceTransformFlagBitsKHR transform = capabilities.currentTransform;
    turnedBySystem_ =
        transform != VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR &&
        (capabilities.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR) != 0;
    if (turnedBySystem_) {
        transform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    }
    // Android's currentExtent can still be the size before a turn, and it would scale that up.
    const VkExtent2D pixels = window_->pixels();
    const VkExtent2D extent{.width = std::clamp(pixels.width, capabilities.minImageExtent.width,
                                                capabilities.maxImageExtent.width),
                            .height = std::clamp(pixels.height, capabilities.minImageExtent.height,
                                                 capabilities.maxImageExtent.height)};
    destroyTargets();
    if (extent.width == 0 || extent.height == 0) {
        // Minimised: nothing to draw into until the window comes back.
        stale_ = true;
        return;
    }
    extent_ = extent;
    lucent::info("retro", "swapchain {}x{}, surface {}x{} turned {}", extent.width, extent.height,
                 capabilities.currentExtent.width, capabilities.currentExtent.height,
                 static_cast<unsigned>(capabilities.currentTransform));
    readable_ = (capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0;
    std::uint32_t images = capabilities.minImageCount + 1;
    if (capabilities.maxImageCount > 0) {
        images = std::min(images, capabilities.maxImageCount);
    }
    VkCompositeAlphaFlagBitsKHR alpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if ((capabilities.supportedCompositeAlpha & alpha) == 0) {
        alpha = static_cast<VkCompositeAlphaFlagBitsKHR>(
            capabilities.supportedCompositeAlpha & (~capabilities.supportedCompositeAlpha + 1));
    }
    const VkSurfaceFormatKHR format = chooseFormat(device_->physical(), surface_);
    const VkSwapchainCreateInfoKHR create{
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .pNext = nullptr,
        .flags = 0,
        .surface = surface_,
        .minImageCount = images,
        .imageFormat = format_,
        .imageColorSpace = format.colorSpace,
        .imageExtent = extent_,
        .imageArrayLayers = 1,
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                      (capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT),
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .queueFamilyIndexCount = 0,
        .pQueueFamilyIndices = nullptr,
        .preTransform = transform,
        .compositeAlpha = alpha,
        .presentMode = choosePresentMode(device_->physical(), surface_),
        .clipped = VK_TRUE,
        .oldSwapchain = swapchain_,
    };
    VkSwapchainKHR replaced = VK_NULL_HANDLE;
    const VkResult made = vkCreateSwapchainKHR(vk_, &create, nullptr, &replaced);
    vkDestroySwapchainKHR(vk_, swapchain_, nullptr);
    swapchain_ = VK_NULL_HANDLE;
    // The shell can take a surface away at any moment; its next one is on the way.
    if (made == VK_ERROR_SURFACE_LOST_KHR || made == VK_ERROR_NATIVE_WINDOW_IN_USE_KHR) {
        dropSurface();
        return;
    }
    check(made, "vkCreateSwapchainKHR");
    swapchain_ = replaced;

    std::uint32_t count = 0;
    vkGetSwapchainImagesKHR(vk_, swapchain_, &count, nullptr);
    std::vector<VkImage> swapchainImages(count);
    vkGetSwapchainImagesKHR(vk_, swapchain_, &count, swapchainImages.data());
    for (VkImage image : swapchainImages) {
        targets_.push_back(Target{image, VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE});
        Target& target = targets_.back();
        target.view = device_->makeView(image, format_);
        target.framebuffer = makeFramebuffer(target.view);
        VkSemaphoreCreateInfo semaphore{};
        semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        check(vkCreateSemaphore(vk_, &semaphore, nullptr, &target.drawn), "vkCreateSemaphore");
    }
}

void Presenter::destroyTargets() {
    for (const Target& target : targets_) {
        vkDestroyFramebuffer(vk_, target.framebuffer, nullptr);
        vkDestroyImageView(vk_, target.view, nullptr);
        vkDestroySemaphore(vk_, target.drawn, nullptr);
        if (options_.hidden) {
            vkDestroyImage(vk_, target.image, nullptr);
        }
        vkFreeMemory(vk_, target.memory, nullptr);
    }
    targets_.clear();
}

void Presenter::dropSurface() {
    if (vk_ == VK_NULL_HANDLE || surface_ == VK_NULL_HANDLE) {
        return;
    }
    device_->waitIdle();
    destroyTargets();
    vkDestroySwapchainKHR(vk_, swapchain_, nullptr);
    swapchain_ = VK_NULL_HANDLE;
    window_->destroySurface(instance_->handle(), surface_);
    surface_ = VK_NULL_HANDLE;
    stale_ = true;
    lucent::info("retro", "the window's surface let go");
}

bool Presenter::onScreen() const {
    return window_->hasSurface();
}

std::chrono::nanoseconds Presenter::refresh() const {
    return window_->refresh();
}

touch::WindowSurface Presenter::surface() const {
    if (placed_) {
        touch::WindowSurface surface = *placed_;
        surface.width = extent_.width;
        surface.height = extent_.height;
        return surface;
    }
    return window_->surface(extent_.width, extent_.height);
}

touch::Box Presenter::picture(const FrameImage& frame) const {
    const VkRect2D placed = compositor_->placed(extent_, frame);
    return touch::Box{static_cast<float>(placed.offset.x), static_cast<float>(placed.offset.y),
                      static_cast<float>(placed.extent.width),
                      static_cast<float>(placed.extent.height)};
}

void Presenter::inject(const touch::Finger& finger) {
    window_->inject(finger);
}

void Presenter::change(const settings::VideoSettings& video) {
    compositor_->change(video, instance_->handle(), options_.librashader);
}

const settings::VideoSettings& Presenter::video() const {
    return compositor_->video();
}

void Presenter::turnPicture(bool turned) {
    compositor_->turn(turned);
}

void Presenter::fitWindow(unsigned width, unsigned height) {
    window_->resize(width, height);
}

void Presenter::reserve(std::uint32_t top, std::uint32_t bottom) noexcept {
    compositor_->reserve(top, bottom);
}

VkResult Presenter::waitForFrame() {
    std::vector<VkFence> fences;
    fences.reserve(slots_.size());
    for (const Slot& slot : slots_) {
        fences.push_back(slot.done);
    }
    return vkWaitForFences(vk_, static_cast<std::uint32_t>(fences.size()), fences.data(), VK_TRUE,
                           UINT64_MAX);
}

void Presenter::waitAll() {
    check(waitForFrame(), "vkWaitForFences");
}

void Presenter::present(const FrameImage& frame, bool fresh, CoreSync sync,
                        const touch::OverlayImage* overlay, FrameStages& stages) {
    using Stage = FrameStages::Stage;
    uploadPending_ = uploadPending_ || fresh;
    lastFrame_ = frame;
    syncPending_.waits.insert(syncPending_.waits.end(), sync.waits.begin(), sync.waits.end());
    syncPending_.commands.insert(syncPending_.commands.end(), sync.commands.begin(),
                                 sync.commands.end());
    if (sync.signal != VK_NULL_HANDLE) {
        syncPending_.signal = sync.signal;
    }
    if (!options_.hidden && surface_ == VK_NULL_HANDLE) {
        // The surface was lost (Android in the background); the window may not have one yet.
        surface_ = window_->makeSurface(instance_->handle());
        if (surface_ == VK_NULL_HANDLE) {
            return;
        }
        lucent::info("retro", "the window's surface made again");
    }
    if (!options_.hidden && stale_) {
        check(device_->waitIdle(), "vkDeviceWaitIdle");
        createSwapchain();
    }
    if (targets_.empty()) {
        return;
    }
    FrameStages::Clock::time_point mark = FrameStages::Clock::now();
    const auto step = [&stages, &mark](Stage stage) {
        const FrameStages::Clock::time_point now = FrameStages::Clock::now();
        stages.add(stage, now - mark);
        mark = now;
    };
    // The frame this slot held last, `slots_.size()` frames ago; the ones after it go on drawing.
    const Slot& slot = slots_[slot_];
    check(vkWaitForFences(vk_, 1, &slot.done, VK_TRUE, UINT64_MAX), "vkWaitForFences");
    step(Stage::Fence);
    auto index = static_cast<std::uint32_t>(slot_);
    if (!options_.hidden) {
        const VkResult acquired = vkAcquireNextImageKHR(vk_, swapchain_, UINT64_MAX, slot.acquired,
                                                        VK_NULL_HANDLE, &index);
        step(Stage::Acquire);
        if (acquired == VK_ERROR_OUT_OF_DATE_KHR) {
            stale_ = true;
            return;
        }
        if (acquired == VK_ERROR_SURFACE_LOST_KHR) {
            dropSurface();
            return;
        }
        if (acquired == VK_SUBOPTIMAL_KHR) {
            stale_ = !turnedBySystem_;
        } else {
            check(acquired, "vkAcquireNextImageKHR");
        }
    }
    check(vkResetFences(vk_, 1, &slot.done), "vkResetFences");
    const VkCommandBuffer commands = slot.commands;
    check(vkResetCommandBuffer(commands, 0), "vkResetCommandBuffer");
    VkCommandBufferBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    check(vkBeginCommandBuffer(commands, &begin), "vkBeginCommandBuffer");
    if (compositor_->record(commands, frame, uploadPending_,
                            DrawTarget{targets_[index].image, targets_[index].framebuffer}, extent_,
                            slot_, stages)) {
        uploadPending_ = false;
    }
    if (overlay != nullptr && overlay->width == extent_.width &&
        overlay->height == extent_.height) {
        if (!overlay_) {
            overlay_ =
                std::make_unique<OverlayPass>(*device_, format_,
                                              options_.hidden ? VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
                                                              : VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                                              VK_FILTER_NEAREST);
        }
        overlay_->recordUpload(commands, *overlay, slot_);
        overlay_->recordDraw(commands, targets_[index].framebuffer, extent_, {{0, 0}, extent_});
    }
    if (capture_ != VK_NULL_HANDLE) {
        recordCapture(commands, targets_[index].image);
    }
    check(vkEndCommandBuffer(commands), "vkEndCommandBuffer");

    std::vector<VkSemaphore> waits;
    std::vector<VkPipelineStageFlags> waitStages;
    std::vector<VkSemaphore> signals;
    if (!options_.hidden) {
        waits.push_back(slot.acquired);
        waitStages.push_back(VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
        signals.push_back(targets_[index].drawn);
    }
    for (VkSemaphore wait : syncPending_.waits) {
        waits.push_back(wait);
        waitStages.push_back(VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    }
    if (syncPending_.signal != VK_NULL_HANDLE) {
        signals.push_back(syncPending_.signal);
    }
    std::vector<VkCommandBuffer> buffers = std::move(syncPending_.commands);
    buffers.push_back(commands);
    syncPending_ = {};
    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount = static_cast<std::uint32_t>(buffers.size());
    submit.pCommandBuffers = buffers.data();
    submit.waitSemaphoreCount = static_cast<std::uint32_t>(waits.size());
    submit.pWaitSemaphores = waits.data();
    submit.pWaitDstStageMask = waitStages.data();
    submit.signalSemaphoreCount = static_cast<std::uint32_t>(signals.size());
    submit.pSignalSemaphores = signals.data();
    check(device_->submit(submit, slot.done), "vkQueueSubmit");
    slot_ = (slot_ + 1) % slots_.size();
    step(Stage::Record);
    if (options_.hidden) {
        drawnOffscreen_ = index;
        shown_ = true;
        return;
    }
    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = &targets_[index].drawn;
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = &swapchain_;
    presentInfo.pImageIndices = &index;
    const VkResult presented = device_->present(presentInfo);
    step(Stage::Present);
    if (presented == VK_ERROR_OUT_OF_DATE_KHR) {
        stale_ = true;
    } else if (presented == VK_SUBOPTIMAL_KHR) {
        stale_ = !turnedBySystem_;
    } else if (presented == VK_ERROR_SURFACE_LOST_KHR) {
        dropSurface();
    } else {
        check(presented, "vkQueuePresentKHR");
    }
    shown_ = shown_ || presented == VK_SUCCESS || presented == VK_SUBOPTIMAL_KHR;
}

void Presenter::recordCapture(VkCommandBuffer commands, VkImage image) {
    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    barrier.oldLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                         VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
    VkBufferImageCopy region{};
    region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.imageExtent = {extent_.width, extent_.height, 1};
    vkCmdCopyImageToBuffer(commands, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, capture_, 1,
                           &region);
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    barrier.dstAccessMask = 0;
    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT,
                         VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1,
                         &barrier);
    captured_ = true;
}

Readback Presenter::readBack() {
    const std::optional<std::size_t> drawn = drawnOffscreen_;
    const std::optional<FrameImage> last = lastFrame_;
    if (options_.hidden ? !drawn || *drawn >= targets_.size()
                        : !last || !readable_ || stale_ || targets_.empty()) {
        return {};
    }
    waitAll();
    const VkDeviceSize size = static_cast<VkDeviceSize>(extent_.width) * extent_.height * 4;
    VkBufferCreateInfo create{};
    create.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    create.size = size;
    create.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    create.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkBuffer buffer = VK_NULL_HANDLE;
    check(vkCreateBuffer(vk_, &create, nullptr, &buffer), "vkCreateBuffer");
    VkDeviceMemory memory = VK_NULL_HANDLE;
    Readback result;
    try {
        VkMemoryRequirements needs{};
        vkGetBufferMemoryRequirements(vk_, buffer, &needs);
        // Cached memory where the GPU has it: reading a full frame out of uncached memory takes
        // longer than drawing one, which a record of every frame cannot afford.
        constexpr VkMemoryPropertyFlags readable =
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        try {
            memory = device_->allocate(needs, readable | VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
        } catch (const VulkanError&) {
            memory = device_->allocate(needs, readable);
        }
        check(vkBindBufferMemory(vk_, buffer, memory, 0), "vkBindBufferMemory");
        // Only a hidden presenter draws offscreen; the check above leaves one of the two.
        if (drawn) {
            const Slot& slot = slots_[slot_];
            check(vkResetFences(vk_, 1, &slot.done), "vkResetFences");
            check(vkResetCommandBuffer(slot.commands, 0), "vkResetCommandBuffer");
            VkCommandBufferBeginInfo begin{};
            begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
            begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
            check(vkBeginCommandBuffer(slot.commands, &begin), "vkBeginCommandBuffer");
            VkBufferImageCopy region{};
            region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            region.imageExtent = {extent_.width, extent_.height, 1};
            vkCmdCopyImageToBuffer(slot.commands, targets_[*drawn].image,
                                   VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer, 1, &region);
            check(vkEndCommandBuffer(slot.commands), "vkEndCommandBuffer");
            VkSubmitInfo submit{};
            submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
            submit.commandBufferCount = 1;
            submit.pCommandBuffers = &slot.commands;
            check(device_->submit(submit, slot.done), "vkQueueSubmit");
            waitAll();
        } else if (last) {
            // A swapchain image is out of reach once presented, so the frame is shown once more.
            capture_ = buffer;
            captured_ = false;
            FrameStages unmeasured;
            present(*last, false, {}, nullptr, unmeasured);
            capture_ = VK_NULL_HANDLE;
            waitAll();
            if (!captured_) {
                vkDestroyBuffer(vk_, buffer, nullptr);
                vkFreeMemory(vk_, memory, nullptr);
                return {};
            }
        }
        void* mapped = nullptr;
        check(vkMapMemory(vk_, memory, 0, VK_WHOLE_SIZE, 0, &mapped), "vkMapMemory");
        const auto* bytes = static_cast<const std::uint8_t*>(mapped);
        result.rgba.assign(bytes, bytes + size);
        vkUnmapMemory(vk_, memory);
        // The swapchain is composited opaque; a shader preset may leave alpha below 1.
        for (std::size_t at = 0; at + 3 < result.rgba.size(); at += 4) {
            if (format_ == VK_FORMAT_B8G8R8A8_UNORM) {
                std::swap(result.rgba[at], result.rgba[at + 2]);
            }
            result.rgba[at + 3] = 0xFF;
        }
        result.width = extent_.width;
        result.height = extent_.height;
    } catch (...) {
        capture_ = VK_NULL_HANDLE;
        vkDestroyBuffer(vk_, buffer, nullptr);
        vkFreeMemory(vk_, memory, nullptr);
        throw;
    }
    vkDestroyBuffer(vk_, buffer, nullptr);
    vkFreeMemory(vk_, memory, nullptr);
    return result;
}

} // namespace paintedwall::retro
