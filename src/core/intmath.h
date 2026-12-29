// 32-bit integer arithmetic as the PowerPC does it: wrapping multiply/add, truncating divide.
// The original traps (crashes) on a divide by zero or INT_MIN / -1; these return 0 instead.
#pragma once
#include <cstdint>

namespace core {

inline int32_t mul(int32_t a, int32_t b) { return int32_t(uint32_t(a) * uint32_t(b)); }
inline int32_t add(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }
inline int32_t div(int32_t a, int32_t b) { return (b == 0 || (a == INT32_MIN && b == -1)) ? 0 : a / b; }
inline int32_t rem(int32_t a, int32_t b) { return (b == 0 || (a == INT32_MIN && b == -1)) ? 0 : a % b; }

// 0x821DD550: integer square root of a 64-bit value (Newton's method); 1 for -1..1
int64_t isqrt(int64_t v);
// 0x821DD680: distance between two points (32-bit differences, 64-bit squares)
int64_t distance(int32_t x0, int32_t y0, int32_t x1, int32_t y1);
// 0x821DD290: a point on a curve from a to b bending towards c, t = 0..256 (64-bit products of
// the values >> 8; the result is >> 8 again, so in 1/256 units like the inputs)
int32_t curve(int32_t a, int32_t b, int32_t c, int32_t t);
// 0x821DD418: do the boxes (x0,y0)-(x1,y1) and (x2,y2)-(x3,y3) overlap (strictly; the signs of
// 32-bit differences, so they wrap)
bool boxes_overlap(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t x3, int32_t y3);
// 0x821DD2D0: do the segments (x0,y0)-(x1,y1) and (x2,y2)-(x3,y3) cross (each one's ends on
// opposite sides of the other, one side counting 0; 32-bit differences, 64-bit products)
bool segments_cross(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t x3, int32_t y3);
// 0x821DD448: is (px,py) inside the triangle (on an edge counts when the first turn is not negative):
// the three turns share a sign (32-bit differences, 64-bit products)
bool point_in_triangle(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t px, int32_t py);
// 0x821DD790: the same question in single floats (in units of 256; the roles of line and ray swap
// when the line is upright). The hit point goes to at (which must be set), and the distance is
// taken from it the original's odd way (the point less the scaled start, times 256).
int32_t ray_hit_f(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t px, int32_t py, int32_t dx, int32_t dy, int32_t* at);
// 0x821DD6A0: where the ray from (px,py) along (dx,dy) (t = 0..256, in 1/256) meets the line through
// (x0,y0)-(x1,y1): the distance to that point, or -1 when parallel or out of reach. "at" (if set)
// gets the point.
int32_t ray_hit(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t px, int32_t py, int32_t dx, int32_t dy, int32_t* at = nullptr);

// 0x8215EC28: (px, py) within radius r of (cx, cy) (64-bit squares)
bool circle_has(int32_t cx, int32_t cy, int32_t r, int32_t px, int32_t py);
// 0x8215F398: where the circle (cx, cy, r) crosses the box's four sides (single floats, 0x8215EA90 per
// side: top, right, bottom, left); up to 8 points into at (x, y pairs). The count.
int32_t circle_box(int32_t cx, int32_t cy, int32_t r, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t* at);
}  // namespace core
