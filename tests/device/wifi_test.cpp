// WifiReader against a fake /sys/class/net and /proc/net/wireless.
#include "device/wifi.hpp"
#include "support/test_main.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>

namespace {

namespace fs = std::filesystem;
using opensu::device::WifiReader;
using opensu::device::WifiStatus;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

fs::path freshRoot(const char* name) {
    const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "wifi" / name;
    fs::remove_all(root);
    fs::create_directories(root / "net");
    return root;
}

void interface(const fs::path& root, const char* name, const char* operstate, bool wireless) {
    const fs::path dir = root / "net" / name;
    fs::create_directories(dir);
    std::ofstream{dir / "operstate"} << operstate << '\n';
    if (wireless) {
        fs::create_directories(dir / "wireless");
    }
}

void table(const fs::path& root, const char* rows) {
    std::ofstream{root / "wireless"}
        << "Inter-| sta-|   Quality        |   Discarded packets               | Missed | WE\n"
           " face | tus | link level noise |  nwid  crypt   frag  retry   misc | beacon | 22\n"
        << rows;
}

void wifi() {
    const fs::path wired = freshRoot("wired");
    interface(wired, "enp8s0", "up", false);
    interface(wired, "lo", "unknown", false);
    expect(!WifiReader{wired / "net", wired / "wireless"}.read(),
           "no wireless interface, no Wi-Fi");

    const fs::path on = freshRoot("on");
    interface(on, "enp8s0", "down", false);
    interface(on, "wlan0", "up", true);
    table(on, "wlan0: 0000   54.  -56.  -256        0      0      0      0      0        0\n");
    const std::optional<WifiStatus> strong = WifiReader{on / "net", on / "wireless"}.read();
    expect(strong && strong->connected && strong->percent == 88, "-56 dBm reads 88%");

    const fs::path off = freshRoot("off");
    interface(off, "wlp1s0", "down", true);
    table(off, "wlp1s0: 0000    0.    0.     0        0      0      0      0      0        0\n");
    const std::optional<WifiStatus> idle = WifiReader{off / "net", off / "wireless"}.read();
    expect(idle && !idle->connected && !idle->percent, "a wireless interface down is offline");

    const fs::path bare = freshRoot("bare");
    interface(bare, "wlp6s0", "up", true);
    const std::optional<WifiStatus> unknown = WifiReader{bare / "net", bare / "wireless"}.read();
    expect(unknown && unknown->connected && !unknown->percent,
           "without /proc/net/wireless (no CONFIG_CFG80211_WEXT) the signal is not known, not 0%");

    const fs::path quality = freshRoot("quality");
    interface(quality, "wlan0", "up", true);
    table(quality, "wlan0: 0000   35.    0.     0        0      0      0      0      0        0\n");
    const std::optional<WifiStatus> half = WifiReader{quality / "net", quality / "wireless"}.read();
    expect(half && half->percent == 50, "a link quality of 35/70 without a dBm level reads 50%");

    expect(WifiReader::percentOf(-100) == 0 && WifiReader::percentOf(-40) == 100,
           "the strength is clamped to 0-100");
}

} // namespace

int main() try {
    wifi();
    std::printf("wifi: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
