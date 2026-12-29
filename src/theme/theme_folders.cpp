#include "theme_folders.hpp"

#include <algorithm>
#include <system_error>

namespace opensu::theme {
namespace {

bool hasManifest(const std::filesystem::path& folder) {
    std::error_code ec;
    return std::filesystem::is_regular_file(folder / manifestFile, ec);
}

/// Whether `name` is hidden, as a theme still being put together is.
bool hidden(std::string_view name) {
    return name.starts_with('.');
}

/// The folders in `root` with a manifest, by name.
std::vector<std::filesystem::path> foldersIn(const std::filesystem::path& root) {
    std::vector<std::filesystem::path> folders;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator{root, ec}) {
        if (!hidden(entry.path().filename().string()) && entry.is_directory(ec) &&
            hasManifest(entry.path())) {
            folders.push_back(entry.path());
        }
    }
    std::ranges::sort(folders);
    return folders;
}

/// Whether `name` is one shown folder's name: no separator, not a step up.
bool plainName(std::string_view name) {
    return !name.empty() && !hidden(name) && name.find_first_of("/\\") == std::string_view::npos;
}

} // namespace

std::vector<ThemeFolder> ThemeFolders::shipped() const {
    std::vector<ThemeFolder> themes;
    for (const std::filesystem::path& folder : foldersIn(shipped_)) {
        themes.push_back(ThemeFolder{folder.filename().string(), folder});
    }
    std::ranges::stable_partition(themes, [this](const ThemeFolder& theme) {
        return theme.id == default_;
    });
    return themes;
}

std::vector<ThemeFolder> ThemeFolders::user() const {
    std::vector<ThemeFolder> themes;
    // Installed under ~/.local, the assets are the data directory: its folders are the shipped.
    if (oneFolder()) {
        return themes;
    }
    for (const std::filesystem::path& folder : foldersIn(user_)) {
        themes.push_back(
            ThemeFolder{std::string{userThemePrefix} + folder.filename().string(), folder});
    }
    return themes;
}

bool ThemeFolders::oneFolder() const {
    std::error_code ec;
    return std::filesystem::equivalent(user_, shipped_, ec);
}

std::string ThemeFolders::userId(std::string_view folder) const {
    return (oneFolder() ? std::string{} : std::string{userThemePrefix}) + std::string{folder};
}

bool ThemeFolders::holds(std::string_view id) const {
    std::string error;
    const std::optional<ThemeFolder> named = folderOf(id, error);
    return named && hasManifest(named->folder);
}

std::optional<ThemeFolder> ThemeFolders::folderOf(std::string_view id, std::string& error) const {
    if (id.empty()) {
        id = default_;
    }
    if (id.starts_with(userThemePrefix)) {
        const std::string_view folder = id.substr(userThemePrefix.size());
        if (!plainName(folder)) {
            error = std::string{id} + " is not a theme folder name";
            return std::nullopt;
        }
        if (!hasManifest(user_ / folder) && hasManifest(shipped_ / folder)) {
            return ThemeFolder{std::string{folder}, shipped_ / folder};
        }
        return ThemeFolder{std::string{id}, user_ / folder};
    }
    if (!plainName(id)) {
        error = std::string{id} + " is not a theme";
        return std::nullopt;
    }
    return ThemeFolder{std::string{id}, shipped_ / id};
}

} // namespace opensu::theme
