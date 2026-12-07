// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cmath>

namespace SkyMath {
constexpr float SKY_PI = 3.14159265359f;
constexpr float DEG = SKY_PI / 180;
struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3 operator+(Vec3 b) const { return {x + b.x, y + b.y, z + b.z}; }
    Vec3 operator-(Vec3 b) const { return {x - b.x, y - b.y, z - b.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    float length() const { return std::sqrt(x*x + y*y + z*z); }
    Vec3 unit() const { const float n = length(); return n > 1e-8f ? *this * (1/n) : Vec3{}; }
    bool finite() const { return std::isfinite(x) && std::isfinite(y) && std::isfinite(z); }
};
inline float dot(Vec3 a, Vec3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x}; }

struct Quaternion {
    float w = 1, x = 0, y = 0, z = 0;
    Quaternion operator*(Quaternion b) const {
        return {w*b.w-x*b.x-y*b.y-z*b.z, w*b.x+x*b.w+y*b.z-z*b.y,
                w*b.y-x*b.z+y*b.w+z*b.x, w*b.z+x*b.y-y*b.x+z*b.w};
    }
    Quaternion conjugate() const { return {w,-x,-y,-z}; }
    Quaternion unit() const {
        const float n = std::sqrt(w*w+x*x+y*y+z*z);
        return n > 1e-8f ? Quaternion{w/n,x/n,y/n,z/n} : Quaternion{};
    }
    Vec3 rotate(Vec3 v) const {
        const Vec3 q{x,y,z};
        const Vec3 t = cross(q,v) * 2;
        return v + t*w + cross(q,t);
    }
    static Quaternion between(Vec3 a, Vec3 b) {
        a = a.unit(); b = b.unit();
        const float d = dot(a,b);
        if (d < -0.99999f) {
            Vec3 axis = cross(a, {1,0,0});
            if (axis.length() < 0.01f) axis = cross(a,{0,1,0});
            axis = axis.unit();
            return {0,axis.x,axis.y,axis.z};
        }
        const Vec3 c = cross(a,b);
        return Quaternion{1+d,c.x,c.y,c.z}.unit();
    }
};
inline Vec3 equatorial(float raDegrees, float decDegrees) {
    const float ra = raDegrees*DEG, dec = decDegrees*DEG;
    return {std::cos(dec)*std::cos(ra),std::cos(dec)*std::sin(ra),std::sin(dec)};
}
}
