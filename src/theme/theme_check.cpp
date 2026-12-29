#include "theme_check.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <utility>

#include "contrast.hpp"
#include "game_colours.hpp"
#include "theme_script.hpp"

namespace opensu::theme {
namespace {

/// A window of a handheld, a wide phone, a phone held upright and a large screen.
constexpr std::array stages{Stage{853, 533, 260}, Stage{909, 421, 200}, Stage{360, 800, 330},
                            Stage{2560, 1440, 900}};
/// How far apart the art colours tried are, in each channel.
constexpr int artStep = 51;

struct Pair {
    const char* what;
    Colour words;
    Colour under;
    float least{textContrast};
};

/// Where the words of `palette` do not read on what they stand on.
void addUnreadable(const Palette& palette, const std::string& when,
                   std::vector<std::string>& problems) {
    const Colour fillEnd = palette.focusFillEnd == none ? palette.focusFill : palette.focusFillEnd;
    std::vector<Pair> pairs{
        {"onFocus on focusFill", palette.onFocus, palette.focusFill},
        {"onFocus on focusFillEnd", palette.onFocus, fillEnd},
        {"accentInk on surface", palette.accentInk, palette.surface},
        {"ink on surface", palette.ink, palette.surface},
        {"inkMuted on surface", palette.inkMuted, palette.surface},
        {"ink on ground", palette.ink, palette.ground},
        {"inkMuted on ground", palette.inkMuted, palette.ground},
        {"ink on selected", palette.ink, palette.selected},
        {"onToast on toast", palette.onToast, palette.toast},
        {"onToastError on toastError", palette.onToastError, palette.toastError},
        {"chromeInk on groundTop", palette.chromeInk, palette.groundTop},
        {"chromeInk on groundBottom", palette.chromeInk, palette.groundBottom},
        {"selected on ground", palette.selected, palette.ground, tabContrast},
    };
    if (palette.washStart != none) {
        pairs.push_back({"ink on washStart", palette.ink, palette.washStart});
        pairs.push_back({"ink on washEnd", palette.ink, palette.washEnd});
        pairs.push_back({"inkMuted on washStart", palette.inkMuted, palette.washStart});
        pairs.push_back({"inkMuted on washEnd", palette.inkMuted, palette.washEnd});
        pairs.push_back(
            {"selected on washStart", palette.selected, palette.washStart, tabContrast});
    }
    for (const Pair& pair : pairs) {
        const float found = contrast(pair.words, pair.under);
        if (found < pair.least) {
            problems.push_back(std::string{pair.what} + " has contrast " + std::to_string(found) +
                               ", less than " + std::to_string(pair.least) + when);
        }
    }
}

} // namespace

std::optional<InterfaceTheme> openWhole(const std::filesystem::path& folder, std::string id,
                                        Side side, std::string& error) {
    std::optional<InterfaceTheme> theme = readTheme(folder, std::move(id), side, error);
    if (theme && !theme->script.empty() && !ThemeScript::open(theme->script, error)) {
        error = theme->script.string() + ": " + error;
        return std::nullopt;
    }
    return theme;
}

std::vector<std::string> readingProblems(const InterfaceTheme& theme) {
    std::vector<std::string> problems;
    addUnreadable(theme.palette, {}, problems);
    if (theme.gameColours == GameColourUse::None) {
        return problems;
    }
    // Art of any colour, the pale and the near black included.
    for (int r = 0; r < 256; r += artStep) {
        for (int g = 0; g < 256; g += artStep) {
            for (int b = 0; b < 256; b += artStep) {
                const Colour first{static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g),
                                   static_cast<std::uint8_t>(b), 255};
                const Colour second{first.b, first.r, first.g, 255};
                addUnreadable(theme.gameColours == GameColourUse::Full
                                  ? inGameHue(theme.palette, {first, second})
                                  : inGameColours(theme.palette, {first, second}),
                              " in the colours of " + std::to_string(r) + "," + std::to_string(g) +
                                  "," + std::to_string(b),
                              problems);
            }
        }
    }
    return problems;
}

std::vector<std::string> drawingProblems(const InterfaceTheme& theme) {
    std::vector<std::string> problems;
    if (theme.script.empty()) {
        return problems;
    }
    std::string error;
    const std::unique_ptr<ThemeScript> script = ThemeScript::open(theme.script, error);
    if (!script) {
        problems.push_back(std::string{scriptFile} + ": " + error);
        return problems;
    }
    bool any = false;
    for (std::size_t each = 0; each < scriptLayers.size(); ++each) {
        const auto layer = static_cast<ScriptLayer>(each);
        any = any || script->draws(layer);
        for (Stage stage : stages) {
            stage.dark = theme.side == Side::Dark;
            const std::optional<Drawing> drawing = script->draw(layer, stage, error);
            if (drawing && drawing->empty() != script->draws(layer)) {
                continue;
            }
            problems.push_back(std::string{scriptFile} + "'s " + std::string{scriptLayers[each]} +
                               " at " + std::to_string(static_cast<int>(stage.width)) + " x " +
                               std::to_string(static_cast<int>(stage.height)) + ": " +
                               (drawing ? "draws nothing" : error));
        }
    }
    if (!any) {
        problems.push_back(std::string{scriptFile} + " returns no layer the format knows");
    }
    return problems;
}

std::vector<std::string> problemsOf(const std::filesystem::path& folder) {
    std::vector<std::string> problems;
    for (const Side side : {Side::Light, Side::Dark}) {
        std::string error;
        const std::optional<InterfaceTheme> theme =
            openWhole(folder, folder.filename().string(), side, error);
        if (!theme) {
            return {error};
        }
        std::string where;
        if (theme->side) {
            where = side == Side::Light ? "light: " : "dark: ";
        }
        for (const std::string& problem : readingProblems(*theme)) {
            problems.push_back(where + problem);
        }
        for (const std::string& problem : drawingProblems(*theme)) {
            problems.push_back(where + problem);
        }
        if (!theme->side) {
            break;
        }
    }
    return problems;
}

} // namespace opensu::theme
