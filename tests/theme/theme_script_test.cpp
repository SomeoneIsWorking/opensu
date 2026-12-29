// A theme's script: what it records, what stops it, and that it cannot hang the frame loop.
#include "theme/theme_script.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "../ui/check.hpp"
#include "support/test_main.hpp"
#include "theme/theme_check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu::theme;

void expect(bool condition, const std::string& what) {
    opensu::test::expect(condition, what.c_str());
}

std::unique_ptr<ThemeScript> opened(const std::string& source, std::string& error) {
    const fs::path scratch = fs::path{OPENSU_TEST_SCRATCH} / "theme-script";
    fs::create_directories(scratch);
    const fs::path file = scratch / "theme.lua";
    std::ofstream{file} << source;
    return ThemeScript::open(file, error);
}

void shapesAreRecorded() {
    std::string error;
    const auto script = opened(R"(
        return {edge = function(d)
            d:fill({0, d.rows, d.width, 10, d.width, d.height}, "ground")
            d:line({1, 2, 3, 4}, 1.5, "#FF000080", 0.5)
            d:box(1, 2, 3, 4, 5, "ink", 1, "accent", 0, true)
        end})",
                               error);
    expect(script != nullptr, "it opens: " + error);
    if (!script) {
        return;
    }
    expect(script->draws(ScriptLayer::Edge) && !script->draws(ScriptLayer::Ground),
           "it draws the layers it returns");
    const auto drawing =
        script->draw(ScriptLayer::Edge, {.width = 100, .height = 50, .rows = 30}, error);
    expect(drawing && drawing->size() == 3, "three shapes: " + error);
    if (!drawing || drawing->size() != 3) {
        return;
    }
    const auto& fill = std::get<FilledShape>((*drawing)[0]);
    expect(fill.points.size() == 3 && fill.points[0] == Spot{0, 30} &&
               fill.points[2] == Spot{100, 50} && fill.ink.token == &Palette::ground,
           "a shape stands where the window is, in a palette colour");
    const auto& line = std::get<Line>((*drawing)[1]);
    expect(line.ink.in(Palette{}) == Colour{255, 0, 0, 64}, "a colour of its own, half as strong");
    const auto& box = std::get<Box>((*drawing)[2]);
    expect(box.across && box.to.token == &Palette::accent && box.to.alpha == 0.0f,
           "a box is washed across");
}

void aScriptKnowsTheSide() {
    std::string error;
    const auto script = opened("return {ground = function(d) "
                               "d:box(0, 0, 1, 1, 0, d.dark and '#000000' or '#FFFFFF') end}",
                               error);
    expect(script != nullptr, "it opens: " + error);
    for (const bool dark : {false, true}) {
        const auto drawing = script->draw(ScriptLayer::Ground, {.width = 9, .dark = dark}, error);
        expect(drawing && std::get<Box>(drawing->front()).ink.own.r == (dark ? 0 : 255),
               "d.dark tells the theme's side: " + error);
    }
}

void badScriptsAreRefused() {
    std::string error;
    expect(!opened("return 3", error) && error.find("table") != std::string::npos,
           "no layers: " + error);
    expect(!opened("return {", error), "it does not compile");
    expect(!opened("while true do end", error), "it never ends");
    for (const std::string body :
         {"d:fill({1, 2}, 'ground')", "d:line({1, 2, 3, 4}, 1, 'pink')",
          "d:box(0/0, 1, 1, 1, 0, 'ink')", "d:line({1, 2, 3, {}}, 1, 'ink')", "while true do end",
          "local t = {} while true do t[#t + 1] = {} end",
          "while true do d:box(0, 0, 1, 1, 0, 'ink') end",
          "d:line(setmetatable({}, {__len = function() return 1 << 40 end}), 1, 'ink')",
          "io.open('x')", "pcall(d.fill)", "string.rep('x', 9)", "local s = ('x'):rep(9)",
          "table.move({}, 1, 1 << 60, 2)"}) {
        const auto script = opened("return {ground = function(d) " + body + " end}", error);
        expect(script != nullptr, body + " opens");
        error.clear();
        expect(script && !script->draw(ScriptLayer::Ground, {}, error) && !error.empty(),
               body + " is stopped");
    }
}

void aKeptPenDrawsTheLayerBeingDrawn() {
    std::string error;
    const auto script = opened("local kept return {ground = function(d) kept = d end, "
                               "edge = function() kept:box(0, 0, 1, 1, 0, 'ink') end}",
                               error);
    expect(script && script->draw(ScriptLayer::Ground, {}, error).has_value(), "it is kept");
    expect(script && script->draw(ScriptLayer::Edge, {}, error).has_value(),
           "and draws into the layer being drawn");
}

void shippedScriptsDraw() {
    for (const auto& each :
         fs::directory_iterator{fs::path{OPENSU_ASSETS_DIR} / "interface-themes"}) {
        std::string error;
        const std::optional<InterfaceTheme> theme =
            readTheme(each.path(), "t", opensu::theme::Side::Light, error);
        expect(theme.has_value(), error);
        for (const std::string& problem :
             theme ? drawingProblems(*theme) : std::vector<std::string>{}) {
            expect(false, each.path().string() + ": " + problem);
        }
    }
}

} // namespace

int main() try {
    shapesAreRecorded();
    aScriptKnowsTheSide();
    badScriptsAreRefused();
    aKeptPenDrawsTheLayerBeingDrawn();
    shippedScriptsDraw();
    std::printf("theme script: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
