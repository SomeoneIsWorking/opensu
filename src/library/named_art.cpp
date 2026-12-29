#include "named_art.hpp"

#include <algorithm>

#include "rom_titles.hpp"

namespace opensu::library {
namespace {

bool isNumber(std::string_view text) {
    return !text.empty() && std::ranges::all_of(text, [](char c) {
        return c >= '0' && c <= '9';
    });
}

} // namespace

std::optional<NamedArt> namedArt(std::string_view text) {
    const std::size_t slash = text.find('/');
    if (slash == std::string_view::npos) {
        return std::nullopt;
    }
    const std::string_view from = text.substr(0, slash);
    const std::string_view rest = text.substr(slash + 1);
    if (from != "steam" && from != "steamgriddb") {
        return rest.empty() || from.empty()
                   ? std::nullopt
                   : std::optional{NamedArt{.of = std::string{from}, .title = std::string{rest}}};
    }
    const std::size_t end = std::min(rest.find('/'), rest.size());
    if (!isNumber(rest.substr(0, end))) {
        return std::nullopt;
    }
    return NamedArt{.kind = from == "steam" ? NamedArt::Kind::Steam : NamedArt::Kind::SteamGridDb,
                    .of = std::string{rest.substr(0, end)},
                    .title =
                        end == rest.size() ? std::string{} : std::string{rest.substr(end + 1)}};
}

std::string namedArtTitle(std::string_view text) {
    const std::optional<NamedArt> art = namedArt(text);
    if (!art) {
        return {};
    }
    return art->kind == NamedArt::Kind::BoxArt ? roms::cleanTitle(art->title) : art->title;
}

} // namespace opensu::library
