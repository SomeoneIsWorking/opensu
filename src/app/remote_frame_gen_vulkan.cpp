#include "remote_frame_gen.hpp"

#include <vulkan/vulkan.h>

#include <array>
#include <atomic>
#include <format>
#include <mutex>
#include <stdexcept>
#include <stop_token>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

#include "frame_gen/generator_gpu.hpp"
#include "frame_gen/interpolator.hpp"
#include "frame_gen/paced_frames.hpp"
#include "framegen/LosslessModules.h"
#include "lucent/log.h"
#include "stream/stream_wire.hpp"

namespace opensu::app {
namespace {

/// What `pack` writes first.
constexpr std::string_view packMagic = "OSULSFG1";
constexpr std::uint64_t nanosPerMicro = 1000;
constexpr std::uint32_t bytesPerPixel = 4;

void put(std::string& out, std::uint64_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) {
        out.push_back(static_cast<char>((value >> (8U * static_cast<unsigned>(i))) & 0xFFU));
    }
}

/// Reads `packed` from the front; fails once anything is missing.
class Unpacker {
  public:
    explicit Unpacker(std::string_view packed) : rest_{packed} {
    }
    std::uint64_t take(int bytes) {
        if (rest_.size() < static_cast<std::size_t>(bytes)) {
            ok_ = false;
            return 0;
        }
        std::uint64_t value = 0;
        for (int i = 0; i < bytes; ++i) {
            value |= std::uint64_t{static_cast<unsigned char>(rest_[static_cast<std::size_t>(i)])}
                     << (8U * static_cast<unsigned>(i));
        }
        rest_.remove_prefix(static_cast<std::size_t>(bytes));
        return value;
    }
    std::string_view bytes(std::size_t count) {
        if (rest_.size() < count) {
            ok_ = false;
            return {};
        }
        const std::string_view taken = rest_.substr(0, count);
        rest_.remove_prefix(count);
        return taken;
    }
    [[nodiscard]] bool whole() const noexcept {
        return ok_ && rest_.empty();
    }

  private:
    std::string_view rest_;
    bool ok_{true};
};

std::optional<framegen::LosslessModules_t> unpack(std::string_view packed) {
    Unpacker in{packed};
    if (in.bytes(packMagic.size()) != packMagic) {
        return std::nullopt;
    }
    framegen::LosslessModules_t modules;
    modules.sFileVersion = std::string{in.bytes(in.take(4))};
    modules.ulDllSize = in.take(8);
    const std::uint64_t count = in.take(4);
    for (std::uint64_t i = 0; i < count; ++i) {
        const auto id = static_cast<std::uint32_t>(in.take(4));
        const std::string_view data = in.bytes(in.take(4));
        modules.resources[id] = std::vector<std::uint8_t>(data.begin(), data.end());
    }
    if (!in.whole()) {
        return std::nullopt;
    }
    return modules;
}

frame_gen::DmabufPlane planeOf(const gpu2d::ImportedPlane& plane) {
    const auto& dmabuf = std::get<gpu2d::DmabufPlane>(plane);
    return frame_gen::DmabufPlane{.fd = dmabuf.fd,
                                  .offset = dmabuf.offset,
                                  .pitch = dmabuf.pitch,
                                  .modifier = dmabuf.modifier};
}

/// A decoder's picture as the generator's device reads it, its samples in `coding`.
frame_gen::Nv12Picture nv12Of(const gpu2d::ImportedYcbcr& picture, stream::YcbcrCoding coding) {
    const gpu2d::YcbcrToRgb colour = stream::rgbFrom(coding);
    const auto row = [](const float (&values)[4]) {
        return std::array<float, 4>{values[0], values[1], values[2], values[3]};
    };
    return frame_gen::Nv12Picture{.luma = planeOf(picture.luma),
                                  .chroma = planeOf(picture.chroma),
                                  .width = static_cast<std::uint32_t>(picture.width),
                                  .height = static_cast<std::uint32_t>(picture.height),
                                  .red = row(colour.red),
                                  .green = row(colour.green),
                                  .blue = row(colour.blue),
                                  .owner = picture.owner};
}

/// `settings` with the detail `gpu` generates at.
settings::FrameGenSettings detailOn(const frame_gen::GeneratorDevice& gpu,
                                    const settings::FrameGenSettings& settings) {
    return settings.lightOnSharedGpu && gpu.integrated() ? settings.light() : settings;
}

/// The Lossless generator on `gpu`, its sizes from the game's settings; throws when it cannot run.
std::unique_ptr<frame_gen::Interpolator>
losslessOf(frame_gen::GeneratorDevice& gpu, const settings::FrameGenSettings& settings,
           std::shared_ptr<const framegen::LosslessModules_t> modules) {
    std::string why;
    std::unique_ptr<frame_gen::Interpolator> generator = frame_gen::lossless(
        gpu, settings, frame_gen::LosslessSource{.dll = {}, .modules = std::move(modules)}, why);
    if (!generator) {
        throw std::runtime_error{why};
    }
    return generator;
}

/// openSU's generator when `settings` name it, else Lossless's on the host's `modules`;
/// throws when it cannot run.
std::unique_ptr<frame_gen::Interpolator>
generatorOf(frame_gen::GeneratorDevice& gpu, const settings::FrameGenSettings& settings,
            std::shared_ptr<const framegen::LosslessModules_t> modules) {
    if (settings.generator != settings::FrameGenGenerator::OpenSU) {
        return losslessOf(gpu, settings, std::move(modules));
    }
    std::string why;
    // The stream's picture is the host's screen, not the core's frame.
    std::unique_ptr<frame_gen::Interpolator> generator = frame_gen::flow(gpu, 1, why);
    if (!generator) {
        throw std::runtime_error{why};
    }
    return generator;
}

class VulkanFrameGen final : public RemoteFrameGen {
  public:
    // The stream does not say how its picture was scaled yet.
    VulkanFrameGen(const settings::FrameGenSettings& settings,
                   std::shared_ptr<const framegen::LosslessModules_t> modules,
                   stream::GuestVideo& video, std::function<void()> planned)
        : frames_{gpu_, generatorOf(gpu_, detailOn(gpu_, settings), std::move(modules)), settings,
                  frame_gen::SourcePixel{}, frame_gen::GeneratedOut::Dmabuf},
          video_{video}, planned_{std::move(planned)} {
        const settings::FrameGenSettings detail = detailOn(gpu_, settings);
        lucent::info("framegen", "generating with {} on {}, up to {} per real frame",
                     settings.generator == settings::FrameGenGenerator::OpenSU
                         ? std::string{OPENSU_DISPLAY_NAME "'s generator"}
                         : std::format("Lossless, {} size mode, motion at {}%",
                                       detail.performance ? "performance" : "balanced",
                                       detail.flowScalePercent),
                     gpu_.name(), frames_.maxGenerated());
        feeding_ = std::jthread{[this](const std::stop_token& stop) {
            feed(stop);
        }};
    }
    ~VulkanFrameGen() override = default;
    VulkanFrameGen(const VulkanFrameGen&) = delete;
    VulkanFrameGen& operator=(const VulkanFrameGen&) = delete;
    VulkanFrameGen(VulkanFrameGen&&) = delete;
    VulkanFrameGen& operator=(VulkanFrameGen&&) = delete;

    std::optional<std::uint64_t> dueUs(std::uint64_t refreshNs) override {
        refreshNs_ = refreshNs;
        const std::scoped_lock lock{mutex_};
        const std::optional<std::uint64_t> due = frames_.dueNs(refreshNs);
        return due ? std::optional{*due / nanosPerMicro} : std::nullopt;
    }

    std::optional<stream::GuestVideo::Frame> present(std::uint64_t nowUs,
                                                     std::uint64_t refreshNs) override {
        const std::scoped_lock lock{mutex_};
        const std::optional<frame_gen::Shown> shown =
            frames_.vblank(nowUs * nanosPerMicro, refreshNs);
        if (!shown) {
            return std::nullopt;
        }
        lucent::debug("framegen", "present at {} us shows {} of real frame {} at t {:.3f}", nowUs,
                      shown->generated ? "a generated frame" : "the real frame", shown->real,
                      shown->t);
        const stream::GuestVideo::Frame& real = reals_[shown->real % frame_gen::bufferedFrames];
        if (!shown->generated) {
            return real;
        }
        const int width = static_cast<int>(frames_.width());
        const int height = static_cast<int>(frames_.height());
        stream::Picture picture{.width = width,
                                .height = height,
                                .rgba = {},
                                .imported = std::nullopt,
                                .generated = std::nullopt,
                                .frame = std::nullopt};
        if (const std::optional<frame_gen::ExportedPicture>& exported = shown->exported) {
            picture.generated = gpu2d::ImportedRgba{
                .plane = gpu2d::DmabufPlane{.fd = exported->plane.fd,
                                            .offset = exported->plane.offset,
                                            .pitch = exported->plane.pitch,
                                            .modifier = exported->plane.modifier},
                .width = width,
                .height = height,
                .owner = exported->lease};
        } else {
            // Copied before the lock goes: a later real frame can reuse the readback.
            picture.rgba.assign(shown->rgba.begin(), shown->rgba.end());
        }
        return stream::GuestVideo::Frame{.number = real.number,
                                         .picture = std::move(picture),
                                         .capturedUs = real.capturedUs,
                                         .sentUs = real.sentUs,
                                         .decodedUs = real.decodedUs};
    }

    bool takesGpuPictures() const override {
        return gpu_.importsDmabuf();
    }

    void readBack() override {
        const std::scoped_lock lock{mutex_};
        frames_.readBack();
    }

    bool failed() const override {
        return failed_;
    }

    std::string summary() const override {
        const std::scoped_lock lock{mutex_};
        return frames_.summary();
    }

  private:
    /// Each frame into the generator as it is decoded, until stopped or generation fails.
    void feed(const std::stop_token& stop) {
        while (std::optional<stream::GuestVideo::Frame> frame = video_.waitFrame(stop)) {
            const std::uint64_t refreshNs = refreshNs_;
            // The display's refresh comes with the loop's first `dueUs`.
            if (refreshNs == 0) {
                continue;
            }
            if (!real(std::move(*frame), refreshNs)) {
                failed_ = true;
                planned_();
                return;
            }
            planned_();
        }
    }

    /// A real frame; false, with why logged, when generation failed. One the generator cannot
    /// take, a picture in the GPU's memory before the decoder reads back, is left out.
    bool real(stream::GuestVideo::Frame&& frame, std::uint64_t refreshNs) {
        const stream::Picture& picture = frame.picture;
        const auto width = static_cast<std::uint32_t>(picture.width);
        const auto height = static_cast<std::uint32_t>(picture.height);
        const bool cpu = picture.rgba.size() == std::size_t{width} * height * bytesPerPixel;
        if (!cpu && (!picture.imported || !gpu_.importsDmabuf())) {
            lucent::debug("framegen", "frame {} is in no memory the generator takes", frame.number);
            return true;
        }
        try {
            const std::uint64_t readyNs = frame.capturedUs * nanosPerMicro;
            // When it reached frame generation, which places it on the output timeline.
            const std::uint64_t arrivalNs = stream::wire::nowMicros() * nanosPerMicro;
            lucent::debug("framegen", "frame {} reached the generator {} us after it decoded",
                          frame.number, arrivalNs / nanosPerMicro - frame.decodedUs);
            const std::scoped_lock lock{mutex_};
            const std::uint64_t index =
                cpu ? frames_.add(picture.rgba, width, height, readyNs, arrivalNs, refreshNs)
                    : frames_.add(nv12Of(*picture.imported, picture.coding), readyNs, arrivalNs,
                                  refreshNs);
            reals_[index % frame_gen::bufferedFrames] = std::move(frame);
            return true;
        } catch (const std::runtime_error& failure) {
            lucent::error("framegen", "frame generation stops at frame {}: {}", frame.number,
                          failure.what());
            return false;
        }
    }

    frame_gen::GeneratorDevice gpu_;
    /// The generator, its device and the real frames' details are used by the feeding thread and
    /// the loop's presents, one at a time.
    mutable std::mutex mutex_;
    frame_gen::PacedFrames frames_;
    /// The real frames the kept intervals show, by their index.
    std::array<stream::GuestVideo::Frame, frame_gen::bufferedFrames> reals_{};
    stream::GuestVideo& video_;
    std::function<void()> planned_;
    std::atomic<std::uint64_t> refreshNs_{0};
    std::atomic<bool> failed_{false};
    /// Last, so it stops before what it uses goes.
    std::jthread feeding_;
};

} // namespace

bool RemoteFrameGen::built() noexcept {
    return true;
}

std::optional<std::string> RemoteFrameGen::pack(const std::filesystem::path& dll,
                                                std::string& why) {
    const std::optional<framegen::LosslessModules_t> modules =
        framegen::ReadLosslessModules(dll.string(), why);
    if (!modules) {
        return std::nullopt;
    }
    std::string out{packMagic};
    put(out, modules->sFileVersion.size(), 4);
    out += modules->sFileVersion;
    put(out, modules->ulDllSize, 8);
    put(out, modules->resources.size(), 4);
    for (const auto& [id, data] : modules->resources) {
        put(out, id, 4);
        put(out, data.size(), 4);
        out.append(data.begin(), data.end());
    }
    return out;
}

std::unique_ptr<RemoteFrameGen> RemoteFrameGen::open(const settings::FrameGenSettings& settings,
                                                     std::string_view packed,
                                                     stream::GuestVideo& video,
                                                     const std::function<void()>& planned,
                                                     std::string& why) {
    std::shared_ptr<const framegen::LosslessModules_t> shared;
    if (settings.generator != settings::FrameGenGenerator::OpenSU) {
        std::optional<framegen::LosslessModules_t> modules = unpack(packed);
        if (!modules) {
            why = "the host's shaders did not arrive whole";
            return nullptr;
        }
        shared = std::make_shared<const framegen::LosslessModules_t>(std::move(*modules));
    }
    try {
        return std::make_unique<VulkanFrameGen>(settings, std::move(shared), video, planned);
    } catch (const std::runtime_error& failure) {
        why = failure.what();
        return nullptr;
    }
}

} // namespace opensu::app
