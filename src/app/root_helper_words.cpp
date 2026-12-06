#include "root_helper_words.hpp"

#include <string>

#include "host/root_helper.hpp"

namespace paintedwall::app {

RootInstallWords rootHelperWords() {
    return RootInstallWords{
        .cardId = "rootHelper.installing",
        .title = "Painted Wall's root helper",
        .explanation =
            std::string{
                "Some of this handheld's settings need root: the stick lights' colour, "
                "which its kernel driver cannot set, and the power profile and limits, "
                "which Painted Wall then sets itself.\n\nThis installs a small helper at "} +
            host::rootHelperPath + " and a sudo rule in " + host::rootHelperRulePath +
            " that lets you run only that helper without a password. It takes a colour, the "
            "rainbow or a power profile and writes nothing but the lights and the power "
            "limits.\n\npolkit then asks for the administrator password.",
        .installed = "Root helper installed"};
}

} // namespace paintedwall::app
