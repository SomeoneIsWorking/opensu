// given_port — a fan port and its files given for its online game, both sides. The host's: what the
// port shares goes on the shelf with an invitation (`giveShared`). The friend's: the port itself
// (`lan::wire::PortProgram`) is put into the games folder once its files are here, under a name
// nothing there has, with a `.desktop` entry beside it that says what the port says of itself. A
// macOS bundle says that in its own Info.plist.
#pragma once

#include <filesystem>
#include <string>

#include "lan/rom_shelf.hpp"
#include "lan/wire.hpp"
#include "library/game.hpp"
#include "port/messages.hpp"

namespace opensu::app {

/// `program` as a copy of a games-folder game, for `CopyPlaces::folderFor`: its folder is a plain
/// name made of the port's.
[[nodiscard]] lan::wire::InstallCopy copyOf(const lan::wire::PortProgram& program);

/// Puts what `game` shares on `shelf` and into `invitation`, until `giveNoMore`.
void giveShared(lan::RomShelf& shelf, const library::Game& game, port::Share share,
                lan::wire::PortInvitation& invitation);
void giveNoMore(lan::RomShelf& shelf, const library::Game& game);

/// Moves the port in `arrived` to `wanted` or, where that is taken, to the first free name after
/// it; empty, or why it cannot be, with `arrived` left as it is.
[[nodiscard]] std::string settlePort(const std::filesystem::path& arrived,
                                     const std::filesystem::path& wanted,
                                     const lan::wire::PortProgram& program);

} // namespace opensu::app
