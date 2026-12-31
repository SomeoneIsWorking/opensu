#include "root_helper_words.hpp"

#include <string>

#include "host/root_helper.hpp"

namespace opensu::app {

RootInstallWords rootHelperWords() {
    return RootInstallWords{
        .cardId = "rootHelper.installing",
        .title = OPENSU_DISPLAY_NAME "'s root helper",
        .explanation =
            std::string{"Some of this device's settings need root: the stick lights' colour, "
                        "which its kernel driver cannot set, and the power profile and limits, "
                        "which " OPENSU_DISPLAY_NAME
                        " then sets itself. So does stopping remote logins while agents are not "
                        "allowed, and keeping Wi-Fi steady while a game streams.\n\nThis installs "
                        "a small helper at "} +
            host::rootHelperPath + " and a sudo rule in " + host::rootHelperRulePath +
            " that lets you run only that helper without a password. It takes a colour, the "
            "rainbow, a power profile, remote logins on or off, or Wi-Fi scans on or off, and "
            "changes nothing "
            "else.\n\npolkit then asks for the administrator password.",
        .installed = "Root helper installed"};
}

} // namespace opensu::app
