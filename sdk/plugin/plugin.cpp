#include "plugin.hpp"

#include <condition_variable>
#include <deque>
#include <iostream>
#include <mutex>
#include <thread>
#include <utility>

namespace opensu::sdk {

/// stdin and stdout, shared by the reading and the answering thread.
class Channel {
  public:
    struct Asked {
        std::int64_t id{0};
        std::string request;
        nlohmann::json params;
        std::stop_token stop;
    };

    void write(const nlohmann::json& line) {
        const std::string text =
            line.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
        const std::lock_guard lock{writing_};
        std::cout << text << '\n' << std::flush;
    }

    /// Takes lines until stdin ends, then stops everything.
    void read() {
        std::string line;
        while (std::getline(std::cin, line)) {
            take(nlohmann::json::parse(line, nullptr, false));
        }
        const std::lock_guard lock{mutex_};
        ended_ = true;
        for (auto& [id, source] : open_) {
            source.request_stop();
        }
        changed_.notify_all();
    }

    /// The next request; nothing once stdin ended.
    std::optional<Asked> next() {
        std::unique_lock lock{mutex_};
        changed_.wait(lock, [this] {
            return ended_ || !asked_.empty();
        });
        if (ended_) {
            return std::nullopt;
        }
        Asked asked = std::move(asked_.front());
        asked_.pop_front();
        return asked;
    }

    void finish(std::int64_t id) {
        const std::lock_guard lock{mutex_};
        open_.erase(id);
        answers_.erase(id);
    }

    /// Waits for the player's answer to `id`'s question; nothing when they gave none.
    std::optional<std::string> answerTo(std::int64_t id, const std::stop_token& stop) {
        std::unique_lock lock{mutex_};
        changed_.wait(lock, [&] {
            return stop.stop_requested() || answers_.contains(id);
        });
        const auto found = answers_.find(id);
        if (found == answers_.end()) {
            return std::nullopt;
        }
        std::optional<std::string> answer = std::move(found->second);
        answers_.erase(found);
        return answer;
    }

  private:
    void take(const nlohmann::json& line) {
        const auto idAt = [&line](const char* key) -> std::int64_t {
            const auto found = line.find(key);
            return found != line.end() && found->is_number_integer() ? found->get<std::int64_t>()
                                                                     : 0;
        };
        if (!line.is_object()) {
            std::cerr << "a line that is no JSON object was left out\n";
            return;
        }
        const std::lock_guard lock{mutex_};
        if (const std::int64_t cancelled = idAt("cancel"); cancelled > 0) {
            if (const auto found = open_.find(cancelled); found != open_.end()) {
                found->second.request_stop();
            }
        } else if (const std::int64_t id = idAt("id"); id > 0 && line.contains("answer")) {
            const nlohmann::json& answer = line["answer"];
            answers_[id] =
                answer.is_string() ? std::optional{answer.get<std::string>()} : std::nullopt;
        } else if (id > 0 && line.contains("request") && line["request"].is_string()) {
            asked_.push_back({.id = id,
                              .request = line["request"].get<std::string>(),
                              .params = line.value("params", nlohmann::json::object()),
                              .stop = open_[id].get_token()});
        } else {
            std::cerr << "a line with nothing to do was left out\n";
        }
        changed_.notify_all();
    }

    std::mutex writing_;
    std::mutex mutex_;
    std::condition_variable changed_;
    std::deque<Asked> asked_;
    std::map<std::int64_t, std::stop_source> open_;
    std::map<std::int64_t, std::optional<std::string>> answers_;
    bool ended_{false};
};

namespace {

nlohmann::json errorLine(std::int64_t id, std::string_view code, std::string_view message) {
    return {{"id", id}, {"error", {{"code", code}, {"message", message}}}};
}

std::string_view nameOf(RequestError::Code code) {
    switch (code) {
    case RequestError::Code::BadParams:
        return "bad_params";
    case RequestError::Code::Cancelled:
        return "cancelled";
    case RequestError::Code::SignedOut:
        return "signed_out";
    case RequestError::Code::NotSignedIn:
        return "not_signed_in";
    case RequestError::Code::Failed:
        break;
    }
    return "failed";
}

} // namespace

Request::Request(Channel& channel, std::int64_t id, nlohmann::json params, std::stop_token stop)
    : channel_{channel}, id_{id}, params_(std::move(params)), stop_{std::move(stop)} {
}

std::string Request::text(const std::string& name) const {
    const auto found = params_.find(name);
    if (found == params_.end() || !found->is_string()) {
        throw RequestError{RequestError::Code::BadParams, "The request has no " + name + "."};
    }
    return found->get<std::string>();
}

std::string Request::optionalText(const std::string& name) const {
    return params_.contains(name) ? text(name) : std::string{};
}

void Request::checkpoint() const {
    if (stop_.stop_requested()) {
        throw RequestError{RequestError::Code::Cancelled, "Cancelled."};
    }
}

void Request::progress(std::string_view text, std::uint64_t done, std::uint64_t total) const {
    nlohmann::json progress{{"text", text}, {"done", done}};
    if (total > 0) {
        progress["total"] = total;
    }
    channel_.write({{"id", id_}, {"progress", std::move(progress)}});
}

std::optional<std::string> Request::ask(std::string_view text,
                                        const std::vector<Choice>& choices) const {
    nlohmann::json listed = nlohmann::json::array();
    for (const Choice& choice : choices) {
        listed.push_back({{"id", choice.id}, {"label", choice.label}});
    }
    return question({{"kind", "choice"}, {"text", text}, {"choices", std::move(listed)}});
}

std::optional<std::string> Request::ask(const FileWanted& file) const {
    nlohmann::json asked{{"kind", "file"},
                         {"text", file.text},
                         {"extensions", file.extensions},
                         {"sha256", file.sha256}};
    if (!file.game.empty()) {
        asked["game"]["title"] = file.game;
        if (!file.system.empty()) {
            asked["game"]["system"] = file.system;
        }
    }
    return question(std::move(asked));
}

std::optional<std::string> Request::ask(const PageWanted& page) const {
    nlohmann::json asked{{"kind", "page"},
                         {"text", page.text},
                         {"address", page.address},
                         {"content", page.content}};
    if (!page.end.empty()) {
        asked["end"] = page.end;
    }
    return question(std::move(asked));
}

std::optional<std::string> Request::question(nlohmann::json question) const {
    checkpoint();
    channel_.write({{"id", id_}, {"question", std::move(question)}});
    std::optional<std::string> answer = channel_.answerTo(id_, stop_);
    checkpoint();
    return answer;
}

Plugin::Plugin(std::string id, std::string version, std::vector<std::string> capabilities) {
    on("hello", [id = std::move(id), version = std::move(version),
                 capabilities = std::move(capabilities)](const Request&) {
        return nlohmann::json{{"contract", contractVersion},
                              {"id", id},
                              {"version", version},
                              {"capabilities", capabilities}};
    });
}

void Plugin::on(const std::string& request, Handler handler) {
    handlers_[request] = std::move(handler);
}

int Plugin::run() {
    Channel channel;
    const std::jthread reader{[&channel] {
        channel.read();
    }};
    while (std::optional<Channel::Asked> asked = channel.next()) {
        answer(channel, asked->id, asked->request, std::move(asked->params), asked->stop);
        channel.finish(asked->id);
    }
    return 0;
}

void Plugin::answer(Channel& channel, std::int64_t id, const std::string& request,
                    nlohmann::json params, const std::stop_token& stop) const {
    const auto handler = handlers_.find(request);
    if (handler == handlers_.end()) {
        channel.write(
            errorLine(id, "unknown_request", "This plugin does not know " + request + "."));
        return;
    }
    try {
        const Request asked{channel, id, std::move(params), stop};
        asked.checkpoint();
        channel.write({{"id", id}, {"result", handler->second(asked)}});
    } catch (const RequestError& error) {
        channel.write(errorLine(id, nameOf(error.code()), error.what()));
    } catch (const std::exception& error) {
        channel.write(errorLine(id, "failed", error.what()));
    }
}

} // namespace opensu::sdk
