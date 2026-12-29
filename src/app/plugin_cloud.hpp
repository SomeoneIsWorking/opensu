// plugin_cloud — a store's cloud saves through its program plugin (`cloud_saves`): the plugin finds
// the save folders and moves the files, `save_sync::StoreCloud` decides.
#pragma once

#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>

#include "library/source.hpp"
#include "plugin/program/client.hpp"
#include "save_sync/store_cloud.hpp"

namespace opensu::app {

class PluginCloud final : public save_sync::CloudStore {
  public:
    explicit PluginCloud(library::Source source) : source_{source} {
    }

    /// Asks `plugin` from now on; null while it is off. Any thread.
    void use(std::shared_ptr<const plugin::program::Client> plugin);
    [[nodiscard]] library::Source source() const noexcept {
        return source_;
    }

    [[nodiscard]] std::string_view id() const override {
        return source_.info().key;
    }
    [[nodiscard]] std::string_view name() const override {
        return source_.info().label;
    }
    [[nodiscard]] bool serves(const library::Game& game) const override;
    [[nodiscard]] std::optional<save_sync::CloudLook>
    look(const std::stop_token& stop, const library::Game& game, std::string& error) override;
    [[nodiscard]] std::optional<save_sync::CloudSaveSet> take(const std::stop_token& stop,
                                                              const library::Game& game,
                                                              const save_sync::CloudLook& seen,
                                                              std::string& error) override;
    [[nodiscard]] bool copy(const std::stop_token& stop, const library::Game& game,
                            const save_sync::CloudLook& seen, const std::filesystem::path& into,
                            std::string& error) override;
    [[nodiscard]] std::optional<save_sync::CloudSaveSet> give(const std::stop_token& stop,
                                                              const library::Game& game,
                                                              const save_sync::CloudLook& seen,
                                                              std::string& error) override;

  private:
    [[nodiscard]] std::shared_ptr<const plugin::program::Client> plugin() const;

    library::Source source_;
    mutable std::mutex mutex_;
    std::shared_ptr<const plugin::program::Client> plugin_;
};

} // namespace opensu::app
