// theme_script — a theme's `theme.lua`: what it draws beyond what `theme.json` can say
// (docs/design/interface-themes.md). It runs in the plugins' sandbox and only records shapes, which
// the shell keeps and draws until the window or the layout changes, so a still screen runs no Lua.
#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "interface_theme.hpp"

struct lua_State;

namespace opensu::plugin {
class LuaRuntime;
}

namespace opensu::theme {

/// A colour a script names: one of the palette's, so it follows the game's colours, or its own.
struct Ink {
    Colour Palette::* token{nullptr};
    Colour own{};
    float alpha{1.0f};

    [[nodiscard]] Colour in(const Palette& palette) const noexcept;
    bool operator==(const Ink&) const = default;
};

struct Spot {
    float x{};
    float y{};

    bool operator==(const Spot&) const = default;
};

// Lengths in dp from the window's top left.

/// A filled convex shape.
struct FilledShape {
    std::vector<Spot> points;
    Ink ink;
};

struct Line {
    std::vector<Spot> points;
    float width{};
    Ink ink;
};

/// A box with round corners, washed from `ink` to `to`, down or `across`.
struct Box {
    Spot at;
    float width{};
    float height{};
    float radius{};
    Ink ink;
    Ink to;
    bool across{false};
};

using Drawing = std::vector<std::variant<FilledShape, Line, Box>>;

/// Where a script draws.
enum class ScriptLayer : std::uint8_t {
    /// Over the ground, under everything on it.
    Ground,
    /// Showcase's lower edge, over the art and under the covers.
    Edge,
};
inline constexpr std::array<std::string_view, 2> scriptLayers{"ground", "edge"};

/// What a script is told of the window.
struct Stage {
    float width{};
    float height{};
    /// Where Showcase's rows start.
    float rows{};
    /// Whether the theme shows its dark side.
    bool dark{false};

    bool operator==(const Stage&) const = default;
};

/// The most a script may hold, and record in one layer.
inline constexpr std::uintmax_t scriptLimit = std::uintmax_t{256} << 10U;
inline constexpr std::size_t pointLimit = 20'000;

class ThemeScript {
  public:
    /// The script in `file`, run once for the functions it returns; nothing with `error`.
    [[nodiscard]] static std::unique_ptr<ThemeScript> open(const std::filesystem::path& file,
                                                           std::string& error);
    ~ThemeScript();
    ThemeScript(const ThemeScript&) = delete;
    ThemeScript& operator=(const ThemeScript&) = delete;
    ThemeScript(ThemeScript&&) = delete;
    ThemeScript& operator=(ThemeScript&&) = delete;

    [[nodiscard]] bool draws(ScriptLayer layer) const noexcept;
    /// What the script draws in `layer`; nothing with `error` when it fails or runs too long.
    [[nodiscard]] std::optional<Drawing> draw(ScriptLayer layer, const Stage& stage,
                                              std::string& error);

  private:
    struct Recorder;

    ThemeScript();
    bool load(std::string_view source, std::string& error);
    /// Pushes the table a script draws through.
    void pushPen(lua_State* state, const Stage& stage);
    static Recorder& recorderOf(lua_State* state);
    static int fill(lua_State* state);
    static int line(lua_State* state);
    static int box(lua_State* state);

    std::atomic<bool> stopping_{false};
    std::unique_ptr<plugin::LuaRuntime> runtime_;
    /// Each layer's function in the registry.
    std::array<int, scriptLayers.size()> functions_{};
    /// Where the shapes go while a layer is drawn.
    Recorder* recorder_{nullptr};
};

} // namespace opensu::theme
