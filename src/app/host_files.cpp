#include "host_files.hpp"

#include <utility>

#include "lucent/log.h"

#include "gpu2d/ui/screen.hpp"

#include "folder_chooser_screen.hpp"

namespace opensu::app {

using Kind = lan::wire::FileStep::Kind;

std::optional<std::string> HostFiles::asked(const lan::Peer& host, const lan::wire::FileAsk& ask) {
    const std::lock_guard lock{news_->mutex};
    if (!ask.open) {
        if (news_->opened && news_->opened->request == ask.request) {
            news_->opened.reset();
        }
        news_->closed = ask.request;
        return std::nullopt;
    }
    if (news_->streamingFrom != host.id) {
        return "this " OPENSU_DISPLAY_NAME " does not play that game from there now";
    }
    lucent::info("remote", "{}'s game asks for a file", host.name);
    news_->opened = Open{.host = host, .request = ask.request};
    return std::nullopt;
}

void HostFiles::service(const std::string& streamingFrom) {
    std::optional<Open> opened;
    std::optional<std::uint64_t> closed;
    std::optional<lan::wire::FileReply> reply;
    std::string why;
    bool answer = false;
    {
        const std::lock_guard lock{news_->mutex};
        news_->streamingFrom = streamingFrom;
        opened = std::exchange(news_->opened, std::nullopt);
        closed = std::exchange(news_->closed, std::nullopt);
        answer = std::exchange(news_->answered, false);
        reply = std::exchange(news_->reply, std::nullopt);
        why = std::exchange(news_->why, {});
    }
    if (answer) {
        answered(std::move(reply), why);
    }
    if (open_ && (open_->host.id != streamingFrom || closed == open_->request)) {
        close();
    }
    if (opened && opened->host.id == streamingFrom) {
        close();
        open_ = std::move(opened);
        step(Kind::Show);
    }
    send();
    if (open_ && card_ && !leaving_ && !active()) {
        // The shell closed its screens under the player.
        navigator_.push(std::make_unique<FolderChooserScreen>(*this, chrome_));
    }
}

bool HostFiles::active() const {
    return FolderChooserScreen::openFor(navigator_, *this) != nullptr;
}

void HostFiles::step(Kind kind, std::string text, std::size_t index) {
    if (open_ && !leaving_) {
        steps_.push_back(
            {.request = open_->request, .kind = kind, .text = std::move(text), .index = index});
    }
}

void HostFiles::send() {
    if (!open_ || sent_ || steps_.empty()) {
        return;
    }
    const bool sent =
        hooks_.step(open_->host.id, steps_.front(),
                    [news = news_](std::optional<lan::wire::FileReply> reply, std::string why) {
                        const std::lock_guard lock{news->mutex};
                        news->answered = true;
                        news->reply = std::move(reply);
                        news->why = std::move(why);
                    });
    if (sent) {
        sent_ = steps_.front().kind;
        steps_.pop_front();
    }
}

void HostFiles::answered(std::optional<lan::wire::FileReply> reply, const std::string& why) {
    const std::optional<Kind> step = std::exchange(sent_, std::nullopt);
    if (!open_ || !step) {
        return;
    }
    if (!reply) {
        hooks_.say(open_->host.name + " did not answer: " + why, true);
        steps_.clear();
        leaving_ = false;
        if (!card_) {
            close();
        }
        return;
    }
    if (!reply->card) {
        close();
        return;
    }
    const std::string before = card_ ? card_->folder : std::string{};
    const PathCard& card = show(std::move(*reply->card), open_->host.name);
    if (*step == Kind::Show) {
        // input-sound.md 3.4 Open: a panel appears.
        sounds_.play(audio::Effect::Open);
    } else if (*step == Kind::Paste) {
        navigator_.focus(FolderChooserScreen::fieldId);
    } else if (*step == Kind::Pick && card.saves) {
        navigator_.focus(FolderChooserScreen::useId);
    } else if (*step != Kind::Place && card.folder != before) {
        // input-sound.md 3.4 Navigation: a focus move in a list.
        sounds_.play(audio::Effect::Navigation);
        navigator_.focus(FolderChooserScreen::landing(card));
    }
    if (const std::optional<PathCard::Question>& question = card.question) {
        navigator_.push(gpu2d::ui::confirm(question->title, question->text, question->yes, [this] {
            HostFiles::step(Kind::Confirm);
        }));
    }
}

const PathCard& HostFiles::show(PathCard card, const std::string& hostName) {
    if (!card.note.empty()) {
        card.note += " on " + hostName;
    }
    ++version_;
    return card_.emplace(std::move(card));
}

void HostFiles::hide() {
    if (const gpu2d::ui::Screen* screen = FolderChooserScreen::openFor(navigator_, *this)) {
        // input-sound.md 3.4 Close: the player dismisses a panel.
        sounds_.play(audio::Effect::Close);
        navigator_.closeFrom(*screen);
    }
}

void HostFiles::close() {
    hide();
    open_.reset();
    card_.reset();
    steps_.clear();
    leaving_ = false;
    ++version_;
}

void HostFiles::type(std::string text) {
    if (card_) {
        card_->typed = std::move(text);
        card_->refusal.clear();
        ++version_;
    }
}

void HostFiles::nameIt(std::string name) {
    if (card_) {
        card_->name = std::move(name);
        card_->refusal.clear();
        ++version_;
    }
}

void HostFiles::paste(const std::string& text) {
    step(Kind::Paste, text);
}

void HostFiles::submitTyped() {
    step(Kind::Submit, card().typed);
}

void HostFiles::take() {
    step(Kind::Take, card().name);
}

void HostFiles::pick(const std::filesystem::path& file) {
    step(Kind::Pick, file.string());
}

void HostFiles::tick(const std::filesystem::path& path) {
    step(Kind::Tick, path.string());
}

void HostFiles::filterBy(std::size_t filter) {
    step(Kind::Filter, {}, filter);
}

void HostFiles::askPlace() {
    navigator_.push(FolderChooserScreen::placeList(card(), [this](std::size_t picked) {
        step(Kind::Place, {}, picked);
    }));
}

void HostFiles::enter(const std::filesystem::path& folder) {
    step(Kind::Enter, folder.string());
}

bool HostFiles::up() {
    if (!card_ || !card_->hasParent) {
        return false;
    }
    step(Kind::Up);
    return true;
}

void HostFiles::cancel() {
    step(Kind::Cancel);
    leaving_ = true;
    hide();
}

} // namespace opensu::app
