#include "lan_login_asks.hpp"

namespace opensu::app {

void LanLoginAsks::service() {
    const lan::LanNode* node = lan_.node();
    std::optional<lan::LoginCopies::Question> asking =
        node != nullptr ? node->loginQuestion() : std::nullopt;
    if (asking == asked_) {
        return;
    }
    question_.close();
    asked_ = std::move(asking);
    if (!asked_) {
        return;
    }
    const std::string& peer = asked_->peer.name;
    const std::string store{lan::wire::label(asked_->store)};
    question_.ask(peer + " asks for your " + store + " sign-in",
                  "Allowed, " + peer + " signs in to your " + store + " account and plays your " +
                      store + " games there. Decline unless it is your own device.",
                  "Allow", [this](bool allow) {
                      answer(allow);
                  });
}

void LanLoginAsks::answer(bool allow) {
    lan::LanNode* node = lan_.node();
    if (node == nullptr || !asked_) {
        return;
    }
    const lan::LoginCopies::Question asked = *asked_;
    if (!node->answerLogin(asked, allow)) {
        say_("The ask from " + asked.peer.name + " lapsed", true);
        return;
    }
    say_(allow ? std::string{lan::wire::label(asked.store)} + " sign-in sent to " + asked.peer.name
               : "Declined " + asked.peer.name,
         false);
}

} // namespace opensu::app
