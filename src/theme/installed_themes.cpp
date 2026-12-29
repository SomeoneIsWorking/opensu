#include "installed_themes.hpp"

#include <algorithm>
#include <optional>
#include <system_error>
#include <utility>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "fileio/read_whole.hpp"
#include "lucent/log.h"
#include "secrets/crypto.hpp"
#include "theme_check.hpp"
#include "theme_folders.hpp"

namespace opensu::theme {
namespace {

namespace fs = std::filesystem;
using json = nlohmann::json;

constexpr std::string_view markFile = ".catalogue.json";
/// Hidden folders beside the themes: one being put together, one moved aside while its successor
/// takes its place, and one on its way out.
constexpr std::string_view readying = ".getting-";
constexpr std::string_view aside = ".before-";
constexpr std::string_view leaving = ".leaving-";

std::string markOf(const CatalogueTheme& theme) {
    json files = json::array();
    for (const CatalogueFile& file : theme.files) {
        files.push_back({{"path", file.path}, {"size", file.size}, {"sha256", file.sha256}});
    }
    return json{{"id", theme.id}, {"version", theme.version}, {"files", std::move(files)}}.dump(1);
}

/// What the mark in `folder` says, when it is `id`'s: a player's copy of a theme under another name
/// carries a mark that is not.
std::optional<InstalledThemes::Found> markIn(const fs::path& folder, std::string_view id) {
    std::string error;
    const std::optional<std::string> text = fileio::readWhole(folder / markFile, error);
    const json mark = text ? json::parse(*text, nullptr, false) : json{};
    if (!mark.is_object() || mark.value("id", json{}) != id) {
        return std::nullopt;
    }
    InstalledThemes::Found found;
    found.owner = InstalledThemes::Owner::Catalogue;
    if (const json version = mark.value("version", json{}); version.is_string()) {
        found.version = version.get<std::string>();
    }
    for (const json& file : mark.value("files", json::array())) {
        if (!file.is_object() || !file.value("path", json{}).is_string() ||
            !file.value("size", json{}).is_number_unsigned() ||
            !file.value("sha256", json{}).is_string()) {
            return std::nullopt;
        }
        found.files.push_back({.path = file["path"].get<std::string>(),
                               .size = file["size"].get<std::uint64_t>(),
                               .sha256 = file["sha256"].get<std::string>()});
    }
    return found;
}

bool holds(const fs::path& file, const CatalogueFile& listed, const std::stop_token& stop = {}) {
    const std::optional<secrets::crypto::FileDigest> digest =
        secrets::crypto::fileSha256(file, stop);
    return digest && digest->bytes == listed.size && digest->sha256 == listed.sha256;
}

/// Whether the files in `folder` are those of its mark, and no others.
bool untouched(const fs::path& folder, const std::vector<CatalogueFile>& files) {
    std::size_t there = 0;
    std::error_code ec;
    for (fs::recursive_directory_iterator at{folder, ec}; !ec && at != fs::end(at);
         at.increment(ec)) {
        if (at->is_directory(ec) || at->path() == folder / markFile) {
            continue;
        }
        const std::string path = at->path().lexically_relative(folder).generic_string();
        const auto listed = std::ranges::find(files, path, &CatalogueFile::path);
        if (listed == files.end() || !holds(at->path(), *listed)) {
            return false;
        }
        ++there;
    }
    return !ec && there == files.size();
}

std::string removed(const fs::path& folder) {
    std::error_code ec;
    fs::remove_all(folder, ec);
    return ec ? ec.message() : std::string{};
}

} // namespace

fs::path InstalledThemes::beside(std::string_view prefix, std::string_view id) const {
    return root_ / (std::string{prefix} + std::string{id});
}

InstalledThemes::Found InstalledThemes::find(std::string_view id) const {
    const fs::path folder = root_ / id;
    std::error_code ec;
    if (!fs::exists(fs::symlink_status(folder, ec))) {
        return {};
    }
    if (!fs::is_symlink(folder, ec)) {
        if (std::optional<Found> marked = markIn(folder, id);
            marked && untouched(folder, marked->files)) {
            return std::move(*marked);
        }
    }
    Found players;
    players.owner = Owner::Player;
    return players;
}

std::vector<std::string> InstalledThemes::fromCatalogue() const {
    std::vector<std::string> ids;
    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator{root_, ec}) {
        std::string id = entry.path().filename().string();
        if (!id.starts_with('.') && markIn(entry.path(), id)) {
            ids.push_back(std::move(id));
        }
    }
    std::ranges::sort(ids);
    return ids;
}

net::Result<bool> InstalledThemes::install(const std::stop_token& stop, const net::WebClient& web,
                                           std::string_view repository, const CatalogueTheme& theme,
                                           const net::WebClient::Progress& progress) const {
    if (find(theme.id).owner == Owner::Player) {
        return net::Failure{"there is a folder named " + theme.id +
                            " that " OPENSU_DISPLAY_NAME
                            " did not make, or that was changed since"};
    }
    const fs::path ready = beside(readying, theme.id);
    std::string why = removed(ready);
    if (!why.empty()) {
        return net::Failure{std::move(why)};
    }
    net::Result<bool> here = download(stop, web, repository, theme, ready, progress);
    if (!here) {
        why = removed(ready);
        if (!why.empty()) {
            lucent::warn("theme", "{}: {}", ready.string(), why);
        }
        return here;
    }
    why = place(ready, theme.id);
    if (!why.empty()) {
        return net::Failure{std::move(why)};
    }
    lucent::info("theme", "{} {} is in {}", theme.name, theme.version, (root_ / theme.id).string());
    return true;
}

net::Result<bool> InstalledThemes::download(const std::stop_token& stop, const net::WebClient& web,
                                            std::string_view repository,
                                            const CatalogueTheme& theme, const fs::path& folder,
                                            const net::WebClient::Progress& progress) const {
    const std::uint64_t whole = theme.size();
    std::uint64_t before = 0;
    for (const CatalogueFile& file : theme.files) {
        const fs::path target = folder / fs::path{file.path};
        std::error_code ec;
        fs::create_directories(target.parent_path(), ec);
        if (ec) {
            return net::Failure{ec.message()};
        }
        bool over = false;
        const net::Result<net::WebClient::BodyFacts> got =
            web.download(stop, theme.addressOf(repository, file.path), target,
                         [&](std::uint64_t received, std::uint64_t /*total*/) {
                             over = received > file.size;
                             return !over && progress(before + received, whole);
                         });
        if (!got && !over) {
            return got.as<bool>(file.path + ": ");
        }
        if (over || !holds(target, file, stop)) {
            if (stop.stop_requested()) {
                return net::Stopped{};
            }
            return net::Failure{file.path + " is not the file that was published"};
        }
        before += file.size;
    }
    std::string error;
    if (!openWhole(folder, theme.id, Side::Dark, error)) {
        lucent::warn("theme", "the catalogue's {} does not open: {}", theme.id, error);
        return net::Failure{"it needs a newer " OPENSU_DISPLAY_NAME};
    }
    if (!fileio::writeWhole(folder / markFile, markOf(theme), error)) {
        return net::Failure{std::move(error)};
    }
    return true;
}

std::string InstalledThemes::place(const fs::path& ready, std::string_view id) const {
    const fs::path target = root_ / id;
    const fs::path old = beside(aside, id);
    std::error_code ec;
    const bool replaces = fs::exists(target, ec);
    if (replaces) {
        fs::rename(target, old, ec);
        if (ec) {
            static_cast<void>(removed(ready));
            return ec.message();
        }
    }
    fs::rename(ready, target, ec);
    if (ec) {
        std::string why = ec.message();
        if (replaces) {
            fs::rename(old, target, ec);
        }
        static_cast<void>(removed(ready));
        return why;
    }
    if (const std::string why = removed(old); !why.empty()) {
        lucent::warn("theme", "{}: {}", old.string(), why);
    }
    return {};
}

std::string InstalledThemes::remove(std::string_view id) const {
    if (find(id).owner != Owner::Catalogue) {
        return "its folder is not one " OPENSU_DISPLAY_NAME " made, or was changed since";
    }
    const fs::path out = beside(leaving, id);
    std::error_code ec;
    fs::rename(root_ / id, out, ec);
    return ec ? ec.message() : removed(out);
}

void InstalledThemes::settle() const {
    std::error_code ec;
    std::vector<fs::path> left;
    for (const fs::directory_entry& entry : fs::directory_iterator{root_, ec}) {
        const std::string name = entry.path().filename().string();
        if (name.starts_with(readying) || name.starts_with(leaving) || name.starts_with(aside)) {
            left.push_back(entry.path());
        }
    }
    for (const fs::path& folder : left) {
        const std::string name = folder.filename().string();
        if (name.starts_with(aside)) {
            const fs::path target = root_ / name.substr(aside.size());
            if (!fs::exists(target, ec)) {
                fs::rename(folder, target, ec);
                continue;
            }
        }
        if (const std::string why = removed(folder); !why.empty()) {
            lucent::warn("theme", "{}: {}", folder.string(), why);
        }
    }
}

bool newerThan(const CatalogueTheme& theme, const InstalledThemes::Found& found) {
    return found.owner == InstalledThemes::Owner::Catalogue &&
           !std::ranges::is_permutation(theme.files, found.files);
}

} // namespace opensu::theme
