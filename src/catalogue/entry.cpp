#include "entry.hpp"

#include <algorithm>
#include <numeric>
#include <set>
#include <utility>

#include <nlohmann/json.hpp>

#include "fileio/relative_path.hpp"
#include "lucent/log.h"

namespace opensu::catalogue {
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

/// Whether `path` names a file inside the entry's folder that any system can hold, none of its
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

/// The texts `entry` lists at `key`.
std::vector<std::string> textsAt(const json& entry, const char* key) {
    std::vector<std::string> texts;
    const auto found = entry.find(key);
    if (found == entry.end() || !found->is_array()) {
        return texts;
    }
    for (const json& each : *found) {
        if (each.is_string() && each.get_ref<const std::string&>().size() <= textMost) {
            texts.push_back(each.get<std::string>());
        }
    }
    return texts;
}

/// The list of files `entry` has for this system, and what its folder ends with; null for none.
std::pair<const json*, std::string> filesFor(const json& entry, const Kind& kind) {
    if (kind.systems.empty()) {
        const auto files = entry.find("files");
        return {files == entry.end() ? nullptr : &*files, {}};
    }
    const auto builds = entry.find("builds");
    if (builds == entry.end() || !builds->is_object()) {
        return {};
    }
    for (const std::string& system : kind.systems) {
        if (const auto build = builds->find(system); build != builds->end()) {
            return {&*build, "/" + system};
        }
    }
    return {};
}

std::string lower(std::string text) {
    std::ranges::transform(text, text.begin(), [](char c) {
        return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    });
    return text;
}

/// Reads `files` into `out`; why not, else empty.
std::string readFiles(const json& files, const Kind& kind, Entry& out) {
    if (!files.is_array() || files.empty() || files.size() > kind.filesMost) {
        return "has no list of files, or too many";
    }
    // Two names that differ in case are one file on some systems.
    std::set<std::string> seen;
    for (const json& each : files) {
        File file{.path = textAt(each, "path"), .sha256 = textAt(each, "sha256")};
        if (!plainPath(file.path)) {
            return "names a file outside its folder";
        }
        const auto size = each.find("size");
        if (size == each.end() || !size->is_number_unsigned() ||
            !hexOf(file.sha256, sha256Digits)) {
            return file.path + " has no size and checksum";
        }
        file.size = size->get<std::uint64_t>();
        if (file.size > kind.bytesMost || !seen.insert(lower(file.path)).second) {
            return file.path + " is too large, or listed twice";
        }
        out.files.push_back(std::move(file));
    }
    if (out.size() > kind.bytesMost) {
        return "is larger than it may be";
    }
    if (std::ranges::find(out.files, kind.manifest, &File::path) == out.files.end()) {
        return "has no " + std::string{kind.manifest};
    }
    return {};
}

/// Reads `entry` into `out`, all but its files; why not, else empty.
std::string readEntry(const json& entry, const Kind& kind, Entry& out) {
    out = {.id = textAt(entry, "id"),
           .name = textAt(entry, "name"),
           .author = textAt(entry, "author"),
           .licence = textAt(entry, "licence"),
           .note = textAt(entry, "note"),
           .version = textAt(entry, "version"),
           .styles = textsAt(entry, "styles"),
           .folder = {},
           .preview = textAt(entry, "preview"),
           .files = {}};
    if (out.id.size() > idMost || !madeOf(out.id, "abcdefghijklmnopqrstuvwxyz0123456789-")) {
        return "has no id";
    }
    const std::string commit = textAt(entry, "commit");
    if (out.name.empty() || !hexOf(commit, commitDigits)) {
        return "has no name or commit";
    }
    if (!out.preview.empty() && !plainPath(out.preview)) {
        return "names a picture outside its folder";
    }
    out.folder = commit + "/" + std::string{kind.content} + "/" + out.id;
    return {};
}

} // namespace

std::uint64_t Entry::size() const noexcept {
    return std::accumulate(files.begin(), files.end(), std::uint64_t{0},
                           [](std::uint64_t sum, const File& file) {
                               return sum + file.size;
                           });
}

std::string Entry::addressOf(std::string_view repository, std::string_view path) const {
    std::string address{repository};
    address += "/" + folder + "/";
    address += path;
    return address;
}

std::vector<Entry> entriesOf(std::string_view text, const Kind& kind) {
    std::vector<Entry> entries;
    const json root = json::parse(text, nullptr, false);
    const auto listed = root.find(kind.content);
    if (listed == root.end() || !listed->is_array()) {
        return entries;
    }
    for (const json& each : *listed) {
        Entry entry;
        std::string why = each.is_object() ? readEntry(each, kind, entry) : "is none";
        if (why.empty()) {
            const auto [files, below] = filesFor(each, kind);
            if (files == nullptr && !kind.systems.empty()) {
                continue;
            }
            entry.folder += below;
            why = files == nullptr ? "has no list of files" : readFiles(*files, kind, entry);
        }
        if (why.empty() && std::ranges::find(entries, entry.id, &Entry::id) != entries.end()) {
            why = "is listed twice";
        }
        if (!why.empty()) {
            lucent::warn("catalogue", "the {} {} {}; it is left out", kind.name, entry.id, why);
            continue;
        }
        entries.push_back(std::move(entry));
    }
    return entries;
}

} // namespace opensu::catalogue
