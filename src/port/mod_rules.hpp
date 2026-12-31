// mod_rules — how a game takes mods, from the file it describes them in
// (sdk/port/mods.schema.json): where they lie, what one is, how it is known and where more are
// found.
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::port {

struct ModRules {
    enum class Root : unsigned char { Data, Config, Program };
    struct Folder {
        Root in{Root::Data};
        std::filesystem::path path{};
    };
    /// The fields of a mod's own file; an empty one is a thing the mods do not say.
    struct About {
        std::filesystem::path file{};
        std::string name{};
        std::string version{};
        std::string author{};
        std::string description{};
        /// The game version it was made for.
        std::string game{};
        /// A picture inside the mod's folder.
        std::filesystem::path picture{};
    };
    struct Site {
        std::string site;
        std::string game;
    };

    Folder folder{};
    /// Endings of a mod that is one file, each with its dot and in lower case.
    std::vector<std::string> files{};
    /// The game unpacks such a file itself, into a folder named as the file without its ending.
    bool unpacked{false};
    /// Nothing when a mod is never a folder.
    std::optional<About> folders{};
    bool ordered{false};
    bool restart{false};
    std::vector<Site> sites{};
};

/// The player's folders and the one the game's program is in.
struct ModPlaces {
    std::filesystem::path data;
    std::filesystem::path config;
    std::filesystem::path program;
};

/// Throws `Broken` (messages.hpp) when `text` is no such description.
[[nodiscard]] ModRules readModRules(std::string_view text);

/// The folder the mods lie in.
[[nodiscard]] std::filesystem::path modsFolder(const ModRules& rules, const ModPlaces& places);

} // namespace opensu::port
