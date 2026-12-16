// os_image — the openSU OS image's update (opensu-os, bootc): the image running, the newer one
// its last check found and the one staged for the next boot, read from the image's update state;
// Check and Update start the image's own check and staging. A staged image takes effect at the
// next boot; openSU never reboots by itself. How the image is asked is `OsImageTransport`.
#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>

namespace opensu::update {

/// How openSU reaches the image's updater; one implementation per way the image offers.
class OsImageTransport {
  public:
    OsImageTransport() = default;
    virtual ~OsImageTransport() = default;
    OsImageTransport(const OsImageTransport&) = delete;
    OsImageTransport& operator=(const OsImageTransport&) = delete;
    OsImageTransport(OsImageTransport&&) = delete;
    OsImageTransport& operator=(OsImageTransport&&) = delete;

    /// Runs the image's check to its end; empty when it ran, else why not.
    [[nodiscard]] virtual std::string check() = 0;
    /// Starts staging the newer image without waiting; empty when it started, else why not.
    [[nodiscard]] virtual std::string stage() = 0;
    /// The update state as the image writes it (`OsImage::parse`), or nothing when none was
    /// written since boot.
    [[nodiscard]] virtual std::optional<std::string> state() = 0;
};

/// The image's updater, or null where this is not the openSU OS image.
[[nodiscard]] std::unique_ptr<OsImageTransport> systemOsImageTransport();

class OsImage {
  public:
    enum class Step : std::uint8_t {
        /// Nothing read yet.
        Unchecked,
        Checking,
        /// The running image is the newest.
        Current,
        /// A newer image is there to stage.
        Available,
        Staging,
        /// A newer image is staged and runs from the next boot.
        Staged,
        /// The last check or staging failed; `error` says why.
        Failed,
    };

    struct Image {
        std::string version{};
        std::string digest{};

        bool operator==(const Image&) const = default;
    };

    struct Status {
        Step step{Step::Unchecked};
        Image booted{};
        std::optional<Image> available{};
        std::optional<Image> staged{};
        std::string error{};
        /// When the image wrote the state, as it spells it.
        std::string at{};
    };

    /// The status the image's update state `json` says; Failed with the reason when it cannot be
    /// read.
    [[nodiscard]] static Status parse(std::string_view json);

    explicit OsImage(OsImageTransport& transport) : transport_{transport} {
    }
    ~OsImage();
    OsImage(const OsImage&) = delete;
    OsImage& operator=(const OsImage&) = delete;
    OsImage(OsImage&&) = delete;
    OsImage& operator=(OsImage&&) = delete;

    /// Reads the state the image last wrote; runs a check when there is none.
    void read();
    /// Runs the image's check, unless a check or staging runs.
    void check();
    /// Stages the newer image, when one is available.
    void update();
    /// Whether the status changed since the last call. Main loop only.
    bool service();
    [[nodiscard]] Status status() const;

  private:
    void start(void (OsImage::*job)(const std::stop_token&));
    void runCheck(const std::stop_token& stop);
    void runStage(const std::stop_token& stop);
    /// Takes the state the image wrote, or `missing` when it wrote none.
    void take(const Status& missing);
    void set(Status status);
    [[nodiscard]] bool busy() const;

    OsImageTransport& transport_;
    mutable std::mutex mutex_;
    Status status_;
    bool changed_{false};
    std::jthread worker_;
};

} // namespace opensu::update
