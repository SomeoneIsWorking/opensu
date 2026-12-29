#include "file_requests.hpp"

#include <cstring>
#include <stdexcept>

#include "file_chooser_object.hpp"
#include "lucent/log.h"
#include "sd_bus.hpp"

namespace opensu::host {
namespace {

/// The name `opensu.portal` gives the desktop portal.
constexpr const char* backendName = "org.freedesktop.impl.portal.desktop.opensu";
constexpr const char* busName = "org.freedesktop.DBus";
constexpr const char* busPath = "/org/freedesktop/DBus";

void check(int code, const char* what) {
    if (code < 0) {
        throw std::runtime_error{std::string{what} + ": " + std::strerror(-code)};
    }
}

sdbus::Bus connect(const std::string& address) {
    sd_bus* made = nullptr;
    check(sd_bus_new(&made), "no connection");
    sdbus::Bus bus{made};
    check(sd_bus_set_address(made, address.c_str()), "the session bus's address is not one");
    check(sd_bus_set_bus_client(made, 1), "no bus client");
    check(sd_bus_start(made), "the session bus cannot be reached");
    return bus;
}

class SessionBusFileRequests final : public FileRequests {
  public:
    SessionBusFileRequests(const std::string& address, FileAsker asker,
                           const std::vector<std::filesystem::path>& dataDirs)
        : bus_{connect(address)}, asker_{asker},
          object_{bus_.get(), asker, MimeTypes{dataDirs}, [this](const std::string& name) {
                      return processOf(name);
                  }} {
        sd_bus_slot* slot = nullptr;
        check(sd_bus_match_signal(bus_.get(), &slot, busName, busPath, busName, "NameOwnerChanged",
                                  ownerChanged, this),
              "programs that end cannot be followed");
        owners_.reset(slot);
        check(sd_bus_request_name(bus_.get(),
                                  asker == FileAsker::Portal ? backendName : gameFilesName, 0),
              "its name is taken");
    }

    std::vector<std::string> environment(ProgramRuns runs) const override {
        if (asker_ == FileAsker::Portal) {
            return {"GTK_USE_PORTAL=1", "QT_QPA_PLATFORMTHEME=xdgdesktopportal"};
        }
        if (runs == ProgramRuns::Elsewhere) {
            return {};
        }
        // Qt keeps the desktop's look, which on KDE has a word of its own for the portal.
        return {"GTK_USE_PORTAL=1", "PLASMA_INTEGRATION_USE_PORTAL=1"};
    }
    void service() override {
        int processed = 0;
        while (!lost_ && (processed = sd_bus_process(bus_.get(), nullptr)) > 0) {
        }
        if (processed < 0) {
            lost_ = true;
            lucent::warn("files", "programs can no longer ask for files: {}",
                         std::strerror(-processed));
        }
    }
    const std::vector<FileRequest>& pending() const override {
        return object_.pending();
    }
    void choose(std::uint64_t id, const FileChoice& choice) override {
        object_.choose(id, choice);
    }
    void cancel(std::uint64_t id) override {
        object_.cancel(id);
    }

  private:
    static int ownerChanged(sd_bus_message* message, void* self, sd_bus_error* /*error*/) {
        const char* name = nullptr;
        const char* before = nullptr;
        const char* now = nullptr;
        if (sd_bus_message_read(message, "sss", &name, &before, &now) >= 0 && *now == '\0') {
            static_cast<SessionBusFileRequests*>(self)->object_.left(name);
        }
        return 0;
    }

    [[nodiscard]] launch::ProcessId processOf(const std::string& asker) const {
        sdbus::BusError error;
        sd_bus_message* answer = nullptr;
        const int code =
            sd_bus_call_method(bus_.get(), busName, busPath, busName, "GetConnectionUnixProcessID",
                               error.get(), &answer, "s", asker.c_str());
        const sdbus::Message held{answer};
        std::uint32_t process = 0;
        if (code < 0 || sd_bus_message_read(answer, "u", &process) < 0) {
            lucent::info("files", "who asks for a file cannot be told: {}", error.text(code));
            return 0;
        }
        return static_cast<launch::ProcessId>(process);
    }

    sdbus::Bus bus_;
    FileAsker asker_;
    FileChooserObject object_;
    sdbus::Slot owners_;
    bool lost_{false};
};

std::unique_ptr<FileRequests> serve(const std::string& bus, FileAsker asker,
                                    const std::vector<std::filesystem::path>& dataDirs) {
    try {
        return std::make_unique<SessionBusFileRequests>(bus, asker, dataDirs);
    } catch (const std::runtime_error& refused) {
        lucent::warn("files", "programs cannot ask " OPENSU_DISPLAY_NAME " for files: {}",
                     refused.what());
        return nullptr;
    }
}

} // namespace

std::unique_ptr<FileRequests>
servePortalFileRequests(const std::string& bus,
                        const std::vector<std::filesystem::path>& dataDirs) {
    return serve(bus, FileAsker::Portal, dataDirs);
}

std::unique_ptr<FileRequests>
serveGameFileRequests(const std::string& bus, const std::vector<std::filesystem::path>& dataDirs) {
    return serve(bus, FileAsker::Program, dataDirs);
}

} // namespace opensu::host
