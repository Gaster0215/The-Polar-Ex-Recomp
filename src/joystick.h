#pragma once
#include <cstdint>

// Reads every connected stick and returns an active-low GBA KEYINPUT mask
// (0x3FF = nothing held). The result is combined with keyboard and gamepad
// input by the runtime.
std::uint16_t polar_joystick_keys();
