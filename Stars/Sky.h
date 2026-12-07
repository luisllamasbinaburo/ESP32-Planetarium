// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#pragma once
#include "SkyMath.h"
#include <M5Unified.h>

class Sky {
public:
    void toggleZoom() { detail_ = !detail_; }
    bool detail() const { return detail_; }
    void render(M5Canvas& canvas, SkyMath::Quaternion orientation,
                bool calibrated, bool imuAvailable) const;
    // Full-screen stereographic projection. Camera looks along -Z.
    static bool project(SkyMath::Vec3 camera, float scale, float halfWidth,
                        float halfHeight, float& x, float& y);
private:
    bool detail_ = false;
};
