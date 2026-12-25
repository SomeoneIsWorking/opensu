#include "interface_text.hpp"

#include <array>
#include <cmath>
#include <stdexcept>
#include <system_error>
#include <vector>

#include <SDL3/SDL_stdinc.h>

#include "gpu2d/gpu_error.hpp"
#include "gpu2d/system_faces.hpp"

#include "lucent/log.h"

namespace opensu::ui {

namespace {

/// Fallbacks for an install without its own faces.
constexpr std::array<const char*, 2> systemFaces{
    "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
    "/usr/share/fonts/google-noto/NotoSans-Bold.ttf",
};

/// The face in `file`, letters it lacks taken from the system's own faces.
std::unique_ptr<gpu2d::Text> open(SDL_GPUDevice& device, const std::filesystem::path& file) {
    return std::make_unique<gpu2d::Text>(device, file, gpu2d::FaceOptions{}, [] {
        std::vector<std::filesystem::path> faces =
            gpu2d::fallbackFaces(gpu2d::systemFaceDirectories());
        lucent::info("ui", "{} system typefaces for letters the interface's lacks", faces.size());
        return faces;
    });
}

} // namespace

void InterfaceText::load(SDL_GPUDevice& device) {
    device_ = &device;
    if (!themeFace_.empty()) {
        try {
            face_ = open(device, themeFace_);
            lucent::info("ui", "typeface loaded from {}", themeFace_.string());
            return;
        } catch (const gpu2d::GpuError& error) {
            lucent::warn("ui", "typeface {}: {}; drawing with " OPENSU_DISPLAY_NAME "'s own",
                         themeFace_.string(), error.what());
        }
    }
    std::vector<std::filesystem::path> candidates{assetsDir_ / own_};
    candidates.insert(candidates.end(), systemFaces.begin(), systemFaces.end());
    for (const std::filesystem::path& path : candidates) {
        if (!std::filesystem::is_regular_file(path)) {
            continue;
        }
        face_ = open(device, path);
        lucent::info("ui", "typeface loaded from {}", path.string());
        return;
    }
    throw gpu2d::GpuError{"no usable typeface under " + assetsDir_.string()};
}

void InterfaceText::useFace(const std::filesystem::path& face) {
    std::error_code ignored;
    const std::filesystem::file_time_type written =
        face.empty() ? std::filesystem::file_time_type{}
                     : std::filesystem::last_write_time(face, ignored);
    if (face == themeFace_ && written == themeFaceWritten_ &&
        (face_ != nullptr || device_ == nullptr)) {
        return;
    }
    themeFace_ = face;
    themeFaceWritten_ = written;
    if (device_ != nullptr) {
        load(*device_);
    }
}

gpu2d::Text& InterfaceText::face() {
    if (face_ == nullptr) {
        throw std::logic_error{"text drawn before the typeface was loaded"};
    }
    return *face_;
}

void InterfaceText::print(gpu2d::Fingerprint& out) const {
    out.add(std::string_view{themeFace_.native()});
    out.add(themeFaceWritten_.time_since_epoch().count());
    out.add(face_ != nullptr);
}

void InterfaceText::retire() {
    if (face_ != nullptr) {
        face_->retire();
    }
}

float InterfaceText::measure(std::string_view text, float size) {
    return face().measure(text, gpu2d::TextStyle{.size = size});
}

float InterfaceText::lineHeight(float size) {
    return face().metrics(size).lineBox();
}

void InterfaceText::draw(gpu2d::Canvas& canvas, std::string_view text, gpu2d::Point topLeft,
                         float size, gpu2d::Colour colour) {
    if (text.empty() || colour.a == 0) {
        return;
    }
    const gpu2d::Point at{std::round(topLeft.x), std::round(topLeft.y)};
    if (!face().draw(canvas, text, at, gpu2d::TextStyle{.size = size}, colour)) {
        lucent::error("ui", "could not shape \"{}\": {}", text, SDL_GetError());
    }
}

void InterfaceText::drawOutline(gpu2d::Canvas& canvas, std::string_view text, gpu2d::Point topLeft,
                                float size, float outline, gpu2d::Colour colour) {
    if (text.empty() || colour.a == 0) {
        return;
    }
    const gpu2d::Point at{std::round(topLeft.x), std::round(topLeft.y)};
    if (!face().draw(canvas, text, at, gpu2d::TextStyle{.size = size, .outline = outline},
                     colour)) {
        lucent::error("ui", "could not shape \"{}\" outlined: {}", text, SDL_GetError());
    }
}

void InterfaceText::drawInkCentred(gpu2d::Canvas& canvas, std::string_view character,
                                   gpu2d::Point centre, float size, gpu2d::Colour colour) {
    if (character.empty()) {
        return;
    }
    const char* cursor = character.data();
    std::size_t left = character.size();
    const auto codepoint = static_cast<char32_t>(SDL_StepUTF8(&cursor, &left));
    const gpu2d::GlyphInk ink = face().ink(codepoint, gpu2d::TextStyle{.size = size});
    draw(canvas, character.substr(0, character.size() - left),
         gpu2d::Point{centre.x - ink.centreX(),
                      centre.y + ink.centreY() - face().metrics(size).ascent},
         size, colour);
}

void InterfaceText::drawFromCapTop(gpu2d::Canvas& canvas, std::string_view text,
                                   gpu2d::Point origin, float size, gpu2d::Colour colour) {
    const float baseline = origin.y + capHeightPerEm * size;
    draw(canvas, text, gpu2d::Point{origin.x, baseline - face().metrics(size).ascent}, size,
         colour);
}

} // namespace opensu::ui
