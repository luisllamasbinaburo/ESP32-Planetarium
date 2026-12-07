// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#pragma once
#include "SkyMath.h"
#include <M5Unified.h>
#include <cstdint>
#include <vector>

class Sky {
public:
    // Builds the lookup tables, the decorative star dust and the nebula clouds.
    void begin(int width, int height);
    void toggleZoom() { detail_ = !detail_; }
    bool detail() const { return detail_; }
    void render(M5Canvas& canvas, SkyMath::Quaternion orientation,
                bool calibrated, bool imuAvailable);
    // Full-screen stereographic projection. Camera looks along -Z.
    static bool project(SkyMath::Vec3 camera, float scale, float halfWidth,
                        float halfHeight, float& x, float& y);

    struct View;   // per-frame camera, defined in Sky.cpp
private:
    struct Dust { int16_t x, y, z; uint8_t peak, tone; };
    struct Cloud { SkyMath::Vec3 center; float radius, cosRadius, invRange, r, g, b; };

    void drawBackground(uint16_t* pixels, const View& view);
    void drawLines(uint16_t* pixels, const View& view) const;
    void drawStars(uint16_t* pixels, const View& view) const;
    void drawLabels(M5Canvas& canvas, const View& view) const;

    std::vector<Dust> dust_;
    std::vector<Cloud> clouds_;
    std::vector<int32_t> grid_;     // nebula samples, RGB in 1/16 units
    std::vector<int32_t> row_;      // one vertically interpolated grid row
    int gridWidth_ = 0, gridHeight_ = 0;
    uint16_t peak_[91] = {};        // star peak intensity by magnitude*10 + 20
    uint8_t kernel_[5][5] = {};     // star glow profile, 255 = full peak
    uint8_t lineProfile_[48] = {};  // line glow by distance in 1/16 px
    bool detail_ = false;
};
