// The catalog loader: a provider that blocks delays neither the caller nor the other stores, and
// each listing is handed over as it arrives.
#include "library/catalog_loader.hpp"
#include "support/test_main.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

using paintedwall::library::Availability;
using paintedwall::library::CatalogLoader;
using paintedwall::library::Game;
using paintedwall::library::Source;

void expect(bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

const paintedwall::library::CatalogSnapshot&
required(const std::optional<paintedwall::library::CatalogSnapshot>& snapshot, const char* what) {
    if (!snapshot) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
    return *snapshot;
}

/// Holds a provider's listing until the test lets it go.
class Gate {
  public:
    void open() {
        {
            const std::lock_guard lock{mutex_};
            open_ = true;
        }
        opened_.notify_all();
    }
    void wait() {
        std::unique_lock lock{mutex_};
        opened_.wait(lock, [this] {
            return open_;
        });
    }

  private:
    std::mutex mutex_;
    std::condition_variable opened_;
    bool open_{false};
};

class FakeProvider final : public paintedwall::library::Provider {
  public:
    FakeProvider(Source source, std::string id, Gate* gate)
        : source_{source}, id_{std::move(id)}, gate_{gate} {
    }
    [[nodiscard]] Source source() const override {
        return source_;
    }
    [[nodiscard]] std::vector<Game> list(const std::stop_token& /*stop*/) override {
        if (gate_ != nullptr) {
            gate_->wait();
        }
        Game game;
        game.id = id_;
        game.title = id_;
        game.source = source_;
        return {game};
    }

  private:
    Source source_;
    std::string id_;
    Gate* gate_;
};

/// Counts its listings.
class CountingProvider final : public paintedwall::library::Provider {
  public:
    CountingProvider(Source source, std::atomic<int>& lists) : source_{source}, lists_{lists} {
    }
    [[nodiscard]] Source source() const override {
        return source_;
    }
    [[nodiscard]] std::vector<Game> list(const std::stop_token& /*stop*/) override {
        ++lists_;
        return {};
    }

  private:
    Source source_;
    std::atomic<int>& lists_;
};

template <class Ready> bool eventually(const Ready& ready) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < deadline) {
        if (ready()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return false;
}

void blockedStoreDoesNotBlockTheCaller() {
    Gate epicGate;
    paintedwall::library::Catalog catalog;
    catalog.add(std::make_unique<FakeProvider>(Source::Steam, "steam:1", nullptr));
    catalog.add(std::make_unique<FakeProvider>(Source::Epic, "epic:1", &epicGate));
    CatalogLoader loader{std::move(catalog)};

    const auto before = std::chrono::steady_clock::now();
    loader.refresh();
    expect(std::chrono::steady_clock::now() - before < std::chrono::milliseconds(500),
           "refresh returns while a provider is still blocked");

    std::optional<paintedwall::library::CatalogSnapshot> early;
    expect(eventually([&] {
               early = loader.take();
               return early.has_value();
           }),
           "the store that is not blocked arrives");
    const paintedwall::library::CatalogSnapshot& first = required(early, "a listing arrived");
    expect(first.games.size() == 1 && first.games[0].id == "steam:1",
           "the listing that arrived is in the catalog");
    expect(first.sources[0].availability == Availability::Ready, "Steam is ready");
    expect(first.sources[1].availability == Availability::Loading,
           "the blocked store is loading, not absent");
    expect(!loader.take(), "nothing new, nothing handed over");
    expect(!loader.idle(), "the loader is still waiting on Epic");

    epicGate.open();
    loader.waitIdle();
    const std::optional<paintedwall::library::CatalogSnapshot> late = loader.take();
    const paintedwall::library::CatalogSnapshot& full = required(late, "the late listing arrived");
    expect(full.games.size() == 2, "the late listing joins the catalog");
    expect(full.sources[1].availability == Availability::Ready, "and Epic is ready");
}

void refreshKeepsWhatIsKnown() {
    paintedwall::library::Catalog catalog;
    catalog.add(std::make_unique<FakeProvider>(Source::Steam, "steam:1", nullptr));
    CatalogLoader loader{std::move(catalog)};
    loader.refresh();
    loader.waitIdle();
    expect(loader.take().has_value(), "the first listing arrives");
    loader.refresh();
    loader.waitIdle();
    const auto again = loader.take();
    expect(again && again->games.size() == 1 &&
               again->sources[0].availability == Availability::Ready,
           "a second read replaces the listing without a Loading gap");
}

/// Replacing the catalog drops a store at once, and a listing of the replaced provider that was
/// still under way is not shown when it ends.
void replaceDropsAStore() {
    Gate gate;
    paintedwall::library::Catalog first;
    first.add(std::make_unique<FakeProvider>(Source::Epic, "epic:slow", &gate));
    first.add(std::make_unique<FakeProvider>(Source::Rom, "rom:a", nullptr));
    CatalogLoader loader{std::move(first)};
    loader.refresh();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{5};
    std::optional<paintedwall::library::CatalogSnapshot> early;
    while (!early && std::chrono::steady_clock::now() < deadline) {
        early = loader.take();
        std::this_thread::sleep_for(std::chrono::milliseconds{5});
    }
    expect(early && early->sources.size() == 2, "both stores are listed before the replace");

    paintedwall::library::Catalog second;
    second.add(std::make_unique<FakeProvider>(Source::Rom, "rom:b", nullptr));
    loader.replace(std::move(second));
    const std::optional<paintedwall::library::CatalogSnapshot> taken = loader.take();
    const paintedwall::library::CatalogSnapshot& at =
        required(taken, "a replace hands over a snapshot at once");
    expect(at.sources.size() == 1 && at.sources[0].source == Source::Rom,
           "the dropped store is gone from the snapshot");
    gate.open();
    loader.waitIdle();
    // The new provider's listing may already have been in the snapshot the replace handed over.
    const std::optional<paintedwall::library::CatalogSnapshot> later = loader.take();
    const paintedwall::library::CatalogSnapshot& shown = later ? *later : at;
    expect(shown.games.size() == 1 && shown.games[0].id == "rom:b",
           "only the new provider's listing is shown");
}

/// Refreshing one store lists it again and leaves the others alone.
void refreshOneStore() {
    std::atomic<int> own{0};
    std::atomic<int> epic{0};
    paintedwall::library::Catalog catalog;
    catalog.add(std::make_unique<CountingProvider>(Source::Own, own));
    catalog.add(std::make_unique<CountingProvider>(Source::Epic, epic));
    CatalogLoader loader{std::move(catalog)};
    loader.refresh();
    loader.waitIdle();
    expect(own == 1 && epic == 1, "both stores list once");
    loader.refresh(Source::Own);
    loader.waitIdle();
    expect(own == 2, "the store asked lists again");
    expect(epic == 1, "the other store does not");
}

} // namespace

Game remoteSteamGame(std::string app, std::string title) {
    Game game;
    game.id = "lan:peer:steam:" + app;
    game.source = Source::Remote;
    game.sourceId = "steam:" + app;
    game.remote.source = "steam";
    game.title = std::move(title);
    game.installed = true;
    return game;
}

void aPeersSteamGameCanBeInstalledHere() {
    using paintedwall::library::SourceListing;
    Game installed;
    installed.id = "steam:504230";
    installed.sourceId = "504230";
    installed.source = Source::Steam;
    installed.installed = true;
    const std::vector<SourceListing> listings{
        {{.source = Source::Steam, .availability = Availability::Ready, .detail = {}}, {installed}},
        {{.source = Source::Remote, .availability = Availability::Ready, .detail = {}},
         {remoteSteamGame("3620", "Zuma's Revenge"), remoteSteamGame("504230", "Celeste")}}};
    const auto snapshot = paintedwall::library::assemble({Source::Steam, Source::Remote}, listings);
    const auto zuma = std::ranges::find(snapshot.games, std::string{"steam:3620"}, &Game::id);
    expect(zuma != snapshot.games.end() && !zuma->installed && zuma->source == Source::Steam &&
               zuma->title == "Zuma's Revenge",
           "a peer's Steam game Steam here does not list is a Steam game to install here");
    expect(std::ranges::count(snapshot.games, std::string{"steam:504230"}, &Game::id) == 1,
           "one Steam here lists is not added again");
    std::vector<SourceListing> noSteam{listings[1]};
    const auto without = paintedwall::library::assemble({Source::Remote}, noSteam);
    expect(std::ranges::none_of(without.games,
                                [](const Game& game) {
                                    return game.source == Source::Steam;
                                }),
           "without Steam here none is added");
}

int main() try {
    aPeersSteamGameCanBeInstalledHere();
    blockedStoreDoesNotBlockTheCaller();
    refreshKeepsWhatIsKnown();
    replaceDropsAStore();
    refreshOneStore();
    std::printf("catalog_loader: all checks passed\n");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
