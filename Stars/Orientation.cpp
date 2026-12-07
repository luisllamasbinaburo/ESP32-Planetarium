// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include "Orientation.h"
#include "Config.h"
#include <algorithm>

using namespace SkyMath;

Vec3 Orientation::mounted(Vec3 v) {
    return Settings::IMU_ROTATE_180_X ? Vec3{v.x,-v.y,-v.z} : v;
}

bool Orientation::ready() const { return samples_ >= Settings::CALIBRATION_SAMPLES; }

void Orientation::update(Vec3 acceleration, Vec3 gyroDegrees, float seconds) {
    if (!acceleration.finite() || !gyroDegrees.finite() || !std::isfinite(seconds) || seconds <= 0) return;
    const Vec3 a = mounted(acceleration);
    const Vec3 gyro = mounted(gyroDegrees);
    const float norm = a.length();
    if (norm < 0.01f) return;
    if (!initialized_) {
        attitude_ = Quaternion::between(a,{0,0,1});
        home_ = attitude_;
        initialized_ = true;
    }
    if (!ready()) {
        // Bias estimation only accepts a stationary device near one g.
        if (gyro.length() < 3 && std::fabs(norm-1) < 0.12f) {
            gyroSum_ = gyroSum_ + gyro;
            if (++samples_ == Settings::CALIBRATION_SAMPLES) {
                bias_ = gyroSum_ * (1.0f/Settings::CALIBRATION_SAMPLES);
                attitude_ = Quaternion::between(a,{0,0,1});
                recenter();
            }
        } else {
            samples_ = 0;
            gyroSum_ = {};
        }
        return;
    }
    // Discard a delayed sample; integrating it would invent a large rotation.
    if (seconds > 0.1f) return;
    Vec3 omega = (gyro-bias_) * DEG;
    if (norm > 0.85f && norm < 1.15f) {
        const Vec3 predicted = attitude_.conjugate().rotate({0,0,1});
        omega = omega + cross(a.unit(),predicted)*Settings::GRAVITY_CORRECTION;
    }
    const Quaternion derivative = attitude_*Quaternion{0,omega.x,omega.y,omega.z};
    attitude_ = Quaternion{attitude_.w+derivative.w*seconds*0.5f,
                           attitude_.x+derivative.x*seconds*0.5f,
                           attitude_.y+derivative.y*seconds*0.5f,
                           attitude_.z+derivative.z*seconds*0.5f}.unit();
}
