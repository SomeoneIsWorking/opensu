// The player's folders: ids, nesting, a game in several folders, and deleting one folder alone.

#include "library/player_folders.hpp"

#include <cstdio>
#include <string>
#include <vector>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using namespace opensu::library;
using opensu::test::expect;
using opensu::test::need;

void foldersAreMadeAndNamed() {
    PlayerFolders folders;
    expect(!folders.create("  "), "a blank name makes nothing");
    expect(!folders.create("Racing", "f9"), "nor does a parent that is no folder");
    const std::string coop = need(folders.create("Co-op"), "a folder is made");
    const std::string couch = need(folders.create("Couch", coop), "and one inside it");
    expect(coop == "f1" && couch == "f2", "ids count up");
    expect(folders.find(coop)->icon == defaultFolderIcon, "a new folder has the folder icon");
    expect(folders.path(couch) == "Co-op / Couch", "a folder's path names the folders above it");
    expect(folders.lineage(couch) == std::vector<std::string>{couch, coop},
           "its lineage runs from it up");
    expect(folders.children({}).size() == 2 && folders.children(coop).size() == 1,
           "the top holds Favourites and Co-op, Co-op holds Couch");
    expect(folders.rename(coop, "Together") && !folders.rename(coop, ""),
           "a folder is renamed, never to nothing");
    expect(folders.setIcon(coop, "people") && folders.find(coop)->icon == "people",
           "and given an icon");
}

void aGameSitsInSeveral() {
    const GameSlot kart{.key = "title:kart"};
    PlayerFolders folders;
    const std::string coop = need(folders.create("Co-op"), "Co-op");
    const std::string racing = need(folders.create("Racing"), "Racing");
    expect(folders.add(coop, kart) && folders.add(racing, kart), "one game goes in two folders");
    expect(!folders.add(coop, kart), "but once in each");
    expect(folders.foldersOf(kart).size() == 2, "it is in both");
    expect(folders.take(coop, kart) && !folders.holds(coop, kart) && folders.holds(racing, kart),
           "taking it out of one leaves it in the other");
    expect(!folders.take(coop, kart), "taking it out again changes nothing");
}

void nestingStaysATree() {
    PlayerFolders folders;
    const std::string a = need(folders.create("A"), "A");
    const std::string b = need(folders.create("B", a), "B");
    const std::string c = need(folders.create("C", b), "C");
    const GameSlot one{.key = "title:one"};
    expect(!folders.setParent(a, c), "a folder cannot move inside its own subfolder");
    expect(!folders.setParent(a, a), "or inside itself");
    expect(folders.setParent(c, {}) && folders.find(c)->parent.empty(), "it can move to the top");
    expect(folders.setParent(c, a) && folders.path(c) == "A / C", "or into another folder");
    folders.add(b, one);
    expect(folders.remove(a), "a folder is deleted");
    expect(folders.find(b)->parent.empty() && folders.find(c)->parent.empty(),
           "its subfolders move up to its parent");
    expect(folders.holds(b, one), "and keep their games");
    const std::string d = need(folders.create("D"), "D");
    expect(d == "f4", "a deleted folder's id is not reused");
}

void favouritesFollowTheStore() {
    PlayerFolders folders;
    const GameSlot starred{.key = "title:kart", .rules = {std::string{favouriteRule}}};
    const GameSlot plain{.key = "title:chess"};
    expect(folders.find(favouritesId) != nullptr && folders.isTab(favouritesId),
           "Favourites is there from the start, as a tab");
    expect(folders.holds(favouritesId, starred) && !folders.holds(favouritesId, plain),
           "it holds the games the store marks favourite");
    expect(folders.add(favouritesId, plain) && folders.holds(favouritesId, plain),
           "and the ones put in by hand");
    expect(folders.take(favouritesId, starred) && !folders.holds(favouritesId, starred),
           "a store favourite taken out stays out");
    expect(folders.add(favouritesId, starred) && folders.find(favouritesId)->removed.empty(),
           "until it is put back");
    expect(!folders.rename(favouritesId, "Stars") && !folders.remove(favouritesId) &&
               !folders.setParent(favouritesId, need(folders.create("A"), "A")),
           "Favourites is never renamed, moved or deleted");
    expect(folders.setIcon(favouritesId, "heart"), "but its icon can change");
}

void anyFolderCanBeATab() {
    PlayerFolders folders;
    const std::string coop = need(folders.create("Co-op"), "Co-op");
    expect(folders.pin(coop) && !folders.pin(coop), "a folder becomes a tab once");
    expect(folders.tabs() == std::vector<std::string>{std::string{favouritesId}, coop},
           "tabs follow in the order made");
    expect(folders.unpin(favouritesId) && !folders.isTab(favouritesId),
           "Favourites can stop being one");
    expect(folders.remove(coop) && folders.tabs().empty(), "a deleted folder's tab goes");
    const PlayerFolders saved{{PlayerFolder{.id = "f1", .name = "A"}},
                              std::vector<std::string>{"f1", "gone"}};
    expect(saved.find(favouritesId) != nullptr, "a saved file without Favourites gets it");
    expect(saved.tabs() == std::vector<std::string>{"f1"}, "its tabs are kept, but no stale one");
    const PlayerFolders old{{}, std::nullopt};
    expect(old.isTab(favouritesId), "a file from before tabs shows Favourites as one");
}

void aDamagedFileIsMended() {
    const PlayerFolders folders{
        {PlayerFolder{.id = "f1", .name = "A", .parent = "f2"},
         PlayerFolder{.id = "f2", .name = "B", .parent = "f1"},
         PlayerFolder{.id = "f3", .name = "C", .parent = "gone"},
         PlayerFolder{.id = std::string{favouritesId}, .name = "Mine", .parent = "f1"}},
        std::nullopt};
    expect(folders.find("f3")->parent.empty(), "a folder whose parent is gone moves to the top");
    expect(folders.find("f1")->parent.empty() || folders.find("f2")->parent.empty(),
           "a loop is broken");
    expect(folders.path("f2").size() < 16, "and a path stays finite");
    expect(folders.find(favouritesId)->name == favouritesName &&
               folders.find(favouritesId)->parent.empty(),
           "Favourites keeps its name and the top");
}

} // namespace

int main() try {
    foldersAreMadeAndNamed();
    aGameSitsInSeveral();
    nestingStaysATree();
    favouritesFollowTheStore();
    anyFolderCanBeATab();
    aDamagedFileIsMended();
    std::printf("player_folders: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
