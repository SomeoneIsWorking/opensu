#include "volume_backend.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <map>

#include <nlohmann/json.hpp>

#include "lucent/text.h"

namespace opensu::audio {
namespace {

constexpr const char* wpctlSink = "@DEFAULT_AUDIO_SINK@";
constexpr const char* pactlSink = "@DEFAULT_SINK@";

int clampPercent(int percent) noexcept {
    return std::clamp(percent, 0, 100);
}

std::string percentArgument(int percent) {
    return std::to_string(clampPercent(percent)) + "%";
}

class Pactl final : public VolumeBackend {
  public:
    explicit Pactl(Runner run) : run_{std::move(run)} {
    }
    [[nodiscard]] std::string_view name() const override {
        return "pactl";
    }
    void follow(const std::string& sink) override {
        sink_ = sink.empty() ? pactlSink : sink;
    }
    std::optional<VolumeState> read() override {
        const std::optional<CommandOutput> volume = run_("pactl", {"get-sink-volume", sink_});
        const std::optional<CommandOutput> mute = run_("pactl", {"get-sink-mute", sink_});
        if (!volume || volume->status != 0 || !mute || mute->status != 0) {
            return std::nullopt;
        }
        return parsePactl(volume->output, mute->output);
    }
    bool setPercent(int percent) override {
        return succeeded(run_("pactl", {"set-sink-volume", sink_, percentArgument(percent)}));
    }
    bool setMuted(bool muted) override {
        return succeeded(run_("pactl", {"set-sink-mute", sink_, muted ? "1" : "0"}));
    }
    std::vector<AudioDevice> sinks() override {
        return devices("sink");
    }
    bool setDefaultSink(const std::string& id) override {
        return succeeded(run_("pactl", {"set-default-sink", id}));
    }
    std::vector<AudioDevice> sources() override {
        return devices("source");
    }
    bool setDefaultSource(const std::string& id) override {
        return succeeded(run_("pactl", {"set-default-source", id}));
    }
    bool setSinkPercent(const std::string& id, int percent) override {
        return succeeded(run_("pactl", {"set-sink-volume", id, percentArgument(percent)}));
    }
    bool setSourcePercent(const std::string& id, int percent) override {
        return succeeded(run_("pactl", {"set-source-volume", id, percentArgument(percent)}));
    }

  private:
    /// Every device of `kind`, "sink" or "source".
    std::vector<AudioDevice> devices(const std::string& kind) {
        const std::optional<CommandOutput> list =
            run_("pactl", {"--format=json", "list", kind + "s"});
        const std::optional<CommandOutput> current = run_("pactl", {"get-default-" + kind});
        if (!list || list->status != 0) {
            return {};
        }
        std::string defaultName = current && current->status == 0 ? current->output : "";
        while (!defaultName.empty() && (defaultName.back() == '\n' || defaultName.back() == ' ')) {
            defaultName.pop_back();
        }
        return parsePactlDevices(list->output, defaultName);
    }
    static bool succeeded(const std::optional<CommandOutput>& out) {
        return out && out->status == 0;
    }
    Runner run_;
    std::string sink_{pactlSink};
};

class Wpctl final : public VolumeBackend {
  public:
    explicit Wpctl(Runner run) : run_{run}, named_{std::move(run)} {
    }
    [[nodiscard]] std::string_view name() const override {
        return "wpctl";
    }
    // wpctl takes an output by a number, which changes each time it comes back; pactl by its name.
    void follow(const std::string& sink) override {
        follows_ = !sink.empty();
        named_.follow(sink);
    }
    std::optional<VolumeState> read() override {
        if (follows_) {
            return named_.read();
        }
        const std::optional<CommandOutput> out = run_("wpctl", {"get-volume", wpctlSink});
        return out && out->status == 0 ? parseWpctl(out->output) : std::nullopt;
    }
    bool setPercent(int percent) override {
        if (follows_) {
            return named_.setPercent(percent);
        }
        return succeeded(run_("wpctl", {"set-volume", wpctlSink, percentArgument(percent)}));
    }
    bool setMuted(bool muted) override {
        if (follows_) {
            return named_.setMuted(muted);
        }
        return succeeded(run_("wpctl", {"set-mute", wpctlSink, muted ? "1" : "0"}));
    }
    std::vector<AudioDevice> sinks() override {
        return devices("Sinks");
    }
    bool setDefaultSink(const std::string& id) override {
        return succeeded(run_("wpctl", {"set-default", id}));
    }
    std::vector<AudioDevice> sources() override {
        return devices("Sources");
    }
    // A number names a device whichever it is.
    bool setDefaultSource(const std::string& id) override {
        return setDefaultSink(id);
    }
    bool setSinkPercent(const std::string& id, int percent) override {
        return succeeded(run_("wpctl", {"set-volume", id, percentArgument(percent)}));
    }
    bool setSourcePercent(const std::string& id, int percent) override {
        return setSinkPercent(id, percent);
    }

  private:
    std::vector<AudioDevice> devices(std::string_view block) {
        const std::optional<CommandOutput> out = run_("wpctl", {"status"});
        return out && out->status == 0 ? parseWpctlDevices(out->output, block)
                                       : std::vector<AudioDevice>{};
    }
    static bool succeeded(const std::optional<CommandOutput>& out) {
        return out && out->status == 0;
    }
    Runner run_;
    Pactl named_;
    bool follows_{false};
};

class ReadOnly final : public VolumeBackend {
  public:
    explicit ReadOnly(std::unique_ptr<VolumeBackend> inner) : inner_{std::move(inner)} {
    }
    [[nodiscard]] std::string_view name() const override {
        return inner_->name();
    }
    void follow(const std::string& sink) override {
        inner_->follow(sink);
        held_.reset();
    }
    std::optional<VolumeState> read() override {
        if (!held_) {
            held_ = inner_->read();
        }
        return held_;
    }
    bool setPercent(int percent) override {
        const std::optional<VolumeState> now = read();
        if (!now) {
            return false;
        }
        held_ = VolumeState{clampPercent(percent), now->muted};
        return true;
    }
    bool setMuted(bool muted) override {
        const std::optional<VolumeState> now = read();
        if (!now) {
            return false;
        }
        held_ = VolumeState{now->percent, muted};
        return true;
    }
    std::vector<AudioDevice> sinks() override {
        return outputs_.over(inner_->sinks());
    }
    bool setDefaultSink(const std::string& id) override {
        return outputs_.choose(inner_->sinks(), id);
    }
    std::vector<AudioDevice> sources() override {
        return inputs_.over(inner_->sources());
    }
    bool setDefaultSource(const std::string& id) override {
        return inputs_.choose(inner_->sources(), id);
    }
    bool setSinkPercent(const std::string& id, int percent) override {
        return outputs_.set(inner_->sinks(), id, percent);
    }
    bool setSourcePercent(const std::string& id, int percent) override {
        return inputs_.set(inner_->sources(), id, percent);
    }

  private:
    /// The default picked and the volumes set among the mixer's devices of one kind.
    class HeldDevices {
      public:
        [[nodiscard]] std::vector<AudioDevice> over(std::vector<AudioDevice> all) const {
            for (AudioDevice& device : all) {
                device.isDefault = chosen_ ? device.id == *chosen_ : device.isDefault;
                if (const auto held = percents_.find(device.id); held != percents_.end()) {
                    device.level.percent = held->second;
                }
            }
            return all;
        }
        bool choose(const std::vector<AudioDevice>& all, const std::string& id) {
            if (!holds(all, id)) {
                return false;
            }
            chosen_ = id;
            return true;
        }
        bool set(const std::vector<AudioDevice>& all, const std::string& id, int percent) {
            if (!holds(all, id)) {
                return false;
            }
            percents_[id] = clampPercent(percent);
            return true;
        }

      private:
        static bool holds(const std::vector<AudioDevice>& all, const std::string& id) {
            return std::ranges::find(all, id, &AudioDevice::id) != all.end();
        }
        std::optional<std::string> chosen_;
        std::map<std::string, int> percents_;
    };

    std::unique_ptr<VolumeBackend> inner_;
    std::optional<VolumeState> held_;
    HeldDevices outputs_;
    HeldDevices inputs_;
};

/// The number that follows `marker` in `text`, or nothing.
std::optional<double> numberAfter(std::string_view text, std::string_view marker) {
    const std::size_t at = text.find(marker);
    if (at == std::string_view::npos) {
        return std::nullopt;
    }
    std::string_view rest = text.substr(at + marker.size());
    while (!rest.empty() && rest.front() == ' ') {
        rest.remove_prefix(1);
    }
    double value = 0.0;
    const auto [end, error] =
        lucent::text::from_chars_real(rest.data(), rest.data() + rest.size(), value);
    if (error != std::errc{}) {
        return std::nullopt;
    }
    return value;
}

} // namespace

std::optional<VolumeState> parseWpctl(std::string_view output) {
    const std::optional<double> level = numberAfter(output, "Volume:");
    if (!level) {
        return std::nullopt;
    }
    return VolumeState{clampPercent(static_cast<int>(std::lround(*level * 100.0))),
                       output.find("[MUTED]") != std::string_view::npos};
}

std::optional<VolumeState> parsePactl(std::string_view volume, std::string_view mute) {
    // "front-left: 26214 /  40% / -23.88 dB": the first percentage is the left channel's.
    const std::size_t percent = volume.find('%');
    if (percent == std::string_view::npos) {
        return std::nullopt;
    }
    std::size_t start = percent;
    while (start > 0 && volume[start - 1] >= '0' && volume[start - 1] <= '9') {
        --start;
    }
    int level = 0;
    const auto [end, error] =
        std::from_chars(volume.data() + start, volume.data() + percent, level);
    if (error != std::errc{} || end != volume.data() + percent) {
        return std::nullopt;
    }
    const std::size_t verdict = mute.find("Mute:");
    if (verdict == std::string_view::npos) {
        return std::nullopt;
    }
    return VolumeState{clampPercent(level),
                       mute.substr(verdict).find("yes") != std::string_view::npos};
}

std::vector<AudioDevice> parseWpctlDevices(std::string_view status, std::string_view block) {
    std::vector<AudioDevice> devices;
    bool inAudio = false;
    bool inBlock = false;
    std::size_t at = 0;
    while (at < status.size()) {
        std::size_t end = status.find('\n', at);
        if (end == std::string_view::npos) {
            end = status.size();
        }
        std::string_view line = status.substr(at, end - at);
        at = end + 1;
        // Top-level headings start in column 0 ("Audio", "Video", "Settings").
        if (!line.empty() && line.front() != ' ') {
            inAudio = line == "Audio";
            inBlock = false;
            continue;
        }
        if (!inAudio) {
            continue;
        }
        // Section headings are drawn after tree glyphs: "├─ Sinks:".
        if (const std::size_t colon = line.find(':');
            colon != std::string_view::npos && line.find("─ ") != std::string_view::npos) {
            inBlock = line.substr(0, colon).ends_with(block);
            continue;
        }
        if (!inBlock) {
            continue;
        }
        const std::size_t dot = line.find(". ");
        if (dot == std::string_view::npos) {
            continue;
        }
        std::size_t start = dot;
        while (start > 0 && line[start - 1] >= '0' && line[start - 1] <= '9') {
            --start;
        }
        if (start == dot) {
            continue;
        }
        AudioDevice device;
        device.id = std::string{line.substr(start, dot - start)};
        device.isDefault = line.substr(0, start).find('*') != std::string_view::npos;
        std::string_view name = line.substr(dot + 2);
        if (const std::size_t volume = name.rfind("[vol:"); volume != std::string_view::npos) {
            const std::string_view level = name.substr(volume);
            device.level = {clampPercent(static_cast<int>(
                                std::lround(numberAfter(level, "[vol:").value_or(1.0) * 100.0))),
                            level.find("MUTED") != std::string_view::npos};
            name = name.substr(0, volume);
        }
        while (!name.empty() && name.back() == ' ') {
            name.remove_suffix(1);
        }
        device.name = std::string{name};
        devices.push_back(std::move(device));
    }
    return devices;
}

std::vector<AudioDevice> parsePactlDevices(std::string_view json, std::string_view defaultName) {
    const nlohmann::json parsed = nlohmann::json::parse(json, nullptr, false);
    std::vector<AudioDevice> devices;
    if (!parsed.is_array()) {
        return devices;
    }
    for (const nlohmann::json& entry : parsed) {
        if (!entry.is_object() || !entry.contains("name") || !entry["name"].is_string()) {
            continue;
        }
        AudioDevice device;
        device.id = entry["name"].get<std::string>();
        if (device.id.ends_with(".monitor")) {
            continue;
        }
        device.name = entry.value("description", device.id);
        device.isDefault = device.id == defaultName;
        if (const auto channels = entry.find("volume");
            channels != entry.end() && channels->is_object() && !channels->empty()) {
            // The first channel's, as `read` takes it.
            const std::string percent = channels->front().value("value_percent", std::string{});
            const auto end = std::from_chars(percent.data(), percent.data() + percent.size(),
                                             device.level.percent);
            device.level.percent = end.ec == std::errc{} ? clampPercent(device.level.percent) : 100;
        }
        device.level.muted = entry.value("mute", false);
        devices.push_back(std::move(device));
    }
    return devices;
}

std::unique_ptr<VolumeBackend> makeWpctl(Runner run) {
    return std::make_unique<Wpctl>(std::move(run));
}

std::unique_ptr<VolumeBackend> makePactl(Runner run) {
    return std::make_unique<Pactl>(std::move(run));
}

std::unique_ptr<VolumeBackend>
detectBackend(Runner run, const std::function<bool(const std::string& program)>& exists) {
    if (exists("wpctl")) {
        return makeWpctl(std::move(run));
    }
    if (exists("pactl")) {
        return makePactl(std::move(run));
    }
    return nullptr;
}

std::unique_ptr<VolumeBackend> makeReadOnly(std::unique_ptr<VolumeBackend> inner) {
    return std::make_unique<ReadOnly>(std::move(inner));
}

std::string missingBackendAdvice() {
    return "no volume control found; install wpctl: sudo dnf install wireplumber, "
           "sudo apt install wireplumber or sudo pacman -S wireplumber";
}

} // namespace opensu::audio
