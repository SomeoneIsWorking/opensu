// epic_cloud — Epic games' saves in Epic's cloud through legendary, for an installed game whose
// metadata says it has cloud saves. legendary's own `sync-saves` compares times only and takes the
// newer side whatever changed, so saves move only with `sync-saves --force-download` or
// `--force-upload`, as `StoreCloud` decides. The cloud's newest save is the one a `-v sync-saves`
// with both transfers skipped compares with, named as its manifest ("2026.11.04-18.09.00.manifest",
// its UTC time): one request for that game's saves, where `list-saves` refreshes legendary's whole
// game list first. The save folder is the one legendary keeps (`info --json --offline`'s
// `install.save_path`), set by a `sync-saves` with both transfers skipped and `--accept-path` when
// it has none.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "store_cloud.hpp"

namespace opensu::save_sync {

/// The file the record is kept in, under the state dir.
inline constexpr std::string_view epicSavesFile = "epic-saves.json";

/// The cloud save of `app` that `-v sync-saves`' output compares with, as its manifest's name;
/// empty for none, nothing when legendary did not check `app`.
[[nodiscard]] std::optional<std::string> cloudSaveIn(std::string_view output, std::string_view app);
/// When a cloud save was made, from its manifest's name; nothing when the name says no time.
[[nodiscard]] std::optional<std::int64_t> cloudSaveTime(std::string_view manifest);

class EpicCloud final : public CloudStore {
  public:
    explicit EpicCloud(std::string legendary = "legendary");

    [[nodiscard]] std::string_view id() const override {
        return "epic";
    }
    [[nodiscard]] std::string_view name() const override {
        return "Epic";
    }
    [[nodiscard]] bool serves(const library::Game& game) const override;
    [[nodiscard]] std::optional<CloudLook>
    look(const std::stop_token& stop, const library::Game& game, std::string& error) override;
    [[nodiscard]] std::optional<CloudSaveSet> take(const std::stop_token& stop,
                                                   const library::Game& game, const CloudLook& seen,
                                                   std::string& error) override;
    /// legendary puts up a set of its own each time and deletes none.
    [[nodiscard]] bool keepsReplaced() const override {
        return true;
    }
    [[nodiscard]] bool copy(const std::stop_token& stop, const library::Game& game,
                            const CloudLook& seen, const std::filesystem::path& into,
                            std::string& error) override;
    [[nodiscard]] std::optional<CloudSaveSet> give(const std::stop_token& stop,
                                                   const library::Game& game, const CloudLook& seen,
                                                   std::string& error) override;

  private:
    /// legendary's output for `arguments`; nothing, with `error`, when it cannot be run or fails.
    [[nodiscard]] std::optional<std::string> legendary(const std::vector<std::string>& arguments,
                                                       std::string& error) const;
    /// The save folder legendary keeps for `app`, set first when it has none; empty, with
    /// `error`, when it can work none out.
    [[nodiscard]] std::filesystem::path saveFolder(const std::string& app,
                                                   std::string& error) const;
    /// The newest cloud save of `app`; nothing, with `error`, when legendary cannot check it.
    [[nodiscard]] std::optional<CloudSaveSet> newestOf(const std::string& app,
                                                       std::string& error) const;

    std::string legendary_;
};

} // namespace opensu::save_sync
