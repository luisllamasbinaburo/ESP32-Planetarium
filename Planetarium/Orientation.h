// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#pragma once
#include "SkyMath.h"

class Orientation {
public:
    void update(SkyMath::Vec3 acceleration, SkyMath::Vec3 gyroDegrees, float seconds);
    void recenter() { home_ = attitude_; }
    bool ready() const;
    SkyMath::Quaternion relative() const { return (home_.conjugate()*attitude_).unit(); }
    static SkyMath::Vec3 mounted(SkyMath::Vec3 v);
private:
    SkyMath::Quaternion attitude_, home_;
    SkyMath::Vec3 gyroSum_, bias_;
    unsigned samples_ = 0;
    bool initialized_ = false;
};
