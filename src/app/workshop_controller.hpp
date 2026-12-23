// workshop_controller — a Steam game's Workshop, opened from its page: the items the account is
// subscribed to and how each stands on this device, the game's Workshop to browse by order, tag
// and words, and each item's page with Subscribe or Unsubscribe. What the screens show is one
// `WorkshopView`, watched; what they ask goes through `WorkshopService`, kept while they are open.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "artwork/web_pictures.hpp"
#include "audio/sdl_sound_player.hpp"
#include "keyboard_pad.hpp"
#include "library/fumarole_workshop.hpp"
#include "library/game.hpp"
#include "observe/observable.hpp"
#include "ui/screen_stack.hpp"
#include "workshop_service.hpp"

namespace opensu::app {

/// What an item's card on the page is called, before the item's id.
inline constexpr std::string_view workshopItemPrefix{"workshop/item/"};

enum class WorkshopTab : std::uint8_t { Subscribed, Browse };

/// One list of items and how asking for it goes.
struct WorkshopListing {
    bool loading{false};
    /// Why there is none; empty when nothing went wrong.
    std::string error{};
    /// Steam has answered.
    bool answered{false};
    std::uint64_t total{0};
    std::vector<library::fumarole::workshop::Item> items{};

    bool operator==(const WorkshopListing&) const = default;
};

/// An item with a page open.
struct WorkshopItemPage {
    library::fumarole::workshop::Item item{};
    /// All of it has come, not only what a list says.
    bool whole{false};
    std::string error{};
    /// A collection's items, or those the item needs.
    std::vector<library::fumarole::workshop::Item> related{};
    /// Steam is asked to subscribe or unsubscribe.
    bool changing{false};

    bool operator==(const WorkshopItemPage&) const = default;
};

struct WorkshopView {
    std::uint32_t app{0};
    /// The game's title.
    std::string game{};
    WorkshopTab tab{WorkshopTab::Subscribed};
    WorkshopListing subscribed{};
    WorkshopListing browse{};
    /// What Browse shows.
    library::fumarole::workshop::Search search{};
    /// The tags seen on the game's items so far, in order.
    std::vector<std::string> tags{};
    std::map<std::string, WorkshopItemPage> pages{};
    WorkshopService::Job job{};

    /// How many pages the search has.
    [[nodiscard]] std::uint32_t pageCount() const noexcept;

    bool operator==(const WorkshopView&) const = default;
};

class WorkshopController {
  public:
    struct Parts {
        gpu2d::ui::Navigator& navigator;
        const ui::Chrome& chrome;
        ui::ScreenImages& images;
        KeyboardPad& keyboard;
        audio::SdlSoundPlayer& sounds;
        WorkshopService& service;
        /// The items' pictures.
        artwork::WebPictures& pictures;
        /// fumarole's data directory, whose records say which games have items.
        std::filesystem::path dataDir;
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
    };

    explicit WorkshopController(Parts parts);

    /// Whether `game`'s page offers its Workshop: one fumarole starts, that Steam says has one or
    /// that has items here. No sign-in is spent on it.
    [[nodiscard]] bool offers(const library::Game& game) const;
    void open(const library::Game& game);
    void close();
    [[nodiscard]] bool isOpen() const;
    /// The title of the item whose page is on top; empty for none.
    [[nodiscard]] std::string openItem() const;
    /// Follows the downloads, and lets the session go once the screens closed. Main loop only.
    void service();

    // What the screens ask.
    [[nodiscard]] const WorkshopView& view() const noexcept {
        return view_.get();
    }
    /// Counts each change to what the screens show, pictures included.
    [[nodiscard]] std::uint64_t revision() const noexcept {
        return revision_ + parts_.pictures.arrivals();
    }
    /// An item's main picture, sized for a card.
    [[nodiscard]] std::filesystem::path picture(const std::string& url) const;
    [[nodiscard]] bool pictureLoading(const std::string& url) const;
    void choose(WorkshopTab tab);
    void sort(library::fumarole::workshop::Sort sort);
    /// An empty tag is every tag.
    void tag(const std::string& tag);
    /// Asks for the words to search for.
    void askSearch();
    /// Searches for `text`; empty for everything.
    void search(const std::string& text);
    void page(std::uint32_t number);
    /// Asks again for what failed.
    void retry();
    void openItem(const std::string& id);
    void setSubscribed(const std::string& id, bool subscribed);

  private:
    void edit(const std::function<void(WorkshopView&)>& change);
    void loadSubscribed();
    void loadBrowse();
    void loadItem(const std::string& id);
    void loadRelated(const std::string& id, const std::vector<std::string>& children);
    void took(const library::fumarole::workshop::Changed& changed);
    void closeSearch();

    Parts parts_;
    observe::Observable<WorkshopView> view_;
    observe::Subscription counted_;
    std::uint64_t revision_{0};
    /// Tells the answers of the page open now from an earlier one's.
    std::uint64_t opened_{0};
    /// The same for the latest search.
    std::uint64_t searched_{0};
    /// The page being fetched starts at its first item, which takes the focus once it is laid out.
    bool turning_{false};
    std::string focusNext_;
    /// The search card's text.
    std::string typed_;
};

} // namespace opensu::app
