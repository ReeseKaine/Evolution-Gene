#include "core/intmath.h"
#include <cmath>

namespace core {

int64_t isqrt(int64_t v) {
    if (v >= -1 && v <= 1) return 1;
    int64_t x = v < 0 ? int64_t(0 - uint64_t(v)) : v;
    int64_t g = 1, t = x;
    if (g < x)
        do {
            g = int64_t(uint64_t(g) << 1);
            t >>= 1;
        } while (g < t);
    for (;;) {   // the original traps on a divide by zero or overflow; those inputs cannot occur here
        int64_t q = (g == 0 || (x == INT64_MIN && g == -1)) ? 0 : x / g;
        int64_t n = int64_t(uint64_t(q) + uint64_t(g)) >> 1;
        if (!(n < g)) return g;
        g = n;
    }
}

int64_t distance(int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    int64_t dx = int32_t(uint32_t(x1) - uint32_t(x0)), dy = int32_t(uint32_t(y1) - uint32_t(y0));
    return isqrt(int64_t(uint64_t(dx * dx) + uint64_t(dy * dy)));
}

int32_t curve(int32_t a, int32_t b, int32_t c, int32_t t) {
    uint64_t A = uint64_t(int64_t(a) >> 8), B = uint64_t(int64_t(b) >> 8), C = uint64_t(int64_t(c) >> 8);
    uint64_t T = uint64_t(int64_t(t)), U = 256 - T;
    uint64_t v = (A * U + 2 * C * T) * U + B * T * T;
    return int32_t(int64_t(v) >> 8);
}

namespace {
int64_t d32(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
int64_t cross(int64_t a, int64_t b, int64_t c, int64_t d) { return int64_t(uint64_t(a * b) - uint64_t(c * d)); }
}  // namespace

bool boxes_overlap(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t x3, int32_t y3) {
    uint32_t v = (uint32_t(x2) - uint32_t(x1)) & (uint32_t(y2) - uint32_t(y1)) & (uint32_t(x0) - uint32_t(x3)) & (uint32_t(y0) - uint32_t(y3));
    return (v & 0x80000000u) != 0;
}

bool point_in_triangle(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t px, int32_t py) {
    int64_t a = cross(d32(x1, x0), d32(py, y0), d32(y1, y0), d32(px, x0));
    int64_t b = cross(d32(x2, x1), d32(py, y1), d32(px, x1), d32(y2, y1));
    int64_t c = cross(d32(x0, x2), d32(py, y2), d32(y0, y2), d32(px, x2));
    return a < 0 ? (b < 0 && c < 0) : (b >= 0 && c >= 0);
}

bool segments_cross(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t x3, int32_t y3) {
    // (the original clears each product's low 8 bits first: that never changes a sign)
    int64_t a = cross(d32(y2, y0), d32(x1, x0), d32(x2, x0), d32(y1, y0));
    int64_t b = cross(d32(y3, y0), d32(x1, x0), d32(x3, x0), d32(y1, y0));
    int64_t c = cross(d32(y1, y2), d32(x3, x2), d32(x1, x2), d32(y3, y2));
    int64_t d = cross(d32(y0, y2), d32(x3, x2), d32(x0, x2), d32(y3, y2));
    if (a < 0) return b >= 0 && c < 0 && d >= 0;
    return b < 0 && c >= 0 && d < 0;
}

int32_t ray_hit(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t px, int32_t py, int32_t dx, int32_t dy, int32_t* at) {
    int64_t ex = d32(x1, x0), ey = d32(y1, y0);
    int64_t den = cross(dx, ey, dy, ex) >> 8;
    if (den == 0) return -1;
    int64_t num = cross(int64_t(py) - y0, ex, int64_t(px) - x0, ey);
    if (num == INT64_MIN && den == -1) return -1;   // (the original traps)
    int64_t t = num / den;
    if (t < 0 || t > 256) return -1;
    int64_t ix = (t * dx >> 8) + px, iy = (t * dy >> 8) + py;
    if (at) at[0] = int32_t(ix), at[1] = int32_t(iy);
    ix -= px, iy -= py;
    return int32_t(isqrt(int64_t(uint64_t(iy * iy) + uint64_t(ix * ix))));
}

namespace {
int32_t fctiwz(float f) {   // PowerPC: toward zero, saturating, NaN -> INT32_MIN
    if (std::isnan(f)) return INT32_MIN;
    if (f >= 2147483648.0f) return INT32_MAX;
    if (f <= -2147483648.0f) return INT32_MIN;
    return int32_t(f);
}
float sf(int32_t v) { return float(double(v)); }   // fcfid then frsp
}  // namespace

int32_t ray_hit_f(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t px, int32_t py, int32_t dx, int32_t dy, int32_t* at) {
    const float S = 0.00390625f, K = 256.0f;
    float A = sf(d32(x1, x0)) * S, C = sf(d32(y1, y0)) * S;   // the line
    float B = sf(dx) * S, D = sf(dy) * S;                       // the ray
    float P = sf(x0) * S, R = sf(y0) * S, Q = sf(px) * S, T = sf(py) * S;
    if (A == 0.0f) std::swap(A, B), std::swap(C, D), std::swap(P, Q), std::swap(R, T);
    float den = std::fmaf(B, C, -(D * A));
    if (den == 0.0f) return -1;
    float inv = 1.0f / A;
    float s = -std::fmaf((Q - P) * inv, C, -(T - R)) / den * A;
    float u = (std::fmaf(s, B, Q) - P) * inv;
    if (u < 0.0f || u > 1.0f || s < 0.0f || s > 1.0f) return -1;
    at[0] = fctiwz(std::fmaf(u, A, P) * K);
    at[1] = fctiwz(std::fmaf(u, C, R) * K);
    int32_t ix = fctiwz((sf(at[0]) - Q) * K), iy = fctiwz((sf(at[1]) - T) * K);
    int32_t sq = int32_t(uint32_t(ix) * uint32_t(ix) + uint32_t(iy) * uint32_t(iy));
    return int32_t(isqrt(int64_t(sq)));
}

bool circle_has(int32_t cx, int32_t cy, int32_t r, int32_t px, int32_t py) {
    int64_t dx = d32(px, cx), dy = d32(py, cy);
    int64_t sum = int64_t(uint64_t(dx * dx) + uint64_t(dy * dy));
    return !(int64_t(r) * r < sum);
}

namespace {
// 0x8215EA90 (z is 0 throughout): where the circle (c, r) crosses the segment a-b, nearest first
int circle_segment(float r, float cx, float cy, float ax, float ay, float bx, float by, float* at) {
    float dx = bx - ax, dy = by - ay;
    float len = std::sqrt(std::fmaf(dx, dx, dy * dy));
    if (len != 0.0f) {
        float inv = 1.0f / len;
        dx *= inv, dy *= inv;
    }
    float mx = ax - cx, my = ay - cy;
    float cc = std::fmaf(mx, mx, my * my);
    float b = std::fmaf(mx, dx, my * dy);
    float disc = std::fmaf(r, r, std::fmaf(b, b, -cc));
    if (disc < 0.0f) return 0;
    float s = std::sqrt(disc);
    float t2 = s - b, t1 = -b - s;
    int n = 0;
    if (!(t1 < 0.0f) && !(t1 > len)) at[0] = std::fmaf(dx, t1, ax), at[1] = std::fmaf(dy, t1, ay), n = 1;
    if (!(t2 < 0.0f) && !(t2 > len)) at[2 * n] = std::fmaf(dx, t2, ax), at[2 * n + 1] = std::fmaf(dy, t2, ay), n++;
    return n;
}
}  // namespace

int32_t circle_box(int32_t cx, int32_t cy, int32_t r, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t* at) {
    float fcx = sf(cx), fcy = sf(cy), fr = sf(r);
    float l = sf(x0), t = sf(y0), rt = sf(x1), b = sf(y1);
    const float side[4][4] = {{l, t, rt, t}, {rt, t, rt, b}, {l, b, rt, b}, {l, t, l, b}};
    int32_t n = 0;
    for (const auto& s : side) {
        float p[4];
        int m = circle_segment(fr, fcx, fcy, s[0], s[1], s[2], s[3], p);
        for (int j = 0; j < m; j++, n++) at[2 * n] = fctiwz(p[2 * j]), at[2 * n + 1] = fctiwz(p[2 * j + 1]);
    }
    return n;
}

}  // namespace core
