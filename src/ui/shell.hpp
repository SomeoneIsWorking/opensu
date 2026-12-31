// ui — the drawn shell.
//
// Composes what the window shows: the interface toolkit's navigator, whose root is Home and whose
// screens open over it, the home grid's tiles, the chrome around them (the top bar, the dock, the
// docked keyboard and the mapping editor, each a chrome screen of the navigator), the HUD's hints
// and toasts, the volume display and the chord list. It lays them out each tick and draws them in
// two passes, so the dock's glass blurs the scene under it.
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL_gpu.h>

#include "gpu2d/image_loader.hpp"
#include "gpu2d/render_target.hpp"
#include "gpu2d/surface.hpp"
#include "gpu2d/texture.hpp"

#include "chord_hint.hpp"
#include "chord_hint_painter.hpp"
#include "config/config.hpp"
#include "config/cover_behind.hpp"
#include "config/interface_style.hpp"
#include "console_art.hpp"
#include "corner_hints.hpp"
#include "corner_hints_chrome.hpp"
#include "edge_guide_chrome.hpp"
#include "game_tint.hpp"
#include "home_dock.hpp"
#include "home_grid.hpp"
#include "home_style.hpp"
#include "hud.hpp"
#include "input/chord_set.hpp"
#include "input/prompts.hpp"
#include "interface_text.hpp"
#include "keyboard_chrome.hpp"
#include "library/sections.hpp"
#include "mapping_chrome.hpp"
#include "mapping_page.hpp"
#include "notice.hpp"
#include "notice_painter.hpp"
#include "observe/observable.hpp"
#include "on_screen_keyboard.hpp"
#include "paint.hpp"
#include "screen_stack.hpp"
#include "shelf_tiles.hpp"
#include "showcase.hpp"
#include "split.hpp"
#include "stream_meter_painter.hpp"
#include "theme/interface_theme.hpp"
#include "top_bar_chrome.hpp"
#include "touch_keyboard.hpp"
#include "vector_icon.hpp"
#include "volume_osd.hpp"
#include "volume_osd_painter.hpp"
#include "wall.hpp"

namespace opensu::ui {

/// How a picture smaller than its place is enlarged to it.
struct PictureScaling {
    /// The filter; without one, AMD FSR.
    std::optional<gpu2d::Filter> filter;
    /// FSR's sharpening in stops below its strongest, 0 to 2.
    float sharpenStops{0.0F};
    /// Only in whole steps, centred in its place.
    bool wholeSteps{false};
};

class Shell {
  public:
    using Clock = std::chrono::steady_clock;

    /// `assetsDir` holds the face and the icons the shell draws.
    Shell(int width, int height, config::HomeMode mode, const std::filesystem::path& assetsDir);

    Shell(const Shell&) = delete;
    Shell& operator=(const Shell&) = delete;
    Shell(Shell&&) = delete;
    Shell& operator=(Shell&&) = delete;
    ~Shell() = default;

    /// Reports a new window size and re-flows the grid.
    void setSize(int width, int height);

    /// Asks for the artwork near the canvas and lands up to `bytes` of decoded
    /// images (the grid's, the screens' pictures and the icons) as textures. Once a frame, drawn
    /// or not.
    void loadArtwork(std::size_t bytes = uploadBytesPerFrame);
    /// Asks for the artwork near the canvas and waits until every image asked for has landed; for a
    /// still render.
    void loadArtworkNow();
    /// Waits for the icons the last draw asked for and lands them; true when there were any, so
    /// a still frame is drawn again with them.
    bool settleIcons();

    /// Draws on `device` from here on: loads the face and makes every texture there. Once, when
    /// the window is up; throws gpu2d::GpuError when no face loads.
    void attach(SDL_GPUDevice& device);

    /// Pixels landed as textures per frame (at least one image), so a screenful of new covers
    /// spreads over a few frames.
    static constexpr std::size_t uploadBytesPerFrame = std::size_t{4} << 20U;

    /// Makes `tab` the one shown, which sets its grid and where the dock stands. The shelf is
    /// the caller's to replace after. `revealDock` slides the dock in for a moment (iiSU
    /// `jk2.java:937`), as an L1 or R1 press does.
    void setSection(const library::Tab& tab, bool revealDock);
    /// The dock's tabs, in order.
    void setTabs(std::vector<DockTab> tabs);
    /// The player's interface size: a dp is `factor` of the display's (`setDisplayDp`).
    void setUiScale(float factor);
    /// Pixels per dp of the display the window is on (`display::DisplayScale`).
    void setDisplayDp(float displayDp);
    /// Draws everything in `tokens` from now on: the toolkit's screens, the chrome, the tiles and
    /// the face. Unchanged tokens change nothing.
    void setTheme(std::shared_ptr<const theme::InterfaceTheme> tokens);
    [[nodiscard]] const theme::InterfaceTheme& theme() const noexcept {
        return *theme_;
    }
    /// Whether the ground and the accent take the colours of the focused game's art.
    void setGameColours(bool follows);
    /// What stands behind covers of another shape than their tile, in every style.
    void setCoverBehind(config::CoverBehind behind);
    /// Pixels in from each window edge the interface keeps clear of: a display cutout, rounded
    /// corners. The ground and backdrops still fill the window.
    void setSafeArea(const gpu2d::ui::Insets& safe);
    /// The on-screen keyboard every field and game opens with from now on, on a system in `system`.
    void setKeyboard(const input::KeyboardChoice& choice, input::KeyboardLanguage system) noexcept {
        keyboard_.setStyle(choice.style);
        keyboard_.setSize(choice.size);
        keyboard_.setLanguage(choice.language, system);
        keyboard_.setSeeThrough(choice.seeThrough);
        touchKeyboard_.setChoice(choice, system);
    }
    /// Whether prompts draw A, B, X and Y as where they sit on the pad.
    void setFacePositions(bool positions) noexcept {
        prompts_.facePositions = positions;
    }
    /// What the next `draw` would draw, as of the last `tick`: two frames that print alike draw
    /// alike, so the frame loop leaves a frame that prints as the last one undrawn.
    [[nodiscard]] std::uint64_t framePrint(std::uint64_t chrome) const;
    /// The part of `framePrint` that is not the game's picture and what lies over it, so that a new
    /// picture alone prints the rest no second time.
    [[nodiscard]] std::uint64_t chromePrint() const;
    /// Shows the volume display with `level`.
    void showVolume(const VolumeLevel& level) {
        volumeOsd_.show(level, now_);
    }
    /// Shows `notice` after those already up.
    void showNotice(Notice notice) {
        notices_.add(std::move(notice));
    }
    /// Takes away what is shown or waiting about `subject`.
    void dropNotice(std::string_view subject) {
        notices_.drop(subject);
    }
    /// Whether a notice is drawn or waits to be.
    [[nodiscard]] bool noticeVisible() const noexcept {
        return notices_.visible(now_);
    }
    [[nodiscard]] const VolumeOsd& volumeOsd() const noexcept {
        return volumeOsd_;
    }
    /// Shows the chords of `modifier`, held long, or hides them for nothing.
    void followChordHint(std::optional<gamepad::Button> modifier, input::BackNames back) {
        chordHint_.follow(modifier, chords_, back, now_);
    }
    [[nodiscard]] const ChordHint& chordHint() const noexcept {
        return chordHint_;
    }
    /// Whether the chord list is drawn, fading out included.
    [[nodiscard]] bool chordHintVisible() const noexcept {
        return chordHint_.visible(now_);
    }

    /// The interface toolkit's screens: Home at the bottom, then the Guide menu, Settings, a
    /// game's details, the tile menu and what opens over them.
    [[nodiscard]] ScreenStack& screens() noexcept {
        return screens_;
    }
    [[nodiscard]] const ScreenStack& screens() const noexcept {
        return screens_;
    }
    /// The home screen's style: its focus and what stands under it.
    [[nodiscard]] HomeStyle& home() noexcept {
        return *home_;
    }
    [[nodiscard]] const HomeStyle& home() const noexcept {
        return *home_;
    }
    /// Shows the home screen in `style`; true when it was another. The shelf is the caller's to
    /// replace after, as a style can show it in rows.
    bool setStyle(config::InterfaceStyle style);
    /// The style shown, to watch.
    [[nodiscard]] const observe::Observable<config::InterfaceStyle>& style() const noexcept {
        return style_;
    }
    /// Whether the shell's own bars show: not where the home screen's style draws its own and no
    /// page covers it.
    [[nodiscard]] bool showsBars() const {
        return !home_->drawsBars() || screens_.navigator().pagesVisible() || gameInView();
    }
    /// How large the tiles are in the styles that take it, on iiSU's icon size scale.
    void setIconSize(int level);
    /// iiSU's style, for the layouts it has.
    [[nodiscard]] HomeGrid& grid() noexcept {
        return grid_;
    }
    /// Split's page, for what it asks about its game.
    [[nodiscard]] Split& split() noexcept {
        return split_;
    }
    /// Home's tiles and their art.
    [[nodiscard]] ShelfTiles& shelf() noexcept {
        return shelf_;
    }
    [[nodiscard]] const ShelfTiles& shelf() const noexcept {
        return shelf_;
    }
    /// Replaces the shelf, focuses tile `focus` and plays the entrance.
    void setShelf(library::RowedShelf shelf, std::size_t focus);
    /// Replaces the shelf in place: the focused tile keeps the focus, or its slot when it went.
    void updateShelf(library::RowedShelf shelf);
    /// Shows `theme`'s console art for `systems` on the tiles, or none when `theme` is null.
    void useConsoleArt(std::shared_ptr<const artwork::ConsoleTheme> theme,
                       const std::vector<std::string>& systems);
    /// The games near the canvas whose artwork is downloading or queued, for the fetcher to do
    /// first.
    [[nodiscard]] std::vector<std::string> downloadingOnScreen() const {
        return shelf_.downloading(home().tilesSeen());
    }
    /// The games whose wide art the home screen wants first; none in a style without any.
    [[nodiscard]] std::vector<std::string> wideArtWanted() const;
    /// Pictures near the canvas still on their way.
    [[nodiscard]] std::size_t artworkPending() const {
        return shelf_.artworkPending(home().artWindow()) + consoleArt_.pending();
    }
    [[nodiscard]] TopBarChrome& topBar() noexcept {
        return topBar_;
    }
    [[nodiscard]] CornerHintsChrome& cornerHints() noexcept {
        return cornerHints_;
    }
    [[nodiscard]] HomeDock& dock() noexcept {
        return dock_;
    }
    [[nodiscard]] KeyboardChrome& keyboardChrome() noexcept {
        return keyboardChrome_;
    }
    [[nodiscard]] MappingChrome& mappingChrome() noexcept {
        return mappingChrome_;
    }
    /// The button a swipe in from the left edge shows.
    [[nodiscard]] EdgeGuideChrome& edgeGuide() noexcept {
        return edgeGuide_;
    }
    /// The on-screen keyboard docked along the bottom edge, which types into the focused field
    /// and takes the place of the nav dock and the corner hints while it is up.
    [[nodiscard]] OnScreenKeyboard& keyboard() noexcept {
        return keyboard_;
    }
    /// Its form for fingers over a game.
    [[nodiscard]] TouchKeyboard& touchKeyboard() noexcept {
        return touchKeyboard_;
    }
    [[nodiscard]] const OnScreenKeyboard& keyboard() const noexcept {
        return keyboard_;
    }

    /// Which device the prompts name. The caller feeds it; the painters read it.
    [[nodiscard]] input::LastDevice& inputDevice() noexcept {
        return prompts_.device;
    }
    [[nodiscard]] const input::LastDevice& inputDevice() const noexcept {
        return prompts_.device;
    }
    /// The face codes are drawn in, whatever the theme's is.
    [[nodiscard]] gpu2d::ui::Typesetter& codeText() noexcept {
        return codeText_;
    }
    /// The shortcut table the prompts name keys from; the app rebinds it.
    [[nodiscard]] input::Shortcuts& shortcuts() noexcept {
        return prompts_.shortcuts;
    }
    /// The chords in force: the shortcut table's and the running game's.
    [[nodiscard]] input::ChordSet& chords() noexcept {
        return chords_;
    }
    /// The button mapping editor, a card over the details page or the Settings screen.
    [[nodiscard]] MappingPage& mappingPage() noexcept {
        return mapping_;
    }
    [[nodiscard]] const MappingPage& mappingPage() const noexcept {
        return mapping_;
    }

    /// Advances motion and the toast to `now` and lays the navigator and its chrome out.
    void tick(Clock::time_point now);

    /// Advances past every one-shot motion, for a still frame.
    void settle();

    /// Records one frame into `target` on `canvas`: the home screen, or while a game is in view,
    /// only the Guide menus and the pages they open, over a transparent frame or, while the shell
    /// is what the compositor shows instead of the game, over the ground. The caller submits it.
    void draw(Canvas& canvas, const gpu2d::Surface& target);

    /// Whether a game is running, which turns the home screen into the in-game overlay. A game
    /// starts with its picture in view.
    void setInGame(bool inGame) noexcept {
        inGame_ = inGame;
        libraryOverGame_ = false;
    }
    [[nodiscard]] bool inGame() const noexcept {
        return inGame_;
    }
    /// Whether the home screen covers the running game, which keeps running behind it.
    void setLibraryOverGame(bool over) noexcept {
        libraryOverGame_ = inGame_ && over;
    }
    [[nodiscard]] bool libraryOverGame() const noexcept {
        return libraryOverGame_;
    }
    /// Whether the running game is what shows: in a game, with the library not over it.
    [[nodiscard]] bool gameInView() const noexcept {
        return inGame_ && !libraryOverGame_;
    }
    /// Whether the running game has no window and the compositor shows the shell in its place.
    void setStandsIn(bool standsIn) noexcept {
        standsIn_ = standsIn;
    }
    /// Whether a running game is drawn below the window, by a compositor, so the shell leaves the
    /// window see-through over it. Otherwise only the desktop is there, and every pixel is opaque.
    void setGameBelow(bool below) noexcept {
        gameBelow_ = below;
    }
    /// Whether the picture has the screen outside a game, as Steam's page on the stage does: only
    /// it and the toast are drawn.
    void setPictureInFront(bool inFront) noexcept {
        pictureInFront_ = inFront;
    }
    /// The picture of a game another openSU runs, shown whole under the in-game overlay in
    /// place of the ground; nothing for none. `revision` is another number whenever the texture's
    /// contents are. Its owner keeps it alive until the frame is submitted.
    void setPicture(std::optional<gpu2d::TextureView> picture, std::uint64_t revision) noexcept {
        picture_ = picture;
        pictureRevision_ = revision;
    }

    /// The picture's shape, width over height, 0 for its own, and how it is enlarged.
    void setPictureShape(float shape, PictureScaling scaling) noexcept {
        pictureShape_ = shape;
        pictureScaling_ = scaling;
    }
    /// How much of the target's bottom the picture stays out of, for controls under it.
    void setPictureBand(int band) noexcept {
        pictureBand_ = band;
    }

    /// An on-screen pad the size of the target, over the picture; nothing for none. `revision` as
    /// `setPicture`'s. Its owner keeps it alive until the frame is submitted.
    void setPictureControls(std::optional<gpu2d::TextureView> controls,
                            std::uint64_t revision) noexcept {
        pictureControls_ = controls;
        controlsRevision_ = revision;
    }

    /// Where the pad points over the picture, across and down it from 0 to 1, drawn as an arrow
    /// (the browser's pointer, which the picture does not show); nothing for none.
    void setPicturePointer(std::optional<Point> share) noexcept {
        picturePointer_ = share;
    }

    /// The remote stream's meter over its picture: the last reading, the line written again only
    /// when it changed; nothing hides it.
    void setStreamMeter(const std::optional<stream::StreamReading>& reading);

    [[nodiscard]] const std::string& status() const noexcept {
        return hud_.status();
    }
    [[nodiscard]] const std::string& toast() const noexcept {
        return hud_.toast();
    }
    [[nodiscard]] bool toastIsError() const noexcept {
        return hud_.toastIsError();
    }

    void setStatus(std::string text) {
        hud_.setStatus(std::move(text));
    }
    void setClock(std::string text) {
        hud_.setClock(std::move(text));
    }
    /// The date a theme's clock bar shows under the time.
    void setDate(std::string text) {
        hud_.setDate(std::move(text));
    }
    void setToast(std::string text, bool isError = false) {
        hud_.setToast(std::move(text), isError, now_);
    }
    void setLaunchers(std::vector<LauncherBadge> launchers) {
        hud_.setLaunchers(std::move(launchers));
    }
    void setHints(const HintContext& hints) noexcept {
        hud_.setHints(hints);
    }
    void setTouchButtons(Hud::TouchButtons buttons) {
        // A finger's prompts are taller.
        const float room = hud_.bottomInset();
        hud_.setTouchButtons(buttons);
        if (hud_.bottomInset() != room) {
            frameGrid();
        }
        home().setTouch({.touching = buttons.menu || buttons.prompts, .back = buttons.back});
    }
    void setTitle(std::string title) {
        hud_.setTitle(std::move(title));
    }
    /// The breadcrumb trail the top bar shows.
    void setTrail(Trail trail) {
        home().setTrail(trail);
        hud_.setTrail(std::move(trail));
    }
    void setBattery(std::optional<device::BatteryStatus> battery) noexcept {
        hud_.setBattery(battery);
    }

  private:
    /// Pixels per dp.
    [[nodiscard]] float dp() const noexcept;
    [[nodiscard]] Hud::Size hudSize() const noexcept;
    /// Logs what failed to load among `uploads`.
    void land(const gpu2d::ImageUploads& uploads);
    /// Reads the focused tile's colours and draws everything but the tiles in the palette they
    /// give, while it changes.
    void tint();
    /// Hands the palette in force to what is drawn in it.
    void recolour();
    /// Asks the image loader for the tiles' and the consoles' art near the canvas.
    void requestArtwork();
    /// Gives the home screen the window and the room the chrome keeps.
    void frameGrid();
    /// The volume display, while shown or fading out, over the shell or a game.
    void drawVolume(Canvas& canvas, Point size);
    /// The notice up.
    /// Over the button hints when they are `hinted` there.
    void drawNotice(Canvas& canvas, Point size, bool hinted);
    /// The held modifier's chords, while shown or fading out.
    void drawChordHint(Canvas& canvas, Point size);
    /// A remote game's picture over black, whole and centred, and the pad's pointer over it.
    void drawPicture(Canvas& canvas, const gpu2d::TextureView& picture,
                     const gpu2d::Surface& target);
    /// The scene's target, as big as the window.
    [[nodiscard]] gpu2d::RenderTarget& sceneTarget();
    [[nodiscard]] SDL_GPUDevice& device() const;

    /// Before every owner that asks it for images.
    gpu2d::ImageLoader images_;
    /// Before the painters that draw with it.
    InterfaceText text_;
    InterfaceText codeText_;
    IconAtlas icons_;
    /// Before the painters that read it.
    input::Prompts prompts_;
    input::ChordSet chords_{prompts_.shortcuts};
    /// The interface theme everything is drawn in; the tokens' defaults until one is set.
    std::shared_ptr<const theme::InterfaceTheme> theme_{
        std::make_shared<const theme::InterfaceTheme>()};
    /// `theme_` with its palette in the focused game's colours: what the screens are drawn in.
    theme::InterfaceTheme tinted_{*theme_};
    GameTint tint_;
    [[nodiscard]] theme::GameColourUse gameColourUse() const noexcept;
    bool gameColours_{false};
    config::CoverBehind coverBehind_{config::CoverBehind::Plain};
    float uiScale_{1.0f};
    float displayDp_{1.0f};
    gpu2d::ui::Insets safe_;
    VolumeOsd volumeOsd_;
    Notices notices_;
    ChordHint chordHint_;
    /// Before the screens, whose prompts give way to it.
    OnScreenKeyboard keyboard_;
    ConsoleArt consoleArt_{icons_, images_};
    TouchKeyboard touchKeyboard_;
    ScreenStack screens_{prompts_, text_, keyboard_, images_, icons_, consoleArt_};
    /// The notice's picture, which outlives the screens' over a game.
    ScreenImages noticeImages_{images_, icons_};
    MappingPage mapping_;
    ScriptArt scriptArt_;
    Hud hud_{prompts_, text_, icons_, scriptArt_};
    ShelfTiles shelf_{images_};
    HomeGrid grid_;
    Showcase showcase_{shelf_, text_, icons_, consoleArt_, images_, scriptArt_, prompts_};
    Wall wall_{shelf_, text_, icons_, consoleArt_, images_};
    Split split_{shelf_, text_, icons_, consoleArt_, images_};
    /// The style in force: one of those above.
    HomeStyle* home_{&grid_};
    observe::Observable<config::InterfaceStyle> style_{config::InterfaceStyle::Tiles};
    HomeDock dock_{prompts_, text_, icons_};
    /// The tabs, for a style that comes in force.
    std::vector<DockTab> tabs_;
    TopBarChrome topBar_{hud_};
    CornerHintsChrome cornerHints_{hud_};
    KeyboardChrome keyboardChrome_{keyboard_, touchKeyboard_, prompts_, text_};
    MappingChrome mappingChrome_{mapping_, prompts_, text_, icons_};
    EdgeGuideChrome edgeGuide_;

    Clock::time_point now_{Clock::now()};

    VolumeOsdPainter volumeOsdPainter_{text_};
    ChordHintPainter chordHintPainter_{prompts_, text_};
    NoticePainter noticePainter_{noticeImages_, text_};
    StreamMeterPainter streamMeterPainter_{text_};
    /// What the game's picture and what lies over it are drawn from.
    void printPicture(gpu2d::Fingerprint& out) const;

    std::optional<StreamMeterLine> streamMeter_;
    /// The frame up to the dock, which the dock's glass blurs.
    std::optional<gpu2d::RenderTarget> scene_;
    SDL_GPUDevice* device_{};

    int width_{};
    int height_{};
    bool inGame_{false};
    bool libraryOverGame_{false};
    bool standsIn_{false};
    bool gameBelow_{true};
    bool pictureInFront_{false};
    std::optional<gpu2d::TextureView> picture_;
    std::uint64_t pictureRevision_{0};
    int pictureBand_{0};
    float pictureShape_{0.0F};
    PictureScaling pictureScaling_;
    std::optional<gpu2d::TextureView> pictureControls_;
    std::uint64_t controlsRevision_{0};
    std::optional<Point> picturePointer_;
};

} // namespace opensu::ui
