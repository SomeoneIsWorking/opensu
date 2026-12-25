#include "requests.hpp"

#include <algorithm>
#include <mutex>
#include <utility>

#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_properties.h>

namespace opensu::file_requests {
namespace {

SDL_FileDialogType dialogOf(Kind kind) {
    switch (kind) {
    case Kind::Folder:
        return SDL_FILEDIALOG_OPENFOLDER;
    case Kind::Save:
    case Kind::SaveFiles:
        return SDL_FILEDIALOG_SAVEFILE;
    case Kind::Open:
        break;
    }
    return SDL_FILEDIALOG_OPENFILE;
}

class SdlRequests final : public Requests {
  public:
    SdlRequests(const RequestOptions& options, SDL_Window* window)
        : options_{options}, window_{window} {
        for (const Filter& filter : options_.filters) {
            filters_.push_back({.name = filter.name.c_str(), .pattern = filter.endings.c_str()});
        }
    }

    void ask(int request) override {
        const SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, window_);
        if (!filters_.empty() && options_.kind != Kind::Folder) {
            SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, filters_.data());
            SDL_SetNumberProperty(props, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER,
                                  static_cast<Sint64>(filters_.size()));
        }
        std::string location = options_.start;
        if (!options_.names.empty()) {
            location += "/" + options_.names.front();
        }
        const auto say = [props](const char* name, const std::string& text) {
            if (!text.empty()) {
                SDL_SetStringProperty(props, name, text.c_str());
            }
        };
        say(SDL_PROP_FILE_DIALOG_LOCATION_STRING, location);
        say(SDL_PROP_FILE_DIALOG_TITLE_STRING, options_.title);
        say(SDL_PROP_FILE_DIALOG_ACCEPT_STRING, options_.accept);
        SDL_SetBooleanProperty(props, SDL_PROP_FILE_DIALOG_MANY_BOOLEAN, options_.multiple);
        auto call = std::make_unique<Call>(Call{.owner = this, .request = request});
        SDL_ShowFileDialogWithProperties(dialogOf(options_.kind), answered, call.get(), props);
        calls_.push_back(std::move(call));
        SDL_DestroyProperties(props);
    }

    std::vector<Answer> take() override {
        const std::lock_guard lock{mutex_};
        return std::exchange(answers_, {});
    }

    void withdraw() override {
    }

  private:
    struct Call {
        SdlRequests* owner;
        int request;
    };

    /// SDL's answer, on whichever thread it has it.
    static void answered(void* userdata, const char* const* files, int filter) {
        const Call& call = *static_cast<Call*>(userdata);
        Answer answer{.request = call.request, .paths = {}, .filter = {}, .failure = {}};
        if (files == nullptr) {
            answer.failure = SDL_GetError();
        } else {
            answer.response =
                *files == nullptr ? Answer::Response::Cancelled : Answer::Response::Chosen;
            for (; *files != nullptr; ++files) {
                answer.paths.emplace_back(*files);
            }
        }
        const std::vector<Filter>& known = call.owner->options_.filters;
        if (filter >= 0 && std::cmp_less(filter, known.size())) {
            answer.filter = known[static_cast<std::size_t>(filter)].name;
        }
        const std::lock_guard lock{call.owner->mutex_};
        call.owner->answers_.push_back(std::move(answer));
    }

    const RequestOptions& options_;
    SDL_Window* window_;
    std::vector<SDL_DialogFileFilter> filters_;
    std::vector<std::unique_ptr<Call>> calls_;
    std::mutex mutex_;
    std::vector<Answer> answers_;
};

} // namespace

std::unique_ptr<Requests> sdlRequests(const RequestOptions& options, SDL_Window* window) {
    return std::make_unique<SdlRequests>(options, window);
}

} // namespace opensu::file_requests
