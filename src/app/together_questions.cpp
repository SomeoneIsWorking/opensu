#include "together_questions.hpp"

#include <memory>
#include <utility>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "ui/size_text.hpp"

namespace opensu::app {
namespace {

/// What comes from the host before a port's online game starts.
std::string filesText(const lan::wire::Given& port, const lan::wire::Given& given) {
    std::string text;
    if (!port.id.empty()) {
        text = " It is not installed here. Its makers give it away, so it is copied from there "
               "first (" +
               ui::sizeText(port.bytes) + ").";
    }
    if (!given.id.empty()) {
        text += " The game there shares " + std::to_string(given.files) +
                (given.files == 1 ? " file" : " files") + " for it (" + ui::sizeText(given.bytes) +
                "), copied here first.";
    }
    return text;
}

} // namespace

std::optional<TogetherQuestions::Question> TogetherQuestions::next() const {
    if (std::optional<RemotePlay::JoinQuestion> join = remote_.joinQuestion()) {
        return Question{.kind = Question::Kind::Join,
                        .peer = std::move(join->peer),
                        .title = std::move(join->title),
                        .takeOver = join->takeOver};
    }
    if (std::optional<PassedAsks::Passed> passed = passed_.next()) {
        return Question{.kind = Question::Kind::Passed,
                        .peer = std::move(passed->asker),
                        .title = std::move(passed->title),
                        .takeOver = passed->takeOver};
    }
    if (std::optional<RemotePlay::Invited> invited = remote_.invitation()) {
        return Question{.kind = Question::Kind::Invitation,
                        .peer = std::move(invited->peer),
                        .title = std::move(invited->title)};
    }
    if (std::optional<PortInvites::Waiting> invited = ports_.next()) {
        return Question{.kind = Question::Kind::PortInvitation,
                        .peer = std::move(invited->peer),
                        .title = std::move(invited->title),
                        .given = std::move(invited->given),
                        .port = std::move(invited->port)};
    }
    return std::nullopt;
}

void TogetherQuestions::service() {
    std::optional<Question> question = next();
    if (question == asked_) {
        return;
    }
    close();
    asked_ = std::move(question);
    if (!asked_) {
        return;
    }
    std::vector<gpu2d::ui::Dialog::Choice> choices;
    choices.push_back(gpu2d::ui::Dialog::Choice{.label = "Decline",
                                                .chosen =
                                                    [this] {
                                                        answer(false);
                                                    },
                                                .kind = gpu2d::ui::ButtonKind::Normal,
                                                .exits = true});
    const bool toPort = asked_->kind == Question::Kind::PortInvitation;
    const bool invitation = toPort || asked_->kind == Question::Kind::Invitation;
    choices.push_back(gpu2d::ui::Dialog::Choice{.label = invitation ? "Join" : "Let in",
                                                .chosen =
                                                    [this] {
                                                        answer(true);
                                                    },
                                                .kind = gpu2d::ui::ButtonKind::Primary,
                                                .exits = false});
    const std::string& peer = asked_->peer.name;
    const bool takeOver = asked_->takeOver;
    const std::string files = filesText(asked_->port, asked_->given);
    title_ = invitation ? "Play with " + peer + "?"
             : takeOver ? "Let " + peer + " take over?"
                        : "Let " + peer + " join?";
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<gpu2d::ui::Dialog>(
        title_,
        toPort ? peer + " invites to an online game of " + asked_->title +
                     ". It starts here and connects to the other machine itself." + files
        : invitation
            ? peer + " invites to play " + asked_->title +
                  ". The game shows here from there, and the controller here plays as the next "
                  "player. The saves stay there."
        : takeOver
            ? peer + " asks to take over " + asked_->title + " and play it from there. Let in, " +
                  peer +
                  " plays on as the game's player, on the same controller port and "
                  "profile, and this screen goes on showing the game."
            : peer + " asks to join " + asked_->title + ". Let in, " + peer +
                  " sees the game and plays it with their own controller as the next player. The "
                  "saves stay this profile's.",
        std::move(choices), 0));
}

void TogetherQuestions::answer(bool allow) {
    title_.clear();
    if (!asked_) {
        return;
    }
    switch (asked_->kind) {
    case Question::Kind::Join:
        remote_.answerJoin(asked_->peer.id, allow);
        break;
    case Question::Kind::Passed:
        passed_.answer(asked_->peer.id, allow);
        break;
    case Question::Kind::Invitation:
        remote_.answerInvitation(asked_->peer.id, allow);
        break;
    case Question::Kind::PortInvitation:
        ports_.answer(asked_->peer.id, allow);
        break;
    }
}

void TogetherQuestions::close() {
    if (title_.empty()) {
        return;
    }
    for (const gpu2d::ui::Screen* screen : navigator_.screens()) {
        if (screen->id() == "dialog" && screen->title() == title_) {
            navigator_.closeFrom(*screen);
            break;
        }
    }
    title_.clear();
}

} // namespace opensu::app
