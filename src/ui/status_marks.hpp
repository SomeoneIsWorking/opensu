// status_marks — the machine's Wi-Fi, battery and clock as one toolkit widget: Wi-Fi as an icon
// filled to its signal, with the percentage beside it only when asked for, then the line
// `StatusLine` draws.
#pragma once

#include <optional>
#include <string>
#include <utility>

#include "gpu2d/ui/widget.hpp"

#include "device/wifi.hpp"
#include "home_style.hpp"
#include "icon_catalogue.hpp"
#include "screen_images.hpp"
#include "status_line.hpp"

namespace opensu::ui {

/// The icon a signal of `percent` fills; the whole one when the strength is not known.
[[nodiscard]] Icon wifiIcon(std::optional<int> percent) noexcept;

class StatusMarks final : public gpu2d::ui::Widget {
  public:
    struct Shown {
        HomeStyle::Status status;
        /// Nothing on a machine without Wi-Fi.
        std::optional<device::WifiStatus> wifi;
        bool wifiPercent{false};

        bool operator==(const Shown&) const = default;
    };

    StatusMarks(Shown shown, ScreenImages& images) : shown_{std::move(shown)}, images_{images} {
    }

    [[nodiscard]] gpu2d::ui::Size measure(gpu2d::ui::LayoutContext& context,
                                          float maxWidth) override;
    void paint(gpu2d::ui::Painter& painter) const override;
    void print(gpu2d::ui::PrintContext& context) const override;

  private:
    [[nodiscard]] static StatusLine line(const gpu2d::ui::Theme& theme) noexcept;
    /// The signal in words, empty unless it is asked for and known.
    [[nodiscard]] std::string signal() const;

    Shown shown_;
    ScreenImages& images_;
};

} // namespace opensu::ui
