#include "mod_browser.hpp"

#include <algorithm>
#include <utility>

#include "lucent/log.h"
#include "port/messages.hpp"

namespace opensu::app {
namespace {

/// Far over any page of a list or of a mod.
constexpr std::size_t mostAnswer = std::size_t{8} << 20U;

const port::SiteMod* knownIn(const std::vector<port::SiteMod>& mods, const std::string& id) {
    const auto found = std::ranges::find(mods, id, &port::SiteMod::id);
    return found == mods.end() ? nullptr : &*found;
}

} // namespace

void ModBrowser::start(const port::ModRules& rules) {
    stop();
    for (const port::ModRules::Site& each : rules.sites) {
        if (const port::ModSite* site = port::modSite(each.site)) {
            sites_.push_back({.site = site, .key = each.site, .game = each.game});
        }
    }
}

void ModBrowser::stop() {
    sites_.clear();
    view_ = {};
    ++opened_;
    ++searched_;
    ++revision_;
    const std::lock_guard lock{mutex_};
    queue_.clear();
}

void ModBrowser::service() {
    std::vector<std::function<void()>> answers;
    {
        const std::lock_guard lock{mutex_};
        answers.swap(answers_);
    }
    for (const std::function<void()>& answer : answers) {
        answer();
    }
}

std::uint32_t ModBrowser::pageCount() const {
    const std::uint32_t size = site().site->pageSize();
    return static_cast<std::uint32_t>(
        std::max<std::uint64_t>(1, (view_.list.total + size - 1) / size));
}

void ModBrowser::show() {
    if (!view_.answered && !view_.loading && view_.error.empty()) {
        load();
    }
}

void ModBrowser::choose(std::size_t site) {
    if (site == view_.site || site >= sites_.size()) {
        return;
    }
    ++opened_;
    view_ = {.site = site, .search = {.text = view_.search.text}};
    load();
}

void ModBrowser::sort(std::size_t order) {
    view_.search.order = order;
    view_.search.page = 1;
    load();
}

void ModBrowser::search(const std::string& text) {
    view_.search.text = text;
    view_.search.page = 1;
    load();
}

void ModBrowser::turnTo(std::uint32_t page) {
    view_.search.page = std::clamp(page, std::uint32_t{1}, pageCount());
    load();
}

void ModBrowser::retry() {
    load();
}

void ModBrowser::load() {
    view_.loading = true;
    view_.error.clear();
    ++revision_;
    const Site& from = site();
    ask({.url = from.site->listUrl(from.game, view_.search),
         .site = from.site,
         .done = [this, site = from.site, searched = ++searched_](const std::string& answer,
                                                                  const std::string& error) {
             if (searched != searched_) {
                 return;
             }
             view_.loading = false;
             view_.error = error;
             if (error.empty()) {
                 try {
                     view_.list = site->readList(answer);
                     view_.answered = true;
                 } catch (const port::Broken& broken) {
                     view_.error = broken.what();
                 }
             }
         }});
}

void ModBrowser::open(const std::string& id) {
    if (const auto here = view_.pages.find(id); here != view_.pages.end() && here->second.whole) {
        return;
    }
    port::SiteMod known{.id = id, .name = id};
    if (const port::SiteMod* listed = knownIn(view_.list.mods, id)) {
        known = *listed;
    }
    for (const auto& [other, page] : view_.pages) {
        if (const port::SiteMod* needed = knownIn(page.mod.needs, id)) {
            known = *needed;
        }
    }
    view_.pages.insert_or_assign(id, ModBrowserView::Page{.mod = std::move(known)});
    ++revision_;
    const Site& from = site();
    ask({.url = from.site->modUrl(from.game, id),
         .site = from.site,
         .done = [this, id, site = from.site, opened = opened_](const std::string& answer,
                                                                const std::string& error) {
             if (opened != opened_) {
                 return;
             }
             ModBrowserView::Page& page = view_.pages[id];
             page.error = error;
             if (error.empty()) {
                 try {
                     page.mod = site->readMod(answer);
                     page.mod.id = id;
                     page.whole = true;
                 } catch (const port::Broken& broken) {
                     page.error = broken.what();
                 }
             }
         }});
}

void ModBrowser::ask(Asked asked) {
    {
        const std::lock_guard lock{mutex_};
        queue_.push_back(std::move(asked));
    }
    if (!worker_.joinable()) {
        worker_ = std::jthread{[this](const std::stop_token& stop) {
            run(stop);
        }};
    }
    wake_.notify_one();
}

void ModBrowser::run(const std::stop_token& stop) {
    while (true) {
        Asked asked;
        {
            std::unique_lock lock{mutex_};
            if (!wake_.wait(lock, stop, [this] {
                    return !queue_.empty();
                })) {
                return;
            }
            asked = std::move(queue_.front());
            queue_.pop_front();
        }
        const net::Result<net::WebClient::Answer> got = web_.request(
            stop, asked.url, {},
            {.maxBody = mostAnswer, .refusal = [site = asked.site](const std::string& url) {
                 return site->refusal(url);
             }});
        if (stop.stop_requested()) {
            return;
        }
        std::string text;
        std::string error;
        if (got.ok() && got->status == 200) {
            text = got->body;
        } else {
            const std::string why = got.ok() ? "HTTP " + std::to_string(got->status) : got.error();
            lucent::warn("mods", "{}: {}", asked.url, why);
            error = std::string{asked.site->name()} + " cannot be reached: " + why;
        }
        const std::lock_guard lock{mutex_};
        answers_.emplace_back(
            [this, done = std::move(asked.done), text = std::move(text), error = std::move(error)] {
                done(text, error);
                ++revision_;
            });
    }
}

} // namespace opensu::app
