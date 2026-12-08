// The Flatpak watch: an app's link added to an export's `applications` folder, or the folder
// appearing, is noticed once, at most once a period.
#include "library/flatpak_watch.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include <unistd.h>

#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using paintedwall::library::FlatpakWatch;
using Clock = std::chrono::steady_clock;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

void touch(const fs::path& file) {
    std::ofstream{file} << "[Desktop Entry]\n";
}

/// Dates `folder` an hour back, so a change now cannot fall in the same timestamp tick.
void age(const fs::path& folder) {
    fs::last_write_time(folder, fs::file_time_type::clock::now() - std::chrono::hours{1});
}

void anInstallIsNoticed(const fs::path& root) {
    const fs::path user = root / "user";
    const fs::path system = root / "system";
    fs::create_directories(user / "applications");
    age(user / "applications");
    FlatpakWatch watch{{user, system}};
    Clock::time_point now = Clock::now();
    expect(!watch.changed(now), "nothing changed");
    touch(user / "applications" / "org.example.Game.desktop");
    expect(!watch.changed(now + std::chrono::milliseconds{500}),
           "not looked again within a period");
    now += FlatpakWatch::period;
    expect(watch.changed(now), "an app added to the user's export is noticed");
    now += FlatpakWatch::period;
    expect(!watch.changed(now), "and noticed once");
    fs::create_directories(system / "applications");
    now += FlatpakWatch::period;
    expect(watch.changed(now), "the system's export appearing is noticed");
    age(user / "applications");
    now += FlatpakWatch::period;
    expect(watch.changed(now), "a folder's time moving is a change");
    fs::remove(user / "applications" / "org.example.Game.desktop");
    now += FlatpakWatch::period;
    expect(watch.changed(now), "an app removed is noticed");
}

} // namespace

int main() try {
    const fs::path root =
        fs::path{PAINTEDWALL_TEST_SCRATCH} / ("flatpak-watch-" + std::to_string(getpid()));
    fs::remove_all(root);
    anInstallIsNoticed(root);
    fs::remove_all(root);
    std::printf("flatpak_watch: all checks passed\n");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
