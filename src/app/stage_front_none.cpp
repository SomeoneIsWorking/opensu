#include "stage_front.hpp"

namespace opensu::app {
namespace {

class NoStageFront final : public StageFront {
  public:
    void want(Layer /*layer*/, std::vector<launch::ProcessId> /*pids*/) override {
    }
    void service() override {
    }
};

} // namespace

std::unique_ptr<StageFront> openStageFront(const display::GameDisplay& /*stage*/) {
    return std::make_unique<NoStageFront>();
}

} // namespace opensu::app
