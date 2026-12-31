// mod_shelf — the mods of one game, by what the game says of them (`ModRules`): the ones that lie
// there, what a file the player gives holds, and putting it there and taking it away again. Only
// the files openSU put there are ever replaced or removed; it keeps a list of them.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "mod_rules.hpp"

namespace opensu::port {

/// The file of a mod site a mod was installed from.
struct ModOrigin {
    /// As the game's description names it.
    std::string site{};
    /// The mod and its file, as the site knows them.
    std::string mod{};
    std::string file{};

    bool operator==(const ModOrigin&) const = default;
};

struct Mod {
    /// Its folder's or file's name, which the game knows it by too.
    std::string id;
    /// What it calls itself; its id when it does not say.
    std::string name{};
    std::string version{};
    std::string author{};
    std::string description{};
    /// The game version it was made for.
    std::string game{};
    std::filesystem::path picture{};
    /// openSU put it there, so openSU can take it away.
    bool ours{false};
    /// Nothing for one that came from the player's own file.
    std::optional<ModOrigin> origin{};

    bool operator==(const Mod&) const = default;
};

/// What is in a file the player gives.
struct ModOffer {
    struct Part {
        /// What it says of itself; its picture is not looked at.
        Mod mod;
        /// The folder inside the archive that is the mod, ending in `/`; empty for all of it.
        std::string prefix{};
        /// The one file it is, inside the archive; empty for a folder.
        std::string file{};
        /// openSU put one of this name there before, which this one takes the place of.
        bool replaces{false};
    };
    std::filesystem::path from;
    /// Kept with what is installed.
    std::optional<ModOrigin> origin{};
    std::vector<Part> parts{};
    std::uint64_t bytes{0};
    /// The files that are programs, which the game would run.
    std::vector<std::string> programs{};
};

/// Whether the game runs, which may have the files it unpacked open: it then takes those away
/// itself once it can (sdk/port/README.md).
enum class GameNow : std::uint8_t { Closed, Runs };

/// Throws `Broken` (messages.hpp), in words for the player, where something cannot be done.
class ModShelf {
  public:
    /// The mods in `folder`, the list of openSU's own files in `record`.
    ModShelf(ModRules rules, std::filesystem::path folder, std::filesystem::path record);

    /// By name.
    [[nodiscard]] std::vector<Mod> mods() const;
    /// What `file` would bring; nothing is written.
    [[nodiscard]] ModOffer look(const std::filesystem::path& file) const;
    /// Puts all of `offer` there; one that fails leaves its place as it was.
    void install(const ModOffer& offer, GameNow now = GameNow::Closed) const;
    /// Takes away the files openSU put there for the mod `id` and what the game unpacked from them;
    /// what the game or the player added beside them stays.
    void remove(const std::string& id, GameNow now = GameNow::Closed) const;

    [[nodiscard]] const ModRules& rules() const noexcept {
        return rules_;
    }

  private:
    /// Where the game unpacks the mod `id`, one file; empty when it does not.
    [[nodiscard]] std::filesystem::path unpackedOf(const std::string& id) const;
    /// Takes away `files`, which openSU put there for the mod `id`, and what came of them.
    void clear(const std::string& id, const std::vector<std::string>& files, GameNow now) const;

    ModRules rules_;
    std::filesystem::path folder_;
    std::filesystem::path record_;
};

} // namespace opensu::port
