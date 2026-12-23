#include "rom_systems.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>

namespace opensu::library::roms {
namespace {

namespace fs = std::filesystem;

/// How deep a game folder is searched for its file: Switch dumps nest one level, Wii U and PS3
/// games two.
constexpr int folderDepth = 3;

/// A Switch title id in a dump's name: `[0100ABCD12345000]`.
constexpr std::size_t titleIdDigits = 16;

std::string lower(std::string_view text) {
    std::string out{text};
    std::ranges::transform(out, out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

std::string folderKey(std::string_view name) {
    std::string out;
    for (const unsigned char c : name) {
        if (std::isalnum(c) != 0) {
            out.push_back(static_cast<char>(std::tolower(c)));
        }
    }
    return out;
}

/// Compressed images, which never hold a hole once written whole.
constexpr auto packedExtensions = std::to_array<std::string_view>(
    {".chd", ".cso", ".zso", ".rvz", ".wia", ".gcz", ".zip", ".7z", ".pbp", ".nsz", ".xcz"});

/// A file that holds data: not hidden (a `._` resource fork, a tool's own file), not empty (the
/// name of a file a download has not filled yet) and, for a compressed image, written whole (a
/// download still running or left unfinished leaves holes).
bool holdsData(const RomNode& file) {
    if (file.name.starts_with('.') || file.size == 0) {
        return false;
    }
    const std::string extension = lower(fs::path{file.name}.extension().string());
    return !file.unwritten ||
           std::ranges::find(packedExtensions, extension) == packedExtensions.end();
}

bool isGameFile(const RomSystem& system, const RomNode& file) {
    const std::string extension = lower(fs::path{file.name}.extension().string());
    return holdsData(file) &&
           std::ranges::find(system.extensions, extension) != system.extensions.end();
}

/// Matches one path component against a pattern with at most one `*`.
bool matches(std::string_view pattern, const std::string& name) {
    const std::string wanted = lower(pattern);
    const std::size_t star = wanted.find('*');
    if (star == std::string::npos) {
        return wanted == name;
    }
    const std::string_view head = std::string_view{wanted}.substr(0, star);
    const std::string_view tail = std::string_view{wanted}.substr(star + 1);
    return name.size() >= head.size() + tail.size() && name.starts_with(head) &&
           name.ends_with(tail);
}

/// The file `marker` names inside `folder`, if there is one.
std::optional<fs::path> findMarker(const RomTree& tree, const RomNode& folder,
                                   std::string_view marker) {
    std::vector<RomNode> here{folder};
    std::size_t start = 0;
    while (start <= marker.size()) {
        const std::size_t end = std::min(marker.find('/', start), marker.size());
        const std::string_view part = marker.substr(start, end - start);
        std::vector<RomNode> next;
        for (const RomNode& dir : here) {
            for (RomNode& entry : tree.children(dir.location).value_or(std::vector<RomNode>{})) {
                if (matches(part, lower(entry.name))) {
                    next.push_back(std::move(entry));
                }
            }
        }
        here = std::move(next);
        if (end == marker.size()) {
            break;
        }
        start = end + 1;
    }
    for (const RomNode& found : here) {
        if (!found.folder) {
            return found.location;
        }
    }
    return std::nullopt;
}

/// An update or DLC beside the base game, by the names dumps give them.
bool isAddOn(const RomNode& file) {
    const std::string name = lower(file.name);
    if (name.find("update") != std::string::npos || name.find("dlc") != std::string::npos) {
        return true;
    }
    // A Switch title id not ending in 000 is an update (800) or an add-on.
    for (std::size_t open = name.find('['); open != std::string::npos;
         open = name.find('[', open + 1)) {
        const std::string_view id = std::string_view{name}.substr(open + 1, titleIdDigits);
        if (id.size() == titleIdDigits && open + 1 + titleIdDigits < name.size() &&
            name[open + 1 + titleIdDigits] == ']' &&
            std::ranges::all_of(
                id,
                [](unsigned char c) {
                    return std::isxdigit(c) != 0;
                })) {
            return !id.ends_with("000");
        }
    }
    // A version tag other than [v0] marks an update.
    const std::size_t tag = name.find("[v");
    return tag != std::string::npos && tag + 2 < name.size() && name[tag + 2] != '0';
}

/// The files of `system` under `folder`, `depth` levels down at most.
void collectGames(const RomTree& tree, const RomSystem& system, const fs::path& folder, int depth,
                  std::vector<RomNode>& files) {
    for (RomNode& entry : tree.children(folder).value_or(std::vector<RomNode>{})) {
        if (entry.folder) {
            if (depth > 0) {
                collectGames(tree, system, entry.location, depth - 1, files);
            }
        } else if (isGameFile(system, entry)) {
            files.push_back(std::move(entry));
        }
    }
}

constexpr auto systems = std::to_array<RomSystem>({
    {"nes",
     "NES",
     "Nintendo - Nintendo Entertainment System",
     {"nes", "famicom", "nintendoentertainmentsystem"},
     {".nes", ".fds"},
     {},
     {".nes", ".fds"}},
    {"snes",
     "Super Nintendo",
     "Nintendo - Super Nintendo Entertainment System",
     {"snes", "superfamicom", "supernintendo", "sfc"},
     {".sfc", ".smc"},
     {},
     {".sfc", ".smc"}},
    {"gb", "Game Boy", "Nintendo - Game Boy", {"gb", "gameboy"}, {".gb"}, {}, {".gb"}},
    {"gbc",
     "Game Boy Color",
     "Nintendo - Game Boy Color",
     {"gbc", "gameboycolor"},
     {".gbc"},
     {},
     {".gbc"}},
    {"gba",
     "Game Boy Advance",
     "Nintendo - Game Boy Advance",
     {"gba", "gameboyadvance"},
     {".gba"},
     {},
     {".gba"}},
    {"n64",
     "Nintendo 64",
     "Nintendo - Nintendo 64",
     {"n64", "nintendo64"},
     {".z64", ".n64", ".v64"},
     {},
     {".z64", ".n64", ".v64"}},
    {"nds",
     "Nintendo DS",
     "Nintendo - Nintendo DS",
     {"nds", "ds", "nintendods"},
     {".nds"},
     {},
     {".nds"}},
    {"n3ds",
     "Nintendo 3DS",
     "Nintendo - Nintendo 3DS",
     {"3ds", "n3ds", "nintendo3ds"},
     {".3ds", ".cci", ".cxi"},
     {},
     {".3ds", ".cci", ".cxi"}},
    {"gc",
     "GameCube",
     "Nintendo - GameCube",
     {"gc", "gamecube", "ngc"},
     {".rvz", ".iso", ".gcm", ".gcz", ".ciso"},
     {},
     {".gcm"}},
    {"wii", "Wii", "Nintendo - Wii", {"wii"}, {".rvz", ".iso", ".wbfs", ".wia"}, {}, {".wbfs"}},
    {"wiiu",
     "Wii U",
     "Nintendo - Wii U",
     {"wiiu"},
     {".wux", ".wud", ".wua", ".rpx"},
     {"code/*.rpx"},
     {".wux", ".wud", ".wua"}},
    {"switch",
     "Nintendo Switch",
     "",
     {"switch", "nintendoswitch", "ns"},
     {".nsp", ".xci", ".nsz", ".xcz"},
     {},
     {".nsp", ".xci", ".nsz", ".xcz"}},
    {"psx",
     "PlayStation",
     "Sony - PlayStation",
     {"psx", "ps1", "playstation", "psxchd", "ps1chd"},
     {".chd", ".cue", ".pbp", ".m3u"},
     {},
     {}},
    {"ps2",
     "PlayStation 2",
     "Sony - PlayStation 2",
     {"ps2", "playstation2"},
     {".chd", ".iso", ".cso"},
     {},
     {}},
    {"ps3",
     "PlayStation 3",
     "Sony - PlayStation 3",
     {"ps3", "playstation3"},
     {".iso"},
     {"ps3_game/usrdir/eboot.bin"},
     {}},
    {"ps4",
     "PlayStation 4",
     "Sony - PlayStation 4",
     {"ps4", "playstation4"},
     {},
     {"eboot.bin"},
     {}},
    {"psp",
     "PSP",
     "Sony - PlayStation Portable",
     {"psp", "playstationportable"},
     {".iso", ".cso"},
     {},
     {}},
    {"mastersystem",
     "Master System",
     "Sega - Master System - Mark III",
     {"mastersystem", "segamastersystem", "sms", "markiii"},
     {".sms"},
     {},
     {".sms"}},
    {"megadrive",
     "Mega Drive",
     "Sega - Mega Drive - Genesis",
     {"megadrive", "genesis", "segamegadrive", "segagenesis", "megadrivegenesis", "md"},
     {".md", ".gen", ".smd", ".bin", ".68k"},
     {},
     {".gen", ".smd", ".68k"}},
    {"segacd",
     "Sega CD",
     "Sega - Mega-CD - Sega CD",
     {"segacd", "megacd", "segamegacd", "megacdsegacd"},
     {".chd", ".cue", ".m3u"},
     {},
     {}},
    {"sega32x",
     "Sega 32X",
     "Sega - 32X",
     {"sega32x", "32x", "genesis32x"},
     {".32x", ".bin"},
     {},
     {".32x"}},
    {"gamegear",
     "Game Gear",
     "Sega - Game Gear",
     {"gamegear", "segagamegear", "gg"},
     {".gg"},
     {},
     {".gg"}},
    {"dreamcast",
     "Dreamcast",
     "Sega - Dreamcast",
     {"dreamcast", "dc"},
     {".chd", ".gdi", ".cdi"},
     {},
     {".gdi"}},
    {"xbox", "Xbox", "Microsoft - Xbox", {"xbox"}, {".iso"}, {}, {}},
    {"xbox360",
     "Xbox 360",
     "Microsoft - Xbox 360",
     {"xbox360", "x360"},
     {".iso", ".xex", ".zar"},
     {},
     {".zar"}},
    {"pcengine",
     "PC Engine",
     "NEC - PC Engine - TurboGrafx 16",
     {"pcengine", "pce", "turbografx16", "turbografx", "tg16", "supergrafx"},
     {".pce", ".sgx"},
     {},
     {".pce", ".sgx"}},
    {"ngpc",
     "Neo Geo Pocket",
     "SNK - Neo Geo Pocket Color",
     {"ngpc", "ngp", "neogeopocket", "neogeopocketcolor"},
     {".ngp", ".ngc", ".ngpc", ".npc"},
     {},
     {".ngp", ".ngc", ".ngpc", ".npc"}},
    {"wonderswancolor",
     "WonderSwan",
     "Bandai - WonderSwan Color",
     {"wonderswancolor", "wonderswan", "ws", "wsc"},
     {".wsc", ".ws"},
     {},
     {".wsc", ".ws"}},
    {"atari2600",
     "Atari 2600",
     "Atari - 2600",
     {"atari2600", "2600"},
     {".a26", ".bin"},
     {},
     {".a26"}},
    {"atari7800", "Atari 7800", "Atari - 7800", {"atari7800", "7800"}, {".a78"}, {}, {".a78"}},
    {"atarilynx", "Atari Lynx", "Atari - Lynx", {"atarilynx", "lynx"}, {".lnx"}, {}, {".lnx"}},
    {"arcade", "Arcade", "MAME", {"arcade", "mame", "fbneo"}, {".zip"}, {}, {}},
});

} // namespace

std::span<const RomSystem> romSystems() {
    return systems;
}

const RomSystem* systemForFolder(std::string_view folderName) {
    const std::string key = folderKey(folderName);
    for (const RomSystem& system : romSystems()) {
        if (std::ranges::find(system.folders, key) != system.folders.end()) {
            return &system;
        }
    }
    return nullptr;
}

const RomSystem* systemForFile(std::string_view fileName) {
    const std::string extension = lower(fs::path{fileName}.extension().string());
    for (const RomSystem& system : romSystems()) {
        if (std::ranges::find(system.loose, extension) != system.loose.end()) {
            return &system;
        }
    }
    return nullptr;
}

std::optional<RootTop> readRoot(const RomTree& tree, const fs::path& root) {
    std::optional<std::vector<RomNode>> children = tree.children(root);
    if (!children) {
        return std::nullopt;
    }
    RootTop top;
    top.children = std::move(*children);
    for (const RomNode& child : top.children) {
        if (child.folder) {
            if (const RomSystem* system = systemForFolder(child.name)) {
                top.folders.push_back({system, child});
            }
        } else if (const RomSystem* system = systemForFile(child.name);
                   system != nullptr && holdsData(child)) {
            top.loose.push_back({system, child});
        } else if (std::ranges::any_of(romSystems(), [&child](const RomSystem& any) {
                       return isGameFile(any, child);
                   })) {
            ++top.leftOut;
        }
    }
    return top;
}

bool holdsGames(const RomTree& tree, const RootTop& top) {
    if (!top.loose.empty()) {
        return true;
    }
    return std::ranges::any_of(top.folders, [&tree](const RootEntry& folder) {
        const std::vector<RomNode> entries =
            tree.children(folder.node.location).value_or(std::vector<RomNode>{});
        return std::ranges::any_of(entries, [&](const RomNode& entry) {
            return gameFile(tree, *folder.system, entry).has_value();
        });
    });
}

const RomSystem* systemByKey(std::string_view key) {
    const auto found = std::ranges::find(romSystems(), key, &RomSystem::key);
    return found == romSystems().end() ? nullptr : &*found;
}

std::optional<fs::path> gameFile(const RomTree& tree, const RomSystem& system,
                                 const RomNode& entry) {
    if (!entry.folder) {
        if (isGameFile(system, entry)) {
            return entry.location;
        }
        return std::nullopt;
    }
    for (const std::string_view marker : system.markers) {
        if (std::optional<fs::path> found = findMarker(tree, entry, marker)) {
            return found;
        }
    }
    std::vector<RomNode> files;
    collectGames(tree, system, entry.location, folderDepth, files);
    if (files.empty()) {
        return std::nullopt;
    }
    std::vector<RomNode> bases;
    std::ranges::copy_if(files, std::back_inserter(bases), [](const RomNode& file) {
        return !isAddOn(file);
    });
    const std::vector<RomNode>& pool = bases.empty() ? files : bases;
    return std::ranges::max_element(pool, {}, &RomNode::size)->location;
}

std::string systemLabel(std::string_view key) {
    const RomSystem* system = systemByKey(key);
    return system != nullptr ? std::string{system->label} : std::string{key};
}

} // namespace opensu::library::roms
