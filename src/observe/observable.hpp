// observable — a value its owner sets and others watch: each observer is told every change until
// its `Subscription` goes. A view model holds its state in these, so what shows a value follows it
// without being told by hand. One thread only: the loop's.
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <utility>
#include <vector>

namespace opensu::observe {

/// An observer's place on a value; letting it go ends the telling. It may outlive the value.
class [[nodiscard]] Subscription {
  public:
    Subscription() = default;
    explicit Subscription(std::function<void()> end) : end_{std::move(end)} {
    }
    ~Subscription() {
        reset();
    }
    Subscription(const Subscription&) = delete;
    Subscription& operator=(const Subscription&) = delete;
    Subscription(Subscription&& other) noexcept : end_{std::exchange(other.end_, nullptr)} {
    }
    Subscription& operator=(Subscription&& other) noexcept {
        if (this != &other) {
            reset();
            end_ = std::exchange(other.end_, nullptr);
        }
        return *this;
    }

    void reset() {
        if (const std::function<void()> end = std::exchange(end_, nullptr)) {
            end();
        }
    }

  private:
    std::function<void()> end_;
};

template <typename T> class Observable {
  public:
    using Observer = std::function<void(const T&)>;

    Observable() = default;
    explicit Observable(T value) : value_{std::move(value)} {
    }
    ~Observable() = default;
    Observable(const Observable&) = delete;
    Observable& operator=(const Observable&) = delete;
    Observable(Observable&&) = delete;
    Observable& operator=(Observable&&) = delete;

    [[nodiscard]] const T& get() const noexcept {
        return value_;
    }

    /// Takes `next` and tells every observer; an equal value tells nobody.
    void set(T next) {
        if (next == value_) {
            return;
        }
        value_ = std::move(next);
        std::vector<std::uint64_t> told;
        for (const auto& [id, observer] : *observers_) {
            told.push_back(id);
        }
        // An observer may end its own subscription or another's while it is told.
        for (const std::uint64_t id : told) {
            if (const auto at = observers_->find(id); at != observers_->end()) {
                const Observer observer = at->second;
                observer(value_);
            }
        }
    }

    /// Tells `observer` every change from now on; the value as it stands is `get`'s.
    Subscription subscribe(Observer observer) const {
        const std::uint64_t id = ++lastId_;
        observers_->emplace(id, std::move(observer));
        return Subscription{[id, observers = std::weak_ptr{observers_}] {
            if (const auto all = observers.lock()) {
                all->erase(id);
            }
        }};
    }

  private:
    using Observers = std::map<std::uint64_t, Observer>;

    T value_{};
    mutable std::uint64_t lastId_{0};
    std::shared_ptr<Observers> observers_{std::make_shared<Observers>()};
};

} // namespace opensu::observe
