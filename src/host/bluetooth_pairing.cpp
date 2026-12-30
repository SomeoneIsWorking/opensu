#include "bluetooth_pairing.hpp"

#include <cstdint>
#include <optional>

#include "lucent/log.h"
#include "sd_bus.hpp"

namespace opensu::host {
namespace {

constexpr const char* bluez = "org.bluez";
constexpr const char* managerPath = "/org/bluez";
constexpr const char* managerInterface = "org.bluez.AgentManager1";
constexpr const char* agentInterface = "org.bluez.Agent1";
constexpr const char* agentPath = "/org/opensu/BluetoothAgent";
/// Nothing to type a code on: BlueZ pairs without one, or asks for a plain yes.
constexpr const char* capability = "NoInputNoOutput";
constexpr std::uint64_t pairingTimeout = 60'000'000;

class Pairing {
  public:
    explicit Pairing(const std::string& device) : device_{device} {
    }

    std::string run() {
        sd_bus* opened = nullptr;
        if (const int code = sd_bus_open_system(&opened); code < 0) {
            return sdbus::BusError{}.text(code);
        }
        const sdbus::Bus bus{opened};
        sd_bus_slot* slot = nullptr;
        if (const int code = sd_bus_add_object_vtable(bus.get(), &slot, agentPath, agentInterface,
                                                      methods, this);
            code < 0) {
            return sdbus::BusError{}.text(code);
        }
        const sdbus::Slot agent{slot};
        sdbus::BusError refused;
        if (const int code =
                sd_bus_call_method(bus.get(), bluez, managerPath, managerInterface, "RegisterAgent",
                                   refused.get(), nullptr, "os", agentPath, capability);
            code < 0) {
            return refused.text(code);
        }
        sd_bus_message* made = nullptr;
        if (const int code = sd_bus_message_new_method_call(
                bus.get(), &made, bluez, device_.c_str(), "org.bluez.Device1", "Pair");
            code < 0) {
            return sdbus::BusError{}.text(code);
        }
        const sdbus::Message call{made};
        sd_bus_slot* asked = nullptr;
        if (const int code = sd_bus_call_async(bus.get(), &asked, call.get(), &Pairing::finished,
                                               this, pairingTimeout);
            code < 0) {
            return sdbus::BusError{}.text(code);
        }
        const sdbus::Slot reply{asked};
        while (!result_) {
            const int handled = sd_bus_process(bus.get(), nullptr);
            if (handled < 0) {
                return sdbus::BusError{}.text(handled);
            }
            if (handled == 0) {
                if (const int code = sd_bus_wait(bus.get(), UINT64_MAX); code < 0) {
                    return sdbus::BusError{}.text(code);
                }
            }
        }
        // BlueZ drops the agent as the connection closes.
        return *result_;
    }

  private:
    static int finished(sd_bus_message* message, void* self, sd_bus_error* /*error*/) {
        const sd_bus_error* failure = sd_bus_message_get_error(message);
        static_cast<Pairing*>(self)->result_ =
            failure == nullptr
                ? std::string{}
                : std::string{failure->message != nullptr ? failure->message : failure->name};
        return 0;
    }

    /// BlueZ asks whether to pair with a device, or to let it use a service.
    static int allow(sd_bus_message* message, void* self, sd_bus_error* error) {
        const char* device = nullptr;
        if (const int code = sd_bus_message_read(message, "o", &device); code < 0) {
            return code;
        }
        const bool picked = static_cast<Pairing*>(self)->device_ == device;
        lucent::info("bluetooth", "{} asks {}: {}", device, sd_bus_message_get_member(message),
                     picked ? "yes" : "no");
        return picked ? sd_bus_reply_method_return(message, "") : refuse(message, self, error);
    }

    static int refuse(sd_bus_message* /*message*/, void* /*self*/, sd_bus_error* error) {
        return sd_bus_error_set_const(error, "org.bluez.Error.Rejected", "Not asked for");
    }

    static int acknowledge(sd_bus_message* message, void* /*self*/, sd_bus_error* /*error*/) {
        return sd_bus_reply_method_return(message, "");
    }

    static const sd_bus_vtable methods[];

    std::string device_;
    std::optional<std::string> result_;
};

const sd_bus_vtable Pairing::methods[] = {
    SD_BUS_VTABLE_START(0),
    SD_BUS_METHOD("Release", "", "", acknowledge, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("RequestPinCode", "o", "s", refuse, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("DisplayPinCode", "os", "", refuse, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("RequestPasskey", "o", "u", refuse, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("DisplayPasskey", "ouq", "", refuse, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("RequestConfirmation", "ou", "", allow, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("RequestAuthorization", "o", "", allow, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("AuthorizeService", "os", "", allow, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("Cancel", "", "", acknowledge, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_VTABLE_END};

} // namespace

std::string pairOnSystemBus(const std::string& path) {
    return Pairing{path}.run();
}

} // namespace opensu::host
