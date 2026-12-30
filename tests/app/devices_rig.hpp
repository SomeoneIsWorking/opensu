// What `DevicesController` acts on, faked: the radios, the mixer, the pads, the Xbox adapters'
// sysfs and the screens. The page Settings shows is a plain value a test sets.
#pragma once

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "devices_controller.hpp"
#include "host_fakes.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace opensu::test {

/// A panel and a TV, the panel in use.
class FakeScreens final : public host::Screens {
  public:
    std::optional<std::vector<host::Screen>> read() override {
        return screens;
    }
    std::string use(const std::string& id) override {
        for (host::Screen& screen : screens) {
            screen.inUse = screen.id == id;
        }
        return {};
    }

    std::vector<host::Screen> screens{{"eDP-1", "Built-in screen", "1920x1080 at 120 Hz", true},
                                      {"DP-2", "DisplayPort (DP-2)", "1920x1080 at 60 Hz", false}};
};

struct DevicesRig {
    DevicesRig(gpu2d::ui::Navigator& navigator, audio::SdlSoundPlayer& sounds, bool withBluetooth,
               bool withWifi)
        : volume{std::make_unique<test::FakeMixer>()}, outputs{volume}, bluetooth{radio},
          roster{{[this] {
                      return pads;
                  },
                  [](const gamepad::PadInfo&) {
                      return std::optional{device::BatteryStatus{90, false}};
                  }}},
          preferences{settings::Store{std::filesystem::path{OPENSU_TEST_SCRATCH} /
                                      "devices_controller" / "settings.json"},
                      [](const std::string&) {
                      }},
          calibration{navigator,
                      preferences,
                      *padSource,
                      sounds,
                      std::filesystem::path{OPENSU_TEST_SCRATCH} / "devices_controller" /
                          "calibration",
                      [this](const std::string& text, bool) {
                          said.push_back(text);
                      }},
          keyboardPad{keyboard, touchKeyboard, navigator, device, sounds}, withWifi_{withWifi},
          controller{navigator,
                     {withBluetooth ? &bluetooth : nullptr, roster, outputs, screenSound,
                      calibration, gyro, &screens, gamepad::allyBackButtons,
                      withWifi ? &wifi : nullptr, &keyboardPad},
                     sounds,
                     {[this](const std::string& text, bool) {
                          said.push_back(text);
                      },
                      [] {
                          return std::string{"1920 x 1080 at 60 Hz"};
                      },
                      [this] {
                          return wiiRemotes;
                      },
                      [this] {
                          return device::findXboxDongles(usb);
                      },
                      [this] {
                          page = app::devicesWifiPage;
                      },
                      [this] {
                          return paired;
                      },
                      [this](const std::string& id) {
                          calls.push_back("install games on " + id);
                      },
                      {},
                      [this] {
                          return page;
                      },
                      [this](const std::string& changedPage) {
                          if (changed) {
                              changed(changedPage);
                          }
                      },
                      app::DevicesController::PadChoices{
                          .setPlayer =
                              [this](const std::string& id, std::size_t player) {
                                  calls.push_back(id + " is player " + std::to_string(player));
                              },
                          .vibration =
                              [this](const std::string& key) {
                                  return vibration.contains(key) ? vibration.at(key) : 100;
                              },
                          .setVibration =
                              [this](const std::string& key, int percent) {
                                  vibration[key] = percent;
                              },
                          .colour =
                              [this](const std::string& key) {
                                  return colours.contains(key) ? colours.at(key) : std::string{};
                              },
                          .setColour =
                              [this](const std::string& key, const std::string& colour) {
                                  colours[key] = colour;
                              },
                          .shake =
                              [this](const std::string& id) {
                                  calls.push_back(id + " shakes");
                              }}}} {
        std::filesystem::remove_all(usb.devices);
        std::filesystem::create_directories(usb.devices);
        std::filesystem::remove_all(usb.drivers);
        radio.state = test::pairedPadAndHeadset();
        radioWifi.state = test::onHomeWifi();
        keyboard.setStyle(input::KeyboardStyle::Regular);
        pads = {{"/dev/input/event5", "Pro Pad", "aa", "Pro Pad aa"}};
    }

    /// Shows `shown`, lets the sessions finish what they started.
    void settle() {
        controller.tick(now_);
        for (int attempt = 0; attempt < 2000; ++attempt) {
            bluetooth.poll(app::BluetoothSession::Clock::now(),
                           controller.showsBluetooth() ? app::BluetoothInterest::Scan
                                                       : app::BluetoothInterest::State);
            if (withWifi_) {
                wifi.poll(app::WifiSession::Clock::now(), controller.showsWifi()
                                                              ? app::WifiInterest::Page
                                                              : app::WifiInterest::State);
            }
            const bool wifiSettled = !withWifi_ || (wifi.known() && wifi.busyWith().empty());
            if (bluetooth.known() && bluetooth.busyWith().empty() && wifiSettled && attempt > 5) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds{1});
        }
    }
    /// The next look at what is read from the system's files, Controllers showing.
    void later() {
        now_ += app::DevicesController::controllerRefresh;
        controller.tick(now_);
    }
    /// Settings goes to `next`.
    void show(const std::string& next) {
        page = next;
        settle();
    }
    [[nodiscard]] std::vector<ui::SettingsRow> rows() {
        return test::need(controller.rows(page), "the page shown");
    }
    /// The rows of the pad `id`'s own page.
    [[nodiscard]] std::vector<ui::SettingsRow> padRows(const std::string& id) {
        return controller.padPage("controller:" + id).rows;
    }
    /// The row `id` of the page shown, or of a connected pad's.
    [[nodiscard]] ui::SettingsRow row(const std::string& id) {
        std::vector<ui::SettingsRow> all = rows();
        for (const gamepad::PadInfo& pad : pads) {
            std::ranges::move(padRows(pad.id), std::back_inserter(all));
        }
        for (const ui::SettingsRow& candidate : all) {
            if (candidate.id == id) {
                return candidate;
            }
        }
        test::fail(("a row " + id).c_str());
    }

    /// The page Settings shows; empty with it closed.
    std::string page;
    /// What is told of a page changed here.
    std::function<void(const std::string&)> changed;
    audio::SystemVolume volume;
    app::AudioDevices outputs;
    test::FakeBluetooth radio;
    app::BluetoothSession bluetooth;
    std::vector<gamepad::PadInfo> pads;
    device::WiiRemotes wiiRemotes;
    /// A fake sysfs for the Xbox adapters, empty until a check puts one there.
    device::UsbPlaces usb{
        .devices = std::filesystem::path{OPENSU_TEST_SCRATCH} / "devices_controller" / "usb",
        .drivers = std::filesystem::path{OPENSU_TEST_SCRATCH} / "devices_controller" / "drivers"};
    app::ControllerRoster roster;
    std::vector<std::string> calls;
    std::vector<app::DevicesController::PairedDevice> paired;
    std::map<std::string, int> vibration;
    std::map<std::string, std::string> colours;
    std::vector<std::string> said;
    app::Preferences preferences;
    std::unique_ptr<gamepad::PadSource> padSource{
        gamepad::openPadSource({.hiddenInputs = std::filesystem::path{OPENSU_TEST_SCRATCH} /
                                                "devices_controller" / "pads"})};
    app::PadCalibrationFlow calibration;
    app::GyroCalibration gyro{preferences, *padSource, [this](const std::string& text, bool) {
                                  said.push_back(text);
                              }};
    FakeScreens screens;
    /// The screen openSU shows on; none until a check sets one.
    std::optional<display::DrmScreen> shownScreen;
    app::ScreenSound screenSound{
        [](const std::string&,
           const std::vector<std::string>& args) -> std::optional<audio::CommandOutput> {
            if (args.back() == "cards") {
                return audio::CommandOutput{0, "[]"};
            }
            return audio::CommandOutput{0, R"([{"name":"speakers","description":"Speakers"},
                       {"name":"headphones","description":"Headphones"}])"};
        },
        preferences,
        [this] {
            return shownScreen;
        }};
    test::FakeWifi radioWifi;
    app::WifiSession wifi{radioWifi};
    ui::OnScreenKeyboard keyboard;
    ui::TouchKeyboard touchKeyboard;
    const input::LastDevice device;
    app::KeyboardPad keyboardPad;
    bool withWifi_;
    app::DevicesController::Clock::time_point now_{app::DevicesController::Clock::now()};
    app::DevicesController controller;
};

} // namespace opensu::test
