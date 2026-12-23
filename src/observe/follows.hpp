// follows — the values something built is made of: a change marks it to be built again, once for
// however many came. Of a value that changes often it may follow only the part it shows, so the
// rest of it marks nothing. One thread only: the loop's.
#pragma once

#include <functional>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include "observable.hpp"

namespace opensu::observe {

class Follows {
  public:
    Follows() = default;
    ~Follows() = default;
    Follows(const Follows&) = delete;
    Follows& operator=(const Follows&) = delete;
    Follows(Follows&&) = delete;
    Follows& operator=(Follows&&) = delete;

    /// Every change of `value` marks it.
    template <typename T> void add(const Observable<T>& value) {
        followed_.push_back(value.subscribe([this](const T&) {
            stale_ = true;
        }));
    }
    /// A change of `value` marks it when `part` gives something else than at the last `built`.
    template <typename T, typename Part> void add(const Observable<T>& value, Part part) {
        const auto shown = std::make_shared<std::invoke_result_t<Part&>>();
        parts_.push_back([shown, part]() mutable {
            *shown = part();
        });
        followed_.push_back(value.subscribe([this, shown, part](const T&) mutable {
            stale_ = stale_ || part() != *shown;
        }));
    }

    /// Marks it for a change no observable tells of.
    void mark() noexcept {
        stale_ = true;
    }
    /// Whether it has to be built again.
    [[nodiscard]] bool stale() const noexcept {
        return stale_;
    }
    /// It was built from the values as they stand.
    void built() {
        stale_ = false;
        for (const std::function<void()>& take : parts_) {
            take();
        }
    }

  private:
    bool stale_{false};
    std::vector<std::function<void()>> parts_;
    std::vector<Subscription> followed_;
};

} // namespace opensu::observe
