// device_pages — the ids of the Settings pages about what this machine has and what is connected.
#pragma once

namespace opensu::app {

inline constexpr const char* devicesWifiPage = "wifi";
inline constexpr const char* devicesBluetoothPage = "bluetooth";
inline constexpr const char* devicesControllersPage = "controllers";
inline constexpr const char* devicesDisplayPage = "display";
inline constexpr const char* devicesAudioPage = "audio";
inline constexpr const char* devicesPerformancePage = "power";
/// The devices paired over the LAN.
inline constexpr const char* devicesPairedPage = "paired";

} // namespace opensu::app
