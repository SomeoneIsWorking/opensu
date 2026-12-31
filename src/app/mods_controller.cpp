#include "mods_controller.hpp"

#include <algorithm>
#include <cctype>
#include <exception>
#include <fstream>
#include <iterator>
#include <memory>
#include <utility>

#include "gpu2d/ui/screen.hpp"

#include "library/game_folder.hpp"
#include "lucent/log.h"
#include "lucent/text.h"
#include "mod_browse_screen.hpp"
#include "mods_screen.hpp"
#include "port/messages.hpp"
#include "ui/entry_screen.hpp"
#include "ui/size_text.hpp"

namespace opensu::app {
namespace {

namespace fs = std::filesystem;
using port::ModOffer;
using port::ModRules;
using port::ModState;

constexpr const char* searchCardId = "mods/search";
constexpr std::size_t searchMostBytes = 128;

ModRules rulesAt(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    if (!in) {
        throw port::Broken{file.filename().string() + " is not there."};
    }
    return port::readModRules(
        std::string{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}});
}

/// `gameId` as a file name.
std::string nameOf(std::string gameId) {
    std::ranges::replace_if(
        gameId,
        [](unsigned char c) {
            return std::isalnum(c) == 0 && c != '-' && c != '.';
        },
        '_');
    return gameId;
}

/// Where a game's own `data`, `config` and `program` folders are.
port::ModPlaces placesOf(const ModsController::Parts& parts, const library::Game& game) {
    port::ModPlaces places{
        .data = parts.dataHome, .config = parts.configHome, .program = game.file.parent_path()};
    if (library::folder::thisHost() == library::folder::Host::Mac) {
        places.data = places.config = parts.home / "Library" / "Application Support";
    }
    return places;
}

bool ours(const gpu2d::ui::Screen* screen) {
    return dynamic_cast<const ModsScreen*>(screen) != nullptr ||
           dynamic_cast<const ModScreen*>(screen) != nullptr ||
           dynamic_cast<const SiteModScreen*>(screen) != nullptr;
}

/// "Clear Skies" or "3 mods".
std::string namesOf(const ModOffer& offer) {
    return offer.parts.size() == 1 ? offer.parts.front().mod.name
                                   : lucent::text::counted(offer.parts.size(), "mod");
}

std::string questionOf(const ModOffer& offer) {
    std::string text;
    if (offer.parts.size() == 1) {
        const port::Mod& mod = offer.parts.front().mod;
        text += mod.version.empty() ? "" : "Version " + mod.version;
        text += mod.author.empty() ? "" : (text.empty() ? "By " : " by ") + mod.author;
    } else {
        for (const ModOffer::Part& part : offer.parts) {
            text += (text.empty() ? "" : ", ") + part.mod.name;
        }
    }
    text += (text.empty() ? "" : ", ") + ui::sizeText(offer.bytes) + ".";
    if (std::ranges::any_of(offer.parts, &ModOffer::Part::replaces)) {
        text += " It replaces the one installed.";
    }
    if (!offer.programs.empty()) {
        text += " It contains program code (" + offer.programs.front() +
                "), which can do anything the game can. Install it only from a trusted source.";
    }
    return text;
}

} // namespace

const ModsView::Row* ModsView::find(std::string_view id) const {
    const auto found = std::ranges::find_if(rows, [id](const Row& row) {
        return row.mod.id == id;
    });
    return found == rows.end() ? nullptr : &*found;
}

bool ModsController::offers(const library::Game& game) {
    std::error_code gone;
    return game.installed && !game.modRules.empty() && fs::is_regular_file(game.modRules, gone);
}

port::ModShelf ModsController::shelfOf(const library::Game& game) const {
    ModRules rules = rulesAt(game.modRules);
    const fs::path folder = port::modsFolder(rules, placesOf(parts_, game));
    return {std::move(rules), folder, parts_.records / (nameOf(game.id) + "-mods.json")};
}

void ModsController::open(const library::Game& game) {
    if (isOpen()) {
        return;
    }
    if (!view_.busy.empty()) {
        parts_.say(view_.busy + ". Wait until it is done.", false);
        return;
    }
    try {
        opened_ = std::make_unique<const Opened>(Opened{game, shelfOf(game)});
    } catch (const port::Broken& broken) {
        lucent::warn("mods", "{}: {}", game.modRules.string(), broken.what());
        parts_.say("How " + game.title + " takes mods cannot be read.", true);
        return;
    }
    browsing_ = false;
    browser_.start(opened_->shelf.rules());
    parts_.sounds.play(audio::Effect::Open);
    show();
    parts_.navigator.push(std::make_unique<ModsScreen>(*this, parts_.chrome, parts_.images));
}

void ModsController::close() {
    for (const gpu2d::ui::Screen* screen : parts_.navigator.screens()) {
        if (dynamic_cast<const ModsScreen*>(screen) != nullptr) {
            parts_.sounds.play(audio::Effect::Close);
            parts_.navigator.closeFrom(*screen);
            return;
        }
    }
}

bool ModsController::isOpen() const {
    return std::ranges::any_of(parts_.navigator.screens(), ours);
}

std::string ModsController::openMod() const {
    if (const auto* site = dynamic_cast<const SiteModScreen*>(parts_.navigator.top())) {
        const auto page = browser_.view().pages.find(site->mod());
        return page == browser_.view().pages.end() ? std::string{} : page->second.mod.name;
    }
    const auto* top = dynamic_cast<const ModScreen*>(parts_.navigator.top());
    const ModsView::Row* row = top == nullptr ? nullptr : view_.find(top->mod());
    return row == nullptr ? std::string{} : row->mod.name;
}

void ModsController::service() {
    std::function<void()> finished;
    {
        const std::lock_guard lock{mutex_};
        finished = std::exchange(finished_, nullptr);
    }
    if (finished) {
        worker_.join();
        view_.busy.clear();
        fetching_.clear();
        ++revision_;
        finished();
    }
    if (!opened_) {
        return;
    }
    browser_.service();
    if (isOpen()) {
        follow();
        followFetch();
        if (!browser_.view().loading && std::exchange(turning_, false) &&
            !browser_.view().list.mods.empty()) {
            focusNext_ = std::string{siteModPrefix} + browser_.view().list.mods.front().id;
        }
        // It can only take the focus once the page with it is laid out.
        if (dynamic_cast<const ModsScreen*>(parts_.navigator.top()) == nullptr ||
            (!focusNext_.empty() && parts_.navigator.focus(focusNext_))) {
            focusNext_.clear();
        }
    } else if (view_.busy.empty()) {
        opened_.reset();
        lying_.clear();
        view_ = {};
        browser_.stop();
        parts_.pictures.forget();
        browsing_ = false;
    }
}

void ModsController::show() {
    lying_ = opened_->shelf.mods();
    follow();
}

void ModsController::follow() {
    const std::optional<std::vector<ModState>> states = parts_.ports.mods(opened_->game);
    ModsView next{.game = opened_->game.title,
                  .rows = {},
                  .tells = states.has_value(),
                  .ordered = states.has_value() && opened_->shelf.rules().ordered,
                  .busy = view_.busy};
    for (const port::Mod& mod : lying_) {
        ModsView::Row row{.mod = mod, .state = std::nullopt};
        if (states) {
            const auto state = std::ranges::find(*states, mod.id, &ModState::id);
            row.state = state == states->end() ? std::nullopt : std::optional{*state};
        }
        next.rows.push_back(std::move(row));
    }
    if (next.ordered) {
        std::ranges::stable_sort(next.rows, {}, [&states](const ModsView::Row& row) {
            return std::ranges::find(*states, row.mod.id, &ModState::id) - states->begin();
        });
    }
    if (next == view_) {
        return;
    }
    view_ = std::move(next);
    ++revision_;
}

void ModsController::openMod(const std::string& id) {
    parts_.sounds.play(audio::Effect::Open);
    parts_.navigator.push(std::make_unique<ModScreen>(*this, parts_.chrome, parts_.images, id));
}

void ModsController::turn(const std::string& id) {
    const ModsView::Row* row = view_.find(id);
    if (row != nullptr && row->state) {
        parts_.ports.setMods(opened_->game, {.on = {{id, !row->state->on}}});
    }
}

void ModsController::move(const std::string& id, std::size_t place) {
    std::vector<std::string> order;
    for (const ModsView::Row& row : view_.rows) {
        if (row.mod.id != id) {
            order.push_back(row.mod.id);
        }
    }
    const std::size_t at = std::min(place, order.size());
    order.insert(order.begin() + static_cast<std::ptrdiff_t>(at), id);
    parts_.ports.setMods(opened_->game, {.order = std::move(order)});
}

port::GameNow ModsController::gameNow() const {
    return parts_.runs(opened_->game) ? port::GameNow::Runs : port::GameNow::Closed;
}

void ModsController::remove(const std::string& id) {
    const ModsView::Row* row = view_.find(id);
    if (row == nullptr || !view_.busy.empty()) {
        return;
    }
    const std::string name = row->mod.name;
    work("Removing " + name, [this, shelf = opened_->shelf, id, name,
                              now = gameNow()](const std::stop_token& /*stop*/) {
        shelf.remove(id, now);
        return [this, name] {
            show();
            parts_.ports.modsPlaced(opened_->game);
            parts_.say(name + " removed", false);
            if (dynamic_cast<const ModScreen*>(parts_.navigator.top()) != nullptr) {
                parts_.navigator.pop();
            }
        };
    });
}

void ModsController::chooseFile() {
    if (!view_.busy.empty()) {
        return;
    }
    std::vector<std::string> endings = opened_->shelf.rules().files;
    endings.emplace_back(".zip");
    std::error_code none;
    const fs::path downloads = parts_.home / "Downloads";
    PathEditor::Request request;
    request.title = "Add a mod";
    request.start = fs::is_directory(downloads, none) ? downloads : parts_.home;
    request.files = [endings = std::move(endings)](const fs::path& file) {
        std::string name = file.filename().string();
        std::ranges::transform(name, name.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return std::ranges::any_of(endings, [&name](const std::string& ending) {
            return name.ends_with(ending);
        });
    };
    request.done = [this](const PathEditor::Choice& choice) {
        if (const std::optional<fs::path> file = choice.path()) {
            offer(*file);
        }
    };
    parts_.paths.begin(std::move(request));
}

void ModsController::offer(const fs::path& file) {
    if (!opened_ || !view_.busy.empty()) {
        return;
    }
    work("Looking at " + file.filename().string(),
         [this, shelf = opened_->shelf, file](const std::stop_token& /*stop*/) {
             return [this, found = shelf.look(file)] {
                 ask(found);
             };
         });
}

void ModsController::offerTo(const std::vector<library::Game>& games, const fs::path& file,
                             std::function<void()> otherwise) {
    struct Taker {
        library::Game game;
        port::ModShelf shelf;
    };
    std::vector<Taker> takers;
    std::error_code gone;
    for (const library::Game& game : games) {
        if (!fs::is_regular_file(file, gone) || !view_.busy.empty() || isOpen() || !offers(game) ||
            std::ranges::any_of(takers, [&game](const Taker& taker) {
                return taker.game.modRules == game.modRules;
            })) {
            continue;
        }
        try {
            takers.push_back({game, shelfOf(game)});
        } catch (const port::Broken& broken) {
            lucent::warn("mods", "{}: {}", game.modRules.string(), broken.what());
        }
    }
    if (takers.empty()) {
        otherwise();
        return;
    }
    work("Looking at " + file.filename().string(),
         [this, takers = std::move(takers), file,
          otherwise = std::move(otherwise)](const std::stop_token& /*stop*/) {
             std::vector<std::pair<library::Game, ModOffer>> fits;
             for (const Taker& taker : takers) {
                 try {
                     fits.emplace_back(taker.game, taker.shelf.look(file));
                 } catch (const port::Broken& broken) {
                     lucent::info("mods", "{}: {}", taker.game.title, broken.what());
                 }
             }
             return [this, fits = std::move(fits), otherwise] {
                 if (fits.empty()) {
                     otherwise();
                 } else if (fits.size() == 1) {
                     openWith(fits.front().first, fits.front().second);
                 } else {
                     std::vector<std::string> titles;
                     for (const auto& [game, offer] : fits) {
                         titles.push_back(game.title);
                     }
                     parts_.navigator.push(std::make_unique<gpu2d::ui::ChoiceList>(
                         "Install the mod in", std::move(titles), 0, [this, fits](std::size_t at) {
                             openWith(fits.at(at).first, fits.at(at).second);
                         }));
                 }
             };
         });
}

void ModsController::openWith(const library::Game& game, ModOffer offer) {
    open(game);
    ask(std::move(offer));
}

void ModsController::ask(ModOffer offer, std::shared_ptr<const Fetched> kept) {
    if (!isOpen()) {
        return;
    }
    const std::string title = "Install " + namesOf(offer) + "?";
    const std::string text = questionOf(offer);
    std::vector<gpu2d::ui::Dialog::Choice> choices;
    choices.push_back({.label = "Cancel",
                       .chosen =
                           [] {
                           },
                       .exits = true});
    choices.push_back({.label = "Install",
                       .chosen =
                           [this, offer = std::move(offer), kept = std::move(kept)] {
                               install(offer, kept);
                           },
                       .kind = gpu2d::ui::ButtonKind::Primary});
    parts_.navigator.push(std::make_unique<gpu2d::ui::Dialog>(title, text, std::move(choices), 1));
}

void ModsController::install(const ModOffer& offer, std::shared_ptr<const Fetched> kept) {
    if (!opened_ || !view_.busy.empty()) {
        return;
    }
    work("Installing " + namesOf(offer),
         [this, shelf = opened_->shelf, offer, kept = std::move(kept),
          now = gameNow()](const std::stop_token& /*stop*/) {
             shelf.install(offer, now);
             return [this, offer] {
                 show();
                 if (!browsing_) {
                     focusNext_ = std::string{modItemPrefix} + offer.parts.front().mod.id;
                 }
                 parts_.ports.modsPlaced(opened_->game);
                 port::ModChanges on;
                 for (const ModOffer::Part& part : offer.parts) {
                     if (!part.replaces) {
                         on.on.emplace(part.mod.id, true);
                     }
                 }
                 if (view_.tells && !on.empty()) {
                     parts_.ports.setMods(opened_->game, std::move(on));
                 }
                 const bool later = opened_->shelf.rules().restart && parts_.runs(opened_->game);
                 parts_.say(namesOf(offer) + " installed" +
                                (later ? ". It takes effect at the game's next start." : ""),
                            false);
             };
         });
}

void ModsController::browse(bool sites) {
    if (sites == browsing_ || browser_.sites().empty()) {
        return;
    }
    browsing_ = sites;
    ++revision_;
    if (sites) {
        browser_.show();
    }
}

fs::path ModsController::picture(const std::string& url) const {
    return url.empty() ? fs::path{} : parts_.pictures.want(url);
}

bool ModsController::pictureLoading(const std::string& url) const {
    return parts_.pictures.loading(url);
}

void ModsController::askSearch() {
    typed_ = browser_.view().search.text;
    parts_.sounds.play(audio::Effect::Open);
    parts_.navigator.push(std::make_unique<ui::EntryScreen>(ui::Entry{
        .id = searchCardId,
        .title = "Search " + std::string{browser_.site().site->name()},
        .note = "Mods for " + view_.game + ". Leave it empty to show them all.",
        .label = "Search",
        .placeholder = "Words",
        .secret = false,
        .mostBytes = searchMostBytes,
        .text = [this]() -> const std::string& {
            return typed_;
        },
        .changed =
            [this](std::string text) {
                typed_ = std::move(text);
            },
        .submitted =
            [this] {
                const std::size_t least = browser_.site().site->leastText();
                if (!typed_.empty() && typed_.size() < least) {
                    parts_.say("Type at least " + std::to_string(least) + " letters.", true);
                    return;
                }
                closeSearch();
                browser_.search(typed_);
            },
        .cancelled =
            [this] {
                closeSearch();
            }}));
    parts_.keyboard.open();
}

void ModsController::closeSearch() {
    for (const gpu2d::ui::Screen* shown : parts_.navigator.screens()) {
        if (shown->id() == searchCardId) {
            parts_.sounds.play(audio::Effect::Close);
            parts_.navigator.closeFrom(*shown);
            return;
        }
    }
}

void ModsController::turnTo(std::uint32_t page) {
    browser_.turnTo(page);
    turning_ = true;
}

void ModsController::openSiteMod(const std::string& id) {
    parts_.sounds.play(audio::Effect::Open);
    browser_.open(id);
    parts_.navigator.push(std::make_unique<SiteModScreen>(*this, parts_.chrome, parts_.images, id));
}

const std::string* ModsController::installedFile(const std::string& id) const {
    for (const port::Mod& mod : lying_) {
        if (mod.origin && mod.origin->mod == id && mod.origin->site == browser_.site().key) {
            return &mod.origin->file;
        }
    }
    return nullptr;
}

struct ModsController::Fetched {
    explicit Fetched(fs::path at) : folder{std::move(at)} {
    }
    ~Fetched() {
        std::error_code ignored;
        fs::remove_all(folder, ignored);
    }
    Fetched(const Fetched&) = delete;
    Fetched& operator=(const Fetched&) = delete;

    fs::path folder;
};

void ModsController::fetch(const std::string& id, const port::SiteFile& file) {
    if (!opened_ || !view_.busy.empty()) {
        return;
    }
    fetching_ = id;
    fetched_ = -1;
    const ModBrowser::Site& from = browser_.site();
    port::ModOrigin origin{.site = from.key, .mod = id, .file = file.id};
    work("Downloading", [this, shelf = opened_->shelf, file, site = from.site,
                         origin = std::move(origin)](const std::stop_token& stop) {
        const auto kept = std::make_shared<const Fetched>(parts_.downloads);
        fs::remove_all(kept->folder);
        fs::create_directories(kept->folder);
        const fs::path to = kept->folder / file.name;
        const net::WebClient web;
        bool tooLarge = false;
        const auto got = web.download(
            stop, file.url, to,
            [this, &file, &tooLarge](std::uint64_t received, std::uint64_t /*total*/) {
                tooLarge = received > file.size;
                fetched_ = file.size == 0 ? -1 : static_cast<int>(received * 100 / file.size);
                return !tooLarge;
            },
            [site](const std::string& url) {
                return site->refusal(url);
            });
        if (tooLarge) {
            throw port::Broken{file.name + " is larger than " + std::string{site->name()} +
                               " says."};
        }
        if (got.stopped()) {
            return std::function<void()>{[] {
            }};
        }
        if (!got) {
            throw port::Broken{file.name + " cannot be downloaded: " + got.error()};
        }
        ModOffer offer = shelf.look(to);
        offer.origin = origin;
        return std::function<void()>{[this, offer = std::move(offer), kept] {
            if (offer.programs.empty()) {
                install(offer, kept);
            } else {
                ask(offer, kept);
            }
        }};
    });
}

void ModsController::cancelFetch() {
    if (!fetching_.empty()) {
        worker_.request_stop();
    }
}

void ModsController::followFetch() {
    if (fetching_.empty()) {
        return;
    }
    const int percent = fetched_;
    std::string busy =
        percent < 0 ? "Downloading" : "Downloading  ·  " + std::to_string(percent) + "%";
    if (busy != view_.busy) {
        view_.busy = std::move(busy);
        ++revision_;
    }
}

void ModsController::work(std::string busy,
                          std::function<std::function<void()>(const std::stop_token& stop)> work) {
    view_.busy = std::move(busy);
    ++revision_;
    worker_ = std::jthread{[this, work = std::move(work)](const std::stop_token& stop) {
        std::function<void()> then;
        try {
            then = work(stop);
        } catch (const std::exception& failed) {
            then = [this, why = std::string{failed.what()}] {
                if (opened_) {
                    show();
                }
                parts_.say(why, true);
            };
        }
        const std::lock_guard lock{mutex_};
        finished_ = std::move(then);
    }};
}

} // namespace opensu::app
