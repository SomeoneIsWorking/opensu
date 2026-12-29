#include "theme_catalogue.hpp"

#include <algorithm>
#include <iterator>
#include <numeric>
#include <set>

#include <nlohmann/json.hpp>

#include "fileio/relative_path.hpp"
#include "lucent/log.h"
#include "theme_folders.hpp"

namespace opensu::theme {
namespace {

using json = nlohmann::json;

constexpr std::size_t idMost = 40;
constexpr std::size_t textMost = 160;
constexpr std::size_t pathMost = 128;
constexpr std::size_t commitDigits = 40;
constexpr std::size_t sha256Digits = 64;

bool madeOf(std::string_view text, std::string_view letters) {
    return !text.empty() && text.find_first_not_of(letters) == std::string_view::npos;
}

bool hexOf(std::string_view text, std::size_t digits) {
    return text.size() == digits && madeOf(text, "0123456789abcdef");
}

/// Whether `path` names a file inside the theme's folder that any system can hold, none of its
/// steps hidden: hidden names are openSU's own there.
bool plainPath(std::string_view path) {
    return path.size() <= pathMost && fileio::staysInside(path) &&
           madeOf(path, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-/") &&
           !path.starts_with('.') && !path.ends_with('.') &&
           path.find("/.") == std::string_view::npos && path.find("./") == std::string_view::npos;
}

/// The text at `key`, without control characters; empty when it has none or one too long.
std::string textAt(const json& object, const char* key) {
    const auto found = object.find(key);
    if (found == object.end() || !found->is_string()) {
        return {};
    }
    const auto& text = found->get_ref<const std::string&>();
    const bool plain = text.size() <= textMost && std::ranges::none_of(text, [](char c) {
                           return static_cast<unsigned char>(c) < 0x20;
                       });
    return plain ? text : std::string{};
}

/// The styles `entry` lists; one this openSU does not know is left out.
std::vector<config::InterfaceStyle> stylesOf(const json& entry) {
    std::vector<config::InterfaceStyle> styles;
    const auto found = entry.find("styles");
    if (found == entry.end() || !found->is_array()) {
        return styles;
    }
    std::ranges::copy_if(
        config::allInterfaceStyles, std::back_inserter(styles),
        [&found](config::InterfaceStyle style) {
            return std::ranges::find(*found, json(std::string{config::key(style)})) != found->end();
        });
    return styles;
}

std::string lower(std::string text) {
    std::ranges::transform(text, text.begin(), [](char c) {
        return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    });
    return text;
}

/// Reads the files of `entry` into `theme`; why not, else empty.
std::string readFiles(const json& entry, CatalogueTheme& theme) {
    const auto files = entry.find("files");
    if (files == entry.end() || !files->is_array() || files->empty() ||
        files->size() > themeFilesMost) {
        return "has no list of files, or too many";
    }
    // Two names that differ in case are one file on some systems.
    std::set<std::string> seen;
    for (const json& each : *files) {
        CatalogueFile file{.path = textAt(each, "path"), .sha256 = textAt(each, "sha256")};
        if (!plainPath(file.path)) {
            return "names a file outside its folder";
        }
        const auto size = each.find("size");
        if (size == each.end() || !size->is_number_unsigned() ||
            !hexOf(file.sha256, sha256Digits)) {
            return file.path + " has no size and checksum";
        }
        file.size = size->get<std::uint64_t>();
        if (file.size > themeBytesMost || !seen.insert(lower(file.path)).second) {
            return file.path + " is too large, or listed twice";
        }
        theme.files.push_back(std::move(file));
    }
    if (theme.size() > themeBytesMost) {
        return "is larger than a theme may be";
    }
    if (std::ranges::find(theme.files, manifestFile, &CatalogueFile::path) == theme.files.end()) {
        return "has no " + std::string{manifestFile};
    }
    return {};
}

/// Reads `entry` into `theme`; why not, else empty.
std::string readTheme(const json& entry, CatalogueTheme& theme) {
    if (!entry.is_object()) {
        return "is no theme";
    }
    theme = {.id = textAt(entry, "id"),
             .name = textAt(entry, "name"),
             .author = textAt(entry, "author"),
             .licence = textAt(entry, "licence"),
             .note = textAt(entry, "note"),
             .version = textAt(entry, "version"),
             .styles = stylesOf(entry),
             .commit = textAt(entry, "commit"),
             .preview = textAt(entry, "preview"),
             .files = {}};
    if (theme.id.size() > idMost || !madeOf(theme.id, "abcdefghijklmnopqrstuvwxyz0123456789-")) {
        return "has no id";
    }
    if (theme.name.empty() || !hexOf(theme.commit, commitDigits)) {
        return "has no name or commit";
    }
    if (!theme.preview.empty() && !plainPath(theme.preview)) {
        return "names a picture outside its folder";
    }
    return readFiles(entry, theme);
}

} // namespace

std::uint64_t CatalogueTheme::size() const noexcept {
    return std::accumulate(files.begin(), files.end(), std::uint64_t{0},
                           [](std::uint64_t sum, const CatalogueFile& file) {
                               return sum + file.size;
                           });
}

std::string CatalogueTheme::addressOf(std::string_view repository, std::string_view path) const {
    std::string address{repository};
    address += "/" + commit + "/themes/" + id + "/";
    address += path;
    return address;
}

std::vector<CatalogueTheme> catalogueOf(std::string_view text) {
    std::vector<CatalogueTheme> themes;
    const json root = json::parse(text, nullptr, false);
    if (!root.is_object() || !root.contains("themes") || !root["themes"].is_array()) {
        return themes;
    }
    for (const json& entry : root["themes"]) {
        CatalogueTheme theme;
        std::string why = readTheme(entry, theme);
        if (why.empty() &&
            std::ranges::find(themes, theme.id, &CatalogueTheme::id) != themes.end()) {
            why = "is listed twice";
        }
        if (!why.empty()) {
            lucent::warn("theme", "the catalogue's theme {} {}; it is left out", theme.id, why);
            continue;
        }
        themes.push_back(std::move(theme));
    }
    return themes;
}

} // namespace opensu::theme
