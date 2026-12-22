// battery_painter — the battery drawn at its level, with the bolt while it charges.
#pragma once

#include "device/battery.hpp"
#include "paint.hpp"

namespace opensu::ui {

/// Draws it `size` square from `x`, centred on `centreY`, in `ink`.
void drawBattery(Canvas& canvas, float x, float centreY, float size,
                 const device::BatteryStatus& battery, Colour ink);

} // namespace opensu::ui
