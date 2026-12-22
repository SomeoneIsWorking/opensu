// folder_size: every file under a folder counted once, links and a stop.
#include "fileio/folder_size.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <stop_token>
#include <string>

#include "fileio/atomic_write.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::fileio::folderSize;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

void write(const fs::path& file, std::size_t bytes) {
    std::string error;
    expect(opensu::fileio::writeWhole(file, std::string(bytes, 'x'), error), error.c_str());
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "folder-size"};
    const fs::path& dir = scratch.path();
    fs::create_directories(dir / "game" / "data");
    write(dir / "game" / "start", 10);
    write(dir / "game" / "data" / "level", 300);
    write(dir / "outside", 5000);
    expect(folderSize(dir / "game") == 310U, "the files of every folder under it");
#ifndef _WIN32
    fs::create_symlink(dir / "outside", dir / "game" / "link");
    expect(folderSize(dir / "game") == 310U, "a link is not what it points at");
#endif
    expect(folderSize(dir / "missing") == 0U, "a folder that is not there takes nothing");
    std::stop_source stop;
    stop.request_stop();
    expect(!folderSize(dir / "game", stop.get_token()), "a stop gives it up");
    std::printf("folder_size: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
