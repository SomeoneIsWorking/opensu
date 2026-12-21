// stage_frames: counts the frames a running Gamescope hands each new link, as openSU's stage takes
// them. Run by tools/stage_frames.py, which starts the Gamescope and the window it shows.

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <string_view>
#include <thread>

#include "stage_capture.hpp"

int main(int argc, char** argv) {
    if (argc != 4 || std::string_view{argv[1]} == "--help") {
        std::puts("stage_frames <gamescope socket> <links> <milliseconds each>\n"
                  "Links to the Gamescope one link after another and prints each link's frames.");
        return argc == 2 ? 0 : 2;
    }
    const std::chrono::milliseconds each{std::atoi(argv[3])};
    try {
        for (int link = 0; link < std::atoi(argv[2]); ++link) {
            int frames = 0; // the link's thread writes it, and is gone when it is read
            {
                const auto stage = opensu::stream::StageLink::open(
                    argv[1], [&frames](const opensu::stream::StageFrame&) {
                        ++frames;
                    });
                std::this_thread::sleep_for(each);
            }
            std::printf("%d\n", frames);
            std::fflush(stdout);
        }
    } catch (const std::exception& failure) {
        std::fprintf(stderr, "%s\n", failure.what());
        return 1;
    }
    return 0;
}
