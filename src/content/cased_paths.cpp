#include "cased_paths.hpp"

#include <system_error>

#include "lucent/text.h"

namespace opensu::content {

namespace fs = std::filesystem;

fs::path CasedPaths::operator()(std::string_view path) {
    fs::path place = root_;
    std::string folder;
    while (!path.empty()) {
        const std::size_t slash = path.find('/');
        const std::string name{path.substr(0, slash)};
        path = slash == std::string_view::npos ? std::string_view{} : path.substr(slash + 1);
        Names& names = namesIn(folder, place);
        const std::string folded = lucent::text::ascii_lower(name);
        place /= names.emplace(folded, name).first->second;
        folder += "/" + folded;
    }
    return place;
}

CasedPaths::Names& CasedPaths::namesIn(const std::string& folder, const fs::path& place) {
    const auto [found, fresh] = known_.try_emplace(folder);
    if (fresh) {
        std::error_code ec;
        for (const fs::directory_entry& entry : fs::directory_iterator{place, ec}) {
            const std::string name = entry.path().filename().string();
            found->second.emplace(lucent::text::ascii_lower(name), name);
        }
    }
    return found->second;
}

} // namespace opensu::content
