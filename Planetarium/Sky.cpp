// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include "Sky.h"
#include "Config.h"
#include "CatalogData.h"
#include <algorithm>
#include <cstring>

using namespace SkyMath;

namespace {
constexpr int GRID_SHIFT = 3;                  // nebula sampled every 8 px, interpolated in between
constexpr int GRID_STEP = 1 << GRID_SHIFT;
constexpr float UNIT = 1.0f / 32767;           // catalog vectors are int16 unit vectors

struct Rgb { int r, g, b; };
// Star colors by B-V class, from hot blue to cool red, a bit saturated for a tiny LCD.
constexpr Rgb STAR_TONES[] = {{150,175,255},{195,212,255},{240,242,255},
                              {255,236,195},{255,195,130},{255,140,110}};
constexpr Rgb LINE_COLOR{55,135,255};
constexpr Rgb NODE_COLOR{140,195,255};
constexpr Rgb BACKGROUND{5,7,24};
constexpr Rgb MILKY_WAY{30,34,86};
constexpr Rgb NEBULA[] = {{56,40,130},{84,36,124},{28,56,140},{18,80,112},{96,30,92}};
// Ordered dithering hides RGB565 banding in the dark gradients.
constexpr uint8_t BAYER[4][4] = {{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};

inline uint16_t swap16(uint16_t v) { return uint16_t(v << 8 | v >> 8); }
inline uint16_t rgb565(int r, int g, int b) {
    return uint16_t((r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3);
}

// Simple deterministic generator: the decoration is identical on every boot.
struct Random {
    uint32_t state;
    float next() { state = state*1664525u + 1013904223u; return (state >> 8) * (1.0f/16777216); }
};

struct Surface {
    uint16_t* pixels;
    int width, height;
    // M5GFX 16-bit sprites store big-endian RGB565. Additive blending lets glows
    // overlap naturally, and a saturated core turns white like a real bright star.
    // weight 256 = the full color.
    void add(int x, int y, Rgb c, int weight) const {
        if (unsigned(x) >= unsigned(width) || unsigned(y) >= unsigned(height) || weight <= 0) return;
        uint16_t& p = pixels[y*width + x];
        const uint16_t v = swap16(p);
        const int r = (v >> 11) + ((c.r*weight + 1024) >> 11);
        const int g = ((v >> 5) & 63) + ((c.g*weight + 512) >> 10);
        const int b = (v & 31) + ((c.b*weight + 1024) >> 11);
        p = swap16(uint16_t(std::min(r,31) << 11 | std::min(g,63) << 5 | std::min(b,31)));
    }
};

const Vec3 GALACTIC_POLE = equatorial(192.85948f, 27.12825f);
const Vec3 GALACTIC_CENTER = equatorial(266.40510f, -28.93617f);
}

struct Sky::View {
    float m[3][3];               // world -> camera rotation
    float scale, cx, cy;
    float cosLimit;              // farthest visible angle (screen corner)
    float cosCull;               // with margin, for whole constellation segments
    int width, height;

    float front(const Catalog::Point& p) const {
        return -(m[2][0]*p.x + m[2][1]*p.y + m[2][2]*p.z) * UNIT;
    }
    // Stereographic projection; false behind the visible cap. x, y may be just off screen.
    bool project(Vec3 p, float& x, float& y) const {
        const float f = -(m[2][0]*p.x + m[2][1]*p.y + m[2][2]*p.z);
        if (f < cosLimit) return false;
        const float k = scale/(1 + f);
        x = cx + k*(m[0][0]*p.x + m[0][1]*p.y + m[0][2]*p.z);
        y = cy - k*(m[1][0]*p.x + m[1][1]*p.y + m[1][2]*p.z);
        return true;
    }
    // Same for raw int16 catalog vectors; most stars are rejected after three products.
    bool project(int16_t px, int16_t py, int16_t pz, int& x, int& y) const {
        const float f = -(m[2][0]*px + m[2][1]*py + m[2][2]*pz) * UNIT;
        if (f < cosLimit) return false;
        const float k = scale*UNIT/(1 + f);
        const float sx = cx + k*(m[0][0]*px + m[0][1]*py + m[0][2]*pz);
        const float sy = cy - k*(m[1][0]*px + m[1][1]*py + m[1][2]*pz);
        if (sx < -0.5f || sy < -0.5f || sx >= width - 0.5f || sy >= height - 0.5f) return false;
        x = int(sx + 0.5f); y = int(sy + 0.5f);
        return true;
    }
};

namespace {
Sky::View makeView(Quaternion orientation, float fovDegrees, int width, int height) {
    const float ra = Settings::HOME_RA_DEGREES*DEG, dec = Settings::HOME_DEC_DEGREES*DEG;
    const Vec3 right{std::sin(ra), -std::cos(ra), 0};
    const Vec3 up{-std::sin(dec)*std::cos(ra), -std::sin(dec)*std::sin(ra), std::cos(dec)};
    const Vec3 forward = equatorial(Settings::HOME_RA_DEGREES, Settings::HOME_DEC_DEGREES);
    const Quaternion inverse = orientation.conjugate();
    Sky::View view{};
    // Columns are the camera-space images of the world axes.
    for (int j = 0; j < 3; ++j) {
        const Vec3 axis{j == 0 ? 1.0f : 0.0f, j == 1 ? 1.0f : 0.0f, j == 2 ? 1.0f : 0.0f};
        const Vec3 c = inverse.rotate({dot(axis,right), dot(axis,up), -dot(axis,forward)});
        view.m[0][j] = c.x; view.m[1][j] = c.y; view.m[2][j] = c.z;
    }
    view.width = width; view.height = height;
    view.cx = width*0.5f; view.cy = height*0.5f;
    view.scale = view.cy/std::tan(fovDegrees*DEG/4);
    const float corner = 2*std::atan(std::sqrt(view.cx*view.cx + view.cy*view.cy)/view.scale);
    view.cosLimit = std::cos(corner);
    view.cosCull = std::cos(std::min(corner + 25*DEG, SKY_PI));
    return view;
}

void glowLine(const Surface& s, const uint8_t* profile, float x0, float y0, float x1, float y1) {
    // Anti-aliased line with a soft halo: every step along the major axis spreads
    // the color over four pixels by their distance to the exact line.
    const bool steep = std::fabs(y1 - y0) > std::fabs(x1 - x0);
    if (steep) { std::swap(x0,y0); std::swap(x1,y1); }
    if (x0 > x1) { std::swap(x0,x1); std::swap(y0,y1); }
    const float gradient = x1 - x0 > 0.001f ? (y1 - y0)/(x1 - x0) : 0;
    // Half-open, so joined pieces of a subdivided segment do not double up.
    const int start = std::max(int(x0 + 1024.5f) - 1024, 0);
    const int end = std::min(int(x1 + 1024.5f) - 1024, steep ? s.height : s.width);
    for (int a = start; a < end; ++a) {
        const float b = y0 + gradient*(a - x0);
        const int bi = int(b + 1024) - 1024;
        const int f = int((b - bi)*16);
        const int distances[4] = {16 + f, f, 16 - f, 32 - f};
        for (int k = 0; k < 4; ++k) {
            const int weight = profile[distances[k]];
            if (steep) s.add(bi - 1 + k, a, LINE_COLOR, weight);
            else s.add(a, bi - 1 + k, LINE_COLOR, weight);
        }
    }
}

void drawStar(const Surface& s, const uint8_t (&kernel)[5][5], int x, int y, Rgb c, int peak) {
    // The core is capped so bright stars keep their color in a wider halo instead of
    // burning into a white square.
    s.add(x, y, c, std::min(peak, 360));
    if (peak < 90) return;                 // faint stars stay sharp single pixels
    const int radius = peak > 700 ? 4 : peak > 380 ? 3 : peak > 200 ? 2 : 1;
    for (int dy = -radius; dy <= radius; ++dy)
        for (int dx = -radius; dx <= radius; ++dx)
            if (dx || dy) s.add(x + dx, y + dy, c, (peak*kernel[std::abs(dy)][std::abs(dx)]) >> 8);
    if (peak < 500) return;
    // A thin cross sparkle on the brightest stars.
    const int length = radius + std::min(6, 2 + (peak - 500)/200);
    for (int i = 1; i <= length; ++i) {
        const int weight = ((peak*28) >> 8)/i;
        s.add(x + i, y, c, weight); s.add(x - i, y, c, weight);
        s.add(x, y + i, c, weight); s.add(x, y - i, c, weight);
    }
}
}

void Sky::begin(int width, int height) {
    // Peak brightness follows the magnitude scale, compressed so that magnitude 6
    // stays visible and the brightest stars saturate into a larger glow.
    for (int i = 0; i < 91; ++i) {
        const float magnitude = (i - 20)*0.1f;
        peak_[i] = uint16_t(std::min(4000.0f, 60*std::pow(10.0f, 0.2f*(6 - magnitude))));
    }
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 5; ++x) {
            const float d = std::sqrt(float(x*x + y*y));
            kernel_[y][x] = uint8_t(255*(0.6f*std::exp(-d*d/0.6f) + 0.4f*std::exp(-d/1.5f)));
        }
    for (int i = 0; i < 48; ++i) {
        const float d = i/16.0f;
        lineProfile_[i] = uint8_t(255*(d < 0.5f ? 1 - 0.5f*d : 0.75f*std::exp(-(d - 0.5f)*1.8f)));
    }

    // Faint decorative dust, denser along the Milky Way, fills the gaps between catalog stars.
    Random random{0x5EED1234u};
    dust_.clear();
    dust_.reserve(Settings::DUST_STARS);
    while (dust_.size() < Settings::DUST_STARS) {
        const float z = 2*random.next() - 1, angle = 2*SKY_PI*random.next();
        const float r = std::sqrt(1 - z*z);
        const Vec3 p{r*std::cos(angle), r*std::sin(angle), z};
        const float latitude = dot(p, GALACTIC_POLE);
        if (random.next() > 0.25f + 0.75f*std::exp(-latitude*latitude*30)) continue;
        const float t = random.next();
        const uint8_t tone = t < 0.15f ? 0 : t < 0.4f ? 1 : t < 0.75f ? 2 : t < 0.88f ? 3 : t < 0.96f ? 4 : 5;
        dust_.push_back({int16_t(p.x*32767), int16_t(p.y*32767), int16_t(p.z*32767),
                         uint8_t(24 + 48*random.next()*random.next()), tone});
    }

    // Soft colored clouds, mostly along the galactic plane, painted under everything.
    const Vec3 center = (GALACTIC_CENTER - GALACTIC_POLE*dot(GALACTIC_CENTER,GALACTIC_POLE)).unit();
    const Vec3 side = cross(GALACTIC_POLE, center);
    clouds_.clear();
    for (int i = 0; i < Settings::NEBULA_CLOUDS; ++i) {
        const bool galactic = i < Settings::NEBULA_CLOUDS*3/4;
        Vec3 position;
        if (galactic) {
            const float longitude = (random.next() - 0.5f)*2*SKY_PI;
            const float latitude = (random.next() - 0.5f)*0.35f;
            position = (center*std::cos(longitude) + side*std::sin(longitude))*std::cos(latitude) +
                       GALACTIC_POLE*std::sin(latitude);
        } else {
            const float z = 2*random.next() - 1, angle = 2*SKY_PI*random.next();
            const float r = std::sqrt(1 - z*z);
            position = {r*std::cos(angle), r*std::sin(angle), z};
        }
        const float radius = (galactic ? 10 + 18*random.next() : 14 + 22*random.next())*DEG;
        const float strength = galactic ? 0.6f + 0.4f*random.next() : 0.3f + 0.3f*random.next();
        const Rgb color = NEBULA[int(random.next()*5) % 5];
        const float cosRadius = std::cos(radius);
        clouds_.push_back({position.unit(), radius, cosRadius, 1/(1 - cosRadius),
                           color.r*strength, color.g*strength, color.b*strength});
    }

    gridWidth_ = ((width - 1) >> GRID_SHIFT) + 2;
    gridHeight_ = ((height - 1) >> GRID_SHIFT) + 2;
    grid_.assign(size_t(gridWidth_)*gridHeight_*3, 0);
    row_.assign(size_t(gridWidth_)*3, 0);
}

void Sky::drawBackground(uint16_t* pixels, const View& v) {
    // Only the clouds that can reach the screen this frame take part.
    const Cloud* visible[Settings::NEBULA_CLOUDS];
    int visibleCount = 0;
    const Vec3 forward{-v.m[2][0], -v.m[2][1], -v.m[2][2]};
    const float corner = std::acos(v.cosLimit);
    for (const Cloud& cloud : clouds_)
        if (dot(cloud.center, forward) > std::cos(std::min(corner + cloud.radius, SKY_PI)))
            visible[visibleCount++] = &cloud;

    // 1) Sample the nebula on a coarse grid, attached to the sky.
    const float maxRadius2 = v.cx*v.cx + v.cy*v.cy;
    int32_t* sample = grid_.data();
    for (int gy = 0; gy < gridHeight_; ++gy)
        for (int gx = 0; gx < gridWidth_; ++gx) {
            const float sx = gx*GRID_STEP - v.cx, sy = gy*GRID_STEP - v.cy;
            const float u = sx/v.scale, w = -sy/v.scale, r2 = u*u + w*w, inv = 1/(1 + r2);
            const Vec3 c{2*u*inv, 2*w*inv, -(1 - r2)*inv};   // inverse stereographic
            const Vec3 d{v.m[0][0]*c.x + v.m[1][0]*c.y + v.m[2][0]*c.z,
                         v.m[0][1]*c.x + v.m[1][1]*c.y + v.m[2][1]*c.z,
                         v.m[0][2]*c.x + v.m[1][2]*c.y + v.m[2][2]*c.z};
            const float latitude = dot(d, GALACTIC_POLE);
            const float band = (0.55f + 0.45f*dot(d, GALACTIC_CENTER))/(1 + 28*latitude*latitude);
            float r = MILKY_WAY.r*band, g = MILKY_WAY.g*band, b = MILKY_WAY.b*band;
            for (int i = 0; i < visibleCount; ++i) {
                const Cloud& cloud = *visible[i];
                const float t = dot(d, cloud.center) - cloud.cosRadius;
                if (t <= 0) continue;
                const float s = t*cloud.invRange, s2 = s*s;
                r += cloud.r*s2; g += cloud.g*s2; b += cloud.b*s2;
            }
            const float vignette = 16*(1 - 0.45f*std::min(1.0f, (sx*sx + sy*sy)/maxRadius2));
            // Limits keep the dithered result inside 5/6/5 bits without per-pixel clamping.
            *sample++ = std::min(3968, int((BACKGROUND.r + r)*vignette));
            *sample++ = std::min(4032, int((BACKGROUND.g + g)*vignette));
            *sample++ = std::min(3968, int((BACKGROUND.b + b)*vignette));
        }

    // 2) Bilinear upscale with ordered dithering, straight into the sprite.
    //    Values are in 1/1024 of an 8-bit level, stepped incrementally along each cell.
    const int stride = gridWidth_*3;
    for (int y = 0; y < v.height; ++y) {
        const int ty = y & (GRID_STEP - 1);
        const int32_t* top = &grid_[size_t(y >> GRID_SHIFT)*stride];
        const int32_t* bottom = top + stride;
        for (int i = 0; i < stride; ++i) row_[i] = top[i]*(GRID_STEP - ty) + bottom[i]*ty;
        uint16_t* out = pixels + y*v.width;
        const uint8_t* bayer = BAYER[y & 3];
        for (int x0 = 0, cell = 0; x0 < v.width; x0 += GRID_STEP, cell += 3) {
            const int32_t* a = &row_[cell];
            int r = a[0]*GRID_STEP, g = a[1]*GRID_STEP, b = a[2]*GRID_STEP;
            const int dr = a[3] - a[0], dg = a[4] - a[1], db = a[5] - a[2];
            const int end = std::min(x0 + GRID_STEP, v.width);
            for (int x = x0; x < end; ++x) {
                const int d = bayer[x & 3];
                out[x] = swap16(uint16_t(((r + (d << 9)) >> 13) << 11 |
                                         ((g + (d << 8)) >> 12) << 5 |
                                         ((b + (d << 9)) >> 13)));
                r += dr; g += dg; b += db;
            }
        }
    }
}

void Sky::drawLines(uint16_t* pixels, const View& v) const {
    const Surface s{pixels, v.width, v.height};
    for (const auto& edge : Catalog::EDGES) {
        const auto& pa = Catalog::VERTICES[edge.a];
        const auto& pb = Catalog::VERTICES[edge.b];
        if (v.front(pa) < v.cosCull && v.front(pb) < v.cosCull) continue;
        const Vec3 a{pa.x*UNIT, pa.y*UNIT, pa.z*UNIT}, b{pb.x*UNIT, pb.y*UNIT, pb.z*UNIT};
        // Subdivide along the great circle: it projects as a curve, and pieces clip cleanly.
        const float angle = std::acos(std::max(-1.0f, std::min(1.0f, dot(a,b))));
        const int steps = 1 + int(angle/(4*DEG));
        float x0 = 0, y0 = 0;
        bool previous = v.project(a, x0, y0);
        for (int i = 1; i <= steps; ++i) {
            const float t = float(i)/steps;
            float x, y;
            const bool visible = v.project((a*(1 - t) + b*t).unit(), x, y);
            if (visible && previous) glowLine(s, lineProfile_, x0, y0, x, y);
            previous = visible; x0 = x; y0 = y;
        }
    }
    // A small blue glow marks every star that belongs to a figure.
    for (const auto& p : Catalog::VERTICES) {
        int x, y;
        if (!v.project(p.x, p.y, p.z, x, y)) continue;
        s.add(x, y, NODE_COLOR, 150);
        s.add(x - 1, y, NODE_COLOR, 50); s.add(x + 1, y, NODE_COLOR, 50);
        s.add(x, y - 1, NODE_COLOR, 50); s.add(x, y + 1, NODE_COLOR, 50);
    }
}

void Sky::drawStars(uint16_t* pixels, const View& v) const {
    const Surface s{pixels, v.width, v.height};
    int x, y;
    for (const Dust& d : dust_)
        if (v.project(d.x, d.y, d.z, x, y)) s.add(x, y, STAR_TONES[d.tone], d.peak);
    // Catalog order draws the brightest stars last, on top of everything else.
    const int limit = int(Settings::LIMITING_MAGNITUDE*10);
    for (const auto& star : Catalog::STARS) {
        if (star.magnitude > limit || !v.project(star.x, star.y, star.z, x, y)) continue;
        const int peak = peak_[std::max(0, std::min(90, star.magnitude + 20))];
        drawStar(s, kernel_, x, y, STAR_TONES[star.tone], peak);
    }
}

void Sky::drawLabels(M5Canvas& canvas, const View& v) const {
    // Keep a few labels readable on the small screen by rejecting overlaps.
    struct Box { int x, y, w; } boxes[3];
    struct Candidate { const char* name; int x, y; float front; };
    Candidate candidates[sizeof(Catalog::LABELS)/sizeof(Catalog::LABELS[0])];
    int candidateCount = 0, boxCount = 0;
    for (const auto& label : Catalog::LABELS) {
        int x, y;
        if (!v.project(label.position.x, label.position.y, label.position.z, x, y)) continue;
        candidates[candidateCount++] = {label.name, x, y, v.front(label.position)};
    }
    std::sort(candidates, candidates + candidateCount,
              [](const Candidate& a, const Candidate& b) { return a.front > b.front; });
    canvas.setTextSize(1);
    canvas.setTextDatum(textdatum_t::top_center);
    for (int c = 0; c < candidateCount && boxCount < 3; ++c) {
        const int x = candidates[c].x, y = candidates[c].y + 5;
        const int width = int(std::strlen(candidates[c].name))*6;
        if (x - width/2 < 5 || x + width/2 > v.width - 5 || y < 5 || y + 8 >= v.height - 5) continue;
        bool overlap = false;
        for (int i = 0; i < boxCount; ++i)
            if (std::abs(y - boxes[i].y) < 12 && std::abs(x - boxes[i].x) < (width + boxes[i].w)/2 + 4)
                overlap = true;
        if (overlap) continue;
        canvas.setTextColor(rgb565(0, 0, 10));
        canvas.drawString(candidates[c].name, x + 1, y + 1);
        canvas.setTextColor(rgb565(185, 200, 255));
        canvas.drawString(candidates[c].name, x, y);
        boxes[boxCount++] = {x, y, width};
    }
}

bool Sky::project(Vec3 camera, float scale, float halfWidth, float halfHeight, float& x, float& y) {
    if (!camera.finite() || scale <= 0 || halfWidth <= 0 || halfHeight <= 0) return false;
    const float norm = camera.length();
    if (norm < 0.01f) return false;
    camera = camera*(1/norm);
    const float front = std::max(-1.0f, std::min(1.0f, -camera.z));
    if (front <= 0) return false;
    x = scale*camera.x/(1 + front); y = -scale*camera.y/(1 + front);
    return std::fabs(x) < halfWidth && std::fabs(y) < halfHeight;
}

void Sky::render(M5Canvas& canvas, Quaternion orientation, bool calibrated, bool imuAvailable) {
    const int w = canvas.width(), h = canvas.height();
    if (grid_.empty()) begin(w, h);
    const float fov = detail_ ? Settings::DETAIL_FOV_DEGREES : Settings::WIDE_FOV_DEGREES;
    const View view = makeView(orientation, fov, w, h);
    uint16_t* pixels = static_cast<uint16_t*>(canvas.getBuffer());
    drawBackground(pixels, view);
    drawLines(pixels, view);
    drawStars(pixels, view);
    drawLabels(canvas, view);
    if (!imuAvailable || !calibrated) {
        canvas.setTextDatum(textdatum_t::middle_center);
        canvas.setTextColor(rgb565(0, 0, 10));
        canvas.drawString(!imuAvailable ? "NO IMU" : "HOLD STILL...", w/2 + 1, h/2 + 1);
        canvas.setTextColor(rgb565(240, 242, 255));
        canvas.drawString(!imuAvailable ? "NO IMU" : "HOLD STILL...", w/2, h/2);
    }
}
