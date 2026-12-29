#include <algorithm>
#include <iterator>
#include <optional>
#include <utility>

#include "file_requests.hpp"

namespace opensu::host {
namespace {

class JoinedFileRequests final : public FileRequests {
  public:
    explicit JoinedFileRequests(std::vector<std::unique_ptr<FileRequests>> sources)
        : sources_{std::move(sources)} {
    }

    std::vector<std::string> environment(ProgramRuns runs) const override {
        std::vector<std::string> out;
        for (const std::unique_ptr<FileRequests>& source : sources_) {
            std::ranges::move(source->environment(runs), std::back_inserter(out));
        }
        return out;
    }
    void service() override {
        for (const std::unique_ptr<FileRequests>& source : sources_) {
            source->service();
        }
        for (std::size_t at = pending_.size(); at-- > 0;) {
            const Origin& origin = origins_[at];
            if (std::ranges::count(origin.source->pending(), origin.id, &FileRequest::id) == 0) {
                forget(at);
            }
        }
        for (const std::unique_ptr<FileRequests>& source : sources_) {
            for (const FileRequest& request : source->pending()) {
                if (std::ranges::count(origins_, Origin{source.get(), request.id}) == 0) {
                    origins_.push_back({source.get(), request.id});
                    pending_.push_back(request);
                    pending_.back().id = ++lastId_;
                }
            }
        }
    }
    const std::vector<FileRequest>& pending() const override {
        return pending_;
    }
    void choose(std::uint64_t id, const FileChoice& choice) override {
        if (const std::optional<Origin> origin = take(id)) {
            origin->source->choose(origin->id, choice);
        }
    }
    void cancel(std::uint64_t id) override {
        if (const std::optional<Origin> origin = take(id)) {
            origin->source->cancel(origin->id);
        }
    }

  private:
    /// Where a request came from, and its id there.
    struct Origin {
        FileRequests* source{};
        std::uint64_t id{};
        bool operator==(const Origin&) const = default;
    };

    void forget(std::size_t at) {
        pending_.erase(pending_.begin() + static_cast<std::ptrdiff_t>(at));
        origins_.erase(origins_.begin() + static_cast<std::ptrdiff_t>(at));
    }
    /// The origin of request `id`, which waits no more.
    std::optional<Origin> take(std::uint64_t id) {
        const auto held = std::ranges::find(pending_, id, &FileRequest::id);
        if (held == pending_.end()) {
            return std::nullopt;
        }
        const auto at = static_cast<std::size_t>(held - pending_.begin());
        const Origin origin = origins_[at];
        forget(at);
        return origin;
    }

    std::vector<std::unique_ptr<FileRequests>> sources_;
    std::vector<FileRequest> pending_;
    /// Of each of `pending_`, in the same order.
    std::vector<Origin> origins_;
    std::uint64_t lastId_{};
};

} // namespace

std::unique_ptr<FileRequests> joinFileRequests(std::vector<std::unique_ptr<FileRequests>> sources) {
    return std::make_unique<JoinedFileRequests>(std::move(sources));
}

} // namespace opensu::host
