#include "launch/command.hpp"
#include "volume_control.hpp"

namespace opensu::app {

std::unique_ptr<audio::VolumeBackend> VolumeControl::detect(const config::Config& config,
                                                            bool readOnly) {
    std::unique_ptr<audio::VolumeBackend> backend =
        audio::detectBackend(mixerRunner(), [&config](const std::string& program) {
            return !launch::resolveExecutable(program, config.executablePath).empty();
        });
    if (backend && readOnly) {
        return audio::makeReadOnly(std::move(backend));
    }
    return backend;
}

} // namespace opensu::app
