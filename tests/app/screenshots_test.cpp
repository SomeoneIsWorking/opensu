// Screenshots against a stand-in for gamescopectl, which writes the file or nothing.
#include "app/screenshots.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <utility>
#include <vector>

namespace {

using namespace opensu;
using test::expect;
namespace fs = std::filesystem;
using std::chrono::seconds;

class Asked final : public host::Holder {
  public:
    [[nodiscard]] bool running() const override {
        return false;
    }
};

struct Rig {
    explicit Rig(const std::string& name, bool insideGamescope = true)
        : folder{fs::path{OPENSU_TEST_SCRATCH} / "screenshots" / name / "Pictures" / "openSU"} {
        fs::remove_all(folder.parent_path());
        shots = std::make_unique<app::Screenshots>(
            [this](const std::string& program, const std::vector<std::string>& args) {
                expect(program == "gamescopectl" && args.size() == 2 &&
                           args.front() == "screenshot",
                       "Gamescope is asked for a screenshot");
                asked.emplace_back(args.back());
                return std::make_unique<Asked>();
            },
            insideGamescope, folder,
            [this](const std::string& text, bool error) {
                said.emplace_back(text, error);
            });
    }

    fs::path folder;
    std::vector<fs::path> asked;
    std::vector<std::pair<std::string, bool>> said;
    std::unique_ptr<app::Screenshots> shots;
};

constexpr app::Screenshots::Clock::time_point start{seconds{100}};
constexpr std::chrono::system_clock::time_point shotAt{seconds{1'766'000'000}};

void saysWhenItIsThere() {
    Rig rig{"saved"};
    rig.shots->take(start, shotAt);
    rig.shots->take(start, shotAt);
    rig.shots->service(start + seconds{1});
    expect(rig.asked.size() == 1 && rig.said.empty(), "one at a time, and nothing said before it");
    std::ofstream{rig.asked.front()} << "png";
    rig.shots->service(start + seconds{2});
    expect(rig.said ==
               std::vector<std::pair<std::string, bool>>{
                   {"Screenshot saved in Pictures › openSU.", false}},
           "it says where the picture is once it is written");
    rig.shots->take(start + seconds{3}, shotAt);
    expect(rig.asked.size() == 2 && rig.asked.back() != rig.asked.front(),
           "a second in the same second takes another name");
}

void saysWhenNoneComes() {
    Rig rig{"none"};
    rig.shots->take(start, shotAt);
    rig.shots->service(start + app::Screenshots::writeWait);
    expect(rig.said.size() == 1 && rig.said.front().second, "none written is an error");
}

void needsGamescope() {
    Rig rig{"desktop", false};
    rig.shots->take(start, shotAt);
    expect(rig.asked.empty() && rig.said.size() == 1 && !rig.said.front().second,
           "on a desktop it points at the desktop's own");
}

} // namespace

int main() try {
    saysWhenItIsThere();
    saysWhenNoneComes();
    needsGamescope();
    std::printf("screenshots: all checks passed\n");
    return 0;
} catch (const std::exception& error) {
    std::fprintf(stderr, "screenshots: %s\n", error.what());
    return 1;
}
