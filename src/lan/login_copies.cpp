#include "login_copies.hpp"

#include "lucent/log.h"

namespace opensu::lan {

bool LoginCopies::ask(const Peer& peer, wire::LoginStore store, Clock::time_point now,
                      std::string& refusal) {
    refusal = source_.missing && source_.exported ? source_.missing(store)
                                                  : "this " OPENSU_DISPLAY_NAME " gives no sign-in";
    if (!refusal.empty() || !asks_.ask(peer, std::string{wire::key(store)}, store, now, refusal)) {
        return false;
    }
    lucent::info("lan", "{} asks for this " OPENSU_DISPLAY_NAME "'s {} sign-in", peer.name,
                 wire::label(store));
    return true;
}

std::optional<wire::LoginVerdict>
LoginCopies::status(std::string_view peerId, wire::LoginStore store, Clock::time_point now) {
    const std::optional<PeerAsk<wire::LoginStore>::Status> asked =
        asks_.status(peerId, wire::key(store), now);
    if (!asked) {
        return std::nullopt;
    }
    wire::LoginVerdict verdict{
        .verdict = std::string{key(asked->verdict)}, .login = {}, .refusal = {}};
    if (asked->verdict != Verdict::Accepted) {
        return verdict;
    }
    std::string why;
    std::optional<std::string> login = source_.exported(store, why);
    if (!login) {
        lucent::warn("lan", "the {} sign-in allowed cannot be read: {}", wire::label(store), why);
        verdict.verdict = std::string{key(Verdict::Declined)};
        verdict.refusal = why.empty()
                              ? "its " + std::string{wire::label(store)} + " sign-in cannot be read"
                              : why;
        return verdict;
    }
    verdict.login = std::move(*login);
    lucent::info("lan", "sending the {} sign-in to the " OPENSU_DISPLAY_NAME " allowed it",
                 wire::label(store));
    return verdict;
}

std::optional<LoginCopies::Question> LoginCopies::question(Clock::time_point now) const {
    std::optional<PeerAsk<wire::LoginStore>::Question> asked = asks_.question(now);
    if (!asked) {
        return std::nullopt;
    }
    return Question{.peer = std::move(asked->peer), .store = asked->subject};
}

bool LoginCopies::decide(const Question& asked, bool allow, Clock::time_point now) {
    return asks_.decide(asked.peer.id, wire::key(asked.store), now,
                        [allow](const Peer& peer, wire::LoginStore store) {
                            lucent::info("lan", "{} {} this " OPENSU_DISPLAY_NAME "'s {} sign-in",
                                         peer.name, allow ? "may take" : "was refused",
                                         wire::label(store));
                            return allow ? Verdict::Accepted : Verdict::Declined;
                        });
}

} // namespace opensu::lan
