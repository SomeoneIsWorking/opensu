// The player's folders: ids, nesting, a game in several folders, and deleting one folder alone.

#include "library/player_folders.hpp"

#include <cstdio>
#include <string>
#include <vector>

#include "check.hpp"

namespace {

using namespace paintedwall::library;
using paintedwall::test::expect;
using paintedwall::test::need;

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
    expect(folders.children({}).size() == 1 && folders.children(coop).size() == 1,
           "the top holds Co-op, Co-op holds Couch");
    expect(folders.rename(coop, "Together") && !folders.rename(coop, ""),
           "a folder is renamed, never to nothing");
    expect(folders.setIcon(coop, "people") && folders.find(coop)->icon == "people",
           "and given an icon");
}

void aGameSitsInSeveral() {
    PlayerFolders folders;
    const std::string coop = need(folders.create("Co-op"), "Co-op");
    const std::string racing = need(folders.create("Racing"), "Racing");
    expect(folders.add(coop, "title:kart") && folders.add(racing, "title:kart"),
           "one game goes in two folders");
    expect(!folders.add(coop, "title:kart"), "but once in each");
    expect(folders.foldersOf("title:kart").size() == 2, "it is in both");
    expect(folders.take(coop, "title:kart") && !folders.holds(coop, "title:kart") &&
               folders.holds(racing, "title:kart"),
           "taking it out of one leaves it in the other");
    expect(!folders.take(coop, "title:kart"), "taking it out again changes nothing");
}

void nestingStaysATree() {
    PlayerFolders folders;
    const std::string a = need(folders.create("A"), "A");
    const std::string b = need(folders.create("B", a), "B");
    const std::string c = need(folders.create("C", b), "C");
    expect(!folders.setParent(a, c), "a folder cannot move inside its own subfolder");
    expect(!folders.setParent(a, a), "or inside itself");
    expect(folders.setParent(c, {}) && folders.find(c)->parent.empty(), "it can move to the top");
    expect(folders.setParent(c, a) && folders.path(c) == "A / C", "or into another folder");
    folders.add(b, "title:one");
    expect(folders.remove(a), "a folder is deleted");
    expect(folders.find(b)->parent.empty() && folders.find(c)->parent.empty(),
           "its subfolders move up to its parent");
    expect(folders.holds(b, "title:one"), "and keep their games");
    const std::string d = need(folders.create("D"), "D");
    expect(d == "f4", "a deleted folder's id is not reused");
}

void aDamagedFileIsMended() {
    const PlayerFolders folders{{PlayerFolder{.id = "f1", .name = "A", .parent = "f2"},
                                 PlayerFolder{.id = "f2", .name = "B", .parent = "f1"},
                                 PlayerFolder{.id = "f3", .name = "C", .parent = "gone"}}};
    expect(folders.find("f3")->parent.empty(), "a folder whose parent is gone moves to the top");
    expect(folders.find("f1")->parent.empty() || folders.find("f2")->parent.empty(),
           "a loop is broken");
    expect(folders.path("f2").size() < 16, "and a path stays finite");
}

} // namespace

int main() {
    foldersAreMadeAndNamed();
    aGameSitsInSeveral();
    nestingStaysATree();
    aDamagedFileIsMended();
    std::printf("player_folders: all checks passed\n");
    return 0;
}
