#include "folder_chooser_screen.hpp"

#include <algorithm>
#include <utility>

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

std::string fileIdOf(const ui::FolderEntry& entry) {
    return "folders/file/" + entry.name;
}

/// What the row that takes the choice says.
std::string takeLabel(const PathEditor& editor) {
    const PathEditor::Request& request = editor.request();
    const std::size_t ticked = editor.ticked().size();
    if (request.saveAs) {
        return "Save here";
    }
    if (ticked == 0) {
        return request.files ? "Choose files" : "Use this folder";
    }
    const std::string many = ticked == 1 ? "" : "s";
    return request.files ? "Choose " + std::to_string(ticked) + " file" + many
                         : "Use " + std::to_string(ticked) + " folder" + many;
}

bool isTicked(const PathEditor& editor, const ui::FolderEntry& entry) {
    return std::ranges::find(editor.ticked(), entry.path) != editor.ticked().end();
}

} // namespace

std::string FolderChooserScreen::landing(const PathEditor& editor) {
    const ui::FolderChooser& folders = editor.folders();
    if (!editor.request().files || editor.request().saveAs) {
        return useId;
    }
    if (!folders.files().empty()) {
        return fileIdOf(folders.files().front());
    }
    return folders.hasParent() ? std::string{"folders/up"} : std::string{fieldId};
}

std::optional<std::uint64_t> FolderChooserScreen::revision() const {
    const ui::FolderChooser& folders = editor_.folders();
    gpu2d::Fingerprint out;
    out.add(seen_(editor_.typed(), editor_.refusal(), folders.problem(), folders.hasParent(),
                  folders.folders(), folders.files(), editor_.name(), editor_.ticked(),
                  editor_.filter()));
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> FolderChooserScreen::build(const tk::Theme& theme) {
    ui::CardFrame frame = ui::tallCard(theme, chrome_, cardDp);
    tk::Card& card = *frame.card;
    const ui::FolderChooser& folders = editor_.folders();
    const PathEditor::Request& request = editor_.request();
    card.add<tk::Label>(title(), tk::TextRole::Title);
    if (!request.note.empty()) {
        card.add<tk::Label>(request.note, tk::TextRole::Caption, true);
    }
    card.add<tk::TextField>(fieldId, "Path", editor_.typed(),
                            [this](std::string text) {
                                editor_.type(std::move(text));
                            })
        .placeholder(request.files ? "Type a file path" : "Type a folder path")
        .limit(pathMostLength)
        .onPaste([this](const std::string& text) {
            editor_.paste(text);
        })
        .onSubmit(
            [this] {
                editor_.submitTyped();
            },
            "Use path");
    if (request.saveAs) {
        card.add<tk::TextField>(nameId, "Name", editor_.name(),
                                [this](std::string text) {
                                    editor_.nameIt(std::move(text));
                                })
            .placeholder("Type a name for the file")
            .limit(nameMostLength)
            .onSubmit(
                [this] {
                    editor_.take();
                },
                "Save here");
    }
    if (!editor_.refusal().empty()) {
        card.add<tk::Label>(ui::sentence(editor_.refusal()), tk::TextRole::Caption, true);
    } else if (!folders.problem().empty()) {
        card.add<tk::Label>(ui::sentence(folders.problem()), tk::TextRole::Caption, true);
    }
    tk::List& list = card.add<tk::List>("folders/list", theme.spacing.gap);
    list.grow();
    addActions(list.rows());
    addEntries(list.rows());
    card.add<tk::HintBar>();
    return std::move(frame.root);
}

void FolderChooserScreen::addActions(tk::Column& rows) {
    const PathEditor::Request& request = editor_.request();
    if (!request.files || request.saveAs || request.several) {
        rows.add<tk::Item>(useId, tk::Item::Text{takeLabel(editor_), ""})
            .onPress([this] {
                editor_.take();
            })
            .disable(!editor_.takes());
    }
    if (request.filters.size() > 1) {
        std::vector<std::string> names;
        names.reserve(request.filters.size());
        for (const PathEditor::Filter& filter : request.filters) {
            names.push_back(filter.name);
        }
        rows.add<tk::Choice>("folders/filter", tk::Item::Text{"Show", ""}, std::move(names),
                             editor_.filter(), [this](std::size_t picked) {
                                 editor_.filterBy(picked);
                             });
    }
    if (const std::string& drop = request.clearLabel; !drop.empty()) {
        rows.add<tk::Item>("folders/drop", tk::Item::Text{drop, ""}).onPress([this] {
            editor_.dropChoice();
        });
    }
    if (!request.places.empty()) {
        rows.add<tk::Item>("folders/places", tk::Item::Text{"Go to", ""})
            .onPress(
                [this] {
                    editor_.askPlace();
                },
                "Open", true);
    }
    if (editor_.folders().hasParent()) {
        rows.add<tk::Item>("folders/up", tk::Item::Text{"Up one level", ""})
            .onPress(
                [this] {
                    editor_.up();
                },
                "Open");
    }
}

void FolderChooserScreen::addEntries(tk::Column& rows) {
    const PathEditor::Request& request = editor_.request();
    for (const ui::FolderEntry& entry : editor_.folders().folders()) {
        tk::Item& row =
            rows.add<tk::Item>("folders/dir/" + entry.name, tk::Item::Text{entry.name, ""});
        row.onPress(
            [this, path = entry.path] {
                editor_.enter(path);
            },
            "Open", true);
        if (request.several && !request.files) {
            const bool ticked = isTicked(editor_, entry);
            row.mark(ticked).onAction(
                tk::Action::Secondary,
                [this, path = entry.path] {
                    editor_.tick(path);
                },
                ticked ? "Leave out" : "Choose");
        }
    }
    for (const ui::FolderEntry& entry : editor_.folders().files()) {
        const bool ticked = request.several && isTicked(editor_, entry);
        rows.add<tk::Item>(fileIdOf(entry), tk::Item::Text{entry.name, ""})
            .onPress(
                [this, path = entry.path] {
                    editor_.pick(path);
                },
                request.saveAs ? "Use this name"
                : ticked       ? "Leave out"
                               : "Choose")
            .mark(ticked);
    }
}

void FolderChooserScreen::paintBackdrop(tk::Painter& painter, const gpu2d::Rect& viewport) const {
    painter.canvas.fillRect(viewport, painter.fade(painter.theme.colours.scrim));
}

tk::Screen::BackReply FolderChooserScreen::back(tk::ActContext& /*context*/) {
    editor_.cancel();
    return BackReply::Stay;
}

bool FolderChooserScreen::paste(std::string_view text, tk::ActContext& /*context*/) {
    editor_.paste(std::string{text});
    return true;
}

bool FolderChooserScreen::act(tk::Action action, tk::ActContext& /*context*/) {
    if (action == tk::Action::Menu && editor_.takes()) {
        editor_.take();
        return true;
    }
    return action == tk::Action::Left && editor_.up();
}

std::vector<tk::Hint> FolderChooserScreen::hints() const {
    std::vector<tk::Hint> hints{tk::Hint{{tk::Action::Back}, "Cancel"},
                                tk::Hint{{tk::Action::Left}, "Up a level"}};
    if (editor_.takes()) {
        hints.push_back(tk::Hint{{tk::Action::Menu}, takeLabel(editor_)});
    }
    return hints;
}

} // namespace opensu::app
