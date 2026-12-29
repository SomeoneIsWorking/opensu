#include "scene_art.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <functional>
#include <system_error>
#include <variant>

#include "gpu2d/image/decode.hpp"
#include "gpu2d/image/resize.hpp"

#include "logo_backing.hpp"
#include "platform.hpp"
#include "round_shape.hpp"

namespace opensu::ui {
namespace {

using gpu2d::image::Bitmap;

// Where a wide picture is cut to its place, down.
constexpr float cropDown = 0.3f;

// A blurred cover: averaged down to a few pixels, then enlarged on the worker, the canvas's linear
// filter doing the rest.
constexpr int blurWidth = 12;
constexpr int blurredWidth = 160;
/// Names a blur, which is the same size wherever it is drawn.
constexpr Rect blurPlace{0.0f, 0.0f, static_cast<float>(blurredWidth),
                         static_cast<float>(blurredWidth)};
/// Dimmed, so the whole cover on it stands out and white words read.
constexpr Colour blurTint{190, 190, 190, 255};
/// What a blurred place does to its picture's colours, for white words and covers to stand on.
constexpr float backdropSaturation = 1.5f;
constexpr float backdropBrightness = 0.45f;
/// A small cover is enlarged no further than this.
constexpr float mostEnlarged = 2.0f;
constexpr float washAlpha = 0.45f;
/// The room round a logo for what stands behind it, of its place's height.
constexpr float logoMarginShare = 0.12f;
/// A logo's pixel this clear is its margin.
constexpr std::uint8_t clearAlpha = 12;

Bitmap scaled(const Bitmap& source, float by) {
    if (by >= 1.0f) {
        return source;
    }
    const auto side = [by](int length) {
        return std::max(static_cast<int>(std::ceil(static_cast<float>(length) * by)), 1);
    };
    return gpu2d::image::resized(source, side(source.width), side(source.height));
}

float share(float length, int of) noexcept {
    return length / static_cast<float>(std::max(of, 1));
}

/// Scaled down to just cover `width` x `height`.
Bitmap covering(const Bitmap& source, float width, float height) {
    return scaled(source, std::max(share(width, source.width), share(height, source.height)));
}

/// Scaled down to fit in `width` x `height`.
Bitmap within(const Bitmap& source, float width, float height) {
    return scaled(source, std::min(share(width, source.width), share(height, source.height)));
}

Bitmap blurred(const Bitmap& source) {
    const float tall = share(static_cast<float>(source.height), source.width);
    const auto rows = [tall](int width) {
        return std::max(static_cast<int>(std::lround(static_cast<float>(width) * tall)), 2);
    };
    return gpu2d::image::resized(gpu2d::image::resized(source, blurWidth, rows(blurWidth)),
                                 blurredWidth, rows(blurredWidth));
}

/// `source` blurred, its colours stronger and dark.
Bitmap backdrop(const Bitmap& source) {
    Bitmap out = blurred(source);
    for (std::size_t at = 0; at + 3 < out.rgba.size(); at += 4) {
        const std::array channels{static_cast<float>(out.rgba[at]),
                                  static_cast<float>(out.rgba[at + 1]),
                                  static_cast<float>(out.rgba[at + 2])};
        const float light = 0.2126f * channels[0] + 0.7152f * channels[1] + 0.0722f * channels[2];
        for (std::size_t i = 0; i < channels.size(); ++i) {
            const float strong = light + (channels[i] - light) * backdropSaturation;
            out.rgba[at + i] = static_cast<std::uint8_t>(
                std::lround(std::clamp(strong * backdropBrightness, 0.0f, 255.0f)));
        }
    }
    return out;
}

/// `source` without the clear rows and columns round it.
Bitmap trimmed(const Bitmap& source) {
    int left = source.width;
    int top = source.height;
    int right = 0;
    int bottom = 0;
    for (int y = 0; y < source.height; ++y) {
        for (int x = 0; x < source.width; ++x) {
            if (source.rgba[source.offset(x, y) + 3] > clearAlpha) {
                left = std::min(left, x);
                right = std::max(right, x + 1);
                top = std::min(top, y);
                bottom = y + 1;
            }
        }
    }
    if (right <= left || (right - left == source.width && bottom - top == source.height)) {
        return source;
    }
    Bitmap out{.width = right - left, .height = bottom - top, .rgba = {}};
    out.rgba.reserve(static_cast<std::size_t>(out.width) * static_cast<std::size_t>(out.height) *
                     4);
    for (int y = top; y < bottom; ++y) {
        const auto row = source.rgba.begin() + static_cast<std::ptrdiff_t>(source.offset(left, y));
        out.rgba.insert(out.rgba.end(), row, row + static_cast<std::ptrdiff_t>(out.width) * 4);
    }
    return out;
}

std::string stamped(const std::filesystem::path& file) {
    std::error_code error;
    const auto written = std::filesystem::last_write_time(file, error);
    if (error) {
        return file.string();
    }
    // libc++ counts the file clock in 128 bits, which to_string does not take.
    const auto since =
        std::chrono::duration_cast<std::chrono::nanoseconds>(written.time_since_epoch());
    return file.string() + "@" + std::to_string(since.count());
}

/// `file` through `shape`, which makes it the size it is drawn at: `use` and that size name it.
gpu2d::ImageHandle load(gpu2d::ImageLoader& images, const std::filesystem::path& file,
                        std::string_view use, const Rect& place,
                        std::function<Bitmap(const Bitmap&)> shape) {
    if (file.empty() || place.width <= 0.0f || place.height <= 0.0f) {
        return {};
    }
    std::string key{use};
    key += ":" + stamped(file) + ":" + std::to_string(std::lround(place.width)) + "x" +
           std::to_string(std::lround(place.height));
    return images.load(gpu2d::ImageRequest{
        .key = std::move(key),
        .decode = [file, shape = std::move(shape)](std::string& error) -> std::optional<Bitmap> {
            const std::optional<Bitmap> decoded = gpu2d::image::decodeFile(file, error);
            return decoded ? std::optional{shape(*decoded)} : std::nullopt;
        }});
}

struct Paths {
    std::filesystem::path wide;
    std::filesystem::path cover;
    std::filesystem::path logo;
};

Paths pathsOf(const Tile& tile) {
    const auto* game = std::get_if<library::Game>(&tile.item);
    return game == nullptr ? Paths{tile.folderArt.wide, tile.folderArt.cover, {}}
                           : Paths{game->artworkWide, game->artwork, game->logo};
}

/// The part of a `texture` wide art is cut to for `place`, `across` of what is left over at its
/// left.
gpu2d::Rect cropOf(const gpu2d::Texture& texture, const Rect& place, float across) noexcept {
    const auto width = static_cast<float>(texture.width());
    const auto height = static_cast<float>(texture.height());
    const float scale = std::max(place.width / width, place.height / height);
    const float shownWidth = place.width / scale;
    const float shownHeight = place.height / scale;
    return gpu2d::Rect{(width - shownWidth) * across, (height - shownHeight) * cropDown, shownWidth,
                       shownHeight};
}

/// `source` of `picture` over `place`, whole down to `from` and gone at the foot.
void imageFading(Canvas& canvas, const gpu2d::Texture& picture, const gpu2d::Rect& source,
                 const gpu2d::Rect& place, float from, Colour tint) {
    const float whole = place.height * from;
    const float wholeSource = source.height * from;
    canvas.image(picture.view(), gpu2d::Rect{source.x, source.y, source.width, wholeSource},
                 gpu2d::Rect{place.x, place.y, place.width, whole}, tint);
    const auto width = static_cast<float>(picture.width());
    const auto height = static_cast<float>(picture.height());
    const auto corner = [&](float across, float down, std::uint8_t alpha) {
        return gpu2d::Vertex{.x = place.x + place.width * across,
                             .y = place.y + std::lerp(whole, place.height, down),
                             .u = (source.x + source.width * across) / width,
                             .v = (source.y + std::lerp(wholeSource, source.height, down)) / height,
                             .r = tint.r,
                             .g = tint.g,
                             .b = tint.b,
                             .a = alpha};
    };
    const std::array vertices{corner(0.0f, 0.0f, tint.a), corner(1.0f, 0.0f, tint.a),
                              corner(1.0f, 1.0f, 0), corner(0.0f, 1.0f, 0)};
    constexpr std::array<std::uint32_t, 6> indices{0, 1, 2, 0, 2, 3};
    canvas.mesh(picture.view(), vertices, indices);
}

} // namespace

std::string SceneArt::idOf(const Tile& tile) {
    const Paths paths = pathsOf(tile);
    std::string id = paths.wide.string() + "|" + paths.cover.string() + "|" + paths.logo.string();
    if (id.size() == 2 && tile.platform != nullptr) {
        id += std::to_string(tile.platform->strokeFrom) + "," +
              std::to_string(tile.platform->strokeTo);
    }
    return id;
}

SceneArt::Scene SceneArt::sceneOf(const Tile& tile, bool wide) const {
    const Paths paths = pathsOf(tile);
    Scene scene{.id = idOf(tile)};
    scene.wide = wide && !paths.wide.empty();
    if (places_.blurred) {
        scene.ground = load(images_, scene.wide ? paths.wide : paths.cover, "scene backdrop",
                            blurPlace, backdrop);
    } else if (scene.wide) {
        scene.ground = load(images_, paths.wide, "scene wide", places_.art,
                            [place = places_.art](const Bitmap& picture) {
                                return covering(picture, place.width, place.height);
                            });
    } else {
        scene.ground = load(images_, paths.cover, "scene blur", blurPlace, blurred);
        scene.cover = load(images_, paths.cover, "scene cover", places_.cover,
                           [place = places_.cover](const Bitmap& picture) {
                               return within(picture, place.width, place.height);
                           });
    }
    scene.logo = load(images_, paths.logo, "scene logo", places_.logo,
                      [place = places_.logo, light = places_.lightGround,
                       margin = logoMargin()](const Bitmap& picture) {
                          return logoOnBacking(within(trimmed(picture), place.width, place.height),
                                               light, margin);
                      });
    if (paths.cover.empty() && !scene.wide && tile.platform != nullptr) {
        scene.wash = {unpack(tile.platform->strokeFrom), unpack(tile.platform->strokeTo)};
    }
    return scene;
}

void SceneArt::setPlaces(const Places& places) {
    const auto same = [](const Rect& a, const Rect& b) {
        return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
    };
    if (!same(places.art, places_.art) || !same(places.cover, places_.cover) ||
        !same(places.logo, places_.logo) || places.blurred != places_.blurred ||
        places.across != places_.across || places.fadeFrom != places_.fadeFrom ||
        places.lightGround != places_.lightGround) {
        places_ = places;
        stale_ = true;
    }
}

void SceneArt::refresh() {
    stale_ = true;
}

void SceneArt::follow(const Tile* focused, const std::array<const Tile*, 2>& beside,
                      Clock::time_point now) {
    const std::string id = focused == nullptr ? std::string{} : idOf(*focused);
    if (id != wanted_.id || stale_) {
        if (id != wanted_.id) {
            wantedAt_ = now;
        }
        wanted_ = focused == nullptr ? Scene{} : sceneOf(*focused);
        if (stale_) {
            beside_ = {};
            stale_ = false;
        }
    }
    // A picture that cannot be read leaves the cover to stand for it.
    if (wanted_.wide && wanted_.ground.state() == gpu2d::ImageState::Failed && focused != nullptr) {
        wanted_ = sceneOf(*focused, false);
    }
    if (!wanted_.pending()) {
        for (std::size_t i = 0; i < beside.size(); ++i) {
            const std::string next = beside[i] == nullptr ? std::string{} : idOf(*beside[i]);
            if (next != beside_[i].id) {
                beside_[i] = beside[i] == nullptr ? Scene{} : sceneOf(*beside[i]);
            }
        }
        if (wanted_.id == shown_.id) {
            // The same picture, decoded for another size.
            shown_ = wanted_;
        } else if (now - wantedAt_ >= GameTint::rest) {
            show(now);
        }
    }
    if (!moving(now)) {
        before_ = Scene{};
    }
}

void SceneArt::show(Clock::time_point now) {
    before_ = std::move(shown_);
    shown_ = wanted_;
    shownAt_ = now;
}

void SceneArt::settle() {
    before_ = Scene{};
    shown_ = wanted_;
    shownAt_ = {};
}

float SceneArt::faded(Clock::time_point now) const noexcept {
    const float t =
        std::chrono::duration<float>(now - shownAt_) / std::chrono::duration<float>(GameTint::fade);
    return std::clamp(t, 0.0f, 1.0f);
}

bool SceneArt::moving(Clock::time_point now) const noexcept {
    return faded(now) < 1.0f;
}

int SceneArt::logoMargin() const noexcept {
    return static_cast<int>(std::lround(places_.logo.height * logoMarginShare));
}

const gpu2d::Texture* SceneArt::logo() const noexcept {
    return wanted_.logo.texture();
}

void SceneArt::paintGround(Canvas& canvas, const Scene& scene, float alpha) const {
    const gpu2d::Rect place = onCanvas(places_.art);
    if (const gpu2d::Texture* picture = scene.ground.texture()) {
        const Colour tint = withAlpha(scene.wide || places_.blurred ? white : blurTint, alpha);
        const gpu2d::Rect source = cropOf(*picture, places_.art, places_.across);
        if (places_.fadeFrom < 1.0f) {
            imageFading(canvas, *picture, source, place, places_.fadeFrom, tint);
        } else {
            canvas.image(picture->view(), source, place, tint);
        }
    } else if (scene.wash && places_.fadeFrom >= 1.0f) {
        canvas.fillRoundRect(
            place, 0.0f,
            gpu2d::Gradient::across(place, withAlpha(scene.wash->first, alpha * washAlpha),
                                    withAlpha(scene.wash->second, alpha * washAlpha)));
    }
}

void SceneArt::paintCover(Canvas& canvas, const Scene& scene, float alpha, float radius) const {
    const gpu2d::Texture* cover = scene.cover.texture();
    if (cover == nullptr || places_.cover.height <= 0.0f) {
        return;
    }
    const float by = std::min({share(places_.cover.width, cover->width()),
                               share(places_.cover.height, cover->height()), mostEnlarged});
    const float width = static_cast<float>(cover->width()) * by;
    const float height = static_cast<float>(cover->height()) * by;
    const RoundRect at{Rect{places_.cover.centreX() - width * 0.5f,
                            places_.cover.centreY() - height * 0.5f, width, height},
                       radius};
    fillSoft(canvas, at.grown(radius * 0.25f), radius * 2.0f, [alpha](Point, float) {
        return withAlpha(black, alpha * 0.4f);
    });
    drawTextureRound(canvas, at, cover->view(), wholeOf(*cover), withAlpha(white, alpha));
}

void SceneArt::paintGround(Canvas& canvas, float alpha, Clock::time_point now) const {
    const float t = faded(now);
    if (t < 1.0f) {
        // Under a picture coming in the last one stays, so the ground does not flash through.
        paintGround(canvas, before_,
                    shown_.ground.texture() != nullptr ? alpha : alpha * (1.0f - t));
    }
    paintGround(canvas, shown_, alpha * t);
}

void SceneArt::paintCover(Canvas& canvas, float alpha, float radius, Clock::time_point now) const {
    const float t = faded(now);
    if (t < 1.0f) {
        paintCover(canvas, before_, alpha * (1.0f - t), radius);
    }
    paintCover(canvas, shown_, alpha * t, radius);
}

} // namespace opensu::ui
