/*
 * Copyright 2026 dalmurii
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 * See the LICENSE file for the full text, including LLVM Exceptions.
 */

typedef float f32;
typedef f32 __attribute__((ext_vector_type(4))) f32x4;
typedef f32 __attribute__((ext_vector_type(3))) f32x3;
typedef f32 __attribute__((ext_vector_type(2))) f32x2;

struct PushData { f32 mx; f32 my; f32 aspect; f32 pad; };

/* ---- helpers ---------------------------------------------------------- */
/* which of the four lanes a horizontal position falls in */
__attribute__((always_inline))
int lane_of(f32 u) {
    if (u < 0.25f) return 0;
    if (u < 0.50f) return 1;
    if (u < 0.75f) return 2;
    return 3;
}

/* the lane's base colour, and its highlighted variant. every branch
 * returns: a carved body with returns is what the loop scaffold is for. */
__attribute__((always_inline))
f32x3 palette(int lane, int hot) {
    if (lane == 0) {
        if (hot) return (f32x3){ 1.00f, 0.62f, 0.56f };
        return (f32x3){ 0.78f, 0.20f, 0.16f };
    }
    if (lane == 1) {
        if (hot) return (f32x3){ 0.62f, 1.00f, 0.72f };
        return (f32x3){ 0.16f, 0.68f, 0.28f };
    }
    if (lane == 2) {
        if (hot) return (f32x3){ 0.64f, 0.78f, 1.00f };
        return (f32x3){ 0.16f, 0.32f, 0.80f };
    }
    if (hot) return (f32x3){ 1.00f, 0.90f, 0.50f };
    return (f32x3){ 0.70f, 0.54f, 0.14f };
}

/* a switch that returns from every arm: the merge is unreachable */
__attribute__((always_inline))
f32 lane_shape(int lane, f32 u) {
    switch (lane) {
    case 0: return u * 4.0f;
    case 1: return (u - 0.25f) * 4.0f;
    case 2: return (u - 0.50f) * 4.0f;
    default: return (u - 0.75f) * 4.0f;
    }
}

inline f32 clamp01(f32 x) {
    if (x < 0.0f) return 0.0f;
    if (x > 1.0f) return 1.0f;
    return x;
}

inline f32 smooth(f32 x) {
    f32 c = clamp01(x);
    return c * c * (3.0f - 2.0f * c);
}

/* squared distance to a segment, the edge included */
inline f32 seg2(f32 px, f32 py, f32 ax, f32 ay, f32 bx, f32 by) {
    f32 vx = bx - ax;
    f32 vy = by - ay;
    f32 wx = px - ax;
    f32 wy = py - ay;
    f32 t = (wx * vx + wy * vy) / (vx * vx + vy * vy);
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    f32 dx = wx - t * vx;
    f32 dy = wy - t * vy;
    return dx * dx + dy * dy;
}

/* apex-up triangle: inside only when inside all three half planes */
inline f32 tri(f32 px, f32 py, f32 cx, f32 cy, f32 r) {
    f32 ax = cx;
    f32 ay = cy - r;
    f32 bx = cx - r * 0.866f;
    f32 by = cy + r * 0.5f;
    f32 qx = cx + r * 0.866f;
    f32 qy = cy + r * 0.5f;
    f32 e = seg2(px, py, ax, ay, bx, by);
    f32 e2 = seg2(px, py, bx, by, qx, qy);
    if (e2 < e) e = e2;
    e2 = seg2(px, py, qx, qy, ax, ay);
    if (e2 < e) e = e2;
    int i0 = (bx - ax) * (py - ay) - (by - ay) * (px - ax) < 0.0f;
    int i1 = (qx - bx) * (py - by) - (qy - by) * (px - bx) < 0.0f;
    int i2 = (ax - qx) * (py - qy) - (ay - qy) * (px - qx) < 0.0f;
    if (i0 && i1 && i2) return -e;
    return e;
}

/* never inlined: FunctionControl says DontInline and the call stays */
__attribute__((noinline))
f32 ring(f32 d, f32 w) {
    f32 a = d / w;
    if (a < 0.0f) a = -a;
    f32 k = 1.0f - a;
    if (k < 0.0f) return 0.0f;
    return k * k;
}

/* a loop with an early return: a fragment may do this, a carved body may
 * not (the inliner refuses a return nested inside a loop). */
inline f32 scan(f32 v, int n) {
    f32 acc = 0.0f;
    for (int i = 0; i < n; i = i + 1) {
        f32 s = v * (f32)(i + 1);
        s = s - __builtin_floorf(s);
        acc = acc <= 2.5f ? acc + s : acc;
    }
    return acc;
}

/* ---- vertex ----------------------------------------------------------- */
__attribute__((annotate("aclspv_execmodel(0)")))
void vs_main(
    __attribute__((annotate("aclspv_storage_class(9)")))
    struct PushData* pc,
    __attribute__((annotate("aclspv_storage_class(1)")))
    __attribute__((annotate("aclspv_bltin(42)")))
    int* in_vertidx,
    __attribute__((annotate("aclspv_storage_class(3)")))
    __attribute__((annotate("aclspv_bltin(0)")))
    f32x4* out_pos,
    __attribute__((annotate("aclspv_location(1)")))
    __attribute__((annotate("aclspv_storage_class(3)")))
    f32x2* out_uv
) {
    int vid = *in_vertidx;
    /* a triangle that covers the screen: two corners far outside */
    if (vid == 0) *out_pos = (f32x4){ -1.0f, -1.0f, 0.0f, 1.0f };
    else if (vid == 1) *out_pos = (f32x4){ 3.0f, -1.0f, 0.0f, 1.0f };
    else *out_pos = (f32x4){ -1.0f, 3.0f, 0.0f, 1.0f };

    /* uv has to read 0..1 across the WINDOW. the covering triangle (two
     * corners at +3, one at -1) spans the NDC square, and each vertex's
     * uv advances 2 per NDC 4, so a window point at fraction f lands on
     * uv (f, f). (0,0) is one corner and (1,1) its opposite. */
    if (vid == 0) *out_uv = (f32x2){ 0.0f, 0.0f };
    else if (vid == 1) *out_uv = (f32x2){ 2.0f, 0.0f };
    else *out_uv = (f32x2){ 0.0f, 2.0f };

    /* keeps the push constant live in the vertex stage */
    if (pc->aspect < 0.0f) *out_uv = (f32x2){ -1.0f, -1.0f };
}

/* ---- fragment --------------------------------------------------------- */
__attribute__((annotate("aclspv_execmode0(7)")))
__attribute__((annotate("aclspv_execmodel(4)")))
void fs_main(
    __attribute__((annotate("aclspv_storage_class(9)")))
    struct PushData* pc,
    __attribute__((annotate("aclspv_location(1)")))
    __attribute__((annotate("aclspv_storage_class(1)")))
    f32x2* in_uv,
    __attribute__((annotate("aclspv_location(0)")))
    __attribute__((annotate("aclspv_storage_class(3)")))
    f32x4* out_color
) {
    f32x2 uv = *in_uv;
    f32 u = uv[0];
    f32 v = uv[1];

    int lane = lane_of(u);

    /* the triangle sits in the lane the pointer is in */
    int hl = lane_of(pc->mx * 0.5f + 0.5f);

    f32 cx = 1.0f / 8.0f + (f32)hl * 0.25f;
    f32 cy = 0.5f;
    f32 r = 0.13f;
    f32 d = tri(u, v, cx, cy, r);
    int inside = d < 0.0f;

    /* body: palette colour, brighter toward the middle */
    f32 shade = smooth((d + r) / (r * 2.0f));
    f32x3 c = palette(lane, inside ? 1 : 0);
    f32 x = c[0] * (0.30f + 0.70f * shade);
    f32 y = c[1] * (0.30f + 0.70f * shade);
    f32 z = c[2] * (0.30f + 0.70f * shade);

    /* a hard bright outline on the triangle's boundary */
    f32 ad = d < 0.0f ? -d : d;
    f32 edge = ring(ad - 0.004f, 0.0030f);
    c = (f32x3){ x + edge, y + edge, z + edge };

    /* background: banded stripes per lane, darker far from the triangle */
    f32 lm = lane_shape(lane, u);
    f32 bands = scan(lm * 1.5f + v * 2.0f, 4);
    f32 gk = 0.55f + 0.45f * (bands * 0.25f);
    if (!inside) {
        c = (f32x3){ c[0] * gk, c[1] * gk, c[2] * gk };
    }

    /* pointer spotlight, in window space (uv reads 0..1 now) */
    f32 mxu = pc->mx * 0.5f + 0.5f;
    f32 myu = pc->my * 0.5f + 0.5f;
    f32 dx = u - mxu;
    f32 dy = (v - myu) * pc->aspect;
    f32 spot = ring(dx * dx + dy * dy, 0.010f);

    c = (f32x3){
        clamp01(c[0] + spot * 0.55f),
        clamp01(c[1] + spot * 0.55f),
        clamp01(c[2] + spot * 0.55f)
    };

    *out_color = (f32x4){ c[0], c[1], c[2], 1.0f };
}
