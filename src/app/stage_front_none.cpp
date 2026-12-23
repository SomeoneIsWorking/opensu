#include "stage_front.hpp"

namespace opensu::app {
namespace {

class NoStageFront final : public StageFront {
  public:
    void wantBrowser(std::vector<launch::ProcessId> /*pids*/) override {
    }
    void follow(std::string_view /*game*/, bool /*amongOthers*/) override {
    }
    std::vector<StageWindow> windows() override {
        return {};
    }
    std::string title(std::uint64_t /*window*/) override {
        return {};
    }
    bool pick(std::uint64_t /*window*/) override {
        return false;
    }
    void service() override {
    }
};

} // namespace

std::unique_ptr<StageFront> openStageFront(const display::GameDisplaySource& /*stage*/,
                                           const StageFront::GameProcesses& /*processes*/) {
    return std::make_unique<NoStageFront>();
}

} // namespace opensu::app
