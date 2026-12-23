// `fumarole workshop`'s lines as fumarole's docs/workshop.md writes them, and the lines asked.
#include "library/fumarole_workshop.hpp"

#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "library/fumarole_lines.hpp"
#include "support/test_main.hpp"

namespace {

namespace workshop = opensu::library::fumarole::workshop;

int failures = 0;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAILED: %s\n", what);
        ++failures;
    }
}

template <typename T> std::optional<T> read(const char* line) {
    const std::optional<workshop::Event> event = workshop::parseEvent(line);
    if (!event || !std::holds_alternative<T>(*event)) {
        return std::nullopt;
    }
    return std::get<T>(*event);
}

void itemsAreRead() {
    const std::optional<workshop::Items> items = read<workshop::Items>(
        R"({"event":"items","app_id":294100,"page":2,"total":61,"items":[
            {"id":"818773962","app_id":294100,"title":"Hugs","subscribed":true,"state":"outdated",
             "result":1,"description":"Hug.","preview_url":"https://example.invalid/a",
             "previews":["https://example.invalid/b"],"collection":false,"children":["7"],
             "tags":["Mod","1.4"],"size":4096,"installed_size":100,"created":5,"updated":6,
             "subscribers":1200,"votes_up":93,"votes_down":7,"score":0.93},
            {"id":"9","result":9}]})");
    expect(items && items->app == 294100 && items->page == 2 && items->total == 61 &&
               items->items.size() == 2,
           "a page of items");
    if (!items || items->items.size() != 2) {
        return;
    }
    const workshop::Item& item = items->items[0];
    expect(item.id == "818773962" && item.title == "Hugs" && item.subscribed &&
               item.state == workshop::ItemState::Outdated && item.size == 4096 &&
               item.updated == 6 && item.votesUp == 93 && item.children.size() == 1 &&
               item.tags.size() == 2 && item.previews.size() == 1,
           "an item's facts");
    expect(items->items[1].result == 9 && !items->items[1].subscribed,
           "an item Steam no longer has");
}

void roundsAreRead() {
    const std::optional<workshop::Changed> changed = read<workshop::Changed>(
        R"({"event":"changed","app_id":1,"subscribed":["5"],"unsubscribed":[]})");
    expect(changed && changed->subscribed == std::vector<std::string>{"5"}, "a change");
    const std::optional<workshop::Progress> progress = read<workshop::Progress>(
        R"({"event":"progress","app_id":1,"item":"5","title":"Hugs","bytes_done":10,
            "bytes_total":40,"bytes_per_second":7})");
    expect(progress && progress->done == 10 && progress->total == 40 && progress->item == "5",
           "how far a download is");
    const std::optional<workshop::Synced> synced = read<workshop::Synced>(
        R"({"event":"synced","app_id":1,"downloaded":["5"],"removed":[],
            "failed":[{"id":"6","title":"Hats","reason":"HTTP 404"}],"stopped":false,"again":true,
            "error":""})");
    expect(synced && synced->downloaded == 1 && synced->again && !synced->stopped &&
               synced->failed.size() == 1 && synced->failed[0].title == "Hats",
           "how it ended");
    const auto refusal = read<workshop::Error>(R"({"event":"error","message":"no"})");
    expect(refusal && refusal->message == "no", "a refusal");
    expect(!workshop::parseEvent("not json") && !workshop::parseEvent(R"({"event":"new"})"),
           "anything else is nothing");
}

void commandsAreWritten() {
    const workshop::Search search{
        .app = 294100, .text = "a \"b\"", .tag = "Mod", .sort = workshop::Sort::Match, .page = 3};
    expect(opensu::library::fumarole::commandLine(workshop::wordsOf(search)) ==
               R"(["search","294100","--count","30","--page","3","--sort","text","--text",)"
               R"("a \"b\"","--tag","Mod"])",
           "a search as the session takes it");
}

} // namespace

int main() try {
    itemsAreRead();
    roundsAreRead();
    commandsAreWritten();
    return failures == 0 ? 0 : 1;
} catch (...) {
    return opensu::test::escaped();
}
