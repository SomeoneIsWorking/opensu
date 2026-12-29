#include "theme_script.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <utility>

#include "lauxlib.h"
#include "lua_runtime.hpp"

namespace opensu::theme {
namespace {

using plugin::Activation;

constexpr plugin::Limits limits{.memoryBytes = std::size_t{8} << 20U,
                                .instructions = 5'000'000,
                                .runTime = std::chrono::milliseconds{150}};
/// A length past any window's, in dp.
constexpr double farthest = 100'000.0;

float numberAt(lua_State* state, int index) {
    const lua_Number value = luaL_checknumber(state, index);
    luaL_argcheck(state, std::abs(value) <= farthest, index, "is not a length");
    return static_cast<float>(value);
}

/// The colour at `index`, a palette key or a hex colour, at the opacity after it.
Ink inkAt(lua_State* state, int index) {
    const std::string_view named = luaL_checkstring(state, index);
    Ink ink;
    ink.alpha = static_cast<float>(std::clamp(luaL_optnumber(state, index + 1, 1.0), 0.0, 1.0));
    if (const auto token = std::ranges::find(paletteColours, named, &PaletteColour::key);
        token != paletteColours.end()) {
        ink.token = token->colour;
        return ink;
    }
    const std::optional<Colour> own = colourFrom(named);
    luaL_argcheck(state, own.has_value(), index, "is not a palette colour, #RRGGBB or #RRGGBBAA");
    ink.own = own.value_or(Colour{});
    return ink;
}

} // namespace

struct ThemeScript::Recorder {
    Drawing drawing;
    std::size_t points{0};

    void take(lua_State* state, std::size_t more) {
        points += more;
        if (points > pointLimit) {
            luaL_error(state, "drew more than %d points", static_cast<int>(pointLimit));
        }
    }

    /// The points of the list {x, y, x, y, ...} at `index`, `least` of them at least.
    std::vector<Spot> spotsAt(lua_State* state, int index, std::size_t least) {
        luaL_checktype(state, index, LUA_TTABLE);
        const auto count = static_cast<std::size_t>(luaL_len(state, index));
        luaL_argcheck(state, count % 2 == 0 && count / 2 >= least, index,
                      "is not a list of enough x, y pairs");
        take(state, count / 2);
        std::vector<Spot> out;
        out.reserve(count / 2);
        for (lua_Integer at = 1; at < static_cast<lua_Integer>(count); at += 2) {
            lua_geti(state, index, at);
            lua_geti(state, index, at + 1);
            out.push_back(Spot{numberAt(state, -2), numberAt(state, -1)});
            lua_pop(state, 2);
        }
        return out;
    }
};

Colour Ink::in(const Palette& palette) const noexcept {
    Colour out = token == nullptr ? own : palette.*token;
    out.a = static_cast<std::uint8_t>(std::lround(static_cast<float>(out.a) * alpha));
    return out;
}

ThemeScript::ThemeScript() : runtime_{std::make_unique<plugin::LuaRuntime>(limits, stopping_)} {
    functions_.fill(LUA_NOREF);
}

ThemeScript::~ThemeScript() = default;

std::unique_ptr<ThemeScript> ThemeScript::open(const std::filesystem::path& file,
                                               std::string& error) {
    std::error_code ec;
    if (std::filesystem::file_size(file, ec) > scriptLimit || ec) {
        error = "is larger than " + std::to_string(scriptLimit >> 10U) + " KiB";
        return nullptr;
    }
    std::ifstream in{file, std::ios::binary};
    const std::string source{std::istreambuf_iterator<char>{in}, {}};
    if (!in) {
        error = "cannot be read";
        return nullptr;
    }
    std::unique_ptr<ThemeScript> script{new ThemeScript};
    return script->load(source, error) ? std::move(script) : nullptr;
}

bool ThemeScript::load(std::string_view source, std::string& error) {
    // It runs on the frame loop, so nothing that could outlast the hook's limits stays: catching
    // the limit's own error, and library calls that loop inside C.
    const bool bare = runtime_->protect(
        [](lua_State* state) {
            for (const char* removed : {"pcall", "xpcall", "string", "table", "utf8"}) {
                lua_pushnil(state);
                lua_setglobal(state, removed);
            }
            lua_pushliteral(state, "");
            lua_pushnil(state);
            lua_setmetatable(state, -2);
        },
        error);
    if (!bare) {
        return false;
    }
    const int chunk = runtime_->compile(source, "theme.lua", error);
    if (chunk == LUA_NOREF) {
        return false;
    }
    const std::unique_ptr<Activation> run = Activation::start(
        *runtime_, chunk,
        [](lua_State*) {
            return 0;
        },
        error);
    if (!run) {
        return false;
    }
    const Activation::Status status = run->resume(error);
    if (status != Activation::Status::Finished) {
        return false;
    }
    return run->results(
        [this](lua_State* state, int count) {
            if (count < 1 || !lua_istable(state, -count)) {
                luaL_error(state, "does not return a table of its layers");
            }
            const int table = lua_absindex(state, -count);
            for (std::size_t each = 0; each < scriptLayers.size(); ++each) {
                lua_pushlstring(state, scriptLayers[each].data(), scriptLayers[each].size());
                if (lua_rawget(state, table) == LUA_TFUNCTION) {
                    functions_[each] = luaL_ref(state, LUA_REGISTRYINDEX);
                } else {
                    lua_pop(state, 1);
                }
            }
        },
        error);
}

bool ThemeScript::draws(ScriptLayer layer) const noexcept {
    return functions_[static_cast<std::size_t>(layer)] != LUA_NOREF;
}

std::optional<Drawing> ThemeScript::draw(ScriptLayer layer, const Stage& stage,
                                         std::string& error) {
    if (!draws(layer)) {
        return Drawing{};
    }
    const std::unique_ptr<Activation> run = Activation::start(
        *runtime_, functions_[static_cast<std::size_t>(layer)],
        [this, &stage](lua_State* state) {
            pushPen(state, stage);
            return 1;
        },
        error);
    if (!run) {
        return std::nullopt;
    }
    Recorder recorder;
    recorder_ = &recorder;
    const Activation::Status status = run->resume(error);
    recorder_ = nullptr;
    if (status != Activation::Status::Finished) {
        return std::nullopt;
    }
    return std::move(recorder.drawing);
}

void ThemeScript::pushPen(lua_State* state, const Stage& stage) {
    lua_newtable(state);
    const auto length = [state](const char* name, float value) {
        lua_pushnumber(state, static_cast<lua_Number>(value));
        lua_setfield(state, -2, name);
    };
    length("width", stage.width);
    length("height", stage.height);
    length("rows", stage.rows);
    lua_pushboolean(state, stage.dark ? 1 : 0);
    lua_setfield(state, -2, "dark");
    const auto call = [this, state](const char* name, lua_CFunction function) {
        lua_pushlightuserdata(state, this);
        lua_pushcclosure(state, function, 1);
        lua_setfield(state, -2, name);
    };
    call("fill", &ThemeScript::fill);
    call("line", &ThemeScript::line);
    call("box", &ThemeScript::box);
}

ThemeScript::Recorder& ThemeScript::recorderOf(lua_State* state) {
    const auto* script =
        static_cast<const ThemeScript*>(lua_touserdata(state, lua_upvalueindex(1)));
    if (script->recorder_ == nullptr) {
        luaL_error(state, "drew outside its layer");
    }
    return *script->recorder_;
}

// Called as methods, so the pen itself is the first argument.

int ThemeScript::fill(lua_State* state) {
    Recorder& recorder = recorderOf(state);
    std::vector<Spot> points = recorder.spotsAt(state, 2, 3);
    recorder.drawing.emplace_back(FilledShape{.points = std::move(points), .ink = inkAt(state, 3)});
    return 0;
}

int ThemeScript::line(lua_State* state) {
    Recorder& recorder = recorderOf(state);
    std::vector<Spot> points = recorder.spotsAt(state, 2, 2);
    recorder.drawing.emplace_back(
        Line{.points = std::move(points), .width = numberAt(state, 3), .ink = inkAt(state, 4)});
    return 0;
}

int ThemeScript::box(lua_State* state) {
    Recorder& recorder = recorderOf(state);
    recorder.take(state, 4);
    Box box{.at = {numberAt(state, 2), numberAt(state, 3)},
            .width = std::max(numberAt(state, 4), 0.0f),
            .height = std::max(numberAt(state, 5), 0.0f),
            .radius = std::max(numberAt(state, 6), 0.0f),
            .ink = inkAt(state, 7),
            .to = {}};
    box.to = lua_isnoneornil(state, 9) ? box.ink : inkAt(state, 9);
    box.across = lua_toboolean(state, 11) != 0;
    recorder.drawing.emplace_back(box);
    return 0;
}

} // namespace opensu::theme
