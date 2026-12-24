#include "process_tree.hpp"

#include <algorithm>
#include <chrono>
#include <iterator>
#include <map>
#include <thread>

#include "lucent/log.h"
#include "process_table.hpp"
#include "procfs.hpp"

namespace opensu::launch {
namespace {

/// Rounds of find-and-kill before giving up on a tree that keeps forking.
constexpr int killRounds = 10;
constexpr auto settle = std::chrono::milliseconds{20};
constexpr int longestLine = 256;

using Children = std::multimap<ProcessId, ProcessId>;

/// Whether `hint` can be a Flatpak app id: two dots or more, and only what an id may hold.
bool flatpakId(const std::string& hint) {
    return std::ranges::count(hint, '.') >= 2 && std::ranges::all_of(hint, [](char c) {
               return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                      c == '.' || c == '-' || c == '_';
           });
}

bool matches(ProcessId pid, const std::string& hint, bool flatpak) {
    return table::commandLine(pid).find(hint) != std::string::npos ||
           (flatpak && procfs::flatpakApp(pid) == hint);
}

/// Whether `holds` is true of `pid` or a process above it, up to this process.
template <typename Holds> bool lineOf(ProcessId pid, const Holds& holds) {
    // A pid given anew between two reads could make a ring of parents.
    for (int step = 0; step < longestLine && pid > 0 && pid != ownProcessId(); ++step) {
        if (holds(pid)) {
            return true;
        }
        pid = table::parentOf(pid);
    }
    return false;
}

Children everyChild() {
    Children children;
    for (const ProcessId pid : table::pids()) {
        if (const ProcessId parent = table::parentOf(pid); parent >= 0) {
            children.emplace(parent, pid);
        }
    }
    return children;
}

std::vector<ProcessId> below(ProcessId root, const Children& children) {
    std::vector<ProcessId> found;
    std::vector<ProcessId> frontier{root};
    while (!frontier.empty()) {
        const ProcessId parent = frontier.back();
        frontier.pop_back();
        const auto [first, last] = children.equal_range(parent);
        for (auto it = first; it != last; ++it) {
            if (std::ranges::find(found, it->second) == found.end()) {
                found.push_back(it->second);
                frontier.push_back(it->second);
            }
        }
    }
    return found;
}

} // namespace

bool ProcessTree::available() {
    return table::available();
}

std::vector<ProcessId> ProcessTree::matching(const std::string& hint) {
    std::vector<ProcessId> found;
    if (hint.empty()) {
        return found;
    }
    const bool flatpak = flatpakId(hint);
    std::ranges::copy_if(table::pids(), std::back_inserter(found), [&](ProcessId pid) {
        return matches(pid, hint, flatpak);
    });
    return found;
}

bool ProcessTree::anyMatches(const std::string& hint) {
    return !hint.empty() &&
           std::ranges::any_of(table::pids(), [&, flatpak = flatpakId(hint)](ProcessId pid) {
               return matches(pid, hint, flatpak);
           });
}

std::vector<ProcessId> ProcessTree::descendants(ProcessId root) {
    return below(root, everyChild());
}

std::vector<ProcessId> ProcessTree::treesMatching(const std::string& hint) {
    std::vector<ProcessId> trees;
    const std::vector<ProcessId> roots = matching(hint);
    if (roots.empty()) {
        return trees;
    }
    const Children children = everyChild();
    for (const ProcessId root : roots) {
        // opensu is never one of them, whatever it was started with.
        if (root == ownProcessId()) {
            continue;
        }
        const std::vector<ProcessId> tree = below(root, children);
        trees.insert(trees.end(), tree.rbegin(), tree.rend());
        trees.push_back(root);
    }
    return trees;
}

bool ProcessTree::isUnder(ProcessId pid, ProcessId root) {
    return lineOf(pid, [root](ProcessId one) {
        return one == root;
    });
}

bool ProcessTree::inTreeMatching(ProcessId pid, const std::string& hint) {
    return !hint.empty() && lineOf(pid, [&, flatpak = flatpakId(hint)](ProcessId one) {
        return matches(one, hint, flatpak);
    });
}

std::size_t ProcessTree::killMatching(const std::string& hint) {
    std::size_t sent = 0;
    for (int round = 0; round < killRounds; ++round) {
        const std::vector<ProcessId> doomed = treesMatching(hint);
        if (doomed.empty()) {
            break;
        }
        for (const ProcessId pid : doomed) {
            if (table::kill(pid)) {
                ++sent;
            }
        }
        std::this_thread::sleep_for(settle);
    }
    if (!treesMatching(hint).empty()) {
        lucent::error("launch", "processes matching the hint outlived SIGKILL");
    }
    return sent;
}

} // namespace opensu::launch
