#include "script_art.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "interface_theme.hpp"
#include "lucent/log.h"
#include "round_shape.hpp"

namespace opensu::ui {
namespace {

/// How far an edge fades, in pixels.
constexpr float feather = 1.0f;
/// The most a corner reaches past its lines, in their half width.
constexpr float mitreMost = 2.0f;

Point scaled(theme::Spot spot, float dp) noexcept {
    return Point{spot.x * dp, spot.y * dp};
}

Point normal(Point from, Point to) noexcept {
    const float x = to.x - from.x;
    const float y = to.y - from.y;
    const float length = std::hypot(x, y);
    return length > 0.0f ? Point{-y / length, x / length} : Point{};
}

/// The way out at a corner between two edges' normals, as far as its mitre goes.
Point mitre(Point a, Point b) noexcept {
    const Point sum{a.x + b.x, a.y + b.y};
    const float length = std::hypot(sum.x, sum.y);
    if (length < 0.001f) {
        return a;
    }
    const float reach = std::min(2.0f / length, mitreMost);
    return Point{sum.x / length * reach, sum.y / length * reach};
}

std::uint32_t add(ScriptArt::Mesh& mesh, Point at, Colour colour) {
    mesh.vertices.push_back(gpu2d::Vertex{.x = at.x,
                                          .y = at.y,
                                          .u = 0.0f,
                                          .v = 0.0f,
                                          .r = colour.r,
                                          .g = colour.g,
                                          .b = colour.b,
                                          .a = colour.a});
    return static_cast<std::uint32_t>(mesh.vertices.size() - 1);
}

/// The band between two points' vertices, each and the one after it.
void join(ScriptArt::Mesh& mesh, std::uint32_t from, std::uint32_t to) {
    for (const std::uint32_t index : {from, from + 1, to + 1, from, to + 1, to}) {
        mesh.indices.push_back(index);
    }
}

void addLine(ScriptArt::Mesh& mesh, const theme::Line& line, Colour colour, float dp) {
    const float half = line.width * dp * 0.5f;
    // A line thinner than its feather is as much fainter.
    const float core = std::max(half - feather * 0.5f, 0.0f);
    const Colour full = withAlpha(colour, std::min(half * 2.0f / feather, 1.0f));
    const Colour gone = withAlpha(colour, 0.0f);
    std::uint32_t before = 0;
    for (std::size_t at = 0; at < line.points.size(); ++at) {
        const Point here = scaled(line.points[at], dp);
        const Point in = at == 0 ? Point{} : normal(scaled(line.points[at - 1], dp), here);
        const Point out =
            at + 1 == line.points.size() ? Point{} : normal(here, scaled(line.points[at + 1], dp));
        const Point way = at == 0 ? out : (at + 1 == line.points.size() ? in : mitre(in, out));
        const auto off = [&](float by) {
            return Point{here.x + way.x * by, here.y + way.y * by};
        };
        const std::uint32_t first = add(mesh, off(-core - feather), gone);
        add(mesh, off(-core), full);
        add(mesh, off(core), full);
        add(mesh, off(core + feather), gone);
        if (at > 0) {
            for (std::uint32_t band = 0; band < 3; ++band) {
                join(mesh, before + band, first + band);
            }
        }
        before = first;
    }
}

void addShape(ScriptArt::Mesh& mesh, const theme::FilledShape& shape, Colour colour, float dp) {
    const std::size_t count = shape.points.size();
    float area = 0.0f;
    for (std::size_t at = 0; at < count; ++at) {
        const theme::Spot& a = shape.points[at];
        const theme::Spot& b = shape.points[(at + 1) % count];
        area += a.x * b.y - b.x * a.y;
    }
    const float outward = area > 0.0f ? -feather : feather;
    std::uint32_t first = 0;
    for (std::size_t at = 0; at < count; ++at) {
        const Point here = scaled(shape.points[at], dp);
        const Point way = mitre(normal(scaled(shape.points[(at + count - 1) % count], dp), here),
                                normal(here, scaled(shape.points[(at + 1) % count], dp)));
        const std::uint32_t vertex = add(mesh, here, colour);
        add(mesh, Point{here.x + way.x * outward, here.y + way.y * outward},
            withAlpha(colour, 0.0f));
        first = at == 0 ? vertex : first;
    }
    for (std::uint32_t at = 0; at < count; ++at) {
        const auto next = static_cast<std::uint32_t>((at + 1) % count);
        join(mesh, first + at * 2, first + next * 2);
        if (at >= 2) {
            mesh.indices.push_back(first);
            mesh.indices.push_back(first + (at - 1) * 2);
            mesh.indices.push_back(first + at * 2);
        }
    }
}

} // namespace

ScriptArt::Pieces piecesOf(const theme::Drawing& drawing, const ScriptArt::Look& look) {
    ScriptArt::Pieces out;
    const auto mesh = [&out]() -> ScriptArt::Mesh& {
        if (out.empty() || !std::holds_alternative<ScriptArt::Mesh>(out.back())) {
            out.emplace_back(ScriptArt::Mesh{});
        }
        return std::get<ScriptArt::Mesh>(out.back());
    };
    const auto colour = [&look](const theme::Ink& ink) {
        return withAlpha(colourOf(ink.in(look.palette)), look.alpha);
    };
    for (const auto& shape : drawing) {
        if (const auto* line = std::get_if<theme::Line>(&shape)) {
            addLine(mesh(), *line, colour(line->ink), look.dp);
        } else if (const auto* fill = std::get_if<theme::FilledShape>(&shape)) {
            addShape(mesh(), *fill, colour(fill->ink), look.dp);
        } else if (const auto* box = std::get_if<theme::Box>(&shape)) {
            const Point at = scaled(box->at, look.dp);
            const gpu2d::Rect rect{at.x, at.y, box->width * look.dp, box->height * look.dp};
            const Point end = box->across ? Point{rect.x + rect.width, rect.y}
                                          : Point{rect.x, rect.y + rect.height};
            out.emplace_back(
                ScriptArt::Panel{.rect = rect,
                                 .radius = box->radius * look.dp,
                                 .gradient = gpu2d::Gradient{colour(box->ink), colour(box->to),
                                                             Point{rect.x, rect.y}, end}});
        }
    }
    return out;
}

void ScriptArt::setTheme(const theme::InterfaceTheme& tokens) {
    script_.reset();
    kept_ = {};
    name_ = tokens.name;
    dark_ = tokens.side == theme::Side::Dark;
    ++revision_;
    if (tokens.script.empty()) {
        return;
    }
    std::string error;
    script_ = theme::ThemeScript::open(tokens.script, error);
    if (!script_) {
        drop(error);
    }
}

void ScriptArt::drop(const std::string& why) {
    lucent::warn("theme", "{}'s theme.lua is left out: {}", name_, why);
    script_.reset();
    kept_ = {};
    fault_ = name_ + "'s drawing failed, so it shows without it.";
    ++revision_;
}

std::string ScriptArt::takeFault() {
    return std::exchange(fault_, {});
}

bool ScriptArt::draws(theme::ScriptLayer layer) const noexcept {
    return script_ && script_->draws(layer);
}

void ScriptArt::paint(Canvas& canvas, theme::ScriptLayer layer, const Look& look) {
    if (!draws(layer) || look.dp <= 0.0f) {
        return;
    }
    Kept& kept = kept_[static_cast<std::size_t>(layer)];
    const theme::Stage stage{.width = look.width / look.dp,
                             .height = look.height / look.dp,
                             .rows = look.rows / look.dp,
                             .dark = dark_};
    const bool redrawn = !kept.drawn || kept.stage != stage;
    if (redrawn) {
        std::string error;
        std::optional<theme::Drawing> drawing = script_->draw(layer, stage, error);
        if (!drawing) {
            drop(error);
            return;
        }
        kept.stage = stage;
        kept.drawing = std::move(*drawing);
        kept.drawn = true;
    }
    if (redrawn || kept.dp != look.dp || kept.alpha != look.alpha || kept.palette != look.palette) {
        kept.pieces = piecesOf(kept.drawing, look);
        kept.dp = look.dp;
        kept.alpha = look.alpha;
        kept.palette = look.palette;
    }
    for (const auto& piece : kept.pieces) {
        if (const auto* mesh = std::get_if<Mesh>(&piece)) {
            canvas.mesh(gpu2d::TextureView{}, mesh->vertices, mesh->indices);
        } else if (const auto* panel = std::get_if<Panel>(&piece)) {
            canvas.fillRoundRect(panel->rect, panel->radius, panel->gradient);
        }
    }
}

} // namespace opensu::ui
