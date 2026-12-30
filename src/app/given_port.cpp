#include "given_port.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <system_error>
#include <utility>

#include "fileio/atomic_write.hpp"
#include "fileio/desktop_command.hpp"
#include "library/game_folder.hpp"
#include "lucent/log.h"

namespace opensu::app {
namespace {

namespace fs = std::filesystem;

constexpr std::size_t mostName = 80;

bool control(char c) {
    return static_cast<unsigned char>(c) < 0x20 || c == 0x7f;
}

/// `text` as a string of a desktop entry, on its one line.
std::string entryText(std::string_view text) {
    std::string written;
    for (const char c : text) {
        if (!control(c)) {
            written += c == '\\' ? "\\\\" : std::string(1, c);
        }
    }
    return written;
}

std::string entryOf(const fs::path& start, const lan::wire::PortProgram& program) {
    std::string entry = "[Desktop Entry]\nType=Application\nName=" + entryText(program.name) +
                        "\nExec=" + fileio::desktopCommandWord(start.string()) +
                        "\nPath=" + entryText(start.parent_path().string()) +
                        "\nTerminal=false\nCategories=Game;\n";
    const auto add = [&entry](std::string_view key, const std::string& value) {
        if (!value.empty()) {
            entry += std::string{key} + "=" + entryText(value) + "\n";
        }
    };
    add(library::folder::boxArtKey, program.boxArt);
    add(library::folder::portLabelKey, program.label);
    add(library::folder::portGamesKey, program.games);
    add(library::folder::portOnlineKey, program.online);
    return entry;
}

fs::path entryAt(const fs::path& folder) {
    return folder.parent_path() / (folder.filename().string() + ".desktop");
}

/// What the port of `game` itself is given as.
std::string programOf(const library::Game& game) {
    return game.id + " program";
}

/// `name` as a folder can be called.
std::string plainName(const std::string& name) {
    std::string plain;
    for (const char c : name) {
        const bool kept =
            !control(c) && std::string_view{"/\\:*?\"<>|"}.find(c) == std::string::npos;
        plain += kept ? c : ' ';
    }
    plain.erase(0, plain.find_first_not_of(" ."));
    plain.resize(std::min(plain.size(), mostName));
    plain.erase(plain.find_last_not_of(" .") + 1);
    return plain.empty() ? "Port" : plain;
}

} // namespace

lan::wire::InstallCopy copyOf(const lan::wire::PortProgram& program) {
    return {.id = {},
            .title = program.name,
            .store = library::key(library::Source::Own),
            .storeId = {},
            .platform = program.platform,
            .folder = plainName(program.name)};
}

void giveShared(lan::RomShelf& shelf, const library::Game& game, port::Share share,
                lan::wire::PortInvitation& invitation) {
    if (!share.content.files.empty()) {
        invitation.given =
            shelf.give(game.id, std::move(share.content.folder), std::move(share.content.files));
    }
    if (!share.port.files.empty()) {
        invitation.program = {.given = shelf.give(programOf(game), std::move(share.port.folder),
                                                  std::move(share.port.files)),
                              .file = std::move(share.program),
                              .platform = std::string{lan::RomShelf::platformHere()},
                              .name = game.portOf.empty() ? game.title : game.portOf,
                              .boxArt = game.boxArt,
                              .label = game.declares.label,
                              .games = game.declares.games,
                              .online = game.declares.online};
    }
}

void giveNoMore(lan::RomShelf& shelf, const library::Game& game) {
    shelf.giveNoMore(game.id);
    shelf.giveNoMore(programOf(game));
}

std::string settlePort(const fs::path& arrived, const fs::path& wanted,
                       const lan::wire::PortProgram& program) {
    std::error_code ec;
    fs::path folder = wanted;
    for (int next = 2; fs::exists(folder, ec) || fs::exists(entryAt(folder), ec); ++next) {
        folder = wanted.parent_path() / (wanted.filename().string() + " " + std::to_string(next));
    }
    fs::rename(arrived, folder, ec);
    if (ec) {
        // Another disk.
        ec.clear();
        fs::copy(arrived, folder, fs::copy_options::recursive, ec);
        std::error_code gone;
        fs::remove_all(ec ? folder : arrived, gone);
    }
    if (ec) {
        return "it cannot be put into " + wanted.parent_path().string() + ": " + ec.message();
    }
    lucent::info("ports", "{} is in {}", program.name, folder.string());
    if (library::folder::thisHost() == library::folder::Host::Mac) {
        return {};
    }
    std::string error;
    if (!fileio::writeWhole(entryAt(folder), entryOf(folder / program.file, program), error)) {
        return "its entry cannot be written: " + error;
    }
    return {};
}

} // namespace opensu::app
