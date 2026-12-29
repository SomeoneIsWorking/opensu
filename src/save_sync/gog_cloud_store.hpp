// gog_cloud_store — GOG games' saves in GOG's cloud (`library::gog::CloudSaves`), for the installed
// Windows build of a game that has them, in the save folders Galaxy's configuration of it names,
// found in the Wine prefix it runs in (`Game::winePrefix`, which the caller fills in). Files are
// read whole and checked before any is written here, one the cloud no longer has is removed here,
// and only files that differ go up.
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "library/gog_auth.hpp"
#include "net/web_client.hpp"
#include "store_cloud.hpp"

namespace opensu::save_sync {

/// The file the record is kept in, under the state dir.
inline constexpr std::string_view gogSavesFile = "gog-saves.json";

class GogCloudStore final : public CloudStore {
  public:
    /// The sign-in is the one kept under `dataDir`.
    GogCloudStore(const std::filesystem::path& dataDir, library::gog::Endpoints endpoints);

    [[nodiscard]] std::string_view id() const override {
        return "gog";
    }
    [[nodiscard]] std::string_view name() const override {
        return "GOG";
    }
    [[nodiscard]] bool serves(const library::Game& game) const override;
    [[nodiscard]] std::optional<CloudLook>
    look(const std::stop_token& stop, const library::Game& game, std::string& error) override;
    [[nodiscard]] std::optional<CloudSaveSet> take(const std::stop_token& stop,
                                                   const library::Game& game, const CloudLook& seen,
                                                   std::string& error) override;
    [[nodiscard]] bool copy(const std::stop_token& stop, const library::Game& game,
                            const CloudLook& seen, const std::filesystem::path& into,
                            std::string& error) override;
    [[nodiscard]] std::optional<CloudSaveSet> give(const std::stop_token& stop,
                                                   const library::Game& game, const CloudLook& seen,
                                                   std::string& error) override;

  private:
    net::WebClient web_;
    library::gog::Auth auth_;
};

} // namespace opensu::save_sync
