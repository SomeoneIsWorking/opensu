// Which handheld this is, against a fake /sys/class/dmi/id.
#include "device/handheld.hpp"
#include "support/test_main.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace {

namespace fs = std::filesystem;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

fs::path fakeDmi(const char* name, const char* product, const char* family) {
    const fs::path dmi = fs::path{OPENSU_TEST_SCRATCH} / "handheld" / name;
    fs::remove_all(dmi);
    fs::create_directories(dmi);
    std::ofstream{dmi / "product_name"} << product << '\n';
    std::ofstream{dmi / "product_family"} << family << '\n';
    return dmi;
}

void allyIsNamedByItsFamily() {
    const fs::path dmi = fakeDmi("ally", "ROG Ally RC71L_RC71L", "ROG Ally");
    expect(opensu::device::rogAlly(dmi), "an Ally's product name names an Ally");
    expect(opensu::device::family(dmi) == "ROG Ally", "its family is its shown name");
}

void unreadableFamilyIsEmpty() {
    const fs::path missing = fs::path{OPENSU_TEST_SCRATCH} / "handheld" / "missing";
    fs::remove_all(missing);
    expect(opensu::device::family(missing).empty(), "no firmware identity names nothing");
    expect(!opensu::device::rogAlly(missing), "nor an Ally");
}

} // namespace

int main() try {
    allyIsNamedByItsFamily();
    unreadableFamilyIsEmpty();
    std::printf("handheld: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
