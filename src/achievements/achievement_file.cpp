#include "achievement_file.hpp"

#include <cstdint>
#include <fstream>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "lucent/log.h"

namespace opensu::achievements {

std::filesystem::path romAchievementsFile(const std::filesystem::path& folder,
                                          const std::filesystem::path& rom) {
    std::filesystem::path name = rom.stem();
    name += ".achievements.json";
    return folder / name;
}

bool writeAchievements(const std::filesystem::path& file, const std::vector<Achievement>& list,
                       std::string& error) {
    nlohmann::json entries = nlohmann::json::array();
    for (const Achievement& one : list) {
        nlohmann::json entry{{"id", one.id},
                             {"title", one.title},
                             {"text", one.text},
                             {"picture", one.picture},
                             {"lockedPicture", one.lockedPicture}};
        if (one.secret) {
            entry["secret"] = true;
        }
        if (one.unlocked) {
            entry["unlocked"] = *one.unlocked;
        }
        entries.push_back(std::move(entry));
    }
    // A name the server sent in broken UTF-8 is mended rather than thrown at.
    const std::string text = nlohmann::json{{"achievements", std::move(entries)}}.dump(
        1, ' ', false, nlohmann::json::error_handler_t::replace);
    return fileio::writeWhole(file, text, error);
}

std::vector<Achievement> readAchievements(const std::filesystem::path& file) {
    std::vector<Achievement> list;
    std::ifstream in{file, std::ios::binary};
    if (!in) {
        return list;
    }
    try {
        const nlohmann::json root = nlohmann::json::parse(in);
        for (const nlohmann::json& entry : root.at("achievements")) {
            Achievement one{.id = entry.at("id").get<std::string>(),
                            .title = entry.at("title").get<std::string>(),
                            .text = entry.value("text", ""),
                            .secret = entry.value("secret", false),
                            .picture = entry.value("picture", ""),
                            .lockedPicture = entry.value("lockedPicture", ""),
                            .unlocked = {}};
            if (const auto unlocked = entry.find("unlocked"); unlocked != entry.end()) {
                one.unlocked = unlocked->get<std::int64_t>();
            }
            list.push_back(std::move(one));
        }
    } catch (const nlohmann::json::exception& broken) {
        lucent::warn("achievements", "{}: {}", file.string(), broken.what());
        return {};
    }
    return list;
}

} // namespace opensu::achievements
