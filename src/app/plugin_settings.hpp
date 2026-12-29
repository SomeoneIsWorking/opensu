// plugin_settings — the Settings screen's Plugins category: each plugin with a switch, where it
// came from, its version, what it can read and reach, and how it is doing (its report, its last
// fault, or why it stopped or was refused). Turning on a plugin the player added first asks, the
// question listing its permissions in words. One with an account has a row that signs in or out.
// Below them are the plugins openSU's repository offers (`catalogue::Downloads`), each with Add;
// one that came is asked about at once, and can be updated and removed.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "catalogue/downloads.hpp"
#include "observe/observable.hpp"
#include "plugin_account_job.hpp"
#include "plugin_service.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class PluginSettings {
  public:
    /// Signs the player in to or out of a plugin's account.
    using Account = std::function<void(library::Source plugin, PluginAccountJob::Task task)>;

    struct Hooks {
        Account account;
        /// A toast.
        std::function<void(const std::string& text, bool error)> say;
    };

    /// The questions go on `navigator`.
    PluginSettings(PluginService& plugins, catalogue::Downloads& downloads,
                   gpu2d::ui::Navigator& navigator, audio::SdlSoundPlayer& sounds,
                   std::filesystem::path home, Hooks hooks)
        : plugins_{plugins}, downloads_{downloads}, navigator_{navigator}, sounds_{sounds},
          home_{std::move(home)}, hooks_{std::move(hooks)} {
    }

    /// The category's id, which its rows' ids start with.
    static constexpr std::string_view categoryId = "plugins";

    [[nodiscard]] ui::SettingsCategory page() const;
    [[nodiscard]] static bool owns(const std::string& id);
    /// Acts on row `id`: A on a plugin's switch turns it off, on, or asks first.
    void run(const std::string& id, int step);
    /// Whether the plugin `id` is on this device, on or off; unknown, so false, while Plugins are
    /// off as a whole.
    [[nodiscard]] bool has(std::string_view id) const {
        return find(id) != nullptr;
    }
    /// Turns the plugin `id` on, asking the player first where it has to; one that is not here is
    /// downloaded from openSU's repository before that. While Plugins are on.
    void bringOn(const std::string& id);
    /// Each frame, `shown` while the category is: reads the list of plugins to add when it opens,
    /// and takes what was downloaded or removed.
    void service(bool shown);
    /// Changes with what is offered and downloading.
    [[nodiscard]] const observe::Observable<std::uint64_t>& offers() const noexcept {
        return offers_;
    }

  private:
    void addOffers(ui::SettingsCategory& page, const catalogue::Downloads::Standing& offers) const;
    void take(const catalogue::Downloads::Ended& ended, bool shown);
    void turnOn(const plugin::PluginInfo& info);
    /// Gets the plugin `id` or its update, or calls that off while it is under way.
    void get(const std::string& id);
    void askRemove(const plugin::PluginInfo& info);
    [[nodiscard]] const plugin::PluginInfo* find(std::string_view id) const;
    /// Whether openSU put `info` here from its repository.
    [[nodiscard]] bool downloaded(const plugin::PluginInfo& info) const;
    void ask(const plugin::PluginInfo& info);
    void account(const plugin::PluginInfo& info);
    [[nodiscard]] std::string luaConsent(const plugin::PluginInfo& info,
                                         const std::string& from) const;
    void confirm(const plugin::PluginInfo& info, std::string body);

    PluginService& plugins_;
    catalogue::Downloads& downloads_;
    gpu2d::ui::Navigator& navigator_;
    audio::SdlSoundPlayer& sounds_;
    std::filesystem::path home_;
    Hooks hooks_;
    observe::Observable<std::uint64_t> offers_;
    bool wasShown_{false};
    /// The plugin `bringOn` downloads; empty for none.
    std::string wanted_;
};

} // namespace opensu::app
