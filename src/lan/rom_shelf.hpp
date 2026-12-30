// rom_shelf — the ROMs this openSU offers paired peers to import: the games of the ROM
// folders it lists (each game's file, or every file of its game folder), grouped by console under
// the folder name they are kept in, and the BIOS files its runner has for each of those consoles;
// and the installed store and games-folder games with a folder of their own (`installs`), each
// one's files walked when a peer asks for them and read only from inside that folder as it is now;
// and the files a running game gives the peers invited to its online game (`give`), known only by
// an id nobody can guess. The listing is worked out when first asked after the catalog changed, off
// the shell's loop. A peer names a file by its kind, ROM folder and path; only a listed file is
// read, so a path outside the folders listed is refused. A file's SHA-256 is worked out on a thread
// of the shelf's the first time it is asked for, and kept while the file's size and time stay. Safe
// from any thread.
#pragma once

#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "library/core_bios.hpp"
#include "library/game.hpp"
#include "wire.hpp"

namespace opensu::lan {

class RomShelf {
  public:
    /// What the shelf is made from.
    struct Contents {
        /// The ROM folders the catalog reads, in its order.
        std::vector<std::filesystem::path> roots;
        /// The catalog's games: its ROMs in those folders are offered, and apart its installs a
        /// store on another openSU can take over.
        std::vector<library::Game> games;
        /// The BIOS files offered for each console, by console key.
        std::map<std::string, std::vector<library::roms::SharedBios>, std::less<>> bios;
    };

    RomShelf();
    ~RomShelf();
    RomShelf(const RomShelf&) = delete;
    RomShelf& operator=(const RomShelf&) = delete;
    RomShelf(RomShelf&&) = delete;
    RomShelf& operator=(RomShelf&&) = delete;

    /// Offers `contents` from now on.
    void share(Contents contents);

    /// What installs here were built for (`wire::InstallCopy::platform`), Windows ones apart.
    [[nodiscard]] static std::string_view platformHere();
    /// Gives the files of `folder` at the paths `files` as `what`, a game's id or more, from now
    /// on, in place of those given for it before: the install id to ask for them by, the same as
    /// before when nothing changed, and what is there; empty when nothing is.
    [[nodiscard]] wire::Given give(const std::string& what, std::filesystem::path folder,
                                   std::vector<std::string> files);
    void giveNoMore(const std::string& what);
    /// Whether `id` is one of `give`'s. A peer that knows it was invited, so it needs no leave to
    /// copy anything else.
    [[nodiscard]] bool gives(std::string_view id);

    /// The consoles and their games, and the installs, as `/lan/roms` lists them. The first after
    /// `share` walks every ROM folder, which takes as long as the disk does.
    [[nodiscard]] wire::Shelf listing();
    /// The installs alone, without waiting for the ROM folders.
    [[nodiscard]] std::vector<wire::InstallCopy> installs();
    /// Every file of listed install `id`, paths inside its folder; nothing when none is listed by
    /// that id or its folder cannot be read whole.
    [[nodiscard]] std::optional<std::vector<wire::RomFile>> installFiles(std::string_view id);
    /// The size of the listed file `ask` names and its SHA-256; a big file's is empty while the
    /// hasher works it out. Nothing when no listed file has that name.
    [[nodiscard]] std::optional<wire::RomFacts> factsOf(const wire::RomAsk& ask);
    /// At most `wire::romChunkBytes` of the listed file `ask` names, from its offset. Nothing, with
    /// `error`, when no listed file has that name, the offset is past its end, or it cannot be
    /// read.
    [[nodiscard]] std::optional<std::string> chunkOf(const wire::RomAsk& ask, std::string& error);

  private:
    struct Listed {
        std::filesystem::path file;
        std::uint64_t bytes{0};
    };
    /// A file's hash, kept for the size and time it had.
    struct Hashed {
        std::uint64_t bytes{0};
        std::int64_t written{0};
        std::string sha256;
    };

    /// The consoles, worked out from `contents_` when they are not yet; with `mutex_` held.
    void build();
    [[nodiscard]] std::optional<Listed> find(const wire::RomAsk& ask);
    /// The folder of listed install `id`, as the catalog has it now.
    [[nodiscard]] std::optional<std::filesystem::path> installFolderOf(std::string_view id);
    void hashAll(const std::stop_token& stop);

    struct Given {
        std::string id;
        std::filesystem::path folder;
        std::vector<std::string> files;
    };
    [[nodiscard]] std::optional<Given> givenBy(std::string_view id);

    struct Install {
        wire::InstallCopy copy;
        std::filesystem::path folder;
    };

    /// Apart from `mutex_`, which a walk of the ROM folders holds.
    std::mutex installsMutex_;
    std::vector<Install> installs_;
    /// By what they are given as.
    std::map<std::string, Given, std::less<>> given_;
    std::mutex mutex_;
    Contents contents_;
    bool built_{false};
    std::vector<wire::RomConsole> consoles_;
    /// Each listed file by "kind root path".
    std::map<std::string, Listed, std::less<>> files_;
    std::map<std::filesystem::path, Hashed> hashes_;
    std::vector<std::filesystem::path> toHash_;
    std::condition_variable_any wake_;
    /// Last, so it stops before what it reads goes.
    std::jthread hasher_;
};

} // namespace opensu::lan
