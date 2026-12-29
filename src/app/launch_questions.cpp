#include "launch_questions.hpp"

#include <algorithm>
#include <utility>

#include "lucent/log.h"

namespace opensu::app {
namespace {

lan::wire::LaunchQuestion toWire(const LaunchMailbox::Question& question) {
    lan::wire::LaunchQuestion sent{.game = question.gameId,
                                   .title = question.title,
                                   .request = question.asked.request,
                                   .text = question.asked.text,
                                   .answers = {},
                                   .keeps = question.asked.keeps};
    for (const launch::SteamLaunchQuestion::Answer& answer : question.asked.answers) {
        sent.answers.push_back({.label = answer.label, .value = answer.value});
    }
    return sent;
}

LaunchMailbox::Question fromWire(const lan::wire::LaunchQuestion& sent) {
    LaunchMailbox::Question question{
        .gameId = sent.game,
        .title = sent.title,
        .asked = {.request = sent.request, .text = sent.text, .answers = {}, .keeps = sent.keeps}};
    for (const lan::wire::LaunchQuestion::Answer& answer : sent.answers) {
        question.asked.answers.push_back({.label = answer.label, .value = answer.value});
    }
    return question;
}

} // namespace

void LaunchQuestions::service(const std::string& playedFrom, const std::string& streamingFrom) {
    std::optional<LaunchMailbox::Question> unpassed;
    std::string unanswered;
    {
        const std::lock_guard lock{news_->mutex};
        unpassed = std::exchange(news_->unpassed, std::nullopt);
        unanswered = std::exchange(news_->unanswered, {});
    }
    if (!unanswered.empty()) {
        hooks_.say("Your answer did not arrive: " + unanswered, true);
    }
    const std::optional<LaunchMailbox::Question> open = mailbox_.openQuestion();
    const std::lock_guard lock{mutex_};
    streamingFrom_ = streamingFrom;
    if (received_ && received_->host.id != streamingFrom_) {
        received_.reset();
    }
    if (!open) {
        passed_.reset();
        return;
    }
    if (passed_ && passed_->question == *open) {
        if (passed_->to != playedFrom || unpassed == open) {
            passed_->to.clear();
        }
        return;
    }
    if (playedFrom.empty()) {
        // Its player may still be on the way.
        return;
    }
    const bool sent = hooks_.pass(
        playedFrom, toWire(*open), [news = news_, question = *open](const std::string& why) {
            lucent::warn("remote", "{}'s question stays here: {}", question.title, why);
            const std::lock_guard taken{news->mutex};
            news->unpassed = question;
        });
    passed_ = Passed{.question = *open, .to = sent ? playedFrom : std::string{}};
    if (sent) {
        lucent::info("remote", "{} asks its player there: {}", open->title, open->asked.text);
    }
}

std::optional<LaunchMailbox::Question> LaunchQuestions::next() const {
    const std::lock_guard lock{mutex_};
    if (received_) {
        return received_->question;
    }
    std::optional<LaunchMailbox::Question> open = mailbox_.openQuestion();
    if (passed_ && !passed_->to.empty() && open == passed_->question) {
        return std::nullopt;
    }
    return open;
}

void LaunchQuestions::answer(const std::string& gameId, launch::SteamLaunchReply reply) {
    std::optional<Received> received;
    {
        const std::lock_guard lock{mutex_};
        if (received_ && received_->question.gameId == gameId) {
            received = std::exchange(received_, std::nullopt);
        }
    }
    if (!received) {
        mailbox_.answer(gameId, std::move(reply));
        return;
    }
    const bool sent =
        hooks_.answer(received->host.id,
                      lan::wire::LaunchAnswer{.game = gameId,
                                              .request = received->question.asked.request,
                                              .value = reply.value,
                                              .keep = reply.keep},
                      [news = news_](const std::string& why) {
                          const std::lock_guard taken{news->mutex};
                          news->unanswered = why;
                      });
    if (!sent) {
        hooks_.say("Your answer did not arrive: LAN is off or busy", true);
    }
}

std::optional<std::string> LaunchQuestions::passed(const lan::Peer& host,
                                                   const lan::wire::LaunchQuestion& question) {
    const std::lock_guard lock{mutex_};
    if (streamingFrom_ != host.id) {
        return "this " OPENSU_DISPLAY_NAME " does not play that game from there now";
    }
    received_ = Received{.host = host, .question = fromWire(question)};
    lucent::info("remote", "{} asks for {}: {}", host.name, question.title, question.text);
    return std::nullopt;
}

std::optional<std::string> LaunchQuestions::answeredThere(const lan::Peer& peer,
                                                          const lan::wire::LaunchAnswer& answer) {
    const std::lock_guard lock{mutex_};
    if (!passed_ || passed_->to != peer.id || passed_->question.gameId != answer.game ||
        passed_->question.asked.request != answer.request) {
        return "no question passed to it waits";
    }
    if (answer.value && std::ranges::find(passed_->question.asked.answers, *answer.value,
                                          &launch::SteamLaunchQuestion::Answer::value) ==
                            passed_->question.asked.answers.end()) {
        return "that is no answer to the question";
    }
    lucent::info("remote", "{} answers for {}: {}", peer.name, passed_->question.title,
                 answer.value.value_or("cancel"));
    mailbox_.answer(answer.game, {.value = answer.value, .keep = answer.keep});
    return std::nullopt;
}

} // namespace opensu::app
