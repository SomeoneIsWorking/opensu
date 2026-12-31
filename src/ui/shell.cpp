#include "shell.hpp"

#include <algorithm>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <variant>

#include "display/letterbox.hpp"
#include "lucent/log.h"

namespace opensu::ui {

Shell::Shell(int width, int height, config::HomeMode mode, const std::filesystem::path& assetsDir)
    : text_{assetsDir}, codeText_{assetsDir, codeFace}, icons_{assetsDir, images_},
      grid_{mode, shelf_, text_, icons_, consoleArt_}, width_{width}, height_{height} {
    hud_.setSize(hudSize());
    frameGrid();
    // The pointer reaches the last added first: the keyboard, the mapping editor, the dock, the
    // corner prompts, the top bar.
    gpu2d::ui::Navigator& navigator = screens_.navigator();
    navigator.addChrome(topBar_);
    navigator.addChrome(cornerHints_);
    navigator.addChrome(dock_);
    navigator.addChrome(mappingChrome_);
    navigator.addChrome(keyboardChrome_);
    navigator.addChrome(edgeGuide_);
}

void Shell::attach(SDL_GPUDevice& device) {
    text_.load(device);
    codeText_.load(device);
    device_ = &device;
}

SDL_GPUDevice& Shell::device() const {
    if (device_ == nullptr) {
        throw std::logic_error{"the shell drew before it was attached to a device"};
    }
    return *device_;
}

float Shell::dp() const noexcept {
    return displayDp_ * uiScale_;
}

Hud::Size Shell::hudSize() const noexcept {
    return Hud::Size{
        .width = width_, .height = height_, .dp = dp(), .displayDp = displayDp_, .safe = safe_};
}

void Shell::setDisplayDp(float displayDp) {
    if (displayDp != displayDp_) {
        displayDp_ = displayDp;
        hud_.setSize(hudSize());
        frameGrid();
    }
}

void Shell::setSafeArea(const gpu2d::ui::Insets& safe) {
    if (safe.left != safe_.left || safe.top != safe_.top || safe.right != safe_.right ||
        safe.bottom != safe_.bottom) {
        safe_ = safe;
        hud_.setSize(hudSize());
        frameGrid();
    }
}

void Shell::setTheme(std::shared_ptr<const theme::InterfaceTheme> tokens) {
    if (*tokens == *theme_) {
        return;
    }
    theme_ = std::move(tokens);
    text_.useFace(theme_->type.face);
    scriptArt_.setTheme(*theme_);
    hud_.setTheme(*theme_);
    home().setTheme(*theme_);
    tinted_ = *theme_;
    tint_.setTheme(theme_->palette, gameColourUse());
    recolour();
    hud_.setSize(hudSize());
    frameGrid();
}

theme::GameColourUse Shell::gameColourUse() const noexcept {
    return gameColours_ ? theme_->gameColours : theme::GameColourUse::None;
}

void Shell::setGameColours(bool follows) {
    if (follows != gameColours_) {
        gameColours_ = follows;
        tint_.setTheme(theme_->palette, gameColourUse());
        recolour();
    }
}

void Shell::setCoverBehind(config::CoverBehind behind) {
    if (behind == coverBehind_) {
        return;
    }
    coverBehind_ = behind;
    for (HomeStyle* style :
         std::initializer_list<HomeStyle*>{&grid_, &showcase_, &wall_, &split_}) {
        style->setCoverBehind(behind);
    }
}

bool Shell::setStyle(config::InterfaceStyle style) {
    HomeStyle* next = &grid_;
    if (style == config::InterfaceStyle::Showcase) {
        next = &showcase_;
    } else if (style == config::InterfaceStyle::Wall) {
        next = &wall_;
    } else if (style == config::InterfaceStyle::Split) {
        next = &split_;
    }
    if (next == home_) {
        return false;
    }
    home_ = next;
    home().setTheme(*theme_);
    home().recolour(tinted_.palette);
    home().setSection(dock_.section());
    home().setTabs(tabs_);
    frameGrid();
    style_.set(style);
    return true;
}

void Shell::setIconSize(int level) {
    if (grid_.iconSize() != level) {
        grid_.setIconSize(level);
    }
    wall_.setIconSize(level);
    showcase_.setIconSize(level);
}

void Shell::recolour() {
    tinted_.palette = tint_.palette();
    home().recolour(tinted_.palette);
    hud_.recolour(tinted_.palette);
    keyboardChrome_.setPalette(tinted_.palette);
    mappingChrome_.setPalette(tinted_.palette);
    volumeOsdPainter_.setPalette(tinted_.palette);
    chordHintPainter_.setPalette(tinted_.palette);
    noticePainter_.setPalette(tinted_.palette);
}

void Shell::tint() {
    const Tile* focused = home().focusedTile();
    // Art on its way keeps the colours there are, rather than going by way of the theme's.
    if (focused == nullptr || !(focused->artLoading() || focused->awaitingArt())) {
        const std::optional<gpu2d::image::Swatch> swatch =
            focused == nullptr ? std::nullopt : focused->swatch();
        tint_.follow(swatch ? std::optional{theme::GameColours{tokenOf(swatch->first),
                                                               tokenOf(swatch->second)}}
                            : std::nullopt,
                     now_);
    }
    if (tint_.step(now_)) {
        recolour();
    }
}

void Shell::frameGrid() {
    const Density density{.dp = dp(), .display = displayDp_};
    const gpu2d::ui::Theme theme = interfaceTheme(density, *theme_);
    home().setFrame(HomeStyle::Frame{.width = width_,
                                     .height = height_,
                                     .dp = density.dp,
                                     .topInset = hud_.topInset(),
                                     .bottomInset = hud_.bottomInset(),
                                     .leftInset = safe_.left,
                                     .rightInset = safe_.right,
                                     .safeTop = safe_.top,
                                     .safeBottom = safe_.bottom,
                                     .slop = theme.px(theme.spacing.touchSlop),
                                     .flingSeconds = theme.motion.fling / 1000.0f,
                                     .fingerDp = fingerDp(density),
                                     .rowText = theme.px(theme.type.body)});
}

void Shell::setSize(int width, int height) {
    width_ = width;
    height_ = height;
    hud_.setSize(hudSize());
    frameGrid();
}

void Shell::setUiScale(float factor) {
    if (factor != uiScale_) {
        uiScale_ = factor;
        hud_.setSize(hudSize());
        frameGrid();
    }
}

void Shell::setShelf(library::RowedShelf shelf, std::size_t focus) {
    shelf_.set(std::move(shelf));
    home().shelfSet(focus);
}

void Shell::updateShelf(library::RowedShelf shelf) {
    const bool first = shelf_.tiles().empty() && !shelf.items.empty();
    const std::size_t focus = shelf_.update(std::move(shelf), home().focusIndex());
    home().shelfUpdated(focus, first);
}

std::vector<std::string> Shell::wideArtWanted() const {
    std::vector<std::string> games;
    for (const std::size_t index : home().wideArtWanted()) {
        if (const auto* game = std::get_if<library::Game>(&shelf_.tiles()[index].item)) {
            games.push_back(game->id);
        }
    }
    return games;
}

void Shell::useConsoleArt(std::shared_ptr<const artwork::ConsoleTheme> theme,
                          const std::vector<std::string>& systems) {
    consoleArt_.use(std::move(theme), systems);
    home().picturesLanded();
}

void Shell::requestArtwork() {
    consoleArt_.request();
    shelf_.requestArtwork(home().artWindow());
}

void Shell::loadArtwork(std::size_t bytes) {
    requestArtwork();
    land(images_.upload(device(), bytes));
}

void Shell::loadArtworkNow() {
    requestArtwork();
    images_.waitAll();
    land(images_.upload(device(), std::numeric_limits<std::size_t>::max()));
}

bool Shell::settleIcons() {
    if (!icons_.pending()) {
        return false;
    }
    icons_.wait();
    land(images_.upload(device(), std::numeric_limits<std::size_t>::max()));
    return true;
}

void Shell::land(const gpu2d::ImageUploads& uploads) {
    if (uploads.textures > 0) {
        home().picturesLanded();
    }
    for (const gpu2d::ImageFailure& failure : uploads.failures) {
        lucent::warn("ui", "image {} unreadable: {}", failure.key, failure.error);
    }
}

void Shell::setSection(const library::Tab& tab, bool revealDock) {
    home().setSection(tab);
    dock_.setSection(tab, revealDock);
}

void Shell::setTabs(std::vector<DockTab> tabs) {
    std::vector<library::Tab> plain;
    plain.reserve(tabs.size());
    for (const DockTab& each : tabs) {
        plain.push_back(each.tab);
    }
    hud_.setDockItems(itemWidths(plain));
    home().setTabs(tabs);
    tabs_ = tabs;
    dock_.setTabs(std::move(tabs));
}

void Shell::tick(Clock::time_point now) {
    now_ = now;
    home().setStatus({.clock = hud_.clock(), .battery = hud_.battery()});
    home().tick(now);
    tint();
    volumeOsd_.tick(now_);
    notices_.tick(now_);
    if (notices_.visible(now_)) {
        noticeImages_.want(notices_.shown().picture);
    } else {
        noticeImages_.clear();
    }
    hud_.tick(now);
    if (std::string fault = scriptArt_.takeFault(); !fault.empty()) {
        setToast(std::move(fault), true);
    }
    const gpu2d::ui::Navigator& navigator = screens_.navigator();
    const auto width = static_cast<float>(width_);
    const auto height = static_cast<float>(height_);
    const ChromeFrame frame{width, height, dp(), now_};
    const float finger = fingerDp(Density{.dp = dp(), .display = displayDp_});
    keyboardChrome_.setFrame(frame, finger, safe_.bottom);
    mappingChrome_.setFrame(frame);
    edgeGuide_.setFrame(frame, finger, safe_.left);
    const bool pages = navigator.pagesVisible();
    home().showPageControls(!pages);
    dock_.setFrame(
        HomeDock::Frame{.width = width,
                        .height = height - safe_.bottom,
                        .dp = dp(),
                        .now = now_,
                        .shown = !gameInView() && !pages && !keyboard_.isOpen() && showsBars(),
                        .live = !gameInView() && navigator.atRoot() && showsBars() &&
                                !keyboard_.isOpen() && !mapping_.isOpen(),
                        .look = glassLook(theme_->palette)});
    // Overlays stand above the docked keyboard, so the field it types into shows.
    screens_.layout(now_, gpu2d::Rect{0.0f, 0.0f, width, height}, height - keyboardChrome_.top(),
                    Density{.dp = dp(), .display = displayDp_}, tinted_,
                    Chrome{.top = hud_.barHeight(),
                           .width = width - safe_.left - safe_.right,
                           .height = height - safe_.top - safe_.bottom},
                    prompts_.device.touching(), safe_);
}

void Shell::settle() {
    // A style can ask for its focused game's art as it is laid out.
    images_.waitAll();
    land(images_.upload(device(), std::numeric_limits<std::size_t>::max()));
    home().settle();
    tint();
    tint_.settle();
    recolour();
}

gpu2d::RenderTarget& Shell::sceneTarget() {
    if (!scene_ || scene_->width() != width_ || scene_->height() != height_) {
        scene_.emplace(device(), width_, height_);
    }
    return *scene_;
}

void Shell::drawVolume(Canvas& canvas, Point size) {
    if (volumeOsd_.visible(now_)) {
        volumeOsdPainter_.paint(canvas, volumeOsd_.level(), size, dp(), hud_.topInset(),
                                volumeOsd_.look(now_));
    }
}

void Shell::drawNotice(Canvas& canvas, Point size, bool hinted) {
    if (notices_.visible(now_)) {
        gpu2d::ui::Insets clear = safe_;
        if (const std::optional<float> top = hud_.endHintsTop(); hinted && top) {
            clear.bottom = size.y - *top;
        }
        noticePainter_.paint(canvas, notices_.shown(), size, dp(), clear, notices_.look(now_));
    }
}

void Shell::drawChordHint(Canvas& canvas, Point size) {
    if (chordHint_.visible(now_)) {
        chordHintPainter_.paint(canvas, chordHint_, size, dp(), chordHint_.look(now_));
    }
}

void Shell::drawPicture(Canvas& canvas, const gpu2d::TextureView& picture,
                        const gpu2d::Surface& target) {
    constexpr Colour black{0, 0, 0, 255};
    const int width = target.width;
    const int height = target.height;
    canvas.fillRect(gpu2d::Rect{0.0F, 0.0F, static_cast<float>(width), static_cast<float>(height)},
                    black);
    const float own = static_cast<float>(picture.width) / static_cast<float>(picture.height);
    display::Placed placed =
        display::letterboxBetween({.width = width, .height = height}, static_cast<int>(safe_.top),
                                  pictureBand_, pictureShape_ > 0.0F ? pictureShape_ : own);
    if (pictureScaling_.wholeSteps) {
        placed = display::wholeSteps(placed, {.width = picture.width, .height = picture.height});
    }
    const gpu2d::Rect where{static_cast<float>(placed.x), static_cast<float>(placed.y),
                            static_cast<float>(placed.width), static_cast<float>(placed.height)};
    if (pictureScaling_.filter || placed.width <= picture.width) {
        gpu2d::TextureView sampled = picture;
        sampled.filter = pictureScaling_.filter.value_or(gpu2d::Filter::Linear);
        canvas.image(sampled,
                     gpu2d::Rect{0.0F, 0.0F, static_cast<float>(picture.width),
                                 static_cast<float>(picture.height)},
                     where, white);
    } else {
        canvas.upscaled(picture, where, pictureScaling_.sharpenStops);
    }
    if (picturePointer_) {
        constexpr Colour outline{0, 0, 0, 255};
        const Point tip{where.x + (picturePointer_->x * where.width),
                        where.y + (picturePointer_->y * where.height)};
        const float size = 22.0F * dp();
        const float edge = 2.0F * dp();
        canvas.triangle(tip, {tip.x, tip.y + size}, {tip.x + (size * 0.7F), tip.y + (size * 0.7F)},
                        outline);
        canvas.triangle(
            {tip.x + edge, tip.y + (edge * 2.4F)}, {tip.x + edge, tip.y + size - (edge * 2.4F)},
            {tip.x + (size * 0.7F) - (edge * 2.4F), tip.y + (size * 0.7F) - edge}, white);
    }
}

void Shell::setStreamMeter(const std::optional<stream::StreamReading>& reading) {
    if (!reading) {
        streamMeter_.reset();
        return;
    }
    if (!streamMeter_ || streamMeter_->reading != *reading) {
        streamMeter_ = streamMeterLine(*reading);
    }
}

void Shell::printPicture(gpu2d::Fingerprint& out) const {
    const auto texture = [&out](const std::optional<gpu2d::TextureView>& view,
                                std::uint64_t revision) {
        out.add(view.has_value());
        if (view) {
            out.add(view->texture);
            out.add(view->width);
            out.add(view->height);
            out.add(view->filter);
            out.add(revision);
        }
    };
    texture(picture_, pictureRevision_);
    if (!picture_) {
        return;
    }
    out.add(pictureShape_);
    out.add(pictureBand_);
    out.add(pictureScaling_.filter);
    out.add(pictureScaling_.sharpenStops);
    out.add(pictureScaling_.wholeSteps);
    out.add(dp());
    out.add(safe_.left);
    out.add(safe_.top);
    out.add(safe_.right);
    out.add(safe_.bottom);
    texture(pictureControls_, controlsRevision_);
    out.add(picturePointer_.has_value());
    if (picturePointer_) {
        out.add(picturePointer_->x);
        out.add(picturePointer_->y);
    }
    out.add(streamMeter_.has_value());
    if (streamMeter_) {
        out.add(std::string_view{streamMeter_->text});
        out.add(streamMeter_->reading.quality);
    }
}

std::uint64_t Shell::framePrint(std::uint64_t chrome) const {
    gpu2d::Fingerprint out;
    out.add(chrome);
    printPicture(out);
    return out.value();
}

std::uint64_t Shell::chromePrint() const {
    gpu2d::Fingerprint out;
    out.add(width_);
    out.add(height_);
    out.add(inGame_);
    out.add(libraryOverGame_);
    out.add(standsIn_);
    out.add(gameBelow_);
    out.add(pictureInFront_);
    out.add(volumeOsd_.visible(now_));
    out.add(chordHint_.visible(now_));
    out.add(notices_.visible(now_));
    if (volumeOsd_.visible(now_) || notices_.visible(now_) || chordHint_.visible(now_)) {
        out.add(now_);
    }
    hud_.print(out);
    screens_.print(out, now_);
    return out.value();
}

void Shell::draw(Canvas& canvas, const gpu2d::Surface& target) {
    // The previous frame was submitted, so the labels it did not draw can go.
    text_.retire();
    codeText_.retire();
    const Point size{static_cast<float>(target.width), static_cast<float>(target.height)};
    gpu2d::ui::Navigator& navigator = screens_.navigator();
    // Transparent only where a compositor shows the game below; the desktop never shows through.
    const Colour clear{0, 0, 0, static_cast<std::uint8_t>(gameBelow_ ? 0 : 255)};
    if (!inGame_ && pictureInFront_ && picture_) {
        canvas.begin(target, clear);
        drawPicture(canvas, *picture_, target);
        hud_.drawToast(canvas, keyboardChrome_.top());
        return;
    }
    if (gameInView()) {
        // Only the Guide menu and what it opens are drawn; the game shows through everywhere else.
        canvas.begin(target, clear);
        if (picture_) {
            drawPicture(canvas, *picture_, target);
            if (pictureControls_) {
                const gpu2d::Rect whole{0.0F, 0.0F, size.x, size.y};
                canvas.image(*pictureControls_, whole, whole, white);
            }
            if (streamMeter_) {
                streamMeterPainter_.paint(canvas, *streamMeter_,
                                          gpu2d::Rect{safe_.left, safe_.top,
                                                      size.x - safe_.left - safe_.right,
                                                      size.y - safe_.top - safe_.bottom},
                                          dp());
            }
        } else if (standsIn_ || !gameBelow_) {
            hud_.drawGround(canvas);
        }
        screens_.paintPages(canvas);
        // A panel over the game (a game's settings) leaves the top bar out; a page has it.
        if (navigator.pagesVisible()) {
            navigator.paintChrome(canvas, topBar_);
            hud_.drawHints(canvas);
        }
        // The mapping card takes every press while up, so it stands over a panel too.
        screens_.paintOverlays(canvas);
        navigator.paintChrome(canvas, mappingChrome_);
        navigator.paintChrome(canvas, keyboardChrome_);
        drawVolume(canvas, size);
        drawNotice(canvas, size, navigator.pagesVisible());
        drawChordHint(canvas, size);
        navigator.paintChrome(canvas, edgeGuide_);
        hud_.drawToast(canvas, keyboardChrome_.top());
        return;
    }

    // The scene goes to its own target so the dock's glass can blur what is behind it.
    const gpu2d::RenderTarget& scene = sceneTarget();
    canvas.begin(scene.surface(), clear);
    const bool bars = showsBars();
    if (bars) {
        hud_.drawGround(canvas);
        hud_.drawClockBar(canvas);
    }
    screens_.paintPages(canvas);
    if (bars) {
        navigator.paintChrome(canvas, topBar_);
    }
    hud_.drawHints(canvas);

    canvas.begin(target, clear);
    const gpu2d::Rect whole{0.0f, 0.0f, static_cast<float>(scene.width()),
                            static_cast<float>(scene.height())};
    canvas.image(scene.view(gpu2d::Filter::Nearest), whole, whole, white);
    dock_.setScene(&scene);
    navigator.paintChrome(canvas, dock_);
    const float toastFloor = std::min(keyboardChrome_.top(), dock_.top().value_or(size.y));
    screens_.paintOverlays(canvas);
    navigator.paintChrome(canvas, mappingChrome_);
    navigator.paintChrome(canvas, keyboardChrome_);
    drawVolume(canvas, size);
    drawNotice(canvas, size, true);
    drawChordHint(canvas, size);
    navigator.paintChrome(canvas, edgeGuide_);
    hud_.drawToast(canvas, toastFloor);
}

} // namespace opensu::ui
