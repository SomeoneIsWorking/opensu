// The observable value: a change is told to every observer, an equal value to none, a subscription
// let go is told no more, also from inside a telling, and one may outlive its value.
#include <cstdio>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "observe/follows.hpp"
#include "observe/observable.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using opensu::observe::Follows;
using opensu::observe::Observable;
using opensu::observe::Subscription;
using opensu::test::expect;

void changesAreToldToEveryObserver() {
    Observable<int> value{40};
    std::vector<int> first;
    std::vector<int> second;
    const Subscription one = value.subscribe([&](const int& now) {
        first.push_back(now);
    });
    const Subscription two = value.subscribe([&](const int& now) {
        second.push_back(now);
    });
    expect(first.empty(), "subscribing tells nothing");
    value.set(45);
    value.set(45);
    expect(first == std::vector{45} && second == std::vector{45} && value.get() == 45,
           "a change is told once to each, an equal value to none");
}

void aSubscriptionLetGoIsToldNoMore() {
    Observable<int> value;
    int told = 0;
    Subscription kept;
    {
        Subscription moved = value.subscribe([&](const int&) {
            ++told;
        });
        kept = std::move(moved);
    }
    value.set(1);
    expect(told == 1, "a moved subscription holds");
    kept.reset();
    value.set(2);
    expect(told == 1, "one let go is told no more");
}

void anObserverMayEndSubscriptionsWhileTold() {
    Observable<int> value;
    int told = 0;
    Subscription own;
    Subscription other;
    own = value.subscribe([&](const int&) {
        ++told;
        own.reset();
        other.reset();
    });
    other = value.subscribe([&](const int&) {
        ++told;
    });
    value.set(1);
    value.set(2);
    expect(told == 1, "the one that ended itself and the next ran once in all");
}

void aSubscriptionMayOutliveItsValue() {
    auto value = std::make_unique<Observable<std::optional<int>>>();
    Subscription left = value->subscribe([](const std::optional<int>&) {
    });
    value.reset();
    left.reset();
}

void aFollowedValueMarksWhatIsBuiltOfIt() {
    Observable<int> whole;
    Observable<std::pair<int, int>> often;
    Follows follows;
    follows.add(whole);
    follows.add(often, [&] {
        return often.get().first;
    });
    follows.built();
    expect(!follows.stale(), "built, it stands");
    often.set({0, 1});
    expect(!follows.stale(), "a change outside the part read marks nothing");
    often.set({1, 1});
    expect(follows.stale(), "one of the part does");
    follows.built();
    often.set({1, 2});
    expect(!follows.stale(), "the part is compared with what was built last");
    whole.set(1);
    expect(follows.stale(), "any change of a value followed whole marks it");
    follows.built();
    follows.mark();
    expect(follows.stale(), "and so does a mark by hand");
}

} // namespace

int main() try {
    changesAreToldToEveryObserver();
    aSubscriptionLetGoIsToldNoMore();
    anObserverMayEndSubscriptionsWhileTold();
    aSubscriptionMayOutliveItsValue();
    aFollowedValueMarksWhatIsBuiltOfIt();
    std::printf("observable: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
