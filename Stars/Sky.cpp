// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include "Sky.h"
#include "Config.h"
#include "CatalogData.h"
#include <algorithm>
#include <cstring>

using namespace SkyMath;

namespace {
uint16_t color(int tone, int light) {
    constexpr uint8_t rgb[][3] = {{150,195,255},{235,240,255},{255,210,150},{45,130,255},{85,60,150}};
    light = std::max(0,std::min(31,light));
    return uint16_t(((rgb[tone][0]*light/31)>>3)<<11 |
                    ((rgb[tone][1]*light/31)>>2)<<5 |
                    ((rgb[tone][2]*light/31)>>3));
}
Vec3 decode(int16_t x, int16_t y, int16_t z) {
    return Vec3{float(x),float(y),float(z)}.unit();
}
Vec3 decode(Catalog::Point p) { return decode(p.x,p.y,p.z); }

struct View {
    Quaternion inverse;
    Vec3 right, up, forward;
    float scale;
    int cx, cy, width, height;
    Vec3 transform(Vec3 p) const {
        return inverse.rotate({dot(p,right),dot(p,up),-dot(p,forward)});
    }
    bool project(Vec3 p, int& x, int& y) const {
        float sx, sy;
        if (!Sky::project(transform(p),scale,width*0.5f,height*0.5f,sx,sy)) return false;
        x = cx + int(std::lround(sx)); y = cy + int(std::lround(sy));
        return true;
    }
    void segment(M5Canvas& canvas, Vec3 a, Vec3 b, uint16_t ink) const {
        // Subdivision clips at the screen edges and follows a short great-circle arc.
        int previousX = 0, previousY = 0;
        bool previousVisible = false;
        const int steps = std::max(2,int(std::acos(std::max(-1.0f,std::min(1.0f,dot(a,b))))/(3*DEG))+1);
        for (int i = 0; i <= steps; ++i) {
            const float t = float(i)/steps;
            int x = 0, y = 0;
            const bool visible = project((a*(1-t)+b*t).unit(),x,y);
            if (visible && previousVisible) canvas.drawLine(previousX,previousY,x,y,ink);
            previousVisible = visible; previousX = x; previousY = y;
        }
    }
};

void drawStar(M5Canvas& canvas, int x, int y, int tone, int light, int magnitude) {
    if (magnitude < 15) {
        const int reach = magnitude < 0 ? 3 : 2;
        for (int d = reach; d >= 1; --d) {
            const uint16_t glow = color(tone,light/(d*3));
            canvas.drawPixel(x-d,y,glow); canvas.drawPixel(x+d,y,glow);
            canvas.drawPixel(x,y-d,glow); canvas.drawPixel(x,y+d,glow);
        }
    }
    canvas.drawPixel(x,y,color(tone,light));
}
}

bool Sky::project(Vec3 camera, float scale, float halfWidth, float halfHeight, float& x, float& y) {
    if (!camera.finite() || scale <= 0 || halfWidth <= 0 || halfHeight <= 0) return false;
    const float norm = camera.length();
    if (norm < 0.01f) return false;
    camera = camera*(1/norm);
    const float front = std::max(-1.0f,std::min(1.0f,-camera.z));
    if (front <= 0) return false;
    x = scale*camera.x/(1+front); y = -scale*camera.y/(1+front);
    return std::fabs(x) < halfWidth && std::fabs(y) < halfHeight;
}

void Sky::render(M5Canvas& canvas, Quaternion orientation, bool calibrated, bool imuAvailable) const {
    const int w = canvas.width(), h = canvas.height();
    const float ra = Settings::HOME_RA_DEGREES*DEG, dec = Settings::HOME_DEC_DEGREES*DEG;
    const float fov = detail_ ? Settings::DETAIL_FOV_DEGREES : Settings::WIDE_FOV_DEGREES;
    View view{orientation.conjugate(), {std::sin(ra),-std::cos(ra),0},
              {-std::sin(dec)*std::cos(ra),-std::sin(dec)*std::sin(ra),std::cos(dec)},
              equatorial(Settings::HOME_RA_DEGREES,Settings::HOME_DEC_DEGREES),
              (h*0.5f)/std::tan(fov*DEG/4),w/2,h/2,w,h};
    // A very faint illustrative galactic band, attached to the sky rather than the screen.
    // Low-resolution sampling leaves CPU time for IMU updates and sharp star rendering.
    const Vec3 pole = equatorial(192.85948f,27.12825f);
    for (int y = 0; y < h; y += 3) for (int x = 0; x < w; x += 3) {
        const float u = (x-view.cx)/view.scale, v = -(y-view.cy)/view.scale;
        const float r2 = u*u+v*v, denominator = 1+r2;
        const Vec3 camera{2*u/denominator,2*v/denominator,-(1-r2)/denominator};
        const Vec3 home = orientation.rotate(camera);
        const Vec3 direction = view.right*home.x + view.up*home.y - view.forward*home.z;
        const float latitude = dot(direction,pole);
        const float cloud = 0.7f+0.3f*std::sin(direction.x*29+direction.y*43+direction.z*17);
        const int glow = int(3.2f*cloud/(1+latitude*latitude*65));
        canvas.fillRect(x,y,3,3,color(4,glow));
    }

    for (const auto& edge : Catalog::EDGES)
        view.segment(canvas,decode(Catalog::VERTICES[edge.a]),decode(Catalog::VERTICES[edge.b]),color(3,17));

    // Catalog order draws the brightest stars last, so they cannot be overwritten.
    for (const auto& p : Catalog::STARS) {
        if (p.magnitude > Settings::LIMITING_MAGNITUDE*10) continue;
        int x, y;
        if (view.project(decode(p.x,p.y,p.z),x,y)) {
            const int light = std::min(31,34-int(p.magnitude)*4/10);
            drawStar(canvas,x,y,p.tone,light,p.magnitude);
        }
    }

    // Keep a few labels readable on the small screen by rejecting overlaps.
    struct Box { int x,y,w; } boxes[3];
    struct Candidate { const char* name; int x,y; float front; } candidates[89];
    int candidateCount = 0;
    int boxCount = 0;
    canvas.setTextSize(1);
    canvas.setTextDatum(textdatum_t::top_center);
    for (const auto& label : Catalog::LABELS) {
        const Vec3 position = decode(label.position);
        const float front = -view.transform(position).z;
        int x,y;
        if (!view.project(position,x,y)) continue;
        candidates[candidateCount++] = {label.name,x,y,front};
    }
    std::sort(candidates,candidates+candidateCount,
              [](const Candidate& a,const Candidate& b) { return a.front>b.front; });
    for (int c = 0; c < candidateCount && boxCount < 3; ++c) {
        const auto& label = candidates[c];
        int x = label.x, y = label.y;
        const int width = int(std::strlen(label.name))*6;
        y += 5;
        if (x-width/2 < 5 || x+width/2 > w-5 || y < 5 || y+8 >= h-5) continue;
        bool overlap = false;
        for (int i = 0; i < boxCount; ++i)
            if (std::abs(y-boxes[i].y)<12 && std::abs(x-boxes[i].x)<(width+boxes[i].w)/2+4) overlap = true;
        if (overlap) continue;
        canvas.setTextColor(0);
        canvas.drawString(label.name,x+1,y+1);
        canvas.setTextColor(color(0,19));
        canvas.drawString(label.name,x,y);
        boxes[boxCount++] = {x,y,width};
    }
    if (!imuAvailable || !calibrated) {
        canvas.setTextColor(color(1,30));
        canvas.drawString(!imuAvailable ? "NO IMU" : "HOLD STILL...",w/2,h/2);
    }
}
