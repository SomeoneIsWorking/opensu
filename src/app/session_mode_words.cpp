#include "session_mode_words.hpp"

#include <string>

#include "host/session_mode.hpp"

namespace opensu::app {

RootInstallWords sessionModeWords() {
    return RootInstallWords{
        .cardId = "session.installing",
        .title = "Install session mode",
        .explanation =
            "Session mode starts " OPENSU_DISPLAY_NAME
            " as its own login session: full screen on Gamescope, "
            "with "
            "no desktop under it. You come back with Power, then Switch to desktop, and go again "
            "from the desktop's menu with Switch to " OPENSU_DISPLAY_NAME ".\n\n" +
            std::string{"This installs the session entry in "} +
            std::string{host::sessionDirs.front()} +
            ", Switch to " OPENSU_DISPLAY_NAME " in the desktop's menu, a small session selector at " +
            host::selectorPath + " and a sudo rule in " + host::sudoersRulePath +
            " that lets you run only that selector without a password.\n\n"
            "polkit then asks for the administrator password.",
        .installed = "Session mode installed. Power now has Switch to session mode"};
}

} // namespace opensu::app
