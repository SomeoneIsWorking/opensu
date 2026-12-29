// uhid_device — a HID device made through /dev/uhid: the kernel binds its driver to it as to a
// plugged-in one, reads the input reports written here and asks for feature reports, which a
// thread of its own answers from a fixed table; that thread hands the driver's output reports on.
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <thread>
#include <vector>

namespace opensu::gamepad {

class UhidDevice {
  public:
    struct Identity {
        std::string name;
        std::string phys;
        /// What programs pair devices by; empty for none.
        std::string uniq{};
        std::uint16_t bus{};
        std::uint32_t vendor{};
        std::uint32_t product{};
        std::uint32_t version{};
    };
    /// Feature reports by id, each with its id as the first byte.
    using Features = std::map<std::uint8_t, std::vector<std::uint8_t>>;
    /// Takes an output report the driver sent, its id first; called on the serving thread.
    using Output = std::function<void(std::span<const std::uint8_t>)>;

    /// Creates the device; throws std::system_error when /dev/uhid cannot be opened or written.
    UhidDevice(const Identity& identity, std::span<const std::uint8_t> descriptor,
               Features features, Output output);
    /// The device another process made, open at `lent`, which it now owns; never destroyed here,
    /// since its maker outlives this.
    UhidDevice(int lent, Features features, Output output);
    UhidDevice(const UhidDevice&) = delete;
    UhidDevice& operator=(const UhidDevice&) = delete;
    UhidDevice(UhidDevice&&) = delete;
    UhidDevice& operator=(UhidDevice&&) = delete;
    ~UhidDevice();

    /// Writes one input report, its id first; throws std::system_error when the write fails.
    void input(std::span<const std::uint8_t> report);

    /// A duplicate of its descriptor for another process to serve it with; this stops answering
    /// the kernel until `reclaim`.
    [[nodiscard]] int lend();
    /// Answers the kernel again.
    void reclaim();

  private:
    /// Answers the kernel's requests until `stop` is woken.
    void serve(const std::stop_token& stop);
    /// Stops the serving thread and waits for it.
    void stopServing();

    int fd_{-1};
    int stop_{-1};
    Features features_;
    Output output_;
    std::jthread thread_;
    /// Made by another process (`lent`): never destroyed here.
    bool borrowed_{false};
};

} // namespace opensu::gamepad
