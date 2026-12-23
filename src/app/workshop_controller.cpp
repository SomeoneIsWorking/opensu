#include "workshop_controller.hpp"

#include <algorithm>
#include <memory>
#include <string_view>
#include <utility>

#include "ui/entry_screen.hpp"
#include "workshop_screen.hpp"

namespace opensu::app {
namespace {

namespace workshop = library::fumarole::workshop;
using workshop::Item;

constexpr const char* searchCardId = "workshop/search";
constexpr std::size_t searchMostBytes = 128;
/// The most items of a collection its page lists.
constexpr std::size_t mostRelated = 30;

/// Steam's picture host scales on request; other hosts give the picture as it is.
std::string scaled(const std::string& url) {
    constexpr std::string_view host = "https://images.steamusercontent.com/";
    return url.starts_with(host) && url.find('?') == std::string::npos
               ? url + "?imw=640&imh=640&ima=fit&impolicy=Letterbox"
               : url;
}

void mark(std::vector<Item>& items, const std::vector<std::string>& ids, bool subscribed) {
    for (Item& item : items) {
        if (std::ranges::find(ids, item.id) != ids.end()) {
            item.subscribed = subscribed;
        }
    }
}

void addTags(std::vector<std::string>& tags, const std::vector<Item>& items) {
    for (const Item& item : items) {
        for (const std::string& tag : item.tags) {
            const auto at = std::ranges::lower_bound(tags, tag);
            if (at == tags.end() || *at != tag) {
                tags.insert(at, tag);
            }
        }
    }
}

const Item* findIn(const std::vector<Item>& items, const std::string& id) {
    const auto found = std::ranges::find(items, id, &Item::id);
    return found == items.end() ? nullptr : &*found;
}

/// What is known of item `id` before its own page has come.
Item knownItem(const WorkshopView& view, const std::string& id) {
    for (const std::vector<Item>* list : {&view.browse.items, &view.subscribed.items}) {
        if (const Item* item = findIn(*list, id)) {
            return *item;
        }
    }
    for (const auto& [other, page] : view.pages) {
        if (const Item* item = findIn(page.related, id)) {
            return *item;
        }
    }
    return Item{.id = id};
}

bool ours(const gpu2d::ui::Screen* screen) {
    return dynamic_cast<const WorkshopScreen*>(screen) != nullptr ||
           dynamic_cast<const WorkshopItemScreen*>(screen) != nullptr;
}

} // namespace

std::uint32_t WorkshopView::pageCount() const noexcept {
    return static_cast<std::uint32_t>(
        std::max<std::uint64_t>(1, (browse.total + workshop::pageSize - 1) / workshop::pageSize));
}

WorkshopController::WorkshopController(Parts parts)
    : parts_{std::move(parts)}, counted_{view_.subscribe([this](const WorkshopView&) {
          ++revision_;
      })} {
}

void WorkshopController::edit(const std::function<void(WorkshopView&)>& change) {
    WorkshopView next = view_.get();
    change(next);
    view_.set(std::move(next));
}

bool WorkshopController::offers(const library::Game& game) const {
    const std::optional<std::uint32_t> app =
        game.fromFumarole ? library::steamAppOf(game) : std::nullopt;
    return app && (game.workshop || workshop::hasRecord(parts_.dataDir, *app));
}

bool WorkshopController::isOpen() const {
    return std::ranges::any_of(parts_.navigator.screens(), ours);
}

std::string WorkshopController::openItem() const {
    const auto* top = dynamic_cast<const WorkshopItemScreen*>(parts_.navigator.top());
    if (top == nullptr) {
        return {};
    }
    const auto page = view().pages.find(top->item());
    return page == view().pages.end() ? std::string{} : page->second.item.title;
}

void WorkshopController::open(const library::Game& game) {
    const std::optional<std::uint32_t> app = library::steamAppOf(game);
    if (isOpen() || !app) {
        return;
    }
    parts_.sounds.play(audio::Effect::Open);
    ++opened_;
    ++searched_;
    WorkshopView view{.app = *app, .game = game.title};
    view.search.app = *app;
    view_.set(std::move(view));
    parts_.service.keep(true);
    // The items recorded here show at once, without a sign-in, until Steam's list comes.
    parts_.service.ask({"installed", std::to_string(*app)},
                       [this, opened = opened_](const WorkshopService::Answer& answer) {
                           const auto* items = std::get_if<workshop::Items>(&answer);
                           if (opened != opened_ || items == nullptr) {
                               return;
                           }
                           edit([items](WorkshopView& view) {
                               if (!view.subscribed.answered) {
                                   view.subscribed.items = items->items;
                                   view.subscribed.total = items->total;
                               }
                           });
                       });
    loadSubscribed();
    parts_.navigator.push(std::make_unique<WorkshopScreen>(*this, parts_.chrome, parts_.images));
}

void WorkshopController::close() {
    for (const gpu2d::ui::Screen* screen : parts_.navigator.screens()) {
        if (dynamic_cast<const WorkshopScreen*>(screen) != nullptr) {
            parts_.sounds.play(audio::Effect::Close);
            parts_.navigator.closeFrom(*screen);
            return;
        }
    }
}

void WorkshopController::service() {
    if (view().app == 0) {
        return;
    }
    if (!isOpen()) {
        parts_.service.keep(false);
        parts_.pictures.forget();
        ++opened_;
        view_.set({});
        return;
    }
    if (view().tab != WorkshopTab::Browse ||
        dynamic_cast<const WorkshopScreen*>(parts_.navigator.top()) == nullptr ||
        (!focusNext_.empty() && parts_.navigator.focus(focusNext_))) {
        focusNext_.clear();
    }
    const WorkshopService::Jobs& jobs = parts_.service.jobs().get();
    const auto job = jobs.find(view().app);
    if (job == jobs.end() || job->second == view().job) {
        return;
    }
    const bool ended = view().job.running && !job->second.running;
    edit([&job](WorkshopView& view) {
        view.job = job->second;
    });
    if (ended && job->second.ended && job->second.ended->error.empty()) {
        loadSubscribed();
        for (const auto& [id, page] : std::map{view().pages}) {
            loadItem(id);
        }
    }
}

void WorkshopController::loadSubscribed() {
    edit([](WorkshopView& view) {
        view.subscribed.loading = true;
        view.subscribed.error.clear();
    });
    parts_.service.ask({"list", std::to_string(view().app)},
                       [this, opened = opened_](const WorkshopService::Answer& answer) {
                           if (opened != opened_) {
                               return;
                           }
                           edit([&answer](WorkshopView& view) {
                               WorkshopListing& list = view.subscribed;
                               list.loading = false;
                               if (const auto* items = std::get_if<workshop::Items>(&answer)) {
                                   list.answered = true;
                                   list.items = items->items;
                                   list.total = items->total;
                                   addTags(view.tags, list.items);
                               } else if (const auto* error =
                                              std::get_if<workshop::Error>(&answer)) {
                                   list.error = error->message;
                               }
                           });
                       });
}

void WorkshopController::loadBrowse() {
    edit([](WorkshopView& view) {
        view.browse.loading = true;
        view.browse.error.clear();
    });
    parts_.service.ask(
        workshop::wordsOf(view().search),
        [this, searched = ++searched_](const WorkshopService::Answer& answer) {
            if (searched != searched_) {
                return;
            }
            const auto* found = std::get_if<workshop::Items>(&answer);
            if (std::exchange(turning_, false) && found != nullptr && !found->items.empty()) {
                focusNext_ = std::string{workshopItemPrefix} + found->items.front().id;
            }
            edit([&answer](WorkshopView& view) {
                WorkshopListing& list = view.browse;
                list.loading = false;
                if (const auto* items = std::get_if<workshop::Items>(&answer)) {
                    list.answered = true;
                    list.items = items->items;
                    list.total = items->total;
                    addTags(view.tags, list.items);
                } else if (const auto* error = std::get_if<workshop::Error>(&answer)) {
                    list.error = error->message;
                }
            });
        });
}

void WorkshopController::loadItem(const std::string& id) {
    parts_.service.ask({"item", id}, [this, id,
                                      opened = opened_](const WorkshopService::Answer& answer) {
        if (opened != opened_) {
            return;
        }
        std::vector<std::string> children;
        edit([&answer, &id, &children](WorkshopView& view) {
            WorkshopItemPage& page = view.pages[id];
            const auto* items = std::get_if<workshop::Items>(&answer);
            if (items != nullptr && !items->items.empty()) {
                page.item = items->items.front();
                page.whole = true;
                page.error.clear();
                children = page.related.empty() ? page.item.children : std::vector<std::string>{};
            } else if (const auto* error = std::get_if<workshop::Error>(&answer)) {
                page.error = error->message;
            }
        });
        if (!children.empty()) {
            loadRelated(id, children);
        }
    });
}

void WorkshopController::loadRelated(const std::string& id,
                                     const std::vector<std::string>& children) {
    std::vector<std::string> words{"item"};
    words.insert(words.end(), children.begin(),
                 children.begin() +
                     static_cast<std::ptrdiff_t>(std::min(children.size(), mostRelated)));
    parts_.service.ask(words, [this, id, opened = opened_](const WorkshopService::Answer& answer) {
        const auto* items = std::get_if<workshop::Items>(&answer);
        if (opened != opened_ || items == nullptr) {
            return;
        }
        edit([items, &id](WorkshopView& view) {
            view.pages[id].related = items->items;
        });
    });
}

std::filesystem::path WorkshopController::picture(const std::string& url) const {
    return parts_.pictures.want(scaled(url));
}

bool WorkshopController::pictureLoading(const std::string& url) const {
    return parts_.pictures.loading(scaled(url));
}

void WorkshopController::choose(WorkshopTab tab) {
    if (tab == view().tab) {
        return;
    }
    edit([tab](WorkshopView& view) {
        view.tab = tab;
    });
    if (tab == WorkshopTab::Browse && !view().browse.answered && !view().browse.loading) {
        loadBrowse();
    }
}

void WorkshopController::sort(workshop::Sort sort) {
    edit([sort](WorkshopView& view) {
        view.search.sort = sort;
        view.search.page = 1;
    });
    loadBrowse();
}

void WorkshopController::tag(const std::string& tag) {
    edit([&tag](WorkshopView& view) {
        view.search.tag = tag;
        view.search.page = 1;
    });
    loadBrowse();
}

void WorkshopController::search(const std::string& text) {
    edit([&text](WorkshopView& view) {
        view.search.text = text;
        view.search.page = 1;
        if (!text.empty()) {
            view.search.sort = workshop::Sort::Match;
        } else if (view.search.sort == workshop::Sort::Match) {
            view.search.sort = workshop::Sort::Trend;
        }
        view.tab = WorkshopTab::Browse;
    });
    loadBrowse();
}

void WorkshopController::page(std::uint32_t number) {
    edit([number](WorkshopView& view) {
        view.search.page = std::clamp(number, std::uint32_t{1}, view.pageCount());
    });
    turning_ = true;
    loadBrowse();
}

void WorkshopController::retry() {
    if (view().tab == WorkshopTab::Browse) {
        loadBrowse();
    } else {
        loadSubscribed();
    }
}

void WorkshopController::askSearch() {
    typed_ = view().search.text;
    parts_.sounds.play(audio::Effect::Open);
    parts_.navigator.push(std::make_unique<ui::EntryScreen>(
        ui::Entry{.id = searchCardId,
                  .title = "Search the Workshop",
                  .note = view().game + "'s items. Leave it empty to show them all.",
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
                          closeSearch();
                          search(typed_);
                      },
                  .cancelled =
                      [this] {
                          closeSearch();
                      }}));
    parts_.keyboard.open();
}

void WorkshopController::closeSearch() {
    for (const gpu2d::ui::Screen* shown : parts_.navigator.screens()) {
        if (shown->id() == searchCardId) {
            parts_.sounds.play(audio::Effect::Close);
            parts_.navigator.closeFrom(*shown);
            return;
        }
    }
}

void WorkshopController::openItem(const std::string& id) {
    parts_.sounds.play(audio::Effect::Open);
    if (!view().pages.contains(id)) {
        edit([&id](WorkshopView& view) {
            Item known = knownItem(view, id);
            view.pages.emplace(id, WorkshopItemPage{.item = std::move(known)});
        });
    }
    if (!view().pages.at(id).whole) {
        loadItem(id);
    }
    parts_.navigator.push(
        std::make_unique<WorkshopItemScreen>(*this, parts_.chrome, parts_.images, id));
}

void WorkshopController::took(const workshop::Changed& changed) {
    edit([&changed](WorkshopView& view) {
        const auto both = [&changed](std::vector<Item>& items) {
            mark(items, changed.subscribed, true);
            mark(items, changed.unsubscribed, false);
        };
        both(view.browse.items);
        both(view.subscribed.items);
        std::erase_if(view.subscribed.items, [](const Item& item) {
            return !item.subscribed;
        });
        for (auto& [id, page] : view.pages) {
            both(page.related);
            if (std::ranges::find(changed.subscribed, id) != changed.subscribed.end()) {
                page.item.subscribed = true;
            } else if (std::ranges::find(changed.unsubscribed, id) != changed.unsubscribed.end()) {
                page.item.subscribed = false;
            }
        }
    });
}

void WorkshopController::setSubscribed(const std::string& id, bool subscribed) {
    if (view().pages.contains(id) && view().pages.at(id).changing) {
        return;
    }
    edit([&id](WorkshopView& view) {
        view.pages[id].changing = true;
    });
    const std::string title = view().pages.at(id).item.title;
    parts_.service.ask(
        {subscribed ? "subscribe" : "unsubscribe", std::to_string(view().app), id},
        [this, id, title, subscribed, opened = opened_](const WorkshopService::Answer& answer) {
            const auto* changed = std::get_if<workshop::Changed>(&answer);
            if (const auto* error = std::get_if<workshop::Error>(&answer)) {
                parts_.say((subscribed ? "Not subscribed to " : "Still subscribed to ") + title +
                               ". " + error->message,
                           true);
            }
            if (opened != opened_) {
                return;
            }
            edit([&id](WorkshopView& view) {
                view.pages[id].changing = false;
            });
            if (changed != nullptr) {
                took(*changed);
            }
        });
}

} // namespace opensu::app
