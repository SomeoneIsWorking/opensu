#include "lutris_prefix.hpp"

#include <algorithm>
#include <system_error>

namespace opensu::library::lutris {
namespace {

namespace fs = std::filesystem;

bool isUnder(const fs::path& file, const fs::path& folder) {
    const fs::path relative = file.lexically_normal().lexically_relative(folder.lexically_normal());
    return !relative.empty() && *relative.begin() != "..";
}

} // namespace

std::vector<fs::path> prefixesOf(const std::vector<Game>& games) {
    std::vector<fs::path> prefixes;
    for (const Game& game : games) {
        if (game.source == Source::Own && !game.winePrefix.empty() &&
            std::ranges::find(prefixes, game.winePrefix) == prefixes.end()) {
            prefixes.push_back(game.winePrefix);
        }
    }
    return prefixes;
}

std::size_t replaceLinks(const fs::path& prefix, const fs::path& lutrisData, std::string& failure) {
    std::size_t replaced = 0;
    for (const char* folder : {"system32", "syswow64"}) {
        std::error_code error;
        // Listed first, as the folder changes below.
        std::vector<fs::path> links;
        for (fs::directory_iterator entry{prefix / "drive_c" / "windows" / folder, error};
             !error && entry != fs::directory_iterator{}; entry.increment(error)) {
            std::error_code unread;
            if (entry->is_symlink(unread) &&
                isUnder(entry->path().parent_path() / fs::read_symlink(entry->path(), unread),
                        lutrisData) &&
                fs::is_regular_file(entry->path(), unread)) {
                links.push_back(entry->path());
            }
        }
        for (const fs::path& link : links) {
            fs::path copy = link;
            copy += ".opensu-new";
            fs::copy_file(link, copy, fs::copy_options::overwrite_existing, error);
            if (!error) {
                fs::rename(copy, link, error);
            }
            if (error) {
                failure = link.string() + ": " + error.message();
                std::error_code left;
                fs::remove(copy, left);
                return replaced;
            }
            ++replaced;
        }
    }
    return replaced;
}

} // namespace opensu::library::lutris
