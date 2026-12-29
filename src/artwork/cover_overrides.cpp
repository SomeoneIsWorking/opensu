#include "cover_overrides.hpp"

#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>
#include <variant>

#include "fileio/atomic_write.hpp"
#include "libretro_index.hpp"
#include "lucent/log.h"

namespace opensu::artwork {
namespace {

namespace fs = std::filesystem;

bool isFile(const fs::path& file) {
    std::error_code ec;
    return fs::is_regular_file(file, ec);
}

fs::path withSuffix(fs::path file, std::string_view suffix) {
    file += std::string{suffix};
    return file;
}

} // namespace

CoverOverrides::CoverOverrides(fs::path chosenDir, fs::path fittedDir)
    : chosenDir_{std::move(chosenDir)}, fittedDir_{std::move(fittedDir)} {
}

fs::path CoverOverrides::chosenPath(std::string_view id) const {
    return chosenDir_ / encodeSegment(id);
}

fs::path CoverOverrides::ownMarker(std::string_view id) const {
    return withSuffix(chosenPath(id), ".own");
}

fs::path CoverOverrides::fittedPath(std::string_view id, CoverShape shape) const {
    fs::path square = fittedDir_ / encodeSegment(id);
    switch (shape) {
    case CoverShape::Portrait:
        return withSuffix(square, ".portrait");
    case CoverShape::Landscape:
        return withSuffix(square, ".landscape");
    case CoverShape::Square:
        break;
    }
    return square;
}

fs::path CoverOverrides::shown(std::string_view id, CoverShape shape, std::string_view kept) const {
    const std::string_view choice = kept.empty() ? id : kept;
    if (const fs::path chosen = chosenPath(choice); isFile(chosen)) {
        return chosen;
    }
    if (const fs::path fitted = fittedPath(id, shape); !keptOwn(choice) && isFile(fitted)) {
        return fitted;
    }
    return {};
}

fs::path CoverOverrides::shown(const library::Game& game, CoverShape shape) const {
    const std::string_view kept = library::dataId(game);
    if (game.ownCover) {
        const fs::path chosen = chosenPath(kept);
        return isFile(chosen) ? chosen : fs::path{};
    }
    fs::path cover = shown(game.id, shape, kept);
    if (!cover.empty() || !game.artwork.empty()) {
        return cover;
    }
    for (const CoverShape other :
         {CoverShape::Portrait, CoverShape::Square, CoverShape::Landscape}) {
        if (cover = shown(game.id, other, kept); !cover.empty()) {
            break;
        }
    }
    return cover;
}

bool CoverOverrides::keptOwn(std::string_view id) const {
    return isFile(ownMarker(id));
}

bool CoverOverrides::holdsChoice(std::string_view id) const {
    return isFile(chosenPath(id)) || keptOwn(id);
}

void CoverOverrides::copyChoice(std::string_view from, std::string_view to) const {
    std::error_code ec;
    for (const auto& [source, target] :
         {std::pair{chosenPath(from), chosenPath(to)}, std::pair{ownMarker(from), ownMarker(to)}}) {
        if (isFile(source)) {
            fs::copy_file(source, target, fs::copy_options::overwrite_existing, ec);
        }
        if (ec) {
            lucent::warn("artwork", "{}: copying a chosen cover: {}", to, ec.message());
        }
    }
}

bool CoverOverrides::wantsFit(std::string_view id, CoverShape shape,
                              ArtworkStore::Clock::time_point now, std::string_view kept) const {
    if (holdsChoice(kept.empty() ? id : kept) || isFile(fittedPath(id, shape))) {
        return false;
    }
    std::error_code ec;
    const fs::file_time_type missed =
        fs::last_write_time(withSuffix(fittedPath(id, shape), ".miss"), ec);
    return ec || now - missed >= ArtworkStore::missLifetime;
}

void CoverOverrides::apply(std::vector<library::ShelfItem>& shelf, CoverShape shape) const {
    for (library::ShelfItem& item : shelf) {
        if (auto* game = std::get_if<library::Game>(&item)) {
            if (fs::path cover = shown(*game, shape); !cover.empty()) {
                game->artwork = std::move(cover);
            }
        }
    }
}

bool CoverOverrides::choose(std::string_view id, std::string_view bytes, std::string& error) const {
    if (!fileio::writeWhole(chosenPath(id), bytes, error)) {
        return false;
    }
    std::error_code ec;
    fs::remove(ownMarker(id), ec);
    return true;
}

bool CoverOverrides::chooseOwn(std::string_view id, std::string& error) const {
    std::error_code ec;
    fs::remove(chosenPath(id), ec);
    return fileio::writeWhole(ownMarker(id), {}, error);
}

bool CoverOverrides::keepLookup(const fs::path& fitted, std::string_view lookup,
                                std::string& error) {
    return fileio::writeWhole(withSuffix(fitted, ".for"), lookup, error);
}

bool CoverOverrides::fit(std::string_view id, CoverShape shape, std::string_view bytes,
                         std::string_view lookup, std::string& error) const {
    const fs::path fitted = fittedPath(id, shape);
    return keepLookup(fitted, lookup, error) && fileio::writeWhole(fitted, bytes, error);
}

void CoverOverrides::recordFitMiss(std::string_view id, CoverShape shape,
                                   std::string_view lookup) const {
    const fs::path fitted = fittedPath(id, shape);
    std::string error;
    if (!keepLookup(fitted, lookup, error) ||
        !fileio::writeWhole(withSuffix(fitted, ".miss"), {}, error)) {
        lucent::warn("artwork", "{}", error);
    }
}

void CoverOverrides::forgetOtherFit(std::string_view id, CoverShape shape,
                                    std::string_view lookup) const {
    const fs::path fitted = fittedPath(id, shape);
    const fs::path miss = withSuffix(fitted, ".miss");
    if (!isFile(fitted) && !isFile(miss)) {
        return;
    }
    const fs::path kept = withSuffix(fitted, ".for");
    std::ifstream in{kept, std::ios::binary};
    if (in && std::string{std::istreambuf_iterator<char>{in}, {}} == lookup) {
        return;
    }
    std::error_code ec;
    fs::remove(fitted, ec);
    fs::remove(miss, ec);
    fs::remove(kept, ec);
}

} // namespace opensu::artwork
