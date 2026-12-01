#include "rom_tree.hpp"

namespace paintedwall::library::roms {

std::unique_ptr<RomTree> openRomTree() {
    return std::make_unique<FileTree>();
}

} // namespace paintedwall::library::roms
