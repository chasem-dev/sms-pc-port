#pragma once

#include <stdint.h>

namespace sms_fludd_trigger {

// The DualSense's effect zones and SDL's reported axis do not coincide.
// The interval and digital click point were tuned on a physical DualSense.
constexpr int kStartZone = 4;
constexpr int kEndZone = 7;
constexpr int kClickPercent = 90;
constexpr int kAxisMax = 32767;
constexpr int kClickAxis = (kAxisMax * kClickPercent + 99) / 100;

// SDL's 47-byte DualSense effect report, without its USB/Bluetooth header.
// Set only the right trigger. Weapon (0x25) resists between the two zones,
// encoded as a bit for each endpoint, with strength 1..8 (encoded 0..7).
// See https://gist.github.com/Nielk1/6d54cc2c00d2201ccb8c2720ad7538db
inline void build_report(uint8_t (&effect)[47], int level)
{
    for (auto& byte : effect)
        byte = 0;
    effect[0] = 0x04;
    uint8_t* right = effect + 10;
    if (level <= 0) {
        right[0] = 0x05;
        return;
    }
    const unsigned zones = (1u << kStartZone) | (1u << kEndZone);
    right[0] = 0x25;
    right[1] = uint8_t(zones);
    right[2] = uint8_t(zones >> 8);
    right[3] = uint8_t((level > 8 ? 8 : level) - 1);
}

inline int raw_pressure(int axis)
{
    return axis <= 0 ? 0 : axis * 255 / kAxisMax;
}

// Use the whole analog-only range before the click point. At and beyond
// it PADRead sees the full pressure and digital click (>= 250).
inline int pressure(int axis)
{
    if (axis <= 0) return 0;
    if (axis >= kClickAxis) return 255;
    return axis * 249 / (kClickAxis - 1);
}

// Calibrate only the R2 contribution of the controller with the active
// effect, before merging it with other controllers' ordinary input.
inline int controller_pressure(int axis, bool effectActive)
{
    return effectActive ? pressure(axis) : raw_pressure(axis);
}

} // namespace sms_fludd_trigger
