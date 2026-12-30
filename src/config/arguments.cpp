#include "arguments.hpp"

#include <charconv>
#include <utility>

namespace opensu::config {

Arguments Arguments::parse(std::span<const std::string> args) {
    Arguments parsed;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i] == "--render" && i + 1 < args.size()) {
            parsed.renderPath = args[++i];
        } else if (args[i] == "--play" && i + 1 < args.size()) {
            parsed.play = args[++i];
        } else if (args[i] == "--add" && i + 1 < args.size()) {
            parsed.add = args[++i];
        } else if (args[i] == "--check-theme" && i + 1 < args.size()) {
            parsed.checkTheme = args[++i];
        } else if (args[i] == "--running") {
            parsed.onlyRunning = true;
        } else if (args[i] == "--stage-keeper" && i + 2 < args.size()) {
            StageKeeper keeper{.report = args[i + 1]};
            const std::string& owner = args[i + 2];
            const auto [end, error] =
                std::from_chars(owner.data(), owner.data() + owner.size(), keeper.owner);
            if (error == std::errc{} && end == owner.data() + owner.size() && keeper.owner > 0) {
                parsed.stageKeeper = std::move(keeper);
            }
            i += 2;
        } else if (args[i] == "--video-coder" && i + 1 < args.size()) {
            parsed.videoCoder = args[++i];
        } else if (args[i] == "--keyboard") {
            parsed.keyboardPrompts = true;
        } else if (args[i] == "--hidden") {
            parsed.hidden = true;
        } else if (args[i] == "--steam") {
            parsed.steam = true;
        } else if (args[i] == "--stage") {
            parsed.stage = true;
        } else if (args[i] == "--sound") {
            parsed.sound = true;
        } else if (args[i] == "--session") {
            parsed.loginSession = true;
        } else if (args[i] == "--switch-to-session") {
            parsed.switchToSession = true;
        } else if (args[i] == "--help" || args[i] == "-h") {
            parsed.help = true;
        }
    }
    return parsed;
}

} // namespace opensu::config
