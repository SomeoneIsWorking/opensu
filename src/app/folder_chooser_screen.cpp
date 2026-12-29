#include "folder_chooser_screen.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "ui/message_text.hpp"
#include "ui/page_frame.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;

/// The card's width, in dp.
constexpr float cardDp = 520.0f;
/// The most bytes a typed path holds: Linux's PATH_MAX.
constexpr std::size_t pathMostLength = 4096;

/// The most bytes a file's name holds: Linux's NAME_MAX.
constexpr std::size_t nameMostLength = 255;

std::string fileIdOf(const PathCard::Entry& entry) {
    return "folders/file/" + entry.name;
}

/// Whether what stands on the card can be taken: a folder, a name, or something ticked.
bool takes(const PathCard& card) {
    return !card.files || card.saves || !card.ticked.empty();
}

/// What the row that takes the choice says.
std::string takeLabel(const PathCard& card) {
    const std::size_t ticked = card.ticked.size();
    if (card.saves) {
        return "Save here";
    }
    if (ticked == 0) {
        return card.files ? "Choose files" : "Use this folder";
    }
    const std::string many = ticked == 1 ? "" : "s";
    return card.files ? "Choose " + std::to_string(ticked) + " file" + many
                      : "Use " + std::to_string(ticked) + " folder" + many;
}

bool isTicked(const PathCard& card, const PathCard::Entry& entry) {
    return std::ranges::find(card.ticked, entry.path) != card.ticked.end();
}

} // namespace

const FolderChooserScreen* FolderChooserScreen::openFor(const tk::Navigator& navigator,
                                                        const PathCardOwner& owner) {
    for (const tk::Screen* screen : navigator.screens()) {
        const auto* card = dynamic_cast<const FolderChooserScreen*>(screen);
        if (card != nullptr && &card->owner_ == &owner) {
            return card;
        }
    }
    return nullptr;
}

std::unique_ptr<tk::Screen> FolderChooserScreen::placeList(const PathCard& card,
                                                           std::function<void(std::size_t)> went) {
    std::vector<std::string> names;
    names.reserve(card.places.size());
    // None is ticked while the folder shown is none of them.
    std::size_t here = card.places.size();
    for (const PathCard::Entry& place : card.places) {
        if (place.path == card.folder) {
            here = names.size();
        }
        names.push_back(place.name);
    }
    return std::make_unique<tk::ChoiceList>("Go to", std::move(names), here, std::move(went));
}

std::string FolderChooserScreen::landing(const PathCard& card) {
    if (!card.files || card.saves) {
        return useId;
    }
    if (!card.listed.empty()) {
        return fileIdOf(card.listed.front());
    }
    return card.hasParent ? std::string{"folders/up"} : std::string{fieldId};
}

const PathCard& FolderChooserScreen::shown() const {
    if (version_ != owner_.version()) {
        version_ = owner_.version();
        card_ = owner_.card();
    }
    return card_;
}

std::optional<std::uint64_t> FolderChooserScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(owner_.version());
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> FolderChooserScreen::build(const tk::Theme& theme) {
    ui::CardFrame frame = ui::tallCard(theme, chrome_, cardDp);
    tk::Card& body = *frame.card;
    const PathCard& card = shown();
    body.add<tk::Label>(title(), tk::TextRole::Title);
    if (!card.note.empty()) {
        body.add<tk::Label>(card.note, tk::TextRole::Caption, true);
    }
    body.add<tk::TextField>(fieldId, "Path", card.typed,
                            [this](std::string text) {
                                owner_.type(std::move(text));
                            })
        .placeholder(card.files ? "Type a file path" : "Type a folder path")
        .limit(pathMostLength)
        .onPaste([this](const std::string& text) {
            owner_.paste(text);
        })
        .onSubmit(
            [this] {
                owner_.submitTyped();
            },
            "Use path");
    if (card.saves) {
        body.add<tk::TextField>(nameId, "Name", card.name,
                                [this](std::string text) {
                                    owner_.nameIt(std::move(text));
                                })
            .placeholder("Type a name for the file")
            .limit(nameMostLength)
            .onSubmit(
                [this] {
                    owner_.take();
                },
                "Save here");
    }
    if (!card.refusal.empty()) {
        body.add<tk::Label>(ui::sentence(card.refusal), tk::TextRole::Caption, true);
    } else if (!card.problem.empty()) {
        body.add<tk::Label>(ui::sentence(card.problem), tk::TextRole::Caption, true);
    }
    tk::List& list = body.add<tk::List>("folders/list", theme.spacing.gap);
    list.grow();
    addActions(list.rows(), card);
    addEntries(list.rows(), card);
    body.add<tk::HintBar>();
    return std::move(frame.root);
}

void FolderChooserScreen::addActions(tk::Column& rows, const PathCard& card) {
    if (!card.files || card.saves || card.several) {
        rows.add<tk::Item>(useId, tk::Item::Text{takeLabel(card), ""})
            .onPress([this] {
                owner_.take();
            })
            .disable(!takes(card));
    }
    if (card.filters.size() > 1) {
        rows.add<tk::Choice>("folders/filter", tk::Item::Text{"Show", ""}, card.filters,
                             card.filter, [this](std::size_t picked) {
                                 owner_.filterBy(picked);
                             });
    }
    if (const std::string& drop = card.drop; !drop.empty()) {
        rows.add<tk::Item>("folders/drop", tk::Item::Text{drop, ""}).onPress([this] {
            owner_.dropChoice();
        });
    }
    if (!card.places.empty()) {
        rows.add<tk::Item>("folders/places", tk::Item::Text{"Go to", ""})
            .onPress(
                [this] {
                    owner_.askPlace();
                },
                "Open", true);
    }
    if (card.hasParent) {
        rows.add<tk::Item>("folders/up", tk::Item::Text{"Up one level", ""})
            .onPress(
                [this] {
                    owner_.up();
                },
                "Open");
    }
}

void FolderChooserScreen::addEntries(tk::Column& rows, const PathCard& card) {
    for (const PathCard::Entry& entry : card.folders) {
        tk::Item& row =
            rows.add<tk::Item>("folders/dir/" + entry.name, tk::Item::Text{entry.name, ""});
        row.onPress(
            [this, path = entry.path] {
                owner_.enter(path);
            },
            "Open", true);
        if (card.several && !card.files) {
            const bool ticked = isTicked(card, entry);
            row.mark(ticked).onAction(
                tk::Action::Secondary,
                [this, path = entry.path] {
                    owner_.tick(path);
                },
                ticked ? "Leave out" : "Choose");
        }
    }
    for (const PathCard::Entry& entry : card.listed) {
        const bool ticked = card.several && isTicked(card, entry);
        rows.add<tk::Item>(fileIdOf(entry), tk::Item::Text{entry.name, ""})
            .onPress(
                [this, path = entry.path] {
                    owner_.pick(path);
                },
                card.saves ? "Use this name"
                : ticked   ? "Leave out"
                           : "Choose")
            .mark(ticked);
    }
}

void FolderChooserScreen::paintBackdrop(tk::Painter& painter, const gpu2d::Rect& viewport) const {
    painter.canvas.fillRect(viewport, painter.fade(painter.theme.colours.scrim));
}

tk::Screen::BackReply FolderChooserScreen::back(tk::ActContext& /*context*/) {
    owner_.cancel();
    return BackReply::Stay;
}

bool FolderChooserScreen::paste(std::string_view text, tk::ActContext& /*context*/) {
    owner_.paste(std::string{text});
    return true;
}

bool FolderChooserScreen::act(tk::Action action, tk::ActContext& /*context*/) {
    if (action == tk::Action::Menu && takes(shown())) {
        owner_.take();
        return true;
    }
    return action == tk::Action::Left && owner_.up();
}

std::vector<tk::Hint> FolderChooserScreen::hints() const {
    std::vector<tk::Hint> hints{tk::Hint{{tk::Action::Back}, "Cancel"},
                                tk::Hint{{tk::Action::Left}, "Up a level"}};
    if (const PathCard& card = shown(); takes(card)) {
        hints.push_back(tk::Hint{{tk::Action::Menu}, takeLabel(card)});
    }
    return hints;
}

} // namespace opensu::app
