// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>

namespace Settings {
// Rotate the virtual sensor frame 180 degrees around X: (x, y, z) -> (x, -y, -z).
// The screen can face you in a comfortable downward-looking pose.
constexpr bool IMU_ROTATE_180_X = true;
constexpr float GRAVITY_CORRECTION = 1.8f;
constexpr unsigned CALIBRATION_SAMPLES = 80;
constexpr uint32_t IMU_SAMPLE_MS = 10;
constexpr uint32_t FRAME_MS = 33;
constexpr uint8_t BRIGHTNESS = 160;
constexpr float HOME_RA_DEGREES = 83.8f;
constexpr float HOME_DEC_DEGREES = 2.0f;
constexpr float WIDE_FOV_DEGREES = 110.0f;
constexpr float DETAIL_FOV_DEGREES = 65.0f;
constexpr float LIMITING_MAGNITUDE = 6.0f;
// Decoration: faint background dust stars and colored nebula clouds (not real data).
constexpr unsigned DUST_STARS = 3600;
constexpr int NEBULA_CLOUDS = 28;
// Print the average render time to Serial every 60 frames.
constexpr bool REPORT_FRAME_TIME = false;
}
