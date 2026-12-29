#include "interface_theme.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <span>
#include <system_error>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "contrast.hpp"

namespace opensu::theme {
namespace {

using Json = nlohmann::json;

/// The format's version this reader knows.
constexpr int formatVersion = 1;
constexpr std::size_t nameLimit = 48;
constexpr std::size_t lineLimit = 160;
constexpr std::size_t versionLimit = 24;
constexpr std::size_t pathLimit = 128;
/// Bounds for type sizes and lengths, in dp.
constexpr float typeLeast = 6.0f;
constexpr float typeMost = 64.0f;
constexpr float lengthMost = 1200.0f;
constexpr float growMost = 1.3f;
constexpr float aspectMost = 2.0f;
constexpr int pageColumnsMost = 8;
constexpr int pageRowsMost = 6;

constexpr std::array faceExtensions{".ttf", ".otf"};
constexpr std::array soundExtensions{".ogg", ".wav"};

/// What a theme's sound set may be: openSU's shipped sets, never iiSU's.
constexpr std::array shippedSets{settings::SoundSet::Marimba, settings::SoundSet::Glass,
                                 settings::SoundSet::Pluck};

/// `relative` under `folder` with links followed, when it stays inside `folder`.
std::optional<std::filesystem::path> within(const std::filesystem::path& folder,
                                            const std::filesystem::path& relative) {
    std::error_code ec;
    const std::filesystem::path root = std::filesystem::weakly_canonical(folder, ec);
    if (ec) {
        return std::nullopt;
    }
    std::filesystem::path resolved = std::filesystem::weakly_canonical(folder / relative, ec);
    const auto [rootEnd, at] = std::ranges::mismatch(root, resolved);
    if (ec || rootEnd != root.end()) {
        return std::nullopt;
    }
    return resolved;
}

/// Reads one object of the manifest, naming each value by its path for an error.
class Reader {
  public:
    Reader(const Json& object, std::string where, const std::filesystem::path& folder,
           std::string& error)
        : object_{object}, where_{std::move(where)}, folder_{folder}, error_{error} {
    }

    /// False, with the error set, when the object holds a key not in `known`.
    bool only(std::initializer_list<std::string_view> known) {
        return only(std::span{known.begin(), known.size()});
    }
    bool only(std::span<const std::string_view> known) {
        for (const auto& [key, value] : object_.items()) {
            if (std::ranges::find(known, key) == known.end()) {
                return fail(name(key) + " is not a key the format knows");
            }
        }
        return true;
    }

    bool text(std::string_view key, std::string& out, std::size_t limit) {
        const Json* value = find(key);
        if (value == nullptr) {
            return true;
        }
        if (!value->is_string()) {
            return fail(name(key) + " is not a string");
        }
        const auto& text = value->get_ref<const std::string&>();
        if (text.size() > limit) {
            return fail(name(key) + " is longer than " + std::to_string(limit) + " bytes");
        }
        if (std::ranges::any_of(text, [](char c) {
                return static_cast<unsigned char>(c) < 0x20;
            })) {
            return fail(name(key) + " holds a control character");
        }
        out = text;
        return true;
    }

    bool flag(std::string_view key, bool& out) {
        const Json* value = find(key);
        if (value == nullptr) {
            return true;
        }
        if (!value->is_boolean()) {
            return fail(name(key) + " is not true or false");
        }
        out = value->get<bool>();
        return true;
    }

    bool number(std::string_view key, float& out, float least, float most) {
        const Json* value = find(key);
        if (value == nullptr) {
            return true;
        }
        if (!value->is_number()) {
            return fail(name(key) + " is not a number");
        }
        const double read = value->get<double>();
        if (!(read >= least && read <= most)) {
            return fail(name(key) + " is outside " + std::to_string(least) + " to " +
                        std::to_string(most));
        }
        out = static_cast<float>(read);
        return true;
    }

    bool whole(std::string_view key, int& out, int least, int most) {
        const Json* value = find(key);
        if (value == nullptr) {
            return true;
        }
        if (!value->is_number_integer()) {
            return fail(name(key) + " is not a whole number");
        }
        const auto read = value->get<std::int64_t>();
        if (read < least || read > most) {
            return fail(name(key) + " is outside " + std::to_string(least) + " to " +
                        std::to_string(most));
        }
        out = static_cast<int>(read);
        return true;
    }

    bool colour(std::string_view key, Colour& out) {
        const Json* value = find(key);
        if (value == nullptr) {
            return true;
        }
        const std::optional<Colour> read =
            value->is_string() ? colourFrom(value->get_ref<const std::string&>()) : std::nullopt;
        if (!read) {
            return fail(name(key) + " is not a colour, #RRGGBB or #RRGGBBAA");
        }
        out = *read;
        return true;
    }

    /// A file of the folder: relative, inside it once links are followed, with one of
    /// `extensions` and at most `limit` bytes.
    template <std::size_t N>
    bool file(std::string_view key, std::filesystem::path& out,
              const std::array<const char*, N>& extensions, std::uintmax_t limit) {
        std::optional<std::filesystem::path> path;
        if (!inside(key, path)) {
            return false;
        }
        if (!path) {
            return true;
        }
        const std::string extension = path->extension().string();
        if (std::ranges::none_of(extensions, [&extension](const char* known) {
                return extension == known;
            })) {
            return fail(name(key) + " is not a " + joined(extensions) + " file");
        }
        std::error_code ec;
        if (!std::filesystem::is_regular_file(*path, ec)) {
            return fail(name(key) + " names no file in the theme's folder");
        }
        if (std::filesystem::file_size(*path, ec) > limit || ec) {
            return fail(name(key) + " is larger than " + std::to_string(limit >> 20U) + " MiB");
        }
        out = *path;
        return true;
    }

    /// A folder of the folder.
    bool directory(std::string_view key, std::filesystem::path& out) {
        std::optional<std::filesystem::path> path;
        if (!inside(key, path)) {
            return false;
        }
        if (!path) {
            return true;
        }
        std::error_code ec;
        if (!std::filesystem::is_directory(*path, ec)) {
            return fail(name(key) + " names no folder in the theme's folder");
        }
        out = *path;
        return true;
    }

    /// The nested object at `key`, or none; false, with the error set, for another type.
    bool object(std::string_view key, const Json*& out) {
        out = find(key);
        if (out != nullptr && !out->is_object()) {
            return fail(name(key) + " is not an object");
        }
        return true;
    }

    [[nodiscard]] const Json* find(std::string_view key) const {
        const auto found = object_.find(key);
        return found == object_.end() ? nullptr : &*found;
    }

    [[nodiscard]] std::string name(std::string_view key) const {
        return where_.empty() ? std::string{key} : where_ + "." + std::string{key};
    }

    bool fail(std::string why) {
        error_ = std::move(why);
        return false;
    }

  private:
    template <std::size_t N> static std::string joined(const std::array<const char*, N>& list) {
        std::string out;
        for (const char* item : list) {
            out += out.empty() ? item : std::string{" or "} + item;
        }
        return out;
    }

    /// The path at `key` within the folder; nothing when unset.
    bool inside(std::string_view key, std::optional<std::filesystem::path>& out) {
        std::string spelled;
        if (!text(key, spelled, pathLimit)) {
            return false;
        }
        if (find(key) == nullptr) {
            return true;
        }
        const std::filesystem::path relative{spelled};
        const bool climbs = std::ranges::any_of(relative, [](const std::filesystem::path& part) {
            return part == "..";
        });
        if (spelled.empty() || relative.has_root_path() || climbs ||
            spelled.find('\\') != std::string::npos) {
            return fail(name(key) + " is not a path inside the theme's folder");
        }
        out = within(folder_, relative);
        if (!out) {
            return fail(name(key) + " leads out of the theme's folder");
        }
        return true;
    }

    const Json& object_;
    std::string where_;
    const std::filesystem::path& folder_;
    std::string& error_;
};

/// Fills in what follows from the colours a theme names, so one that names its accent or its
/// ground alone does not mix them with the defaults'.
void derive(const Reader& reader, Palette& palette) {
    const auto named = [&reader](std::string_view key) {
        return reader.find(key) != nullptr;
    };
    const auto follow = [&named](std::string_view key, Colour& token, Colour value) {
        if (!named(key)) {
            token = value;
        }
    };
    const bool accented = named("accent");
    if (accented) {
        follow("accentEnd", palette.accentEnd, none);
        follow("focusRing", palette.focusRing, palette.accent);
        follow("onFocus", palette.onFocus, palette.onAccent);
        follow("focusFill", palette.focusFill, readable(palette.accent, palette.onFocus));
    }
    if (accented || named("focusFill")) {
        follow("focusFillEnd", palette.focusFillEnd, none);
    }
    if (accented || named("surface")) {
        follow("accentInk", palette.accentInk,
               readable(accented ? palette.accent : palette.accentInk, palette.surface));
    }
    if (named("ink")) {
        follow("divider", palette.divider,
               Colour{palette.ink.r, palette.ink.g, palette.ink.b, palette.divider.a});
    }
    if (named("ground") || named("groundTop") || named("groundBottom")) {
        follow("washStart", palette.washStart, none);
        follow("washEnd", palette.washEnd, none);
    }
}

bool readPalette(Reader& reader, Palette& palette) {
    std::vector<std::string_view> known{"groundDots"};
    std::ranges::transform(paletteColours, std::back_inserter(known), &PaletteColour::key);
    if (!reader.only(known) || !reader.flag("groundDots", palette.groundDots)) {
        return false;
    }
    for (const PaletteColour& each : paletteColours) {
        if (!reader.colour(each.key, palette.*each.colour)) {
            return false;
        }
    }
    derive(reader, palette);
    return true;
}

bool readType(Reader& reader, Type& type) {
    return reader.only({"face", "title", "heading", "body", "caption", "value", "hint", "toast"}) &&
           reader.file("face", type.face, faceExtensions, faceLimit) &&
           reader.number("title", type.title, typeLeast, typeMost) &&
           reader.number("heading", type.heading, typeLeast, typeMost) &&
           reader.number("body", type.body, typeLeast, typeMost) &&
           reader.number("caption", type.caption, typeLeast, typeMost) &&
           reader.number("value", type.value, typeLeast, typeMost) &&
           reader.number("hint", type.hint, typeLeast, typeMost) &&
           reader.number("toast", type.toast, typeLeast, typeMost);
}

bool readShape(Reader& reader, Shape& shape) {
    constexpr float most = 40.0f;
    return reader.only({"radius", "smallRadius", "outline", "focusRing", "focusGap"}) &&
           reader.number("radius", shape.radius, 0.0f, most) &&
           reader.number("smallRadius", shape.smallRadius, 0.0f, most) &&
           reader.number("outline", shape.outline, 0.0f, 8.0f) &&
           reader.number("focusRing", shape.focusRing, 0.0f, 8.0f) &&
           reader.number("focusGap", shape.focusGap, 0.0f, 8.0f);
}

bool readSpacing(Reader& reader, Spacing& spacing) {
    return reader.only({"gap", "pad", "section", "rowHeight", "compactRowHeight", "sidebarWidth",
                        "contentWidth", "hintBarHeight", "dialogWidth"}) &&
           reader.number("gap", spacing.gap, 0.0f, 64.0f) &&
           reader.number("pad", spacing.pad, 0.0f, 64.0f) &&
           reader.number("section", spacing.section, 0.0f, 64.0f) &&
           reader.number("rowHeight", spacing.rowHeight, 24.0f, 160.0f) &&
           reader.number("compactRowHeight", spacing.compactRowHeight, 20.0f, 160.0f) &&
           reader.number("sidebarWidth", spacing.sidebarWidth, 80.0f, lengthMost) &&
           reader.number("contentWidth", spacing.contentWidth, 200.0f, lengthMost) &&
           reader.number("hintBarHeight", spacing.hintBarHeight, 20.0f, 120.0f) &&
           reader.number("dialogWidth", spacing.dialogWidth, 200.0f, lengthMost);
}

bool readTiles(Reader& reader, Tiles& tiles) {
    if (!reader.only({"style", "grow", "body", "edge", "well", "focus", "aspect"})) {
        return false;
    }
    std::string style;
    if (!reader.text("style", style, nameLimit)) {
        return false;
    }
    if (reader.find("style") != nullptr) {
        if (style == "glass") {
            tiles.style = TileStyle::Glass;
        } else if (style == "channel") {
            tiles.style = TileStyle::Channel;
        } else if (style == "label") {
            tiles.style = TileStyle::Label;
        } else {
            return reader.fail(reader.name("style") + " is not glass, channel or label");
        }
    }
    return reader.number("grow", tiles.grow, 1.0f, growMost) && reader.colour("body", tiles.body) &&
           reader.colour("edge", tiles.edge) && reader.colour("well", tiles.well) &&
           reader.colour("focus", tiles.focus) &&
           reader.number("aspect", tiles.aspect, 1.0f, aspectMost);
}

/// Whether `key` names `on` rather than `off`; left as it is when unset.
bool readEither(Reader& reader, std::string_view key, std::string_view on, std::string_view off,
                bool& value) {
    std::string named;
    if (!reader.text(key, named, nameLimit)) {
        return false;
    }
    if (reader.find(key) == nullptr) {
        return true;
    }
    if (named != on && named != off) {
        return reader.fail(reader.name(key) + " is not " + std::string{on} + " or " +
                           std::string{off});
    }
    value = named == on;
    return true;
}

/// The styles `home.styles` lists, `home.style` among them.
bool readStyles(Reader& reader, Home& home) {
    const Json* listed = reader.find("styles");
    if (listed == nullptr) {
        return true;
    }
    if (!listed->is_array()) {
        return reader.fail(reader.name("styles") + " is not a list");
    }
    std::vector<config::InterfaceStyle> named;
    for (const Json& each : *listed) {
        const std::optional<config::InterfaceStyle> style =
            each.is_string() ? config::interfaceStyleOf(each.get_ref<const std::string&>())
                             : std::nullopt;
        if (!style) {
            return reader.fail(reader.name("styles") + " has " + each.dump() +
                               ", which is not tiles, showcase, wall or split");
        }
        named.push_back(*style);
    }
    std::erase_if(home.styles, [&named](config::InterfaceStyle style) {
        return std::ranges::find(named, style) == named.end();
    });
    if (std::ranges::find(home.styles, home.style) == home.styles.end()) {
        return reader.fail(reader.name("styles") + " does not have " +
                           std::string{config::key(home.style)} + ", the style it opens in");
    }
    return true;
}

bool readHome(Reader& reader, Home& home) {
    if (!reader.only({"style", "styles", "lightArt", "scroll", "clockBar", "pillClock", "columns",
                      "rows", "fill"})) {
        return false;
    }
    std::string style;
    if (!reader.text("style", style, nameLimit)) {
        return false;
    }
    if (reader.find("style") != nullptr) {
        const std::optional<config::InterfaceStyle> named = config::interfaceStyleOf(style);
        if (!named) {
            return reader.fail(reader.name("style") + " is not tiles, showcase, wall or split");
        }
        home.style = *named;
    }
    return readStyles(reader, home) &&
           readEither(reader, "scroll", "pages", "scrolling", home.pages) &&
           readEither(reader, "fill", "rows", "columns", home.fillRows) &&
           reader.flag("lightArt", home.lightArt) && reader.flag("clockBar", home.clockBar) &&
           reader.flag("pillClock", home.pillClock) &&
           reader.whole("columns", home.columns, 1, pageColumnsMost) &&
           reader.whole("rows", home.rows, 1, pageRowsMost);
}

bool readShowcase(Reader& reader, Showcase& showcase) {
    return reader.only({"art", "covers", "names", "ring"}) && reader.flag("art", showcase.art) &&
           readEither(reader, "covers", "square", "upright", showcase.square) &&
           reader.flag("names", showcase.names) &&
           readEither(reader, "ring", "accent", "ink", showcase.accentRing);
}

/// `true`, `false` or `"full"`; unset, a theme that names its accent keeps its colours.
bool readGameColours(Reader& top, GameColourUse& use) {
    const Json* value = top.find("gameColours");
    if (value == nullptr) {
        const Json* palette = top.find("palette");
        use = palette == nullptr || !palette->contains("accent") ? GameColourUse::Accents
                                                                 : GameColourUse::None;
        return true;
    }
    if (value->is_boolean()) {
        use = value->get<bool>() ? GameColourUse::Accents : GameColourUse::None;
        return true;
    }
    if (*value != "full") {
        return top.fail(top.name("gameColours") + " is not true, false or \"full\"");
    }
    use = GameColourUse::Full;
    return true;
}

bool readSounds(Reader& reader, Sounds& sounds) {
    if (!reader.only({"set", "folder"})) {
        return false;
    }
    std::string set;
    if (!reader.text("set", set, nameLimit)) {
        return false;
    }
    if (reader.find("set") != nullptr) {
        const std::optional<settings::SoundSet> named = settings::soundSetOf(set);
        if (!named || std::ranges::find(shippedSets, *named) == shippedSets.end()) {
            return reader.fail(reader.name("set") + " is not marimba, glass or pluck");
        }
        sounds.set = *named;
    }
    return reader.directory("folder", sounds.folder);
}

/// Reads the nested object `key` with `read`, when there is one.
template <typename Part>
bool nested(Reader& top, std::string_view key, const std::filesystem::path& folder,
            std::string& error, Part& part, bool (*read)(Reader&, Part&)) {
    const Json* object = nullptr;
    if (!top.object(key, object)) {
        return false;
    }
    if (object == nullptr) {
        return true;
    }
    Reader reader{*object, std::string{key}, folder, error};
    return read(reader, part);
}

/// The look `document` describes, its sides aside; nothing, with `error` set, when it breaks the
/// format.
std::optional<InterfaceTheme> readLook(const Json& document, const std::filesystem::path& folder,
                                       std::string& error) {
    InterfaceTheme theme;
    theme.folder = folder;
    Reader top{document, {}, folder, error};
    if (!top.text("name", theme.name, nameLimit) || !top.text("author", theme.author, lineLimit) ||
        !top.text("note", theme.note, lineLimit) ||
        !top.text("licence", theme.licence, nameLimit) ||
        !top.text("version", theme.version, versionLimit)) {
        return std::nullopt;
    }
    if (theme.name.empty()) {
        error = "name is missing";
        return std::nullopt;
    }
    const bool read = nested(top, "palette", folder, error, theme.palette, readPalette) &&
                      nested(top, "type", folder, error, theme.type, readType) &&
                      nested(top, "shape", folder, error, theme.shape, readShape) &&
                      nested(top, "spacing", folder, error, theme.spacing, readSpacing) &&
                      nested(top, "tiles", folder, error, theme.tiles, readTiles) &&
                      nested(top, "home", folder, error, theme.home, readHome) &&
                      nested(top, "showcase", folder, error, theme.showcase, readShowcase) &&
                      nested(top, "sounds", folder, error, theme.sounds, readSounds) &&
                      top.file("music", theme.music, soundExtensions, musicLimit) &&
                      readGameColours(top, theme.gameColours);
    if (!read) {
        return std::nullopt;
    }
    return theme;
}

/// Adds what the side `key` of `document` says to `look`, the part both sides share: a side sets
/// colours alone, and none the shared part has set.
bool addSide(Reader& top, std::string_view key, const std::filesystem::path& folder,
             std::string& error, Json& look) {
    const Json* side = nullptr;
    if (!top.object(key, side)) {
        return false;
    }
    Reader reader{*side, std::string{key}, folder, error};
    if (!reader.only({"palette", "tiles", "home"})) {
        return false;
    }
    for (const auto& [part, values] : side->items()) {
        if (!values.is_object()) {
            return reader.fail(reader.name(part) + " is not an object");
        }
        Reader colours{values, reader.name(part), folder, error};
        if ((part == "tiles" && !colours.only({"body", "edge", "well", "focus"})) ||
            (part == "home" && !colours.only({"lightArt"}))) {
            return false;
        }
        Json& shared = look[part];
        for (const auto& [name, value] : values.items()) {
            if (shared.contains(name)) {
                return colours.fail(colours.name(name) + " is set for both sides already");
            }
            shared[name] = value;
        }
    }
    return true;
}

} // namespace

std::optional<Colour> colourFrom(std::string_view text) noexcept {
    if ((text.size() != 7 && text.size() != 9) || text.front() != '#') {
        return std::nullopt;
    }
    std::array<std::uint8_t, 4> parts{0, 0, 0, 255};
    for (std::size_t i = 0; i * 2 + 1 < text.size(); ++i) {
        const char* begin = text.data() + 1 + i * 2;
        const auto [end, ec] = std::from_chars(begin, begin + 2, parts.at(i), 16);
        if (ec != std::errc{} || end != begin + 2) {
            return std::nullopt;
        }
    }
    return Colour{parts[0], parts[1], parts[2], parts[3]};
}

std::optional<InterfaceTheme> parseTheme(std::string_view manifest,
                                         const std::filesystem::path& folder, std::string id,
                                         Side side, std::string& error) {
    if (manifest.size() > manifestLimit) {
        error = std::string{manifestFile} + " is larger than " +
                std::to_string(manifestLimit >> 10U) + " KiB";
        return std::nullopt;
    }
    const Json document = Json::parse(manifest, nullptr, false);
    if (!document.is_object()) {
        error = std::string{manifestFile} + " is not a JSON object";
        return std::nullopt;
    }
    Reader top{document, {}, folder, error};
    if (!top.only({"format", "name", "author", "note", "licence", "version", "palette", "type",
                   "shape", "spacing", "tiles", "home", "showcase", "sounds", "music",
                   "gameColours", "light", "dark"})) {
        return std::nullopt;
    }
    const Json* format = top.find("format");
    if (format == nullptr || !format->is_number_integer() || format->get<int>() != formatVersion) {
        error = "format is not " + std::to_string(formatVersion);
        return std::nullopt;
    }
    std::optional<InterfaceTheme> theme = readLook(document, folder, error);
    if (!theme) {
        return std::nullopt;
    }
    if (document.contains("light") != document.contains("dark")) {
        error = "light and dark go together; a theme with a single look has neither";
        return std::nullopt;
    }
    if (document.contains("light")) {
        // Both are read, so the switch never meets a broken side.
        for (const Side each : {Side::Light, Side::Dark}) {
            const std::string_view key = each == Side::Light ? "light" : "dark";
            Json look = document;
            if (!addSide(top, key, folder, error, look)) {
                return std::nullopt;
            }
            std::optional<InterfaceTheme> read = readLook(look, folder, error);
            if (!read) {
                error.insert(0, std::string{key} + ": ");
                return std::nullopt;
            }
            if (each == side) {
                theme = std::move(read);
                theme->side = each;
            }
        }
    }
    theme->id = std::move(id);
    return theme;
}

std::optional<InterfaceTheme> readTheme(const std::filesystem::path& folder, std::string id,
                                        Side side, std::string& error) {
    const std::filesystem::path file = folder / manifestFile;
    std::ifstream in{file, std::ios::binary};
    if (!in) {
        error = file.string() + " is missing";
        return std::nullopt;
    }
    std::string manifest;
    manifest.resize(manifestLimit + 1);
    in.read(manifest.data(), static_cast<std::streamsize>(manifest.size()));
    manifest.resize(static_cast<std::size_t>(in.gcount()));
    std::optional<InterfaceTheme> theme = parseTheme(manifest, folder, std::move(id), side, error);
    if (!theme) {
        error = file.string() + ": " + error;
        return std::nullopt;
    }
    std::error_code ec;
    theme->written = std::filesystem::last_write_time(file, ec);
    if (std::filesystem::exists(std::filesystem::symlink_status(folder / scriptFile, ec))) {
        const std::optional<std::filesystem::path> script = within(folder, scriptFile);
        if (!script || !std::filesystem::is_regular_file(*script, ec)) {
            error = (folder / scriptFile).string() + " is not a file of the folder";
            return std::nullopt;
        }
        theme->script = *script;
    }
    return theme;
}

std::optional<std::filesystem::path> soundFile(const InterfaceTheme& theme, std::string_view name,
                                               std::string& error) {
    error.clear();
    std::error_code ec;
    if (theme.sounds.folder.empty() ||
        !std::filesystem::exists(std::filesystem::symlink_status(theme.sounds.folder / name, ec))) {
        return std::nullopt;
    }
    std::optional<std::filesystem::path> file =
        within(theme.sounds.folder, std::filesystem::path{name});
    if (!file) {
        error = "leads out of the theme's folder";
        return std::nullopt;
    }
    if (!std::filesystem::is_regular_file(*file, ec)) {
        error = "is not a file";
        return std::nullopt;
    }
    if (std::filesystem::file_size(*file, ec) > soundLimit || ec) {
        error = "is larger than " + std::to_string(soundLimit >> 20U) + " MiB";
        return std::nullopt;
    }
    return file;
}

} // namespace opensu::theme
