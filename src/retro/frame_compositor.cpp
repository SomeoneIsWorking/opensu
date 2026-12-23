#include "frame_compositor.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

#include "display/letterbox.hpp"
#include "frame_filter.hpp"
#include "fullscreen_pipeline.hpp"
#include "lucent/log.h"

namespace opensu::retro {
namespace {

/// The whole multiple of `size` that fits `room`, or with `overscale` the one that fills it; at
/// least 1.
float wholeScale(float room, float size, bool overscale) {
    const float fit = room / size;
    return std::max(1.0F, overscale ? std::ceil(fit) : std::floor(fit));
}

/// The part of `rect` inside `extent`.
VkRect2D clipped(VkRect2D rect, VkExtent2D extent) {
    const auto left = std::max<std::int64_t>(rect.offset.x, 0);
    const auto top = std::max<std::int64_t>(rect.offset.y, 0);
    const auto right =
        std::min<std::int64_t>(rect.offset.x + std::int64_t{rect.extent.width}, extent.width);
    const auto bottom =
        std::min<std::int64_t>(rect.offset.y + std::int64_t{rect.extent.height}, extent.height);
    VkRect2D inside{};
    inside.offset = {static_cast<std::int32_t>(left), static_cast<std::int32_t>(top)};
    inside.extent = {static_cast<std::uint32_t>(std::max<std::int64_t>(right - left, 0)),
                     static_cast<std::uint32_t>(std::max<std::int64_t>(bottom - top, 0))};
    return inside;
}

/// Sets the viewport to `rect` and the scissor to its part inside `extent`; nothing when none of
/// it is inside.
std::optional<VkViewport> placeViewport(VkCommandBuffer commands, VkRect2D rect,
                                        VkExtent2D extent) {
    const VkRect2D scissor = clipped(rect, extent);
    if (scissor.extent.width == 0 || scissor.extent.height == 0) {
        return std::nullopt;
    }
    VkViewport viewport{};
    viewport.x = static_cast<float>(rect.offset.x);
    viewport.y = static_cast<float>(rect.offset.y);
    viewport.width = static_cast<float>(rect.extent.width);
    viewport.height = static_cast<float>(rect.extent.height);
    viewport.maxDepth = 1.0F;
    vkCmdSetViewport(commands, 0, 1, &viewport);
    vkCmdSetScissor(commands, 0, 1, &scissor);
    return viewport;
}

/// `size` times `scale`, at least one pixel.
std::uint32_t scaled(std::uint32_t size, float scale) {
    return std::max(1U, static_cast<std::uint32_t>(std::lround(static_cast<float>(size) * scale)));
}

} // namespace

VkRect2D letterbox(VkExtent2D extent, float aspect) {
    const display::Placed placed = display::letterbox(
        {.width = static_cast<int>(extent.width), .height = static_cast<int>(extent.height)},
        aspect);
    VkRect2D rect{};
    rect.extent.width = static_cast<std::uint32_t>(placed.width);
    rect.extent.height = static_cast<std::uint32_t>(placed.height);
    rect.offset.x = placed.x;
    rect.offset.y = placed.y;
    return rect;
}

VkRect2D placeFrame(VkExtent2D extent, const FrameImage& frame,
                    const settings::VideoSettings& video, bool turned) {
    if (turned) {
        const VkRect2D upright = placeFrame({extent.height, extent.width}, frame, video);
        VkRect2D rect{};
        rect.offset = {upright.offset.y, upright.offset.x};
        rect.extent = {upright.extent.height, upright.extent.width};
        return rect;
    }
    using settings::Aspect;
    using settings::IntegerScale;
    const auto width = static_cast<float>(frame.width);
    const auto height = static_cast<float>(frame.height);
    const auto roomWidth = static_cast<float>(extent.width);
    const auto roomHeight = static_cast<float>(extent.height);
    const float square = frame.height == 0 ? 0.0F : width / height;
    float aspect = 0.0F;
    switch (video.aspect) {
    case Aspect::Core:
        aspect = frame.aspect > 0.0F ? frame.aspect : square;
        break;
    case Aspect::FourThree:
        aspect = 4.0F / 3.0F;
        break;
    case Aspect::Square:
        aspect = square;
        break;
    case Aspect::Stretch:
        break;
    }
    if (video.integer == IntegerScale::Off || frame.width == 0 || frame.height == 0) {
        return letterbox(extent, aspect);
    }
    const bool overscale = video.integer == IntegerScale::Overscale;
    float drawnWidth = 0.0F;
    float drawnHeight = 0.0F;
    if (video.aspect == Aspect::Stretch) {
        drawnWidth = width * wholeScale(roomWidth, width, overscale);
        drawnHeight = height * wholeScale(roomHeight, height, overscale);
    } else {
        // Whole multiples of the frame's height, its width following at the aspect.
        const float scale = wholeScale(std::min(roomHeight, roomWidth / aspect), height, overscale);
        drawnHeight = height * scale;
        drawnWidth = video.aspect == Aspect::Square ? width * scale : drawnHeight * aspect;
    }
    const display::Placed placed = display::standIn(
        {.width = static_cast<int>(extent.width), .height = static_cast<int>(extent.height)},
        std::max(1, static_cast<int>(std::lround(drawnWidth))),
        std::max(1, static_cast<int>(std::lround(drawnHeight))));
    VkRect2D rect{};
    rect.extent.width = static_cast<std::uint32_t>(placed.width);
    rect.extent.height = static_cast<std::uint32_t>(placed.height);
    rect.offset.x = placed.x;
    rect.offset.y = placed.y;
    return rect;
}

FrameCompositor::FrameCompositor(VkInstance instance, VulkanDevice& device, VkFormat format,
                                 VkImageLayout finalLayout, const settings::VideoSettings& video,
                                 const std::filesystem::path& librashader)
    : device_{device}, vk_{device.handle()}, video_{video}, format_{format},
      finalLayout_{finalLayout}, scale_{video.shaderResolution}, timer_{device},
      // librashader copies the frame into a preset's OriginalHistory.
      texture_{device, VK_IMAGE_USAGE_TRANSFER_SRC_BIT} {
    art_.load(video_);
    try {
        renderPass_ = makeColourPass(vk_, format, VK_ATTACHMENT_LOAD_OP_CLEAR,
                                     VK_IMAGE_LAYOUT_UNDEFINED, finalLayout);
        createPipeline();
        if (!video_.shaderPreset.empty()) {
            chain_ =
                std::make_unique<ShaderChain>(librashader, video_.shaderPreset, instance, device_);
            chain_->setParameters(video_.shaderParameters);
            noteUntimed();
        }
    } catch (...) {
        release();
        throw;
    }
}

FrameCompositor::~FrameCompositor() {
    release();
}

void FrameCompositor::release() {
    device_.waitIdle();
    framePass_.reset();
    reduced_.reset();
    chain_.reset();
    destroyPipeline();
    vkDestroyRenderPass(vk_, renderPass_, nullptr);
    renderPass_ = VK_NULL_HANDLE;
}

void FrameCompositor::destroyPipeline() {
    vkDestroyPipeline(vk_, pipeline_, nullptr);
    vkDestroyPipelineLayout(vk_, pipelineLayout_, nullptr);
    pipeline_ = VK_NULL_HANDLE;
    pipelineLayout_ = VK_NULL_HANDLE;
    input_.reset();
}

void FrameCompositor::change(const settings::VideoSettings& video, VkInstance instance,
                             const std::filesystem::path& librashader) {
    std::unique_ptr<ShaderChain> chain;
    const bool samePreset = video.shaderPreset == video_.shaderPreset;
    if (!video.shaderPreset.empty() && !samePreset) {
        chain = std::make_unique<ShaderChain>(librashader, video.shaderPreset, instance, device_);
    }
    check(device_.waitIdle(), "vkDeviceWaitIdle");
    destroyPipeline();
    const bool rescale = !samePreset || video.shaderResolution != video_.shaderResolution;
    video_ = video;
    art_.load(video_);
    uploadedArt_ = nullptr;
    if (!samePreset) {
        chain_ = std::move(chain);
    }
    if (chain_) {
        chain_->setParameters(video_.shaderParameters);
    }
    if (rescale) {
        scale_.reset(video_.shaderResolution);
        if (chain_) {
            noteUntimed();
        }
    }
    createPipeline();
}

VkRect2D FrameCompositor::room(VkExtent2D extent) const noexcept {
    const std::uint32_t top = std::min(clearTop_, extent.height);
    const std::uint32_t height = extent.height - top - std::min(clearBottom_, extent.height - top);
    return VkRect2D{{0, static_cast<std::int32_t>(top)}, {extent.width, height}};
}

std::optional<std::pair<const ArtImage*, Framing>>
FrameCompositor::framing(VkExtent2D extent) const {
    const VkRect2D area = room(extent);
    const ArtImage* art = turned_ ? nullptr : art_.forRoom(area.extent);
    if (art == nullptr || area.extent.width == 0 || area.extent.height == 0) {
        return std::nullopt;
    }
    return std::pair{art, frameIn(area, *art)};
}

VkRect2D FrameCompositor::placed(VkExtent2D extent, const FrameImage& frame) const {
    const auto framed = framing(extent);
    const VkRect2D area = framed ? framed->second.picture : room(extent);
    VkRect2D rect = placeFrame(area.extent, frame, video_, turned_);
    rect.offset.x += area.offset.x;
    rect.offset.y += area.offset.y;
    return rect;
}

void FrameCompositor::recordFrameArt(VkCommandBuffer commands, const DrawTarget& target,
                                     VkExtent2D extent) {
    const auto framed = framing(extent);
    if (!framed) {
        return;
    }
    const ArtImage& art = *framed->first;
    if (!framePass_) {
        framePass_ =
            std::make_unique<OverlayPass>(device_, format_, finalLayout_, VK_FILTER_LINEAR);
    }
    framePass_->recordUpload(commands,
                             touch::OverlayImage{.rgba = art.rgba,
                                                 .width = art.width,
                                                 .height = art.height,
                                                 .changed = uploadedArt_ != &art},
                             slot_);
    uploadedArt_ = &art;
    framePass_->recordDraw(commands, target.framebuffer, extent, framed->second.art);
}

void FrameCompositor::turn(bool turned) {
    check(device_.waitIdle(), "vkDeviceWaitIdle");
    destroyPipeline();
    reduced_.reset();
    turned_ = turned;
    createPipeline();
}

void FrameCompositor::noteUntimed() const {
    if (scale_.timed() && !timer_.available()) {
        lucent::warn("retro", "the GPU's queue keeps no timestamps, so the shader preset stays at "
                              "full resolution");
    }
}

void FrameCompositor::createPipeline() {
    input_ = std::make_unique<SampledInput>(
        vk_, video_.sampling == settings::Sampling::Nearest ? VK_FILTER_NEAREST : VK_FILTER_LINEAR,
        framesInFlight);
    const VkDescriptorSetLayout setLayout = input_->setLayout();
    const VkPushConstantRange push{VK_SHADER_STAGE_FRAGMENT_BIT, 0, framePushSize};
    VkPipelineLayoutCreateInfo layout{};
    layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout.setLayoutCount = 1;
    layout.pSetLayouts = &setLayout;
    layout.pushConstantRangeCount = 1;
    layout.pPushConstantRanges = &push;
    check(vkCreatePipelineLayout(vk_, &layout, nullptr, &pipelineLayout_),
          "vkCreatePipelineLayout");
    pipeline_ = makeFullscreenPipeline(vk_, renderPass_, pipelineLayout_, fragmentShader(video_),
                                       false, facing());
    textureBound_.fill(false);
    if (texture_.ready()) {
        input_->bind(texture_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        textureBound_.fill(true);
    }
}

void FrameCompositor::bindTexture() {
    if (!textureBound_.at(slot_)) {
        input_->bind(slot_, texture_.view(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        textureBound_.at(slot_) = true;
    }
}

void FrameCompositor::ensureTexture(unsigned width, unsigned height) {
    if (texture_.ensure(width, height)) {
        textureBound_.fill(false);
    }
}

void FrameCompositor::recordUpload(VkCommandBuffer commands, const FrameImage& frame) {
    ensureTexture(frame.width, frame.height);
    texture_.recordUpload(commands, frame.rgba, slot_);
    bindTexture();
}

void FrameCompositor::recordChain(VkCommandBuffer commands, const DrawTarget& target,
                                  VkExtent2D extent, const FrameImage& frame,
                                  const ChainImage& source) {
    timer_.recordStart(commands, slot_);
    const VkRect2D rect = placed(extent, frame);
    // librashader cannot turn its output, so a turned picture is drawn from the reduced image.
    if (scale_.scale() < 1.0F || turned_) {
        recordReducedChain(commands, target, extent, frame, source, rect);
    } else {
        recordFullChain(commands, target, extent, frame, source, rect);
    }
    timer_.recordEnd(commands, slot_);
}

void FrameCompositor::takeShaderTime(const FrameImage& frame, FrameStages& stages) {
    // The presenter waited for this slot's fence, so the times of its last frame are in.
    if (const std::optional<std::chrono::nanoseconds> spent = timer_.take(slot_)) {
        stages.add(FrameStages::Stage::Shader, *spent);
        scale_.add(*spent, frame.interval);
    }
}

void FrameCompositor::recordFullChain(VkCommandBuffer commands, const DrawTarget& target,
                                      VkExtent2D extent, const FrameImage& frame,
                                      const ChainImage& source, VkRect2D rect) {
    // The chain clears the whole target itself, so what it held before is not kept.
    imageBarrier(commands, target.image, VK_IMAGE_LAYOUT_UNDEFINED,
                 VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                 VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT, 0,
                 VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                 VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
    chain_->record(commands, source, ChainImage{target.image, format_, extent}, rect, frame.aspect);
    const bool readBack = finalLayout_ == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    imageBarrier(commands, target.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, finalLayout_,
                 VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                 VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                 readBack ? VK_PIPELINE_STAGE_TRANSFER_BIT : VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                 readBack ? VK_ACCESS_TRANSFER_READ_BIT : 0);
}

void FrameCompositor::recordReducedChain(VkCommandBuffer commands, const DrawTarget& target,
                                         VkExtent2D extent, const FrameImage& frame,
                                         const ChainImage& source, VkRect2D rect) {
    if (!reduced_) {
        reduced_ = std::make_unique<ReducedOutput>(device_, format_, renderPass_, facing());
    }
    const std::uint32_t wide = turned_ ? rect.extent.height : rect.extent.width;
    const std::uint32_t high = turned_ ? rect.extent.width : rect.extent.height;
    const VkExtent2D size{scaled(wide, scale_.scale()), scaled(high, scale_.scale())};
    const ChainImage output = reduced_->recordBegin(commands, size);
    chain_->record(commands, source, output, VkRect2D{{0, 0}, size}, frame.aspect);
    reduced_->recordEnd(commands);
    beginPass(commands, target, extent);
    if (placeViewport(commands, rect, extent)) {
        reduced_->recordDraw(commands);
    }
    vkCmdEndRenderPass(commands);
}

void FrameCompositor::beginPass(VkCommandBuffer commands, const DrawTarget& target,
                                VkExtent2D extent) const {
    VkClearValue black{};
    black.color = {{0.0F, 0.0F, 0.0F, 1.0F}};
    VkRenderPassBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    begin.renderPass = renderPass_;
    begin.framebuffer = target.framebuffer;
    begin.renderArea.extent = extent;
    begin.clearValueCount = 1;
    begin.pClearValues = &black;
    vkCmdBeginRenderPass(commands, &begin, VK_SUBPASS_CONTENTS_INLINE);
}

void FrameCompositor::recordDraw(VkCommandBuffer commands, const DrawTarget& target,
                                 VkExtent2D extent, const FrameImage& frame,
                                 const ChainImage& source, bool ready) {
    if (chain_ && ready) {
        recordChain(commands, target, extent, frame, source);
        return;
    }
    beginPass(commands, target, extent);
    const std::optional<VkViewport> viewport =
        ready ? placeViewport(commands, placed(extent, frame), extent) : std::nullopt;
    if (viewport) {
        vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_);
        const VkDescriptorSet set = input_->set(slot_);
        vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout_, 0, 1,
                                &set, 0, nullptr);
        const auto texelsWide = static_cast<float>(source.extent.width);
        const auto texelsHigh = static_cast<float>(source.extent.height);
        const float drawnWide = turned_ ? viewport->height : viewport->width;
        const float drawnHigh = turned_ ? viewport->width : viewport->height;
        const FramePush push = framePush(
            video_, {texelsWide, texelsHigh},
            {wholeScale(drawnWide, texelsWide, false), wholeScale(drawnHigh, texelsHigh, false)});
        vkCmdPushConstants(commands, pipelineLayout_, VK_SHADER_STAGE_FRAGMENT_BIT, 0, push.size,
                           push.bytes.data());
        vkCmdDraw(commands, 3, 1, 0, 0);
    }
    vkCmdEndRenderPass(commands);
}

ChainImage FrameCompositor::textureImage() const {
    return ChainImage{
        texture_.image(), VK_FORMAT_R8G8B8A8_UNORM, {texture_.width(), texture_.height()}};
}

void FrameCompositor::recordCopy(VkCommandBuffer commands, const FrameImage& frame,
                                 const CoreImage& image) {
    ensureTexture(frame.width, frame.height);
    texture_.beginWrite(commands);
    const auto wide = static_cast<std::int32_t>(frame.width);
    const auto high = static_cast<std::int32_t>(frame.height);
    VkImageBlit region{};
    region.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.srcOffsets[1] = {wide, high, 1};
    region.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.dstOffsets[1] = {wide, high, 1};
    vkCmdBlitImage(commands, image.image, image.layout, texture_.image(),
                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region, VK_FILTER_NEAREST);
    texture_.endWrite(commands);
}

void FrameCompositor::recordCoreImage(VkCommandBuffer commands, const DrawTarget& target,
                                      VkExtent2D extent, const FrameImage& frame,
                                      const CoreImage& image) {
    const std::uint32_t own = device_.queueFamily();
    const bool transfer = image.queueFamily != VK_QUEUE_FAMILY_IGNORED && image.queueFamily != own;
    VkImageMemoryBarrier ownership{};
    ownership.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    ownership.oldLayout = image.layout;
    ownership.newLayout = image.layout;
    ownership.image = image.image;
    ownership.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, VK_REMAINING_MIP_LEVELS, 0,
                                  VK_REMAINING_ARRAY_LAYERS};
    if (transfer) {
        ownership.srcQueueFamilyIndex = image.queueFamily;
        ownership.dstQueueFamilyIndex = own;
        ownership.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                             VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
                             0, 0, nullptr, 0, nullptr, 1, &ownership);
    }
    const VkExtent2D size{frame.width, frame.height};
    if (!chain_) {
        // Every frame: a view the core destroyed and made again can come back with the same handle.
        input_->bind(slot_, image.view, image.layout);
        textureBound_.at(slot_) = false;
        recordDraw(commands, target, extent, frame, ChainImage{image.image, image.format, size},
                   true);
    } else if (image.layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        // librashader reads it there and copies it for the preset's history (TRANSFER_SRC).
        recordDraw(commands, target, extent, frame, ChainImage{image.image, image.format, size},
                   true);
    } else {
        recordCopy(commands, frame, image);
        recordDraw(commands, target, extent, frame, textureImage(), true);
    }
    if (transfer) {
        ownership.srcQueueFamilyIndex = own;
        ownership.dstQueueFamilyIndex = image.queueFamily;
        ownership.srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT;
        ownership.dstAccessMask = 0;
        vkCmdPipelineBarrier(
            commands, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1, &ownership);
    }
    // The core's next writes to the image, in later submissions, wait for this read.
    vkCmdPipelineBarrier(commands,
                         VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
                         VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 0, nullptr);
}

bool FrameCompositor::record(VkCommandBuffer commands, const FrameImage& frame, bool upload,
                             const DrawTarget& target, VkExtent2D extent, std::size_t slot,
                             FrameStages& stages) {
    slot_ = slot;
    takeShaderTime(frame, stages);
    if (frame.gpu) {
        recordCoreImage(commands, target, extent, frame, *frame.gpu);
        recordFrameArt(commands, target, extent);
        return false;
    }
    const bool complete =
        frame.width > 0 && frame.height > 0 &&
        frame.rgba.size() >= static_cast<std::size_t>(frame.width) * frame.height * 4;
    const bool uploaded = upload && complete;
    if (uploaded) {
        recordUpload(commands, frame);
    } else if (texture_.ready()) {
        bindTexture();
    }
    recordDraw(commands, target, extent, frame, textureImage(), texture_.ready());
    recordFrameArt(commands, target, extent);
    return uploaded;
}

} // namespace opensu::retro
