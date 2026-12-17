// quick_settings_panel — the Quick settings panel: a toolkit overlay down the right edge, over the
// home screen or a running game. Its tabs show as icons; the chosen tab's categories each head the
// items under them, and an item is a live Settings row (`QuickLayoutEditor`'s pins, looked up
// through `SettingsController`, which also does what the row does). The Game tab lists the running
// game's setting categories instead, each opening the layered editor's page as a panel over it.
// Customize arranges tabs, categories and items by grabbing and moving them, removes them, renames
// a category, changes a tab's icon and adds any Settings row through Add a setting. The Quick
// settings shortcut opens and closes it; Back, Start or a tap beside it closes it. The game is not
// held while it is up, so a change is heard and seen as it is made.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "gpu2d/ui/navigator.hpp"
#include "gpu2d/ui/screen.hpp"

#include "audio/sdl_sound_player.hpp"
#include "device/battery.hpp"
#include "device/power_events.hpp"
#include "device/wifi.hpp"
#include "devices_controller.hpp"
#include "keyboard_pad.hpp"
#include "layered_editor.hpp"
#include "layered_settings.hpp"
#include "quick_layout.hpp"
#include "settings_controller.hpp"
#include "system_controls.hpp"
#include "ui/row_widgets.hpp"
#include "ui/screen_images.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class QuickSettingsPanel final : public ui::RowActions {
  public:
    struct Services {
        QuickLayoutEditor& layout;
        SettingsController& settings;
        /// Read as the panel opens: the brightness and power profile its rows show.
        SystemControls& system;
        ui::ScreenImages& images;
        KeyboardPad& keyboard;
        /// The running game's settings, for the Game tab.
        LayeredSettings& layered;
        /// Devices' rows the panel holds (each pad, the Bluetooth switch), and what they do.
        DevicesController& devices;
        const ui::Chrome& chrome;
        /// The machine's own battery, shown at the panel's top with the clock and Wi-Fi.
        device::BatteryReader battery;
    };

    struct Hooks {
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// The game played now, here or over remote play, or null.
        std::function<const library::Game*()> game;
        /// The time as the top bar shows it.
        std::function<std::string()> clock;
        /// Opens the search card on the Game tab's settings editors.
        OpenSearch search;
    };

    QuickSettingsPanel(gpu2d::ui::Navigator& navigator, Services services,
                       audio::SdlSoundPlayer& sounds, Hooks hooks)
        : navigator_{navigator}, layout_{services.layout}, settings_{services.settings},
          system_{services.system}, images_{services.images}, keyboard_{services.keyboard},
          layered_{services.layered}, devices_{services.devices}, chrome_{services.chrome},
          battery_{services.battery}, sounds_{sounds}, hooks_{std::move(hooks)} {
    }

    /// Opens the panel, or closes it when open.
    void toggle();
    /// Opens the panel on tab `tab`, in Customize when `customize`; open already, it shows that.
    void open(std::size_t tab, bool customize);
    /// Closes the panel and what is over it.
    void close();
    [[nodiscard]] bool isOpen() const;
    /// Whether the tab in view holds `pin`, so what it shows is read now.
    [[nodiscard]] bool shows(const settings::QuickPin& pin) const;

    // What the screens ask.
    [[nodiscard]] QuickLayoutEditor& layout() noexcept {
        return layout_;
    }
    [[nodiscard]] SettingsController& settings() noexcept {
        return settings_;
    }
    [[nodiscard]] ui::ScreenImages& images() noexcept {
        return images_;
    }
    /// The rows leading to the running game's setting pages, and its title; nothing without a
    /// game in front or with nothing to set for it.
    [[nodiscard]] const EditorPages* gamePages();
    /// The settings the Game tab's pages read.
    [[nodiscard]] const settings::SettingLayers& layers() const noexcept {
        return layered_.layersOf();
    }
    [[nodiscard]] std::string gameTitle() const;
    /// The rows `pin` shows now: the Settings row it names, or Devices' rows for a Devices pin;
    /// none when this machine does not show it or the panel cannot hold it.
    [[nodiscard]] std::vector<ui::SettingsRow> rowsOf(const settings::QuickPin& pin);
    /// What does what `pin`'s rows do: Devices for a Devices pin, else Settings through the panel.
    [[nodiscard]] ui::RowActions& actionsOf(const settings::QuickPin& pin);
    /// The name of the page a pin comes from: a Settings page, or Devices.
    [[nodiscard]] std::string pageTitle(const std::string& page) const;
    /// The entry card renaming the category.
    void rename(std::size_t tab, std::size_t category);
    /// The list of icons for the tab.
    void chooseIcon(std::size_t tab);
    /// Browses Settings for a row to add to the category.
    void addSetting(std::size_t tab, std::size_t category);
    /// Tells the player something.
    void say(const std::string& text) const;
    /// The clock, the battery and Wi-Fi as one line; the battery is read again as the panel opens
    /// and when the minute turns, Wi-Fi as NetworkManager last told it, else from the kernel then.
    [[nodiscard]] std::string status();

    void run(const std::string& id, int step) override;
    void setLevel(const std::string& id, int level) override;

  private:
    /// The running game's editor context, read once per game while the panel is open.
    struct GamePages {
        GamePages(LayeredSettings& settings, gpu2d::ui::Navigator& navigator,
                  const ui::Chrome& chrome, OpenSearch search, EditorContext editorContext)
            : context{std::move(editorContext)}, schema{settings.schemaOf(context)},
              pages{settings, navigator,         chrome, std::move(search),
                    context,  EditorLook::Panel, schema, more} {
        }
        GamePages(const GamePages&) = delete;
        GamePages& operator=(const GamePages&) = delete;
        GamePages(GamePages&&) = delete;
        GamePages& operator=(GamePages&&) = delete;
        ~GamePages() = default;

        EditorContext context;
        settings::Schema schema;
        EditorRows more;
        EditorPages pages;
    };

    [[nodiscard]] const gpu2d::ui::Screen* panel() const;
    void closeEntry();

    gpu2d::ui::Navigator& navigator_;
    QuickLayoutEditor& layout_;
    SettingsController& settings_;
    SystemControls& system_;
    ui::ScreenImages& images_;
    KeyboardPad& keyboard_;
    LayeredSettings& layered_;
    DevicesController& devices_;
    const ui::Chrome& chrome_;
    device::BatteryReader battery_;
    device::PowerEvents power_;
    device::WifiReader wifi_;
    audio::SdlSoundPlayer& sounds_;
    Hooks hooks_;
    std::unique_ptr<GamePages> game_;
    /// The clock the battery and Wi-Fi were last read at, and what they read.
    std::string statusClock_;
    bool statusStale_{true};
    std::optional<device::BatteryStatus> batteryNow_;
    std::optional<device::WifiStatus> wifiNow_;
    /// The category the entry card renames, and its name as the card edits it.
    std::size_t namingTab_{};
    std::size_t namingCategory_{};
    std::string draft_;
};

class QuickSettingsScreen final : public gpu2d::ui::Screen {
  public:
    QuickSettingsScreen(QuickSettingsPanel& panel, std::size_t tab, bool customize)
        : Screen{"quickSettings", "Quick settings"}, panel_{panel}, tab_{tab}, editing_{customize} {
    }

    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] gpu2d::Rect area(const gpu2d::Rect& viewport,
                                   const gpu2d::ui::Theme& theme) const override;
    [[nodiscard]] bool overlay() const override {
        return true;
    }
    void paintBackdrop(gpu2d::ui::Painter& painter, const gpu2d::Rect& viewport) const override;
    [[nodiscard]] BackReply back(gpu2d::ui::ActContext& context) override;
    bool act(gpu2d::ui::Action action, gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;
    /// The first setting of the first tab; its tab when it has none.
    [[nodiscard]] std::string initialFocus() const override;
    /// The tab in view, and whether Customize shows it.
    [[nodiscard]] std::size_t tab() const noexcept {
        return tab_;
    }
    [[nodiscard]] bool editing() const noexcept {
        return editing_;
    }

  private:
    gpu2d::ui::ModelRevision<settings::QuickLayout, std::string, std::vector<ui::SettingsRow>,
                             std::string, settings::SettingLayers>
        seen_;
    /// What is held while Customize moves it.
    struct Grab {
        enum class Kind : std::uint8_t { Tab, Category, Item };
        Kind kind{Kind::Item};
        ItemPlace place;
        /// The layout before the grab, put back by B.
        settings::QuickLayout before;
    };

    void buildTabs(gpu2d::ui::Column& root, const gpu2d::ui::Theme& theme,
                   const settings::QuickLayout& layout);
    void buildUse(gpu2d::ui::Column& rows, const settings::QuickTab& tab);
    /// The Game tab: the running game's setting categories.
    void buildGame(gpu2d::ui::Column& rows);
    void buildEdit(gpu2d::ui::Column& rows, const gpu2d::ui::Theme& theme,
                   const settings::QuickTab& tab);
    /// A press on a row or tab in Customize: grabs it, drops what is held, or drops it there.
    void press(Grab::Kind kind, ItemPlace place);
    /// Moves what is held `step` places.
    void move(int step, gpu2d::ui::ActContext& context);
    /// Removes the focused tab, category or item.
    void removeFocused();
    /// The focused row's place in Customize; nothing for another widget.
    [[nodiscard]] std::optional<std::pair<Grab::Kind, ItemPlace>> focusedPlace() const;
    [[nodiscard]] std::size_t tabCount() const;

    QuickSettingsPanel& panel_;
    std::size_t tab_{};
    bool editing_{false};
    std::optional<Grab> grab_;
    /// The Game tab's first row as last built.
    std::string firstGameRow_;
};

} // namespace opensu::app
