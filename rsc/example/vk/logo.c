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

/**
 * @file logo.c
 *
 * the aclspv "essential" logo, reproduced from `bitmap.svg` in the svg's own
 * 512x512 user space. nothing is parsed at run time: every flat region is a
 * convex polygon (a set of normalised half-planes traced straight off the
 * svg's `points`), the one gradient fill is the svg's linear gradient, and
 * every glyph of the `#aclspv` script is the svg's pen outline sampled into a
 * poly-line and stroked with a half-width. the svg's halftone field is a
 * diamond lattice whose white ink grows toward one corner.
 *
 * one module carries both entry points (`vs_main`, `fs_main`), so a host
 * compiles `rsc/example/vk/logo.c` once and binds the two entry names:
 *
 *   - `example/vk-glfw/render-logo.c`  draws it into a window.
 *   - `example/vk/raw-logo.c`          renders it and writes a raw `.rgba`.
 *
 * the fragment stage maps each pixel into the 512x512 svg box and paints in
 * the svg's back-to-front order:
 *
 *   1. the halftone field (black, with white diamond dots that grow);
 *   2. group `g94`: the violet band `#8686bf`, the light-violet `#afafde`,
 *      the dark bottom strip `#353564`, the gradient wedge `#4d4d9f ->
 *      transparent`, and the light slab `#e9e9ff`;
 *   3. the `#aclspv` handwriting in black;
 *   4. group `g103`: the top chip (`#e9e9ff`, `#353564`, `#4d4d9f`,
 *      `#d7d7ff`, `#8686bf`).
 *
 * coverage of every polygon and every glyph is anti-aliased with `smoothstep`
 * across a band one pixel wide, taken from `fwidth`.
 */

#include <aclspv-dev/decor.h>
#include <aclspv-dev/execmode.h>
#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/flt.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/vec.h>

typedef __vec(f32, 4) f32x4;
typedef __vec(f32, 2) f32x2;
typedef __vec(f32, 3) f32x3;

/* ── math helpers (no bodies: each lowers in place) ──────────────────────── */

static f32 s_min(f32 a, f32 b) { return __builtin_fminf(a, b); }
static f32 s_max(f32 a, f32 b) { return __builtin_fmaxf(a, b); }
static f32 s_abs(f32 a) { return __builtin_elementwise_abs(a); }
static f32 s_sqrt(f32 a) { return __builtin_elementwise_sqrt(a); }
static f32 s_clamp01(f32 a) { return s_min(s_max(a, 0.0f), 1.0f); }
static f32 s_mix(f32 a, f32 b, f32 t) { return a + (b - a) * t; }

/** GLSL.std.450 SmoothStep: the anti-aliasing ramp. */
static f32 s_smoothstep(f32 e0, f32 e1, f32 x) {
	return __builtin_spirv_smoothstep(e0, e1, x);
}

/** the screen-space footprint of one svg unit, used as the aa band. */
static f32 s_aa_width(f32 c_px) {
	return s_max(__builtin_spirv_fwidth(c_px), 1.0e-5f);
}

/* ── signed distance functions ───────────────────────────────────────────── */

/** signed distance to the line through (px,py) with the line `a*x + b*y + c`
 * normalised (a*a+b*b == 1). negative on the side (a,b) points to. */
static f32 s_halfplane(f32 a, f32 b, f32 c, f32 px, f32 py) {
	return a * px + b * py + c;
}

/** signed distance to a convex polygon as up to six normalised half-planes.
 * `n` says how many are live; each plane is three scalars (a,b,c) with
 * a*x+b*y+c <= 0 inside. the value is the LARGEST half-plane value: <= 0
 * inside, magnitude = distance to the nearest edge. */
static f32 s_poly_sdf(
	int n,
	f32 a0, f32 b0, f32 c0,
	f32 a1, f32 b1, f32 c1,
	f32 a2, f32 b2, f32 c2,
	f32 a3, f32 b3, f32 c3,
	f32 a4, f32 b4, f32 c4,
	f32 a5, f32 b5, f32 c5,
	f32 px, f32 py
) {
	f32 c_mx = -1.0e30f;
	if(n > 0) c_mx = s_max(c_mx, s_halfplane(a0, b0, c0, px, py));
	if(n > 1) c_mx = s_max(c_mx, s_halfplane(a1, b1, c1, px, py));
	if(n > 2) c_mx = s_max(c_mx, s_halfplane(a2, b2, c2, px, py));
	if(n > 3) c_mx = s_max(c_mx, s_halfplane(a3, b3, c3, px, py));
	if(n > 4) c_mx = s_max(c_mx, s_halfplane(a4, b4, c4, px, py));
	if(n > 5) c_mx = s_max(c_mx, s_halfplane(a5, b5, c5, px, py));
	return c_mx;
}

/** signed distance to one segment (a -> b). */
static f32 s_seg_sdf(f32 ax, f32 ay, f32 bx, f32 by, f32 px, f32 py) {
	f32 c_ex = bx - ax;
	f32 c_ey = by - ay;
	f32 c_vx = px - ax;
	f32 c_vy = py - ay;
	f32 c_len2 = c_ex * c_ex + c_ey * c_ey;
	f32 c_t = c_len2 > 0.0f ? (c_vx * c_ex + c_vy * c_ey) / c_len2 : 0.0f;
	c_t = s_min(s_max(c_t, 0.0f), 1.0f);
	f32 c_dx = -__builtin_fmaf(c_ex, c_t, -c_vx);
	f32 c_dy = c_vy - c_ey * c_t;
	return s_sqrt(c_dx * c_dx + c_dy * c_dy);
}

/** fold one segment into a running minimum. */
static f32 s_chain(f32 c_dmin, f32 c_ax, f32 c_ay, f32 c_bx, f32 c_by, f32 c_px, f32 c_py) {
	return s_min(c_dmin, s_seg_sdf(c_ax, c_ay, c_bx, c_by, c_px, c_py));
}

/** one stroke: subtract the half width. */
static f32 s_stroke(f32 c_d, f32 c_hw) { return c_d - c_hw; }

/* ── the halftone field ──────────────────────────────────────────────────── */

/**
 * the svg's `shading29` pattern: white diamond lozenges (holes in the black
 * ink) on a ~12.7 x 9.34 unit cell. each lozenge is the full cell height and
 * its WIDTH grows with x (~0.059 units/unit), so the field reads as sub-pixel
 * dots near the left edge that widen into solid vertical white stripes before
 * the tile repeats ~304 units later. the svg's `patternTransform` offset is
 * baked into the two phase anchors, taken straight off the reference render.
 *
 * @return 1.0 where the field is WHITE, 0.0 where it is BLACK.
 */
static f32 s_halftone(f32 px, f32 py) {
	const f32 PX = 12.7f;      /* column pitch */
	const f32 PY = 9.3364f;    /* pattern height */
	const f32 TILE = 304.5338f; /* growth sweep, then the dots reset */
	const f32 PHY = 4.06f;     /* y of a cell top (diamond pinch) */
	f32 c_iyp = __builtin_floorf((py - PHY) / PY);
	f32 c_fyp = (py - PHY) / PY - c_iyp;
	f32 c_ix = __builtin_floorf(px / PX);
	f32 c_fx = px / PX - c_ix;
	/* distance into the tile; the dot diameter grows ~0.059 units/unit */
	f32 c_xt = px - __builtin_floorf((px - 17.3f) / TILE) * TILE;
	f32 c_diam = 0.059f * (c_xt - 17.3f) + 0.32f;
	f32 c_hw = s_max(c_diam * 0.5f / PX, 2.0e-3f);
	f32 c_d = s_abs(c_fx - 0.5f) / c_hw + s_abs(c_fyp - 0.5f) / 0.5f;
	return c_d < 1.0f ? 1.0f : 0.0f;
}

/* ── colour compositing ──────────────────────────────────────────────────── */

/** a flat colour as an `f32x3` (srgb, 0..1). */
static f32x3 s_rgb(f32 r, f32 g, f32 b) {
	f32x3 c_col;
	c_col[0] = r; c_col[1] = g; c_col[2] = b;
	return c_col;
}

/** composite `c_col` over `c_dst` by `c_a` (coverage); returns the result. */
static f32x3 s_over(f32x3 c_dst, f32x3 c_col, f32 c_a) {
	f32x3 c_r;
	c_r[0] = s_mix(c_dst[0], c_col[0], c_a);
	c_r[1] = s_mix(c_dst[1], c_col[1], c_a);
	c_r[2] = s_mix(c_dst[2], c_col[2], c_a);
	return c_r;
}

/** paint where `c_d <= 0` over `c_dst`, anti-aliased across `c_w` units. */
static f32x3 s_paint_sdf(f32x3 c_dst, f32 c_d, f32x3 c_col, f32 c_w) {
	f32 c_cov = s_smoothstep(c_w, -c_w, c_d);
	return s_over(c_dst, c_col, c_cov);
}


/** the `#aclspv` script, traced from `bitmap.svg`'s glyph outlines and
 * stroked with a half-width that reads as the bold pen. the outline is
 * folded into a running minimum of segment distances. */
static f32 s_script_cov(f32 px, f32 py) {
	f32 c_cov = 0.0f;
	{
		f32 c_d = 1.0e30f;
		_Bool c_par = 0;
		c_d = s_chain(c_d, 122.63f,280.84f, 121.37f,284.44f, px,py);
		if ((280.84f - py) * (284.44f - py) < 0.0f) {
			f32 c_x = 122.63f + (py - 280.84f) * (121.37f - 122.63f) / (284.44f - 280.84f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 121.37f,284.44f, 120.12f,288.04f, px,py);
		if ((284.44f - py) * (288.04f - py) < 0.0f) {
			f32 c_x = 121.37f + (py - 284.44f) * (120.12f - 121.37f) / (288.04f - 284.44f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 120.12f,288.04f, 118.89f,291.65f, px,py);
		if ((288.04f - py) * (291.65f - py) < 0.0f) {
			f32 c_x = 120.12f + (py - 288.04f) * (118.89f - 120.12f) / (291.65f - 288.04f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 118.89f,291.65f, 117.69f,295.27f, px,py);
		if ((291.65f - py) * (295.27f - py) < 0.0f) {
			f32 c_x = 118.89f + (py - 291.65f) * (117.69f - 118.89f) / (295.27f - 291.65f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 117.69f,295.27f, 116.57f,298.82f, px,py);
		if ((295.27f - py) * (298.82f - py) < 0.0f) {
			f32 c_x = 117.69f + (py - 295.27f) * (116.57f - 117.69f) / (298.82f - 295.27f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 116.57f,298.82f, 115.46f,302.37f, px,py);
		if ((298.82f - py) * (302.37f - py) < 0.0f) {
			f32 c_x = 116.57f + (py - 298.82f) * (115.46f - 116.57f) / (302.37f - 298.82f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 115.46f,302.37f, 114.34f,305.92f, px,py);
		if ((302.37f - py) * (305.92f - py) < 0.0f) {
			f32 c_x = 115.46f + (py - 302.37f) * (114.34f - 115.46f) / (305.92f - 302.37f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 114.34f,305.92f, 113.17f,309.46f, px,py);
		if ((305.92f - py) * (309.46f - py) < 0.0f) {
			f32 c_x = 114.34f + (py - 305.92f) * (113.17f - 114.34f) / (309.46f - 305.92f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 113.17f,309.46f, 111.60f,313.98f, px,py);
		if ((309.46f - py) * (313.98f - py) < 0.0f) {
			f32 c_x = 113.17f + (py - 309.46f) * (111.60f - 113.17f) / (313.98f - 309.46f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 111.60f,313.98f, 109.98f,318.49f, px,py);
		if ((313.98f - py) * (318.49f - py) < 0.0f) {
			f32 c_x = 111.60f + (py - 313.98f) * (109.98f - 111.60f) / (318.49f - 313.98f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 109.98f,318.49f, 108.34f,322.99f, px,py);
		if ((318.49f - py) * (322.99f - py) < 0.0f) {
			f32 c_x = 109.98f + (py - 318.49f) * (108.34f - 109.98f) / (322.99f - 318.49f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 108.34f,322.99f, 106.66f,327.48f, px,py);
		if ((322.99f - py) * (327.48f - py) < 0.0f) {
			f32 c_x = 108.34f + (py - 322.99f) * (106.66f - 108.34f) / (327.48f - 322.99f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 106.66f,327.48f, 104.79f,332.35f, px,py);
		if ((327.48f - py) * (332.35f - py) < 0.0f) {
			f32 c_x = 106.66f + (py - 327.48f) * (104.79f - 106.66f) / (332.35f - 327.48f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 104.79f,332.35f, 102.89f,337.21f, px,py);
		if ((332.35f - py) * (337.21f - py) < 0.0f) {
			f32 c_x = 104.79f + (py - 332.35f) * (102.89f - 104.79f) / (337.21f - 332.35f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 102.89f,337.21f, 100.97f,342.06f, px,py);
		if ((337.21f - py) * (342.06f - py) < 0.0f) {
			f32 c_x = 102.89f + (py - 337.21f) * (100.97f - 102.89f) / (342.06f - 337.21f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 100.97f,342.06f, 99.06f,346.92f, px,py);
		if ((342.06f - py) * (346.92f - py) < 0.0f) {
			f32 c_x = 100.97f + (py - 342.06f) * (99.06f - 100.97f) / (346.92f - 342.06f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 99.06f,346.92f, 94.14f,359.30f, px,py);
		if ((346.92f - py) * (359.30f - py) < 0.0f) {
			f32 c_x = 99.06f + (py - 346.92f) * (94.14f - 99.06f) / (359.30f - 346.92f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 94.14f,359.30f, 89.25f,371.70f, px,py);
		if ((359.30f - py) * (371.70f - py) < 0.0f) {
			f32 c_x = 94.14f + (py - 359.30f) * (89.25f - 94.14f) / (371.70f - 359.30f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 89.25f,371.70f, 84.39f,384.11f, px,py);
		if ((371.70f - py) * (384.11f - py) < 0.0f) {
			f32 c_x = 89.25f + (py - 371.70f) * (84.39f - 89.25f) / (384.11f - 371.70f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 84.39f,384.11f, 79.56f,396.54f, px,py);
		if ((384.11f - py) * (396.54f - py) < 0.0f) {
			f32 c_x = 84.39f + (py - 384.11f) * (79.56f - 84.39f) / (396.54f - 384.11f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 79.56f,396.54f, 78.52f,399.22f, px,py);
		if ((396.54f - py) * (399.22f - py) < 0.0f) {
			f32 c_x = 79.56f + (py - 396.54f) * (78.52f - 79.56f) / (399.22f - 396.54f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 78.52f,399.22f, 77.48f,401.91f, px,py);
		if ((399.22f - py) * (401.91f - py) < 0.0f) {
			f32 c_x = 78.52f + (py - 399.22f) * (77.48f - 78.52f) / (401.91f - 399.22f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 77.48f,401.91f, 76.44f,404.60f, px,py);
		if ((401.91f - py) * (404.60f - py) < 0.0f) {
			f32 c_x = 77.48f + (py - 401.91f) * (76.44f - 77.48f) / (404.60f - 401.91f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 76.44f,404.60f, 75.40f,407.28f, px,py);
		if ((404.60f - py) * (407.28f - py) < 0.0f) {
			f32 c_x = 76.44f + (py - 404.60f) * (75.40f - 76.44f) / (407.28f - 404.60f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 75.40f,407.28f, 74.65f,409.24f, px,py);
		if ((407.28f - py) * (409.24f - py) < 0.0f) {
			f32 c_x = 75.40f + (py - 407.28f) * (74.65f - 75.40f) / (409.24f - 407.28f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 74.65f,409.24f, 73.90f,411.21f, px,py);
		if ((409.24f - py) * (411.21f - py) < 0.0f) {
			f32 c_x = 74.65f + (py - 409.24f) * (73.90f - 74.65f) / (411.21f - 409.24f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 73.90f,411.21f, 73.14f,413.17f, px,py);
		if ((411.21f - py) * (413.17f - py) < 0.0f) {
			f32 c_x = 73.90f + (py - 411.21f) * (73.14f - 73.90f) / (413.17f - 411.21f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 73.14f,413.17f, 72.36f,415.12f, px,py);
		if ((413.17f - py) * (415.12f - py) < 0.0f) {
			f32 c_x = 73.14f + (py - 413.17f) * (72.36f - 73.14f) / (415.12f - 413.17f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 72.36f,415.12f, 71.84f,416.39f, px,py);
		if ((415.12f - py) * (416.39f - py) < 0.0f) {
			f32 c_x = 72.36f + (py - 415.12f) * (71.84f - 72.36f) / (416.39f - 415.12f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 71.84f,416.39f, 71.29f,417.64f, px,py);
		if ((416.39f - py) * (417.64f - py) < 0.0f) {
			f32 c_x = 71.84f + (py - 416.39f) * (71.29f - 71.84f) / (417.64f - 416.39f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 71.29f,417.64f, 70.74f,418.89f, px,py);
		if ((417.64f - py) * (418.89f - py) < 0.0f) {
			f32 c_x = 71.29f + (py - 417.64f) * (70.74f - 71.29f) / (418.89f - 417.64f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 70.74f,418.89f, 70.19f,420.14f, px,py);
		if ((418.89f - py) * (420.14f - py) < 0.0f) {
			f32 c_x = 70.74f + (py - 418.89f) * (70.19f - 70.74f) / (420.14f - 418.89f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 70.19f,420.14f, 71.81f,421.02f, px,py);
		if ((420.14f - py) * (421.02f - py) < 0.0f) {
			f32 c_x = 70.19f + (py - 420.14f) * (71.81f - 70.19f) / (421.02f - 420.14f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 71.81f,421.02f, 75.38f,422.95f, px,py);
		if ((421.02f - py) * (422.95f - py) < 0.0f) {
			f32 c_x = 71.81f + (py - 421.02f) * (75.38f - 71.81f) / (422.95f - 421.02f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 75.38f,422.95f, 78.95f,424.89f, px,py);
		if ((422.95f - py) * (424.89f - py) < 0.0f) {
			f32 c_x = 75.38f + (py - 422.95f) * (78.95f - 75.38f) / (424.89f - 422.95f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 78.95f,424.89f, 80.57f,425.77f, px,py);
		if ((424.89f - py) * (425.77f - py) < 0.0f) {
			f32 c_x = 78.95f + (py - 424.89f) * (80.57f - 78.95f) / (425.77f - 424.89f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 80.57f,425.77f, 80.72f,424.31f, px,py);
		if ((425.77f - py) * (424.31f - py) < 0.0f) {
			f32 c_x = 80.57f + (py - 425.77f) * (80.72f - 80.57f) / (424.31f - 425.77f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 80.72f,424.31f, 80.86f,422.84f, px,py);
		if ((424.31f - py) * (422.84f - py) < 0.0f) {
			f32 c_x = 80.72f + (py - 424.31f) * (80.86f - 80.72f) / (422.84f - 424.31f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 80.86f,422.84f, 81.02f,421.38f, px,py);
		if ((422.84f - py) * (421.38f - py) < 0.0f) {
			f32 c_x = 80.86f + (py - 422.84f) * (81.02f - 80.86f) / (421.38f - 422.84f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 81.02f,421.38f, 81.20f,419.93f, px,py);
		if ((421.38f - py) * (419.93f - py) < 0.0f) {
			f32 c_x = 81.02f + (py - 421.38f) * (81.20f - 81.02f) / (419.93f - 421.38f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 81.20f,419.93f, 82.63f,411.05f, px,py);
		if ((419.93f - py) * (411.05f - py) < 0.0f) {
			f32 c_x = 81.20f + (py - 419.93f) * (82.63f - 81.20f) / (411.05f - 419.93f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 82.63f,411.05f, 84.39f,402.20f, px,py);
		if ((411.05f - py) * (402.20f - py) < 0.0f) {
			f32 c_x = 82.63f + (py - 411.05f) * (84.39f - 82.63f) / (402.20f - 411.05f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 84.39f,402.20f, 86.46f,393.42f, px,py);
		if ((402.20f - py) * (393.42f - py) < 0.0f) {
			f32 c_x = 84.39f + (py - 402.20f) * (86.46f - 84.39f) / (393.42f - 402.20f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 86.46f,393.42f, 88.81f,384.75f, px,py);
		if ((393.42f - py) * (384.75f - py) < 0.0f) {
			f32 c_x = 86.46f + (py - 393.42f) * (88.81f - 86.46f) / (384.75f - 393.42f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 88.81f,384.75f, 90.09f,380.37f, px,py);
		if ((384.75f - py) * (380.37f - py) < 0.0f) {
			f32 c_x = 88.81f + (py - 384.75f) * (90.09f - 88.81f) / (380.37f - 384.75f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 90.09f,380.37f, 91.42f,376.00f, px,py);
		if ((380.37f - py) * (376.00f - py) < 0.0f) {
			f32 c_x = 90.09f + (py - 380.37f) * (91.42f - 90.09f) / (376.00f - 380.37f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 91.42f,376.00f, 92.82f,371.65f, px,py);
		if ((376.00f - py) * (371.65f - py) < 0.0f) {
			f32 c_x = 91.42f + (py - 376.00f) * (92.82f - 91.42f) / (371.65f - 376.00f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 92.82f,371.65f, 94.28f,367.33f, px,py);
		if ((371.65f - py) * (367.33f - py) < 0.0f) {
			f32 c_x = 92.82f + (py - 371.65f) * (94.28f - 92.82f) / (367.33f - 371.65f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 94.28f,367.33f, 96.02f,362.54f, px,py);
		if ((367.33f - py) * (362.54f - py) < 0.0f) {
			f32 c_x = 94.28f + (py - 367.33f) * (96.02f - 94.28f) / (362.54f - 367.33f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 96.02f,362.54f, 97.84f,357.79f, px,py);
		if ((362.54f - py) * (357.79f - py) < 0.0f) {
			f32 c_x = 96.02f + (py - 362.54f) * (97.84f - 96.02f) / (357.79f - 362.54f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 97.84f,357.79f, 99.70f,353.05f, px,py);
		if ((357.79f - py) * (353.05f - py) < 0.0f) {
			f32 c_x = 97.84f + (py - 357.79f) * (99.70f - 97.84f) / (353.05f - 357.79f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 99.70f,353.05f, 101.54f,348.30f, px,py);
		if ((353.05f - py) * (348.30f - py) < 0.0f) {
			f32 c_x = 99.70f + (py - 353.05f) * (101.54f - 99.70f) / (348.30f - 353.05f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 101.54f,348.30f, 103.65f,343.57f, px,py);
		if ((348.30f - py) * (343.57f - py) < 0.0f) {
			f32 c_x = 101.54f + (py - 348.30f) * (103.65f - 101.54f) / (343.57f - 348.30f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 103.65f,343.57f, 105.74f,338.82f, px,py);
		if ((343.57f - py) * (338.82f - py) < 0.0f) {
			f32 c_x = 103.65f + (py - 343.57f) * (105.74f - 103.65f) / (338.82f - 343.57f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 105.74f,338.82f, 107.86f,334.09f, px,py);
		if ((338.82f - py) * (334.09f - py) < 0.0f) {
			f32 c_x = 105.74f + (py - 338.82f) * (107.86f - 105.74f) / (334.09f - 338.82f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 107.86f,334.09f, 110.06f,329.40f, px,py);
		if ((334.09f - py) * (329.40f - py) < 0.0f) {
			f32 c_x = 107.86f + (py - 334.09f) * (110.06f - 107.86f) / (329.40f - 334.09f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 110.06f,329.40f, 114.21f,321.08f, px,py);
		if ((329.40f - py) * (321.08f - py) < 0.0f) {
			f32 c_x = 110.06f + (py - 329.40f) * (114.21f - 110.06f) / (321.08f - 329.40f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 114.21f,321.08f, 117.87f,314.31f, px,py);
		if ((321.08f - py) * (314.31f - py) < 0.0f) {
			f32 c_x = 114.21f + (py - 321.08f) * (117.87f - 114.21f) / (314.31f - 321.08f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 117.87f,314.31f, 121.73f,307.80f, px,py);
		if ((314.31f - py) * (307.80f - py) < 0.0f) {
			f32 c_x = 117.87f + (py - 314.31f) * (121.73f - 117.87f) / (307.80f - 314.31f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 121.73f,307.80f, 126.47f,300.26f, px,py);
		if ((307.80f - py) * (300.26f - py) < 0.0f) {
			f32 c_x = 121.73f + (py - 307.80f) * (126.47f - 121.73f) / (300.26f - 307.80f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 126.47f,300.26f, 127.61f,298.47f, px,py);
		if ((300.26f - py) * (298.47f - py) < 0.0f) {
			f32 c_x = 126.47f + (py - 300.26f) * (127.61f - 126.47f) / (298.47f - 300.26f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 127.61f,298.47f, 128.78f,296.70f, px,py);
		if ((298.47f - py) * (296.70f - py) < 0.0f) {
			f32 c_x = 127.61f + (py - 298.47f) * (128.78f - 127.61f) / (296.70f - 298.47f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 128.78f,296.70f, 129.98f,294.94f, px,py);
		if ((296.70f - py) * (294.94f - py) < 0.0f) {
			f32 c_x = 128.78f + (py - 296.70f) * (129.98f - 128.78f) / (294.94f - 296.70f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 129.98f,294.94f, 131.20f,293.21f, px,py);
		if ((294.94f - py) * (293.21f - py) < 0.0f) {
			f32 c_x = 129.98f + (py - 294.94f) * (131.20f - 129.98f) / (293.21f - 294.94f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 131.20f,293.21f, 132.25f,291.83f, px,py);
		if ((293.21f - py) * (291.83f - py) < 0.0f) {
			f32 c_x = 131.20f + (py - 293.21f) * (132.25f - 131.20f) / (291.83f - 293.21f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 132.25f,291.83f, 133.30f,290.57f, px,py);
		if ((291.83f - py) * (290.57f - py) < 0.0f) {
			f32 c_x = 132.25f + (py - 291.83f) * (133.30f - 132.25f) / (290.57f - 291.83f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 133.30f,290.57f, 134.37f,289.36f, px,py);
		if ((290.57f - py) * (289.36f - py) < 0.0f) {
			f32 c_x = 133.30f + (py - 290.57f) * (134.37f - 133.30f) / (289.36f - 290.57f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 134.37f,289.36f, 135.49f,288.12f, px,py);
		if ((289.36f - py) * (288.12f - py) < 0.0f) {
			f32 c_x = 134.37f + (py - 289.36f) * (135.49f - 134.37f) / (288.12f - 289.36f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 135.49f,288.12f, 122.63f,280.84f, px,py);
		if ((288.12f - py) * (280.84f - py) < 0.0f) {
			f32 c_x = 135.49f + (py - 288.12f) * (122.63f - 135.49f) / (280.84f - 288.12f);
			if (px < c_x) c_par = !c_par;
		}
		f32 c_sd;
		if (c_par) { c_sd = -c_d; } else { c_sd = c_d; }
		f32 c_w = s_max(__builtin_spirv_fwidth(px), 1.0e-5f);
		c_cov = s_max(c_cov, s_smoothstep(c_w, -c_w, c_sd));
	}
	{
		f32 c_d = 1.0e30f;
		_Bool c_par = 0;
		c_d = s_chain(c_d, 136.08f,300.27f, 135.97f,301.34f, px,py);
		if ((300.27f - py) * (301.34f - py) < 0.0f) {
			f32 c_x = 136.08f + (py - 300.27f) * (135.97f - 136.08f) / (301.34f - 300.27f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 135.97f,301.34f, 135.86f,302.40f, px,py);
		if ((301.34f - py) * (302.40f - py) < 0.0f) {
			f32 c_x = 135.97f + (py - 301.34f) * (135.86f - 135.97f) / (302.40f - 301.34f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 135.86f,302.40f, 135.75f,303.47f, px,py);
		if ((302.40f - py) * (303.47f - py) < 0.0f) {
			f32 c_x = 135.86f + (py - 302.40f) * (135.75f - 135.86f) / (303.47f - 302.40f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 135.75f,303.47f, 135.60f,304.53f, px,py);
		if ((303.47f - py) * (304.53f - py) < 0.0f) {
			f32 c_x = 135.75f + (py - 303.47f) * (135.60f - 135.75f) / (304.53f - 303.47f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 135.60f,304.53f, 134.62f,309.98f, px,py);
		if ((304.53f - py) * (309.98f - py) < 0.0f) {
			f32 c_x = 135.60f + (py - 304.53f) * (134.62f - 135.60f) / (309.98f - 304.53f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 134.62f,309.98f, 133.27f,316.87f, px,py);
		if ((309.98f - py) * (316.87f - py) < 0.0f) {
			f32 c_x = 134.62f + (py - 309.98f) * (133.27f - 134.62f) / (316.87f - 309.98f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 133.27f,316.87f, 131.92f,323.44f, px,py);
		if ((316.87f - py) * (323.44f - py) < 0.0f) {
			f32 c_x = 133.27f + (py - 316.87f) * (131.92f - 133.27f) / (323.44f - 316.87f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 131.92f,323.44f, 130.92f,327.94f, px,py);
		if ((323.44f - py) * (327.94f - py) < 0.0f) {
			f32 c_x = 131.92f + (py - 323.44f) * (130.92f - 131.92f) / (327.94f - 323.44f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 130.92f,327.94f, 128.69f,336.70f, px,py);
		if ((327.94f - py) * (336.70f - py) < 0.0f) {
			f32 c_x = 130.92f + (py - 327.94f) * (128.69f - 130.92f) / (336.70f - 327.94f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 128.69f,336.70f, 126.19f,345.71f, px,py);
		if ((336.70f - py) * (345.71f - py) < 0.0f) {
			f32 c_x = 128.69f + (py - 336.70f) * (126.19f - 128.69f) / (345.71f - 336.70f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 126.19f,345.71f, 123.54f,354.67f, px,py);
		if ((345.71f - py) * (354.67f - py) < 0.0f) {
			f32 c_x = 126.19f + (py - 345.71f) * (123.54f - 126.19f) / (354.67f - 345.71f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 123.54f,354.67f, 120.89f,363.31f, px,py);
		if ((354.67f - py) * (363.31f - py) < 0.0f) {
			f32 c_x = 123.54f + (py - 354.67f) * (120.89f - 123.54f) / (363.31f - 354.67f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 120.89f,363.31f, 119.59f,367.40f, px,py);
		if ((363.31f - py) * (367.40f - py) < 0.0f) {
			f32 c_x = 120.89f + (py - 363.31f) * (119.59f - 120.89f) / (367.40f - 363.31f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 119.59f,367.40f, 118.27f,371.48f, px,py);
		if ((367.40f - py) * (371.48f - py) < 0.0f) {
			f32 c_x = 119.59f + (py - 367.40f) * (118.27f - 119.59f) / (371.48f - 367.40f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 118.27f,371.48f, 116.93f,375.55f, px,py);
		if ((371.48f - py) * (375.55f - py) < 0.0f) {
			f32 c_x = 118.27f + (py - 371.48f) * (116.93f - 118.27f) / (375.55f - 371.48f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 116.93f,375.55f, 115.60f,379.63f, px,py);
		if ((375.55f - py) * (379.63f - py) < 0.0f) {
			f32 c_x = 116.93f + (py - 375.55f) * (115.60f - 116.93f) / (379.63f - 375.55f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 115.60f,379.63f, 112.87f,387.74f, px,py);
		if ((379.63f - py) * (387.74f - py) < 0.0f) {
			f32 c_x = 115.60f + (py - 379.63f) * (112.87f - 115.60f) / (387.74f - 379.63f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 112.87f,387.74f, 110.10f,395.84f, px,py);
		if ((387.74f - py) * (395.84f - py) < 0.0f) {
			f32 c_x = 112.87f + (py - 387.74f) * (110.10f - 112.87f) / (395.84f - 387.74f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 110.10f,395.84f, 107.24f,403.92f, px,py);
		if ((395.84f - py) * (403.92f - py) < 0.0f) {
			f32 c_x = 110.10f + (py - 395.84f) * (107.24f - 110.10f) / (403.92f - 395.84f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 107.24f,403.92f, 104.26f,411.95f, px,py);
		if ((403.92f - py) * (411.95f - py) < 0.0f) {
			f32 c_x = 107.24f + (py - 403.92f) * (104.26f - 107.24f) / (411.95f - 403.92f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 104.26f,411.95f, 103.73f,413.31f, px,py);
		if ((411.95f - py) * (413.31f - py) < 0.0f) {
			f32 c_x = 104.26f + (py - 411.95f) * (103.73f - 104.26f) / (413.31f - 411.95f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 103.73f,413.31f, 103.19f,414.66f, px,py);
		if ((413.31f - py) * (414.66f - py) < 0.0f) {
			f32 c_x = 103.73f + (py - 413.31f) * (103.19f - 103.73f) / (414.66f - 413.31f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 103.19f,414.66f, 102.65f,416.02f, px,py);
		if ((414.66f - py) * (416.02f - py) < 0.0f) {
			f32 c_x = 103.19f + (py - 414.66f) * (102.65f - 103.19f) / (416.02f - 414.66f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 102.65f,416.02f, 102.11f,417.37f, px,py);
		if ((416.02f - py) * (417.37f - py) < 0.0f) {
			f32 c_x = 102.65f + (py - 416.02f) * (102.11f - 102.65f) / (417.37f - 416.02f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 102.11f,417.37f, 103.70f,418.23f, px,py);
		if ((417.37f - py) * (418.23f - py) < 0.0f) {
			f32 c_x = 102.11f + (py - 417.37f) * (103.70f - 102.11f) / (418.23f - 417.37f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 103.70f,418.23f, 107.21f,420.13f, px,py);
		if ((418.23f - py) * (420.13f - py) < 0.0f) {
			f32 c_x = 103.70f + (py - 418.23f) * (107.21f - 103.70f) / (420.13f - 418.23f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 107.21f,420.13f, 110.71f,422.03f, px,py);
		if ((420.13f - py) * (422.03f - py) < 0.0f) {
			f32 c_x = 107.21f + (py - 420.13f) * (110.71f - 107.21f) / (422.03f - 420.13f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 110.71f,422.03f, 112.30f,422.89f, px,py);
		if ((422.03f - py) * (422.89f - py) < 0.0f) {
			f32 c_x = 110.71f + (py - 422.03f) * (112.30f - 110.71f) / (422.89f - 422.03f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 112.30f,422.89f, 112.50f,421.35f, px,py);
		if ((422.89f - py) * (421.35f - py) < 0.0f) {
			f32 c_x = 112.30f + (py - 422.89f) * (112.50f - 112.30f) / (421.35f - 422.89f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 112.50f,421.35f, 112.69f,419.81f, px,py);
		if ((421.35f - py) * (419.81f - py) < 0.0f) {
			f32 c_x = 112.50f + (py - 421.35f) * (112.69f - 112.50f) / (419.81f - 421.35f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 112.69f,419.81f, 112.88f,418.27f, px,py);
		if ((419.81f - py) * (418.27f - py) < 0.0f) {
			f32 c_x = 112.69f + (py - 419.81f) * (112.88f - 112.69f) / (418.27f - 419.81f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 112.88f,418.27f, 113.10f,416.73f, px,py);
		if ((418.27f - py) * (416.73f - py) < 0.0f) {
			f32 c_x = 112.88f + (py - 418.27f) * (113.10f - 112.88f) / (416.73f - 418.27f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 113.10f,416.73f, 114.49f,407.99f, px,py);
		if ((416.73f - py) * (407.99f - py) < 0.0f) {
			f32 c_x = 113.10f + (py - 416.73f) * (114.49f - 113.10f) / (407.99f - 416.73f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 114.49f,407.99f, 116.09f,399.28f, px,py);
		if ((407.99f - py) * (399.28f - py) < 0.0f) {
			f32 c_x = 114.49f + (py - 407.99f) * (116.09f - 114.49f) / (399.28f - 407.99f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 116.09f,399.28f, 117.91f,390.62f, px,py);
		if ((399.28f - py) * (390.62f - py) < 0.0f) {
			f32 c_x = 116.09f + (py - 399.28f) * (117.91f - 116.09f) / (390.62f - 399.28f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 117.91f,390.62f, 119.94f,382.00f, px,py);
		if ((390.62f - py) * (382.00f - py) < 0.0f) {
			f32 c_x = 117.91f + (py - 390.62f) * (119.94f - 117.91f) / (382.00f - 390.62f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 119.94f,382.00f, 121.06f,377.82f, px,py);
		if ((382.00f - py) * (377.82f - py) < 0.0f) {
			f32 c_x = 119.94f + (py - 382.00f) * (121.06f - 119.94f) / (377.82f - 382.00f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 121.06f,377.82f, 122.17f,373.63f, px,py);
		if ((377.82f - py) * (373.63f - py) < 0.0f) {
			f32 c_x = 121.06f + (py - 377.82f) * (122.17f - 121.06f) / (373.63f - 377.82f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 122.17f,373.63f, 123.30f,369.45f, px,py);
		if ((373.63f - py) * (369.45f - py) < 0.0f) {
			f32 c_x = 122.17f + (py - 373.63f) * (123.30f - 122.17f) / (369.45f - 373.63f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 123.30f,369.45f, 124.50f,365.29f, px,py);
		if ((369.45f - py) * (365.29f - py) < 0.0f) {
			f32 c_x = 123.30f + (py - 369.45f) * (124.50f - 123.30f) / (365.29f - 369.45f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 124.50f,365.29f, 127.14f,356.84f, px,py);
		if ((365.29f - py) * (356.84f - py) < 0.0f) {
			f32 c_x = 124.50f + (py - 365.29f) * (127.14f - 124.50f) / (356.84f - 365.29f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 127.14f,356.84f, 130.11f,348.04f, px,py);
		if ((356.84f - py) * (348.04f - py) < 0.0f) {
			f32 c_x = 127.14f + (py - 356.84f) * (130.11f - 127.14f) / (348.04f - 356.84f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 130.11f,348.04f, 133.30f,339.31f, px,py);
		if ((348.04f - py) * (339.31f - py) < 0.0f) {
			f32 c_x = 130.11f + (py - 348.04f) * (133.30f - 130.11f) / (339.31f - 348.04f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 133.30f,339.31f, 136.62f,331.07f, px,py);
		if ((339.31f - py) * (331.07f - py) < 0.0f) {
			f32 c_x = 133.30f + (py - 339.31f) * (136.62f - 133.30f) / (331.07f - 339.31f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 136.62f,331.07f, 138.65f,326.60f, px,py);
		if ((331.07f - py) * (326.60f - py) < 0.0f) {
			f32 c_x = 136.62f + (py - 331.07f) * (138.65f - 136.62f) / (326.60f - 331.07f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 138.65f,326.60f, 141.32f,321.10f, px,py);
		if ((326.60f - py) * (321.10f - py) < 0.0f) {
			f32 c_x = 138.65f + (py - 326.60f) * (141.32f - 138.65f) / (321.10f - 326.60f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 141.32f,321.10f, 144.18f,315.48f, px,py);
		if ((321.10f - py) * (315.48f - py) < 0.0f) {
			f32 c_x = 141.32f + (py - 321.10f) * (144.18f - 141.32f) / (315.48f - 321.10f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 144.18f,315.48f, 146.76f,310.68f, px,py);
		if ((315.48f - py) * (310.68f - py) < 0.0f) {
			f32 c_x = 144.18f + (py - 315.48f) * (146.76f - 144.18f) / (310.68f - 315.48f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 146.76f,310.68f, 147.26f,309.83f, px,py);
		if ((310.68f - py) * (309.83f - py) < 0.0f) {
			f32 c_x = 146.76f + (py - 310.68f) * (147.26f - 146.76f) / (309.83f - 310.68f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 147.26f,309.83f, 147.79f,308.98f, px,py);
		if ((309.83f - py) * (308.98f - py) < 0.0f) {
			f32 c_x = 147.26f + (py - 309.83f) * (147.79f - 147.26f) / (308.98f - 309.83f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 147.79f,308.98f, 148.33f,308.15f, px,py);
		if ((308.98f - py) * (308.15f - py) < 0.0f) {
			f32 c_x = 147.79f + (py - 308.98f) * (148.33f - 147.79f) / (308.15f - 308.98f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 148.33f,308.15f, 148.87f,307.31f, px,py);
		if ((308.15f - py) * (307.31f - py) < 0.0f) {
			f32 c_x = 148.33f + (py - 308.15f) * (148.87f - 148.33f) / (307.31f - 308.15f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 148.87f,307.31f, 136.08f,300.27f, px,py);
		if ((307.31f - py) * (300.27f - py) < 0.0f) {
			f32 c_x = 148.87f + (py - 307.31f) * (136.08f - 148.87f) / (300.27f - 307.31f);
			if (px < c_x) c_par = !c_par;
		}
		f32 c_sd;
		if (c_par) { c_sd = -c_d; } else { c_sd = c_d; }
		f32 c_w = s_max(__builtin_spirv_fwidth(px), 1.0e-5f);
		c_cov = s_max(c_cov, s_smoothstep(c_w, -c_w, c_sd));
	}
	{
		f32 c_d = 1.0e30f;
		_Bool c_par = 0;
		c_d = s_chain(c_d, 70.16f,364.87f, 77.37f,361.72f, px,py);
		if ((364.87f - py) * (361.72f - py) < 0.0f) {
			f32 c_x = 70.16f + (py - 364.87f) * (77.37f - 70.16f) / (361.72f - 364.87f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 77.37f,361.72f, 84.66f,358.79f, px,py);
		if ((361.72f - py) * (358.79f - py) < 0.0f) {
			f32 c_x = 77.37f + (py - 361.72f) * (84.66f - 77.37f) / (358.79f - 361.72f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 84.66f,358.79f, 92.05f,356.11f, px,py);
		if ((358.79f - py) * (356.11f - py) < 0.0f) {
			f32 c_x = 84.66f + (py - 358.79f) * (92.05f - 84.66f) / (356.11f - 358.79f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 92.05f,356.11f, 99.54f,353.71f, px,py);
		if ((356.11f - py) * (353.71f - py) < 0.0f) {
			f32 c_x = 92.05f + (py - 356.11f) * (99.54f - 92.05f) / (353.71f - 356.11f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 99.54f,353.71f, 106.11f,351.86f, px,py);
		if ((353.71f - py) * (351.86f - py) < 0.0f) {
			f32 c_x = 99.54f + (py - 353.71f) * (106.11f - 99.54f) / (351.86f - 353.71f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 106.11f,351.86f, 111.70f,350.47f, px,py);
		if ((351.86f - py) * (350.47f - py) < 0.0f) {
			f32 c_x = 106.11f + (py - 351.86f) * (111.70f - 106.11f) / (350.47f - 351.86f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 111.70f,350.47f, 117.30f,349.23f, px,py);
		if ((350.47f - py) * (349.23f - py) < 0.0f) {
			f32 c_x = 111.70f + (py - 350.47f) * (117.30f - 111.70f) / (349.23f - 350.47f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 117.30f,349.23f, 123.90f,347.81f, px,py);
		if ((349.23f - py) * (347.81f - py) < 0.0f) {
			f32 c_x = 117.30f + (py - 349.23f) * (123.90f - 117.30f) / (347.81f - 349.23f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 123.90f,347.81f, 130.36f,346.63f, px,py);
		if ((347.81f - py) * (346.63f - py) < 0.0f) {
			f32 c_x = 123.90f + (py - 347.81f) * (130.36f - 123.90f) / (346.63f - 347.81f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 130.36f,346.63f, 133.24f,346.12f, px,py);
		if ((346.63f - py) * (346.12f - py) < 0.0f) {
			f32 c_x = 130.36f + (py - 346.63f) * (133.24f - 130.36f) / (346.12f - 346.63f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 133.24f,346.12f, 135.83f,345.76f, px,py);
		if ((346.12f - py) * (345.76f - py) < 0.0f) {
			f32 c_x = 133.24f + (py - 346.12f) * (135.83f - 133.24f) / (345.76f - 346.12f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 135.83f,345.76f, 141.41f,345.04f, px,py);
		if ((345.76f - py) * (345.04f - py) < 0.0f) {
			f32 c_x = 135.83f + (py - 345.76f) * (141.41f - 135.83f) / (345.04f - 345.76f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 141.41f,345.04f, 140.00f,344.07f, px,py);
		if ((345.04f - py) * (344.07f - py) < 0.0f) {
			f32 c_x = 141.41f + (py - 345.04f) * (140.00f - 141.41f) / (344.07f - 345.04f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 140.00f,344.07f, 136.91f,341.92f, px,py);
		if ((344.07f - py) * (341.92f - py) < 0.0f) {
			f32 c_x = 140.00f + (py - 344.07f) * (136.91f - 140.00f) / (341.92f - 344.07f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 136.91f,341.92f, 133.82f,339.77f, px,py);
		if ((341.92f - py) * (339.77f - py) < 0.0f) {
			f32 c_x = 136.91f + (py - 341.92f) * (133.82f - 136.91f) / (339.77f - 341.92f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 133.82f,339.77f, 132.42f,338.79f, px,py);
		if ((339.77f - py) * (338.79f - py) < 0.0f) {
			f32 c_x = 133.82f + (py - 339.77f) * (132.42f - 133.82f) / (338.79f - 339.77f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 132.42f,338.79f, 127.69f,340.21f, px,py);
		if ((338.79f - py) * (340.21f - py) < 0.0f) {
			f32 c_x = 132.42f + (py - 338.79f) * (127.69f - 132.42f) / (340.21f - 338.79f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 127.69f,340.21f, 125.48f,340.86f, px,py);
		if ((340.21f - py) * (340.86f - py) < 0.0f) {
			f32 c_x = 127.69f + (py - 340.21f) * (125.48f - 127.69f) / (340.86f - 340.21f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 125.48f,340.86f, 122.94f,341.58f, px,py);
		if ((340.86f - py) * (341.58f - py) < 0.0f) {
			f32 c_x = 125.48f + (py - 340.86f) * (122.94f - 125.48f) / (341.58f - 340.86f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 122.94f,341.58f, 117.20f,343.18f, px,py);
		if ((341.58f - py) * (343.18f - py) < 0.0f) {
			f32 c_x = 122.94f + (py - 341.58f) * (117.20f - 122.94f) / (343.18f - 341.58f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 117.20f,343.18f, 114.41f,343.94f, px,py);
		if ((343.18f - py) * (343.94f - py) < 0.0f) {
			f32 c_x = 117.20f + (py - 343.18f) * (114.41f - 117.20f) / (343.94f - 343.18f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 114.41f,343.94f, 111.61f,344.70f, px,py);
		if ((343.94f - py) * (344.70f - py) < 0.0f) {
			f32 c_x = 114.41f + (py - 343.94f) * (111.61f - 114.41f) / (344.70f - 343.94f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 111.61f,344.70f, 108.82f,345.45f, px,py);
		if ((344.70f - py) * (345.45f - py) < 0.0f) {
			f32 c_x = 111.61f + (py - 344.70f) * (108.82f - 111.61f) / (345.45f - 344.70f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 108.82f,345.45f, 106.02f,346.19f, px,py);
		if ((345.45f - py) * (346.19f - py) < 0.0f) {
			f32 c_x = 108.82f + (py - 345.45f) * (106.02f - 108.82f) / (346.19f - 345.45f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 106.02f,346.19f, 99.83f,347.76f, px,py);
		if ((346.19f - py) * (347.76f - py) < 0.0f) {
			f32 c_x = 106.02f + (py - 346.19f) * (99.83f - 106.02f) / (347.76f - 346.19f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 99.83f,347.76f, 93.26f,349.38f, px,py);
		if ((347.76f - py) * (349.38f - py) < 0.0f) {
			f32 c_x = 99.83f + (py - 347.76f) * (93.26f - 99.83f) / (349.38f - 347.76f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 93.26f,349.38f, 86.67f,350.96f, px,py);
		if ((349.38f - py) * (350.96f - py) < 0.0f) {
			f32 c_x = 93.26f + (py - 349.38f) * (86.67f - 93.26f) / (350.96f - 349.38f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 86.67f,350.96f, 80.45f,352.41f, px,py);
		if ((350.96f - py) * (352.41f - py) < 0.0f) {
			f32 c_x = 86.67f + (py - 350.96f) * (80.45f - 86.67f) / (352.41f - 350.96f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 80.45f,352.41f, 76.22f,353.38f, px,py);
		if ((352.41f - py) * (353.38f - py) < 0.0f) {
			f32 c_x = 80.45f + (py - 352.41f) * (76.22f - 80.45f) / (353.38f - 352.41f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 76.22f,353.38f, 71.61f,354.41f, px,py);
		if ((353.38f - py) * (354.41f - py) < 0.0f) {
			f32 c_x = 76.22f + (py - 353.38f) * (71.61f - 76.22f) / (354.41f - 353.38f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 71.61f,354.41f, 66.94f,355.39f, px,py);
		if ((354.41f - py) * (355.39f - py) < 0.0f) {
			f32 c_x = 71.61f + (py - 354.41f) * (66.94f - 71.61f) / (355.39f - 354.41f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 66.94f,355.39f, 62.55f,356.20f, px,py);
		if ((355.39f - py) * (356.20f - py) < 0.0f) {
			f32 c_x = 66.94f + (py - 355.39f) * (62.55f - 66.94f) / (356.20f - 355.39f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 62.55f,356.20f, 61.51f,356.36f, px,py);
		if ((356.20f - py) * (356.36f - py) < 0.0f) {
			f32 c_x = 62.55f + (py - 356.20f) * (61.51f - 62.55f) / (356.36f - 356.20f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 61.51f,356.36f, 60.46f,356.49f, px,py);
		if ((356.36f - py) * (356.49f - py) < 0.0f) {
			f32 c_x = 61.51f + (py - 356.36f) * (60.46f - 61.51f) / (356.49f - 356.36f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 60.46f,356.49f, 59.41f,356.60f, px,py);
		if ((356.49f - py) * (356.60f - py) < 0.0f) {
			f32 c_x = 60.46f + (py - 356.49f) * (59.41f - 60.46f) / (356.60f - 356.49f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 59.41f,356.60f, 58.37f,356.72f, px,py);
		if ((356.60f - py) * (356.72f - py) < 0.0f) {
			f32 c_x = 59.41f + (py - 356.60f) * (58.37f - 59.41f) / (356.72f - 356.60f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 58.37f,356.72f, 70.16f,364.87f, px,py);
		if ((356.72f - py) * (364.87f - py) < 0.0f) {
			f32 c_x = 58.37f + (py - 356.72f) * (70.16f - 58.37f) / (364.87f - 356.72f);
			if (px < c_x) c_par = !c_par;
		}
		f32 c_sd;
		if (c_par) { c_sd = -c_d; } else { c_sd = c_d; }
		f32 c_w = s_max(__builtin_spirv_fwidth(px), 1.0e-5f);
		c_cov = s_max(c_cov, s_smoothstep(c_w, -c_w, c_sd));
	}
	{
		f32 c_d = 1.0e30f;
		_Bool c_par = 0;
		c_d = s_chain(c_d, 71.24f,395.24f, 71.71f,394.93f, px,py);
		if ((395.24f - py) * (394.93f - py) < 0.0f) {
			f32 c_x = 71.24f + (py - 395.24f) * (71.71f - 71.24f) / (394.93f - 395.24f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 71.71f,394.93f, 72.18f,394.62f, px,py);
		if ((394.93f - py) * (394.62f - py) < 0.0f) {
			f32 c_x = 71.71f + (py - 394.93f) * (72.18f - 71.71f) / (394.62f - 394.93f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 72.18f,394.62f, 72.65f,394.31f, px,py);
		if ((394.62f - py) * (394.31f - py) < 0.0f) {
			f32 c_x = 72.18f + (py - 394.62f) * (72.65f - 72.18f) / (394.31f - 394.62f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 72.65f,394.31f, 73.13f,394.02f, px,py);
		if ((394.31f - py) * (394.02f - py) < 0.0f) {
			f32 c_x = 72.65f + (py - 394.31f) * (73.13f - 72.65f) / (394.02f - 394.31f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 73.13f,394.02f, 76.15f,392.34f, px,py);
		if ((394.02f - py) * (392.34f - py) < 0.0f) {
			f32 c_x = 73.13f + (py - 394.02f) * (76.15f - 73.13f) / (392.34f - 394.02f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 76.15f,392.34f, 79.02f,390.87f, px,py);
		if ((392.34f - py) * (390.87f - py) < 0.0f) {
			f32 c_x = 76.15f + (py - 392.34f) * (79.02f - 76.15f) / (390.87f - 392.34f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 79.02f,390.87f, 81.99f,389.49f, px,py);
		if ((390.87f - py) * (389.49f - py) < 0.0f) {
			f32 c_x = 79.02f + (py - 390.87f) * (81.99f - 79.02f) / (389.49f - 390.87f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 81.99f,389.49f, 85.29f,388.06f, px,py);
		if ((389.49f - py) * (388.06f - py) < 0.0f) {
			f32 c_x = 81.99f + (py - 389.49f) * (85.29f - 81.99f) / (388.06f - 389.49f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 85.29f,388.06f, 91.27f,385.62f, px,py);
		if ((388.06f - py) * (385.62f - py) < 0.0f) {
			f32 c_x = 85.29f + (py - 388.06f) * (91.27f - 85.29f) / (385.62f - 388.06f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 91.27f,385.62f, 97.25f,383.35f, px,py);
		if ((385.62f - py) * (383.35f - py) < 0.0f) {
			f32 c_x = 91.27f + (py - 385.62f) * (97.25f - 91.27f) / (383.35f - 385.62f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 97.25f,383.35f, 103.28f,381.21f, px,py);
		if ((383.35f - py) * (381.21f - py) < 0.0f) {
			f32 c_x = 97.25f + (py - 383.35f) * (103.28f - 97.25f) / (381.21f - 383.35f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 103.28f,381.21f, 109.43f,379.19f, px,py);
		if ((381.21f - py) * (379.19f - py) < 0.0f) {
			f32 c_x = 103.28f + (py - 381.21f) * (109.43f - 103.28f) / (379.19f - 381.21f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 109.43f,379.19f, 112.77f,378.17f, px,py);
		if ((379.19f - py) * (378.17f - py) < 0.0f) {
			f32 c_x = 109.43f + (py - 379.19f) * (112.77f - 109.43f) / (378.17f - 379.19f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 112.77f,378.17f, 116.13f,377.19f, px,py);
		if ((378.17f - py) * (377.19f - py) < 0.0f) {
			f32 c_x = 112.77f + (py - 378.17f) * (116.13f - 112.77f) / (377.19f - 378.17f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 116.13f,377.19f, 119.50f,376.24f, px,py);
		if ((377.19f - py) * (376.24f - py) < 0.0f) {
			f32 c_x = 116.13f + (py - 377.19f) * (119.50f - 116.13f) / (376.24f - 377.19f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 119.50f,376.24f, 122.86f,375.27f, px,py);
		if ((376.24f - py) * (375.27f - py) < 0.0f) {
			f32 c_x = 119.50f + (py - 376.24f) * (122.86f - 119.50f) / (375.27f - 376.24f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 122.86f,375.27f, 130.24f,373.34f, px,py);
		if ((375.27f - py) * (373.34f - py) < 0.0f) {
			f32 c_x = 122.86f + (py - 375.27f) * (130.24f - 122.86f) / (373.34f - 375.27f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 130.24f,373.34f, 137.65f,371.51f, px,py);
		if ((373.34f - py) * (371.51f - py) < 0.0f) {
			f32 c_x = 130.24f + (py - 373.34f) * (137.65f - 130.24f) / (371.51f - 373.34f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 137.65f,371.51f, 145.08f,369.80f, px,py);
		if ((371.51f - py) * (369.80f - py) < 0.0f) {
			f32 c_x = 137.65f + (py - 371.51f) * (145.08f - 137.65f) / (369.80f - 371.51f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 145.08f,369.80f, 152.55f,368.23f, px,py);
		if ((369.80f - py) * (368.23f - py) < 0.0f) {
			f32 c_x = 145.08f + (py - 369.80f) * (152.55f - 145.08f) / (368.23f - 369.80f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 152.55f,368.23f, 153.86f,367.97f, px,py);
		if ((368.23f - py) * (367.97f - py) < 0.0f) {
			f32 c_x = 152.55f + (py - 368.23f) * (153.86f - 152.55f) / (367.97f - 368.23f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 153.86f,367.97f, 155.18f,367.72f, px,py);
		if ((367.97f - py) * (367.72f - py) < 0.0f) {
			f32 c_x = 153.86f + (py - 367.97f) * (155.18f - 153.86f) / (367.72f - 367.97f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 155.18f,367.72f, 156.50f,367.48f, px,py);
		if ((367.72f - py) * (367.48f - py) < 0.0f) {
			f32 c_x = 155.18f + (py - 367.72f) * (156.50f - 155.18f) / (367.48f - 367.72f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 156.50f,367.48f, 157.81f,367.23f, px,py);
		if ((367.48f - py) * (367.23f - py) < 0.0f) {
			f32 c_x = 156.50f + (py - 367.48f) * (157.81f - 156.50f) / (367.23f - 367.48f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 157.81f,367.23f, 156.23f,366.15f, px,py);
		if ((367.23f - py) * (366.15f - py) < 0.0f) {
			f32 c_x = 157.81f + (py - 367.23f) * (156.23f - 157.81f) / (366.15f - 367.23f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 156.23f,366.15f, 152.76f,363.78f, px,py);
		if ((366.15f - py) * (363.78f - py) < 0.0f) {
			f32 c_x = 156.23f + (py - 366.15f) * (152.76f - 156.23f) / (363.78f - 366.15f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 152.76f,363.78f, 149.29f,361.41f, px,py);
		if ((363.78f - py) * (361.41f - py) < 0.0f) {
			f32 c_x = 152.76f + (py - 363.78f) * (149.29f - 152.76f) / (361.41f - 363.78f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 149.29f,361.41f, 147.71f,360.33f, px,py);
		if ((361.41f - py) * (360.33f - py) < 0.0f) {
			f32 c_x = 149.29f + (py - 361.41f) * (147.71f - 149.29f) / (360.33f - 361.41f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 147.71f,360.33f, 146.69f,360.78f, px,py);
		if ((360.33f - py) * (360.78f - py) < 0.0f) {
			f32 c_x = 147.71f + (py - 360.33f) * (146.69f - 147.71f) / (360.78f - 360.33f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 146.69f,360.78f, 145.67f,361.24f, px,py);
		if ((360.78f - py) * (361.24f - py) < 0.0f) {
			f32 c_x = 146.69f + (py - 360.78f) * (145.67f - 146.69f) / (361.24f - 360.78f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 145.67f,361.24f, 144.65f,361.69f, px,py);
		if ((361.24f - py) * (361.69f - py) < 0.0f) {
			f32 c_x = 145.67f + (py - 361.24f) * (144.65f - 145.67f) / (361.69f - 361.24f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 144.65f,361.69f, 143.62f,362.12f, px,py);
		if ((361.69f - py) * (362.12f - py) < 0.0f) {
			f32 c_x = 144.65f + (py - 361.69f) * (143.62f - 144.65f) / (362.12f - 361.69f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 143.62f,362.12f, 137.08f,364.63f, px,py);
		if ((362.12f - py) * (364.63f - py) < 0.0f) {
			f32 c_x = 143.62f + (py - 362.12f) * (137.08f - 143.62f) / (364.63f - 362.12f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 137.08f,364.63f, 130.47f,366.97f, px,py);
		if ((364.63f - py) * (366.97f - py) < 0.0f) {
			f32 c_x = 137.08f + (py - 364.63f) * (130.47f - 137.08f) / (366.97f - 364.63f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 130.47f,366.97f, 123.83f,369.20f, px,py);
		if ((366.97f - py) * (369.20f - py) < 0.0f) {
			f32 c_x = 130.47f + (py - 366.97f) * (123.83f - 130.47f) / (369.20f - 366.97f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 123.83f,369.20f, 117.18f,371.39f, px,py);
		if ((369.20f - py) * (371.39f - py) < 0.0f) {
			f32 c_x = 123.83f + (py - 369.20f) * (117.18f - 123.83f) / (371.39f - 369.20f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 117.18f,371.39f, 113.86f,372.40f, px,py);
		if ((371.39f - py) * (372.40f - py) < 0.0f) {
			f32 c_x = 117.18f + (py - 371.39f) * (113.86f - 117.18f) / (372.40f - 371.39f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 113.86f,372.40f, 110.54f,373.42f, px,py);
		if ((372.40f - py) * (373.42f - py) < 0.0f) {
			f32 c_x = 113.86f + (py - 372.40f) * (110.54f - 113.86f) / (373.42f - 372.40f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 110.54f,373.42f, 107.22f,374.43f, px,py);
		if ((373.42f - py) * (374.43f - py) < 0.0f) {
			f32 c_x = 110.54f + (py - 373.42f) * (107.22f - 110.54f) / (374.43f - 373.42f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 107.22f,374.43f, 103.89f,375.41f, px,py);
		if ((374.43f - py) * (375.41f - py) < 0.0f) {
			f32 c_x = 107.22f + (py - 374.43f) * (103.89f - 107.22f) / (375.41f - 374.43f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 103.89f,375.41f, 92.72f,378.54f, px,py);
		if ((375.41f - py) * (378.54f - py) < 0.0f) {
			f32 c_x = 103.89f + (py - 375.41f) * (92.72f - 103.89f) / (378.54f - 375.41f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 92.72f,378.54f, 81.51f,381.50f, px,py);
		if ((378.54f - py) * (381.50f - py) < 0.0f) {
			f32 c_x = 92.72f + (py - 378.54f) * (81.51f - 92.72f) / (381.50f - 378.54f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 81.51f,381.50f, 70.28f,384.35f, px,py);
		if ((381.50f - py) * (384.35f - py) < 0.0f) {
			f32 c_x = 81.51f + (py - 381.50f) * (70.28f - 81.51f) / (384.35f - 381.50f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 70.28f,384.35f, 59.02f,387.13f, px,py);
		if ((384.35f - py) * (387.13f - py) < 0.0f) {
			f32 c_x = 70.28f + (py - 384.35f) * (59.02f - 70.28f) / (387.13f - 384.35f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 59.02f,387.13f, 71.24f,395.24f, px,py);
		if ((387.13f - py) * (395.24f - py) < 0.0f) {
			f32 c_x = 59.02f + (py - 387.13f) * (71.24f - 59.02f) / (395.24f - 387.13f);
			if (px < c_x) c_par = !c_par;
		}
		f32 c_sd;
		if (c_par) { c_sd = -c_d; } else { c_sd = c_d; }
		f32 c_w = s_max(__builtin_spirv_fwidth(px), 1.0e-5f);
		c_cov = s_max(c_cov, s_smoothstep(c_w, -c_w, c_sd));
	}
	{
		f32 c_d = 1.0e30f;
		_Bool c_par = 0;
		c_d = s_chain(c_d, 201.20f,337.28f, 195.27f,339.65f, px,py);
		if ((337.28f - py) * (339.65f - py) < 0.0f) {
			f32 c_x = 201.20f + (py - 337.28f) * (195.27f - 201.20f) / (339.65f - 337.28f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 195.27f,339.65f, 189.72f,342.87f, px,py);
		if ((339.65f - py) * (342.87f - py) < 0.0f) {
			f32 c_x = 195.27f + (py - 339.65f) * (189.72f - 195.27f) / (342.87f - 339.65f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 189.72f,342.87f, 184.53f,346.66f, px,py);
		if ((342.87f - py) * (346.66f - py) < 0.0f) {
			f32 c_x = 189.72f + (py - 342.87f) * (184.53f - 189.72f) / (346.66f - 342.87f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 184.53f,346.66f, 179.65f,350.78f, px,py);
		if ((346.66f - py) * (350.78f - py) < 0.0f) {
			f32 c_x = 184.53f + (py - 346.66f) * (179.65f - 184.53f) / (350.78f - 346.66f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 179.65f,350.78f, 177.34f,352.87f, px,py);
		if ((350.78f - py) * (352.87f - py) < 0.0f) {
			f32 c_x = 179.65f + (py - 350.78f) * (177.34f - 179.65f) / (352.87f - 350.78f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 177.34f,352.87f, 175.08f,355.01f, px,py);
		if ((352.87f - py) * (355.01f - py) < 0.0f) {
			f32 c_x = 177.34f + (py - 352.87f) * (175.08f - 177.34f) / (355.01f - 352.87f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 175.08f,355.01f, 172.89f,357.21f, px,py);
		if ((355.01f - py) * (357.21f - py) < 0.0f) {
			f32 c_x = 175.08f + (py - 355.01f) * (172.89f - 175.08f) / (357.21f - 355.01f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 172.89f,357.21f, 170.76f,359.49f, px,py);
		if ((357.21f - py) * (359.49f - py) < 0.0f) {
			f32 c_x = 172.89f + (py - 357.21f) * (170.76f - 172.89f) / (359.49f - 357.21f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 170.76f,359.49f, 168.93f,361.66f, px,py);
		if ((359.49f - py) * (361.66f - py) < 0.0f) {
			f32 c_x = 170.76f + (py - 359.49f) * (168.93f - 170.76f) / (361.66f - 359.49f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 168.93f,361.66f, 167.18f,363.91f, px,py);
		if ((361.66f - py) * (363.91f - py) < 0.0f) {
			f32 c_x = 168.93f + (py - 361.66f) * (167.18f - 168.93f) / (363.91f - 361.66f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 167.18f,363.91f, 165.48f,366.20f, px,py);
		if ((363.91f - py) * (366.20f - py) < 0.0f) {
			f32 c_x = 167.18f + (py - 363.91f) * (165.48f - 167.18f) / (366.20f - 363.91f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 165.48f,366.20f, 163.75f,368.47f, px,py);
		if ((366.20f - py) * (368.47f - py) < 0.0f) {
			f32 c_x = 165.48f + (py - 366.20f) * (163.75f - 165.48f) / (368.47f - 366.20f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 163.75f,368.47f, 161.75f,372.19f, px,py);
		if ((368.47f - py) * (372.19f - py) < 0.0f) {
			f32 c_x = 163.75f + (py - 368.47f) * (161.75f - 163.75f) / (372.19f - 368.47f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 161.75f,372.19f, 160.01f,375.64f, px,py);
		if ((372.19f - py) * (375.64f - py) < 0.0f) {
			f32 c_x = 161.75f + (py - 372.19f) * (160.01f - 161.75f) / (375.64f - 372.19f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 160.01f,375.64f, 158.85f,379.24f, px,py);
		if ((375.64f - py) * (379.24f - py) < 0.0f) {
			f32 c_x = 160.01f + (py - 375.64f) * (158.85f - 160.01f) / (379.24f - 375.64f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 158.85f,379.24f, 158.57f,383.43f, px,py);
		if ((379.24f - py) * (383.43f - py) < 0.0f) {
			f32 c_x = 158.85f + (py - 379.24f) * (158.57f - 158.85f) / (383.43f - 379.24f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 158.57f,383.43f, 158.69f,384.80f, px,py);
		if ((383.43f - py) * (384.80f - py) < 0.0f) {
			f32 c_x = 158.57f + (py - 383.43f) * (158.69f - 158.57f) / (384.80f - 383.43f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 158.69f,384.80f, 158.96f,386.17f, px,py);
		if ((384.80f - py) * (386.17f - py) < 0.0f) {
			f32 c_x = 158.69f + (py - 384.80f) * (158.96f - 158.69f) / (386.17f - 384.80f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 158.96f,386.17f, 159.46f,387.42f, px,py);
		if ((386.17f - py) * (387.42f - py) < 0.0f) {
			f32 c_x = 158.96f + (py - 386.17f) * (159.46f - 158.96f) / (387.42f - 386.17f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 159.46f,387.42f, 160.29f,388.44f, px,py);
		if ((387.42f - py) * (388.44f - py) < 0.0f) {
			f32 c_x = 159.46f + (py - 387.42f) * (160.29f - 159.46f) / (388.44f - 387.42f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 160.29f,388.44f, 163.88f,391.24f, px,py);
		if ((388.44f - py) * (391.24f - py) < 0.0f) {
			f32 c_x = 160.29f + (py - 388.44f) * (163.88f - 160.29f) / (391.24f - 388.44f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 163.88f,391.24f, 167.68f,393.80f, px,py);
		if ((391.24f - py) * (393.80f - py) < 0.0f) {
			f32 c_x = 163.88f + (py - 391.24f) * (167.68f - 163.88f) / (393.80f - 391.24f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 167.68f,393.80f, 171.67f,396.02f, px,py);
		if ((393.80f - py) * (396.02f - py) < 0.0f) {
			f32 c_x = 167.68f + (py - 393.80f) * (171.67f - 167.68f) / (396.02f - 393.80f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 171.67f,396.02f, 175.84f,397.84f, px,py);
		if ((396.02f - py) * (397.84f - py) < 0.0f) {
			f32 c_x = 171.67f + (py - 396.02f) * (175.84f - 171.67f) / (397.84f - 396.02f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 175.84f,397.84f, 178.87f,397.61f, px,py);
		if ((397.84f - py) * (397.61f - py) < 0.0f) {
			f32 c_x = 175.84f + (py - 397.84f) * (178.87f - 175.84f) / (397.61f - 397.84f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 178.87f,397.61f, 182.05f,395.63f, px,py);
		if ((397.61f - py) * (395.63f - py) < 0.0f) {
			f32 c_x = 178.87f + (py - 397.61f) * (182.05f - 178.87f) / (395.63f - 397.61f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 182.05f,395.63f, 184.81f,393.12f, px,py);
		if ((395.63f - py) * (393.12f - py) < 0.0f) {
			f32 c_x = 182.05f + (py - 395.63f) * (184.81f - 182.05f) / (393.12f - 395.63f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 184.81f,393.12f, 186.61f,391.33f, px,py);
		if ((393.12f - py) * (391.33f - py) < 0.0f) {
			f32 c_x = 184.81f + (py - 393.12f) * (186.61f - 184.81f) / (391.33f - 393.12f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 186.61f,391.33f, 190.32f,386.75f, px,py);
		if ((391.33f - py) * (386.75f - py) < 0.0f) {
			f32 c_x = 186.61f + (py - 391.33f) * (190.32f - 186.61f) / (386.75f - 391.33f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 190.32f,386.75f, 193.64f,381.90f, px,py);
		if ((386.75f - py) * (381.90f - py) < 0.0f) {
			f32 c_x = 190.32f + (py - 386.75f) * (193.64f - 190.32f) / (381.90f - 386.75f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 193.64f,381.90f, 196.65f,376.85f, px,py);
		if ((381.90f - py) * (376.85f - py) < 0.0f) {
			f32 c_x = 193.64f + (py - 381.90f) * (196.65f - 193.64f) / (376.85f - 381.90f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 196.65f,376.85f, 199.40f,371.65f, px,py);
		if ((376.85f - py) * (371.65f - py) < 0.0f) {
			f32 c_x = 196.65f + (py - 376.85f) * (199.40f - 196.65f) / (371.65f - 376.85f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 199.40f,371.65f, 200.00f,370.40f, px,py);
		if ((371.65f - py) * (370.40f - py) < 0.0f) {
			f32 c_x = 199.40f + (py - 371.65f) * (200.00f - 199.40f) / (370.40f - 371.65f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 200.00f,370.40f, 200.56f,369.14f, px,py);
		if ((370.40f - py) * (369.14f - py) < 0.0f) {
			f32 c_x = 200.00f + (py - 370.40f) * (200.56f - 200.00f) / (369.14f - 370.40f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 200.56f,369.14f, 201.13f,367.88f, px,py);
		if ((369.14f - py) * (367.88f - py) < 0.0f) {
			f32 c_x = 200.56f + (py - 369.14f) * (201.13f - 200.56f) / (367.88f - 369.14f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 201.13f,367.88f, 201.71f,366.62f, px,py);
		if ((367.88f - py) * (366.62f - py) < 0.0f) {
			f32 c_x = 201.13f + (py - 367.88f) * (201.71f - 201.13f) / (366.62f - 367.88f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 201.71f,366.62f, 202.03f,365.86f, px,py);
		if ((366.62f - py) * (365.86f - py) < 0.0f) {
			f32 c_x = 201.71f + (py - 366.62f) * (202.03f - 201.71f) / (365.86f - 366.62f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 202.03f,365.86f, 202.34f,365.07f, px,py);
		if ((365.86f - py) * (365.07f - py) < 0.0f) {
			f32 c_x = 202.03f + (py - 365.86f) * (202.34f - 202.03f) / (365.07f - 365.86f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 202.34f,365.07f, 202.71f,364.34f, px,py);
		if ((365.07f - py) * (364.34f - py) < 0.0f) {
			f32 c_x = 202.34f + (py - 365.07f) * (202.71f - 202.34f) / (364.34f - 365.07f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 202.71f,364.34f, 203.23f,363.72f, px,py);
		if ((364.34f - py) * (363.72f - py) < 0.0f) {
			f32 c_x = 202.71f + (py - 364.34f) * (203.23f - 202.71f) / (363.72f - 364.34f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 203.23f,363.72f, 203.46f,363.70f, px,py);
		if ((363.72f - py) * (363.70f - py) < 0.0f) {
			f32 c_x = 203.23f + (py - 363.72f) * (203.46f - 203.23f) / (363.70f - 363.72f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 203.46f,363.70f, 203.69f,363.92f, px,py);
		if ((363.70f - py) * (363.92f - py) < 0.0f) {
			f32 c_x = 203.46f + (py - 363.70f) * (203.69f - 203.46f) / (363.92f - 363.70f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 203.69f,363.92f, 203.92f,364.25f, px,py);
		if ((363.92f - py) * (364.25f - py) < 0.0f) {
			f32 c_x = 203.69f + (py - 363.92f) * (203.92f - 203.69f) / (364.25f - 363.92f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 203.92f,364.25f, 204.15f,364.52f, px,py);
		if ((364.25f - py) * (364.52f - py) < 0.0f) {
			f32 c_x = 203.92f + (py - 364.25f) * (204.15f - 203.92f) / (364.52f - 364.25f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 204.15f,364.52f, 201.54f,363.24f, px,py);
		if ((364.52f - py) * (363.24f - py) < 0.0f) {
			f32 c_x = 204.15f + (py - 364.52f) * (201.54f - 204.15f) / (363.24f - 364.52f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 201.54f,363.24f, 198.95f,361.76f, px,py);
		if ((363.24f - py) * (361.76f - py) < 0.0f) {
			f32 c_x = 201.54f + (py - 363.24f) * (198.95f - 201.54f) / (361.76f - 363.24f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 198.95f,361.76f, 196.33f,360.68f, px,py);
		if ((361.76f - py) * (360.68f - py) < 0.0f) {
			f32 c_x = 198.95f + (py - 361.76f) * (196.33f - 198.95f) / (360.68f - 361.76f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 196.33f,360.68f, 193.66f,360.62f, px,py);
		if ((360.68f - py) * (360.62f - py) < 0.0f) {
			f32 c_x = 196.33f + (py - 360.68f) * (193.66f - 196.33f) / (360.62f - 360.68f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 193.66f,360.62f, 193.14f,361.45f, px,py);
		if ((360.62f - py) * (361.45f - py) < 0.0f) {
			f32 c_x = 193.66f + (py - 360.62f) * (193.14f - 193.66f) / (361.45f - 360.62f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 193.14f,361.45f, 194.17f,362.91f, px,py);
		if ((361.45f - py) * (362.91f - py) < 0.0f) {
			f32 c_x = 193.14f + (py - 361.45f) * (194.17f - 193.14f) / (362.91f - 361.45f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 194.17f,362.91f, 195.82f,364.62f, px,py);
		if ((362.91f - py) * (364.62f - py) < 0.0f) {
			f32 c_x = 194.17f + (py - 362.91f) * (195.82f - 194.17f) / (364.62f - 362.91f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 195.82f,364.62f, 197.15f,366.20f, px,py);
		if ((364.62f - py) * (366.20f - py) < 0.0f) {
			f32 c_x = 195.82f + (py - 364.62f) * (197.15f - 195.82f) / (366.20f - 364.62f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 197.15f,366.20f, 200.01f,370.75f, px,py);
		if ((366.20f - py) * (370.75f - py) < 0.0f) {
			f32 c_x = 197.15f + (py - 366.20f) * (200.01f - 197.15f) / (370.75f - 366.20f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 200.01f,370.75f, 202.90f,375.27f, px,py);
		if ((370.75f - py) * (375.27f - py) < 0.0f) {
			f32 c_x = 200.01f + (py - 370.75f) * (202.90f - 200.01f) / (375.27f - 370.75f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 202.90f,375.27f, 205.90f,379.72f, px,py);
		if ((375.27f - py) * (379.72f - py) < 0.0f) {
			f32 c_x = 202.90f + (py - 375.27f) * (205.90f - 202.90f) / (379.72f - 375.27f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 205.90f,379.72f, 209.03f,384.08f, px,py);
		if ((379.72f - py) * (384.08f - py) < 0.0f) {
			f32 c_x = 205.90f + (py - 379.72f) * (209.03f - 205.90f) / (384.08f - 379.72f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 209.03f,384.08f, 209.82f,385.09f, px,py);
		if ((384.08f - py) * (385.09f - py) < 0.0f) {
			f32 c_x = 209.03f + (py - 384.08f) * (209.82f - 209.03f) / (385.09f - 384.08f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 209.82f,385.09f, 210.64f,386.09f, px,py);
		if ((385.09f - py) * (386.09f - py) < 0.0f) {
			f32 c_x = 209.82f + (py - 385.09f) * (210.64f - 209.82f) / (386.09f - 385.09f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 210.64f,386.09f, 211.46f,387.08f, px,py);
		if ((386.09f - py) * (387.08f - py) < 0.0f) {
			f32 c_x = 210.64f + (py - 386.09f) * (211.46f - 210.64f) / (387.08f - 386.09f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 211.46f,387.08f, 212.28f,388.08f, px,py);
		if ((387.08f - py) * (388.08f - py) < 0.0f) {
			f32 c_x = 211.46f + (py - 387.08f) * (212.28f - 211.46f) / (388.08f - 387.08f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 212.28f,388.08f, 216.60f,391.10f, px,py);
		if ((388.08f - py) * (391.10f - py) < 0.0f) {
			f32 c_x = 212.28f + (py - 388.08f) * (216.60f - 212.28f) / (391.10f - 388.08f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 216.60f,391.10f, 220.91f,393.61f, px,py);
		if ((391.10f - py) * (393.61f - py) < 0.0f) {
			f32 c_x = 216.60f + (py - 391.10f) * (220.91f - 216.60f) / (393.61f - 391.10f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 220.91f,393.61f, 225.81f,395.36f, px,py);
		if ((393.61f - py) * (395.36f - py) < 0.0f) {
			f32 c_x = 220.91f + (py - 393.61f) * (225.81f - 220.91f) / (395.36f - 393.61f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 225.81f,395.36f, 231.89f,396.10f, px,py);
		if ((395.36f - py) * (396.10f - py) < 0.0f) {
			f32 c_x = 225.81f + (py - 395.36f) * (231.89f - 225.81f) / (396.10f - 395.36f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 231.89f,396.10f, 233.59f,395.56f, px,py);
		if ((396.10f - py) * (395.56f - py) < 0.0f) {
			f32 c_x = 231.89f + (py - 396.10f) * (233.59f - 231.89f) / (395.56f - 396.10f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 233.59f,395.56f, 234.97f,394.18f, px,py);
		if ((395.56f - py) * (394.18f - py) < 0.0f) {
			f32 c_x = 233.59f + (py - 395.56f) * (234.97f - 233.59f) / (394.18f - 395.56f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 234.97f,394.18f, 236.20f,392.44f, px,py);
		if ((394.18f - py) * (392.44f - py) < 0.0f) {
			f32 c_x = 234.97f + (py - 394.18f) * (236.20f - 234.97f) / (392.44f - 394.18f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 236.20f,392.44f, 237.44f,390.81f, px,py);
		if ((392.44f - py) * (390.81f - py) < 0.0f) {
			f32 c_x = 236.20f + (py - 392.44f) * (237.44f - 236.20f) / (390.81f - 392.44f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 237.44f,390.81f, 239.06f,388.97f, px,py);
		if ((390.81f - py) * (388.97f - py) < 0.0f) {
			f32 c_x = 237.44f + (py - 390.81f) * (239.06f - 237.44f) / (388.97f - 390.81f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 239.06f,388.97f, 240.63f,387.09f, px,py);
		if ((388.97f - py) * (387.09f - py) < 0.0f) {
			f32 c_x = 239.06f + (py - 388.97f) * (240.63f - 239.06f) / (387.09f - 388.97f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 240.63f,387.09f, 242.16f,385.17f, px,py);
		if ((387.09f - py) * (385.17f - py) < 0.0f) {
			f32 c_x = 240.63f + (py - 387.09f) * (242.16f - 240.63f) / (385.17f - 387.09f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 242.16f,385.17f, 243.69f,383.25f, px,py);
		if ((385.17f - py) * (383.25f - py) < 0.0f) {
			f32 c_x = 242.16f + (py - 385.17f) * (243.69f - 242.16f) / (383.25f - 385.17f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 243.69f,383.25f, 246.17f,380.06f, px,py);
		if ((383.25f - py) * (380.06f - py) < 0.0f) {
			f32 c_x = 243.69f + (py - 383.25f) * (246.17f - 243.69f) / (380.06f - 383.25f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 246.17f,380.06f, 250.12f,374.91f, px,py);
		if ((380.06f - py) * (374.91f - py) < 0.0f) {
			f32 c_x = 246.17f + (py - 380.06f) * (250.12f - 246.17f) / (374.91f - 380.06f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 250.12f,374.91f, 254.08f,369.73f, px,py);
		if ((374.91f - py) * (369.73f - py) < 0.0f) {
			f32 c_x = 250.12f + (py - 374.91f) * (254.08f - 250.12f) / (369.73f - 374.91f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 254.08f,369.73f, 256.58f,366.46f, px,py);
		if ((369.73f - py) * (366.46f - py) < 0.0f) {
			f32 c_x = 254.08f + (py - 369.73f) * (256.58f - 254.08f) / (366.46f - 369.73f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 256.58f,366.46f, 260.00f,361.96f, px,py);
		if ((366.46f - py) * (361.96f - py) < 0.0f) {
			f32 c_x = 256.58f + (py - 366.46f) * (260.00f - 256.58f) / (361.96f - 366.46f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 260.00f,361.96f, 263.45f,357.49f, px,py);
		if ((361.96f - py) * (357.49f - py) < 0.0f) {
			f32 c_x = 260.00f + (py - 361.96f) * (263.45f - 260.00f) / (357.49f - 361.96f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 263.45f,357.49f, 266.90f,353.01f, px,py);
		if ((357.49f - py) * (353.01f - py) < 0.0f) {
			f32 c_x = 263.45f + (py - 357.49f) * (266.90f - 263.45f) / (353.01f - 357.49f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 266.90f,353.01f, 270.32f,348.51f, px,py);
		if ((353.01f - py) * (348.51f - py) < 0.0f) {
			f32 c_x = 266.90f + (py - 353.01f) * (270.32f - 266.90f) / (348.51f - 353.01f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 270.32f,348.51f, 271.09f,347.52f, px,py);
		if ((348.51f - py) * (347.52f - py) < 0.0f) {
			f32 c_x = 270.32f + (py - 348.51f) * (271.09f - 270.32f) / (347.52f - 348.51f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 271.09f,347.52f, 272.29f,345.90f, px,py);
		if ((347.52f - py) * (345.90f - py) < 0.0f) {
			f32 c_x = 271.09f + (py - 347.52f) * (272.29f - 271.09f) / (345.90f - 347.52f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 272.29f,345.90f, 273.44f,344.14f, px,py);
		if ((345.90f - py) * (344.14f - py) < 0.0f) {
			f32 c_x = 272.29f + (py - 345.90f) * (273.44f - 272.29f) / (344.14f - 345.90f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 273.44f,344.14f, 274.06f,342.71f, px,py);
		if ((344.14f - py) * (342.71f - py) < 0.0f) {
			f32 c_x = 273.44f + (py - 344.14f) * (274.06f - 273.44f) / (342.71f - 344.14f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 274.06f,342.71f, 274.06f,342.23f, px,py);
		if ((342.71f - py) * (342.23f - py) < 0.0f) {
			f32 c_x = 274.06f + (py - 342.71f) * (274.06f - 274.06f) / (342.23f - 342.71f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 274.06f,342.23f, 273.94f,341.76f, px,py);
		if ((342.23f - py) * (341.76f - py) < 0.0f) {
			f32 c_x = 274.06f + (py - 342.23f) * (273.94f - 274.06f) / (341.76f - 342.23f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 273.94f,341.76f, 273.76f,341.28f, px,py);
		if ((341.76f - py) * (341.28f - py) < 0.0f) {
			f32 c_x = 273.94f + (py - 341.76f) * (273.76f - 273.94f) / (341.28f - 341.76f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 273.76f,341.28f, 273.61f,340.81f, px,py);
		if ((341.28f - py) * (340.81f - py) < 0.0f) {
			f32 c_x = 273.76f + (py - 341.28f) * (273.61f - 273.76f) / (340.81f - 341.28f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 273.61f,340.81f, 269.76f,338.92f, px,py);
		if ((340.81f - py) * (338.92f - py) < 0.0f) {
			f32 c_x = 273.61f + (py - 340.81f) * (269.76f - 273.61f) / (338.92f - 340.81f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 269.76f,338.92f, 265.94f,336.90f, px,py);
		if ((338.92f - py) * (336.90f - py) < 0.0f) {
			f32 c_x = 269.76f + (py - 338.92f) * (265.94f - 269.76f) / (336.90f - 338.92f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 265.94f,336.90f, 262.05f,335.13f, px,py);
		if ((336.90f - py) * (335.13f - py) < 0.0f) {
			f32 c_x = 265.94f + (py - 336.90f) * (262.05f - 265.94f) / (335.13f - 336.90f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 262.05f,335.13f, 257.97f,334.01f, px,py);
		if ((335.13f - py) * (334.01f - py) < 0.0f) {
			f32 c_x = 262.05f + (py - 335.13f) * (257.97f - 262.05f) / (334.01f - 335.13f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 257.97f,334.01f, 256.55f,334.23f, px,py);
		if ((334.01f - py) * (334.23f - py) < 0.0f) {
			f32 c_x = 257.97f + (py - 334.01f) * (256.55f - 257.97f) / (334.23f - 334.01f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 256.55f,334.23f, 255.27f,335.12f, px,py);
		if ((334.23f - py) * (335.12f - py) < 0.0f) {
			f32 c_x = 256.55f + (py - 334.23f) * (255.27f - 256.55f) / (335.12f - 334.23f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 255.27f,335.12f, 254.07f,336.33f, px,py);
		if ((335.12f - py) * (336.33f - py) < 0.0f) {
			f32 c_x = 255.27f + (py - 335.12f) * (254.07f - 255.27f) / (336.33f - 335.12f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 254.07f,336.33f, 252.90f,337.48f, px,py);
		if ((336.33f - py) * (337.48f - py) < 0.0f) {
			f32 c_x = 254.07f + (py - 336.33f) * (252.90f - 254.07f) / (337.48f - 336.33f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 252.90f,337.48f, 248.35f,341.83f, px,py);
		if ((337.48f - py) * (341.83f - py) < 0.0f) {
			f32 c_x = 252.90f + (py - 337.48f) * (248.35f - 252.90f) / (341.83f - 337.48f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 248.35f,341.83f, 244.37f,346.82f, px,py);
		if ((341.83f - py) * (346.82f - py) < 0.0f) {
			f32 c_x = 248.35f + (py - 341.83f) * (244.37f - 248.35f) / (346.82f - 341.83f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 244.37f,346.82f, 241.26f,352.36f, px,py);
		if ((346.82f - py) * (352.36f - py) < 0.0f) {
			f32 c_x = 244.37f + (py - 346.82f) * (241.26f - 244.37f) / (352.36f - 346.82f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 241.26f,352.36f, 239.29f,358.36f, px,py);
		if ((352.36f - py) * (358.36f - py) < 0.0f) {
			f32 c_x = 241.26f + (py - 352.36f) * (239.29f - 241.26f) / (358.36f - 352.36f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 239.29f,358.36f, 239.04f,360.22f, px,py);
		if ((358.36f - py) * (360.22f - py) < 0.0f) {
			f32 c_x = 239.29f + (py - 358.36f) * (239.04f - 239.29f) / (360.22f - 358.36f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 239.04f,360.22f, 238.99f,362.09f, px,py);
		if ((360.22f - py) * (362.09f - py) < 0.0f) {
			f32 c_x = 239.04f + (py - 360.22f) * (238.99f - 239.04f) / (362.09f - 360.22f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 238.99f,362.09f, 239.02f,363.97f, px,py);
		if ((362.09f - py) * (363.97f - py) < 0.0f) {
			f32 c_x = 238.99f + (py - 362.09f) * (239.02f - 238.99f) / (363.97f - 362.09f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 239.02f,363.97f, 239.01f,365.85f, px,py);
		if ((363.97f - py) * (365.85f - py) < 0.0f) {
			f32 c_x = 239.02f + (py - 363.97f) * (239.01f - 239.02f) / (365.85f - 363.97f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 239.01f,365.85f, 240.00f,369.49f, px,py);
		if ((365.85f - py) * (369.49f - py) < 0.0f) {
			f32 c_x = 239.01f + (py - 365.85f) * (240.00f - 239.01f) / (369.49f - 365.85f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 240.00f,369.49f, 240.78f,372.09f, px,py);
		if ((369.49f - py) * (372.09f - py) < 0.0f) {
			f32 c_x = 240.00f + (py - 369.49f) * (240.78f - 240.00f) / (372.09f - 369.49f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 240.78f,372.09f, 241.92f,374.51f, px,py);
		if ((372.09f - py) * (374.51f - py) < 0.0f) {
			f32 c_x = 240.78f + (py - 372.09f) * (241.92f - 240.78f) / (374.51f - 372.09f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 241.92f,374.51f, 243.95f,377.57f, px,py);
		if ((374.51f - py) * (377.57f - py) < 0.0f) {
			f32 c_x = 241.92f + (py - 374.51f) * (243.95f - 241.92f) / (377.57f - 374.51f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 243.95f,377.57f, 245.35f,379.28f, px,py);
		if ((377.57f - py) * (379.28f - py) < 0.0f) {
			f32 c_x = 243.95f + (py - 377.57f) * (245.35f - 243.95f) / (379.28f - 377.57f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 245.35f,379.28f, 247.04f,380.97f, px,py);
		if ((379.28f - py) * (380.97f - py) < 0.0f) {
			f32 c_x = 245.35f + (py - 379.28f) * (247.04f - 245.35f) / (380.97f - 379.28f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 247.04f,380.97f, 248.87f,382.52f, px,py);
		if ((380.97f - py) * (382.52f - py) < 0.0f) {
			f32 c_x = 247.04f + (py - 380.97f) * (248.87f - 247.04f) / (382.52f - 380.97f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 248.87f,382.52f, 250.71f,383.79f, px,py);
		if ((382.52f - py) * (383.79f - py) < 0.0f) {
			f32 c_x = 248.87f + (py - 382.52f) * (250.71f - 248.87f) / (383.79f - 382.52f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 250.71f,383.79f, 257.78f,388.09f, px,py);
		if ((383.79f - py) * (388.09f - py) < 0.0f) {
			f32 c_x = 250.71f + (py - 383.79f) * (257.78f - 250.71f) / (388.09f - 383.79f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 257.78f,388.09f, 261.42f,390.27f, px,py);
		if ((388.09f - py) * (390.27f - py) < 0.0f) {
			f32 c_x = 257.78f + (py - 388.09f) * (261.42f - 257.78f) / (390.27f - 388.09f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 261.42f,390.27f, 264.01f,391.58f, px,py);
		if ((390.27f - py) * (391.58f - py) < 0.0f) {
			f32 c_x = 261.42f + (py - 390.27f) * (264.01f - 261.42f) / (391.58f - 390.27f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 264.01f,391.58f, 267.93f,393.26f, px,py);
		if ((391.58f - py) * (393.26f - py) < 0.0f) {
			f32 c_x = 264.01f + (py - 391.58f) * (267.93f - 264.01f) / (393.26f - 391.58f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 267.93f,393.26f, 268.45f,393.53f, px,py);
		if ((393.26f - py) * (393.53f - py) < 0.0f) {
			f32 c_x = 267.93f + (py - 393.26f) * (268.45f - 267.93f) / (393.53f - 393.26f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 268.45f,393.53f, 269.07f,393.86f, px,py);
		if ((393.53f - py) * (393.86f - py) < 0.0f) {
			f32 c_x = 268.45f + (py - 393.53f) * (269.07f - 268.45f) / (393.86f - 393.53f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 269.07f,393.86f, 269.50f,394.08f, px,py);
		if ((393.86f - py) * (394.08f - py) < 0.0f) {
			f32 c_x = 269.07f + (py - 393.86f) * (269.50f - 269.07f) / (394.08f - 393.86f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 269.50f,394.08f, 269.46f,394.05f, px,py);
		if ((394.08f - py) * (394.05f - py) < 0.0f) {
			f32 c_x = 269.50f + (py - 394.08f) * (269.46f - 269.50f) / (394.05f - 394.08f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 269.46f,394.05f, 266.62f,392.43f, px,py);
		if ((394.05f - py) * (392.43f - py) < 0.0f) {
			f32 c_x = 269.46f + (py - 394.05f) * (266.62f - 269.46f) / (392.43f - 394.05f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 266.62f,392.43f, 263.78f,390.81f, px,py);
		if ((392.43f - py) * (390.81f - py) < 0.0f) {
			f32 c_x = 266.62f + (py - 392.43f) * (263.78f - 266.62f) / (390.81f - 392.43f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 263.78f,390.81f, 260.94f,389.21f, px,py);
		if ((390.81f - py) * (389.21f - py) < 0.0f) {
			f32 c_x = 263.78f + (py - 390.81f) * (260.94f - 263.78f) / (389.21f - 390.81f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 260.94f,389.21f, 258.08f,387.62f, px,py);
		if ((389.21f - py) * (387.62f - py) < 0.0f) {
			f32 c_x = 260.94f + (py - 389.21f) * (258.08f - 260.94f) / (387.62f - 389.21f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 258.08f,387.62f, 258.02f,387.62f, px,py);
		if ((387.62f - py) * (387.62f - py) < 0.0f) {
			f32 c_x = 258.08f + (py - 387.62f) * (258.02f - 258.08f) / (387.62f - 387.62f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 258.02f,387.62f, 258.40f,387.88f, px,py);
		if ((387.62f - py) * (387.88f - py) < 0.0f) {
			f32 c_x = 258.02f + (py - 387.62f) * (258.40f - 258.02f) / (387.88f - 387.62f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 258.40f,387.88f, 258.94f,388.24f, px,py);
		if ((387.88f - py) * (388.24f - py) < 0.0f) {
			f32 c_x = 258.40f + (py - 387.88f) * (258.94f - 258.40f) / (388.24f - 387.88f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 258.94f,388.24f, 259.42f,388.52f, px,py);
		if ((388.24f - py) * (388.52f - py) < 0.0f) {
			f32 c_x = 258.94f + (py - 388.24f) * (259.42f - 258.94f) / (388.52f - 388.24f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 259.42f,388.52f, 262.96f,390.55f, px,py);
		if ((388.52f - py) * (390.55f - py) < 0.0f) {
			f32 c_x = 259.42f + (py - 388.52f) * (262.96f - 259.42f) / (390.55f - 388.52f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 262.96f,390.55f, 266.50f,392.57f, px,py);
		if ((390.55f - py) * (392.57f - py) < 0.0f) {
			f32 c_x = 262.96f + (py - 390.55f) * (266.50f - 262.96f) / (392.57f - 390.55f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 266.50f,392.57f, 270.06f,394.55f, px,py);
		if ((392.57f - py) * (394.55f - py) < 0.0f) {
			f32 c_x = 266.50f + (py - 392.57f) * (270.06f - 266.50f) / (394.55f - 392.57f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 270.06f,394.55f, 273.68f,396.42f, px,py);
		if ((394.55f - py) * (396.42f - py) < 0.0f) {
			f32 c_x = 270.06f + (py - 394.55f) * (273.68f - 270.06f) / (396.42f - 394.55f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 273.68f,396.42f, 275.05f,396.73f, px,py);
		if ((396.42f - py) * (396.73f - py) < 0.0f) {
			f32 c_x = 273.68f + (py - 396.42f) * (275.05f - 273.68f) / (396.73f - 396.42f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 275.05f,396.73f, 276.52f,396.58f, px,py);
		if ((396.73f - py) * (396.58f - py) < 0.0f) {
			f32 c_x = 275.05f + (py - 396.73f) * (276.52f - 275.05f) / (396.58f - 396.73f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 276.52f,396.58f, 277.95f,396.20f, px,py);
		if ((396.58f - py) * (396.20f - py) < 0.0f) {
			f32 c_x = 276.52f + (py - 396.58f) * (277.95f - 276.52f) / (396.20f - 396.58f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 277.95f,396.20f, 279.20f,395.83f, px,py);
		if ((396.20f - py) * (395.83f - py) < 0.0f) {
			f32 c_x = 277.95f + (py - 396.20f) * (279.20f - 277.95f) / (395.83f - 396.20f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 279.20f,395.83f, 280.40f,395.24f, px,py);
		if ((395.83f - py) * (395.24f - py) < 0.0f) {
			f32 c_x = 279.20f + (py - 395.83f) * (280.40f - 279.20f) / (395.24f - 395.83f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 280.40f,395.24f, 281.60f,394.68f, px,py);
		if ((395.24f - py) * (394.68f - py) < 0.0f) {
			f32 c_x = 280.40f + (py - 395.24f) * (281.60f - 280.40f) / (394.68f - 395.24f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 281.60f,394.68f, 282.78f,394.07f, px,py);
		if ((394.68f - py) * (394.07f - py) < 0.0f) {
			f32 c_x = 281.60f + (py - 394.68f) * (282.78f - 281.60f) / (394.07f - 394.68f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 282.78f,394.07f, 283.89f,393.36f, px,py);
		if ((394.07f - py) * (393.36f - py) < 0.0f) {
			f32 c_x = 282.78f + (py - 394.07f) * (283.89f - 282.78f) / (393.36f - 394.07f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 283.89f,393.36f, 291.84f,386.17f, px,py);
		if ((393.36f - py) * (386.17f - py) < 0.0f) {
			f32 c_x = 283.89f + (py - 393.36f) * (291.84f - 283.89f) / (386.17f - 393.36f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 291.84f,386.17f, 298.91f,377.56f, px,py);
		if ((386.17f - py) * (377.56f - py) < 0.0f) {
			f32 c_x = 291.84f + (py - 386.17f) * (298.91f - 291.84f) / (377.56f - 386.17f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 298.91f,377.56f, 305.09f,368.27f, px,py);
		if ((377.56f - py) * (368.27f - py) < 0.0f) {
			f32 c_x = 298.91f + (py - 377.56f) * (305.09f - 298.91f) / (368.27f - 377.56f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 305.09f,368.27f, 310.41f,359.06f, px,py);
		if ((368.27f - py) * (359.06f - py) < 0.0f) {
			f32 c_x = 305.09f + (py - 368.27f) * (310.41f - 305.09f) / (359.06f - 368.27f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 310.41f,359.06f, 316.08f,348.18f, px,py);
		if ((359.06f - py) * (348.18f - py) < 0.0f) {
			f32 c_x = 310.41f + (py - 359.06f) * (316.08f - 310.41f) / (348.18f - 359.06f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 316.08f,348.18f, 320.45f,338.71f, px,py);
		if ((348.18f - py) * (338.71f - py) < 0.0f) {
			f32 c_x = 316.08f + (py - 348.18f) * (320.45f - 316.08f) / (338.71f - 348.18f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 320.45f,338.71f, 324.48f,329.09f, px,py);
		if ((338.71f - py) * (329.09f - py) < 0.0f) {
			f32 c_x = 320.45f + (py - 338.71f) * (324.48f - 320.45f) / (329.09f - 338.71f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 324.48f,329.09f, 329.11f,317.76f, px,py);
		if ((329.09f - py) * (317.76f - py) < 0.0f) {
			f32 c_x = 324.48f + (py - 329.09f) * (329.11f - 324.48f) / (317.76f - 329.09f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 329.11f,317.76f, 330.81f,313.10f, px,py);
		if ((317.76f - py) * (313.10f - py) < 0.0f) {
			f32 c_x = 329.11f + (py - 317.76f) * (330.81f - 329.11f) / (313.10f - 317.76f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 330.81f,313.10f, 332.52f,308.43f, px,py);
		if ((313.10f - py) * (308.43f - py) < 0.0f) {
			f32 c_x = 330.81f + (py - 313.10f) * (332.52f - 330.81f) / (308.43f - 313.10f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 332.52f,308.43f, 334.21f,303.76f, px,py);
		if ((308.43f - py) * (303.76f - py) < 0.0f) {
			f32 c_x = 332.52f + (py - 308.43f) * (334.21f - 332.52f) / (303.76f - 308.43f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 334.21f,303.76f, 335.84f,299.07f, px,py);
		if ((303.76f - py) * (299.07f - py) < 0.0f) {
			f32 c_x = 334.21f + (py - 303.76f) * (335.84f - 334.21f) / (299.07f - 303.76f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 335.84f,299.07f, 337.84f,292.92f, px,py);
		if ((299.07f - py) * (292.92f - py) < 0.0f) {
			f32 c_x = 335.84f + (py - 299.07f) * (337.84f - 335.84f) / (292.92f - 299.07f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 337.84f,292.92f, 339.89f,286.05f, px,py);
		if ((292.92f - py) * (286.05f - py) < 0.0f) {
			f32 c_x = 337.84f + (py - 292.92f) * (339.89f - 337.84f) / (286.05f - 292.92f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 339.89f,286.05f, 341.69f,279.04f, px,py);
		if ((286.05f - py) * (279.04f - py) < 0.0f) {
			f32 c_x = 339.89f + (py - 286.05f) * (341.69f - 339.89f) / (279.04f - 286.05f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 341.69f,279.04f, 342.92f,272.48f, px,py);
		if ((279.04f - py) * (272.48f - py) < 0.0f) {
			f32 c_x = 341.69f + (py - 279.04f) * (342.92f - 341.69f) / (272.48f - 279.04f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 342.92f,272.48f, 343.25f,270.86f, px,py);
		if ((272.48f - py) * (270.86f - py) < 0.0f) {
			f32 c_x = 342.92f + (py - 272.48f) * (343.25f - 342.92f) / (270.86f - 272.48f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 343.25f,270.86f, 343.60f,269.18f, px,py);
		if ((270.86f - py) * (269.18f - py) < 0.0f) {
			f32 c_x = 343.25f + (py - 270.86f) * (343.60f - 343.25f) / (269.18f - 270.86f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 343.60f,269.18f, 343.61f,267.62f, px,py);
		if ((269.18f - py) * (267.62f - py) < 0.0f) {
			f32 c_x = 343.60f + (py - 269.18f) * (343.61f - 343.60f) / (267.62f - 269.18f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 343.61f,267.62f, 342.92f,266.41f, px,py);
		if ((267.62f - py) * (266.41f - py) < 0.0f) {
			f32 c_x = 343.61f + (py - 267.62f) * (342.92f - 343.61f) / (266.41f - 267.62f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 342.92f,266.41f, 334.20f,259.82f, px,py);
		if ((266.41f - py) * (259.82f - py) < 0.0f) {
			f32 c_x = 342.92f + (py - 266.41f) * (334.20f - 342.92f) / (259.82f - 266.41f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 334.20f,259.82f, 329.52f,258.66f, px,py);
		if ((259.82f - py) * (258.66f - py) < 0.0f) {
			f32 c_x = 334.20f + (py - 259.82f) * (329.52f - 334.20f) / (258.66f - 259.82f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 329.52f,258.66f, 326.69f,261.86f, px,py);
		if ((258.66f - py) * (261.86f - py) < 0.0f) {
			f32 c_x = 329.52f + (py - 258.66f) * (326.69f - 329.52f) / (261.86f - 258.66f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 326.69f,261.86f, 323.55f,268.35f, px,py);
		if ((261.86f - py) * (268.35f - py) < 0.0f) {
			f32 c_x = 326.69f + (py - 261.86f) * (323.55f - 326.69f) / (268.35f - 261.86f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 323.55f,268.35f, 322.52f,271.82f, px,py);
		if ((268.35f - py) * (271.82f - py) < 0.0f) {
			f32 c_x = 323.55f + (py - 268.35f) * (322.52f - 323.55f) / (271.82f - 268.35f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 322.52f,271.82f, 321.46f,275.28f, px,py);
		if ((271.82f - py) * (275.28f - py) < 0.0f) {
			f32 c_x = 322.52f + (py - 271.82f) * (321.46f - 322.52f) / (275.28f - 271.82f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 321.46f,275.28f, 320.45f,278.76f, px,py);
		if ((275.28f - py) * (278.76f - py) < 0.0f) {
			f32 c_x = 321.46f + (py - 275.28f) * (320.45f - 321.46f) / (278.76f - 275.28f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 320.45f,278.76f, 319.59f,282.27f, px,py);
		if ((278.76f - py) * (282.27f - py) < 0.0f) {
			f32 c_x = 320.45f + (py - 278.76f) * (319.59f - 320.45f) / (282.27f - 278.76f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 319.59f,282.27f, 316.94f,298.48f, px,py);
		if ((282.27f - py) * (298.48f - py) < 0.0f) {
			f32 c_x = 319.59f + (py - 282.27f) * (316.94f - 319.59f) / (298.48f - 282.27f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 316.94f,298.48f, 315.82f,314.90f, px,py);
		if ((298.48f - py) * (314.90f - py) < 0.0f) {
			f32 c_x = 316.94f + (py - 298.48f) * (315.82f - 316.94f) / (314.90f - 298.48f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 315.82f,314.90f, 316.08f,331.37f, px,py);
		if ((314.90f - py) * (331.37f - py) < 0.0f) {
			f32 c_x = 315.82f + (py - 314.90f) * (316.08f - 315.82f) / (331.37f - 314.90f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 316.08f,331.37f, 317.60f,347.73f, px,py);
		if ((331.37f - py) * (347.73f - py) < 0.0f) {
			f32 c_x = 316.08f + (py - 331.37f) * (317.60f - 316.08f) / (347.73f - 331.37f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 317.60f,347.73f, 318.00f,350.43f, px,py);
		if ((347.73f - py) * (350.43f - py) < 0.0f) {
			f32 c_x = 317.60f + (py - 347.73f) * (318.00f - 317.60f) / (350.43f - 347.73f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 318.00f,350.43f, 318.47f,353.12f, px,py);
		if ((350.43f - py) * (353.12f - py) < 0.0f) {
			f32 c_x = 318.00f + (py - 350.43f) * (318.47f - 318.00f) / (353.12f - 350.43f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 318.47f,353.12f, 318.96f,355.80f, px,py);
		if ((353.12f - py) * (355.80f - py) < 0.0f) {
			f32 c_x = 318.47f + (py - 353.12f) * (318.96f - 318.47f) / (355.80f - 353.12f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 318.96f,355.80f, 319.44f,358.49f, px,py);
		if ((355.80f - py) * (358.49f - py) < 0.0f) {
			f32 c_x = 318.96f + (py - 355.80f) * (319.44f - 318.96f) / (358.49f - 355.80f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 319.44f,358.49f, 320.58f,362.98f, px,py);
		if ((358.49f - py) * (362.98f - py) < 0.0f) {
			f32 c_x = 319.44f + (py - 358.49f) * (320.58f - 319.44f) / (362.98f - 358.49f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 320.58f,362.98f, 321.94f,367.45f, px,py);
		if ((362.98f - py) * (367.45f - py) < 0.0f) {
			f32 c_x = 320.58f + (py - 362.98f) * (321.94f - 320.58f) / (367.45f - 362.98f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 321.94f,367.45f, 323.77f,371.73f, px,py);
		if ((367.45f - py) * (371.73f - py) < 0.0f) {
			f32 c_x = 321.94f + (py - 367.45f) * (323.77f - 321.94f) / (371.73f - 367.45f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 323.77f,371.73f, 326.29f,375.64f, px,py);
		if ((371.73f - py) * (375.64f - py) < 0.0f) {
			f32 c_x = 323.77f + (py - 371.73f) * (326.29f - 323.77f) / (375.64f - 371.73f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 326.29f,375.64f, 330.33f,378.90f, px,py);
		if ((375.64f - py) * (378.90f - py) < 0.0f) {
			f32 c_x = 326.29f + (py - 375.64f) * (330.33f - 326.29f) / (378.90f - 375.64f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 330.33f,378.90f, 335.81f,381.80f, px,py);
		if ((378.90f - py) * (381.80f - py) < 0.0f) {
			f32 c_x = 330.33f + (py - 378.90f) * (335.81f - 330.33f) / (381.80f - 378.90f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 335.81f,381.80f, 340.80f,383.93f, px,py);
		if ((381.80f - py) * (383.93f - py) < 0.0f) {
			f32 c_x = 335.81f + (py - 381.80f) * (340.80f - 335.81f) / (383.93f - 381.80f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 340.80f,383.93f, 343.34f,384.84f, px,py);
		if ((383.93f - py) * (384.84f - py) < 0.0f) {
			f32 c_x = 340.80f + (py - 383.93f) * (343.34f - 340.80f) / (384.84f - 383.93f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 343.34f,384.84f, 344.30f,384.68f, px,py);
		if ((384.84f - py) * (384.68f - py) < 0.0f) {
			f32 c_x = 343.34f + (py - 384.84f) * (344.30f - 343.34f) / (384.68f - 384.84f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 344.30f,384.68f, 345.13f,383.93f, px,py);
		if ((384.68f - py) * (383.93f - py) < 0.0f) {
			f32 c_x = 344.30f + (py - 384.68f) * (345.13f - 344.30f) / (383.93f - 384.68f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 345.13f,383.93f, 345.90f,382.94f, px,py);
		if ((383.93f - py) * (382.94f - py) < 0.0f) {
			f32 c_x = 345.13f + (py - 383.93f) * (345.90f - 345.13f) / (382.94f - 383.93f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 345.90f,382.94f, 346.70f,382.07f, px,py);
		if ((382.94f - py) * (382.07f - py) < 0.0f) {
			f32 c_x = 345.90f + (py - 382.94f) * (346.70f - 345.90f) / (382.07f - 382.94f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 346.70f,382.07f, 355.93f,372.45f, px,py);
		if ((382.07f - py) * (372.45f - py) < 0.0f) {
			f32 c_x = 346.70f + (py - 382.07f) * (355.93f - 346.70f) / (372.45f - 382.07f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 355.93f,372.45f, 365.63f,363.32f, px,py);
		if ((372.45f - py) * (363.32f - py) < 0.0f) {
			f32 c_x = 355.93f + (py - 372.45f) * (365.63f - 355.93f) / (363.32f - 372.45f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 365.63f,363.32f, 375.65f,354.54f, px,py);
		if ((363.32f - py) * (354.54f - py) < 0.0f) {
			f32 c_x = 365.63f + (py - 363.32f) * (375.65f - 365.63f) / (354.54f - 363.32f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 375.65f,354.54f, 385.83f,345.94f, px,py);
		if ((354.54f - py) * (345.94f - py) < 0.0f) {
			f32 c_x = 375.65f + (py - 354.54f) * (385.83f - 375.65f) / (345.94f - 354.54f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 385.83f,345.94f, 387.76f,344.28f, px,py);
		if ((345.94f - py) * (344.28f - py) < 0.0f) {
			f32 c_x = 385.83f + (py - 345.94f) * (387.76f - 385.83f) / (344.28f - 345.94f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 387.76f,344.28f, 390.27f,342.23f, px,py);
		if ((344.28f - py) * (342.23f - py) < 0.0f) {
			f32 c_x = 387.76f + (py - 344.28f) * (390.27f - 387.76f) / (342.23f - 344.28f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 390.27f,342.23f, 392.57f,339.98f, px,py);
		if ((342.23f - py) * (339.98f - py) < 0.0f) {
			f32 c_x = 390.27f + (py - 342.23f) * (392.57f - 390.27f) / (339.98f - 342.23f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 392.57f,339.98f, 393.91f,337.72f, px,py);
		if ((339.98f - py) * (337.72f - py) < 0.0f) {
			f32 c_x = 392.57f + (py - 339.98f) * (393.91f - 392.57f) / (337.72f - 339.98f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 393.91f,337.72f, 394.01f,337.26f, px,py);
		if ((337.72f - py) * (337.26f - py) < 0.0f) {
			f32 c_x = 393.91f + (py - 337.72f) * (394.01f - 393.91f) / (337.26f - 337.72f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 394.01f,337.26f, 394.06f,336.77f, px,py);
		if ((337.26f - py) * (336.77f - py) < 0.0f) {
			f32 c_x = 394.01f + (py - 337.26f) * (394.06f - 394.01f) / (336.77f - 337.26f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 394.06f,336.77f, 394.00f,336.32f, px,py);
		if ((336.77f - py) * (336.32f - py) < 0.0f) {
			f32 c_x = 394.06f + (py - 336.77f) * (394.00f - 394.06f) / (336.32f - 336.77f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 394.00f,336.32f, 393.75f,335.99f, px,py);
		if ((336.32f - py) * (335.99f - py) < 0.0f) {
			f32 c_x = 394.00f + (py - 336.32f) * (393.75f - 394.00f) / (335.99f - 336.32f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 393.75f,335.99f, 387.02f,331.07f, px,py);
		if ((335.99f - py) * (331.07f - py) < 0.0f) {
			f32 c_x = 393.75f + (py - 335.99f) * (387.02f - 393.75f) / (331.07f - 335.99f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 387.02f,331.07f, 383.64f,328.65f, px,py);
		if ((331.07f - py) * (328.65f - py) < 0.0f) {
			f32 c_x = 387.02f + (py - 331.07f) * (383.64f - 387.02f) / (328.65f - 331.07f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 383.64f,328.65f, 381.16f,327.80f, px,py);
		if ((328.65f - py) * (327.80f - py) < 0.0f) {
			f32 c_x = 383.64f + (py - 328.65f) * (381.16f - 383.64f) / (327.80f - 328.65f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 381.16f,327.80f, 377.09f,327.60f, px,py);
		if ((327.80f - py) * (327.60f - py) < 0.0f) {
			f32 c_x = 381.16f + (py - 327.80f) * (377.09f - 381.16f) / (327.60f - 327.80f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 377.09f,327.60f, 372.52f,328.26f, px,py);
		if ((327.60f - py) * (328.26f - py) < 0.0f) {
			f32 c_x = 377.09f + (py - 327.60f) * (372.52f - 377.09f) / (328.26f - 327.60f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 372.52f,328.26f, 368.24f,329.62f, px,py);
		if ((328.26f - py) * (329.62f - py) < 0.0f) {
			f32 c_x = 372.52f + (py - 328.26f) * (368.24f - 372.52f) / (329.62f - 328.26f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 368.24f,329.62f, 365.11f,332.34f, px,py);
		if ((329.62f - py) * (332.34f - py) < 0.0f) {
			f32 c_x = 368.24f + (py - 329.62f) * (365.11f - 368.24f) / (332.34f - 329.62f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 365.11f,332.34f, 363.98f,337.06f, px,py);
		if ((332.34f - py) * (337.06f - py) < 0.0f) {
			f32 c_x = 365.11f + (py - 332.34f) * (363.98f - 365.11f) / (337.06f - 332.34f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 363.98f,337.06f, 364.62f,341.13f, px,py);
		if ((337.06f - py) * (341.13f - py) < 0.0f) {
			f32 c_x = 363.98f + (py - 337.06f) * (364.62f - 363.98f) / (341.13f - 337.06f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 364.62f,341.13f, 366.07f,345.01f, px,py);
		if ((341.13f - py) * (345.01f - py) < 0.0f) {
			f32 c_x = 364.62f + (py - 341.13f) * (366.07f - 364.62f) / (345.01f - 341.13f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 366.07f,345.01f, 367.94f,348.72f, px,py);
		if ((345.01f - py) * (348.72f - py) < 0.0f) {
			f32 c_x = 366.07f + (py - 345.01f) * (367.94f - 366.07f) / (348.72f - 345.01f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 367.94f,348.72f, 369.85f,352.30f, px,py);
		if ((348.72f - py) * (352.30f - py) < 0.0f) {
			f32 c_x = 367.94f + (py - 348.72f) * (369.85f - 367.94f) / (352.30f - 348.72f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 369.85f,352.30f, 374.80f,360.35f, px,py);
		if ((352.30f - py) * (360.35f - py) < 0.0f) {
			f32 c_x = 369.85f + (py - 352.30f) * (374.80f - 369.85f) / (360.35f - 352.30f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 374.80f,360.35f, 374.76f,360.28f, px,py);
		if ((360.35f - py) * (360.28f - py) < 0.0f) {
			f32 c_x = 374.80f + (py - 360.35f) * (374.76f - 374.80f) / (360.28f - 360.35f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 374.76f,360.28f, 374.55f,359.87f, px,py);
		if ((360.28f - py) * (359.87f - py) < 0.0f) {
			f32 c_x = 374.76f + (py - 360.28f) * (374.55f - 374.76f) / (359.87f - 360.28f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 374.55f,359.87f, 379.01f,366.91f, px,py);
		if ((359.87f - py) * (366.91f - py) < 0.0f) {
			f32 c_x = 374.55f + (py - 359.87f) * (379.01f - 374.55f) / (366.91f - 359.87f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 379.01f,366.91f, 380.00f,368.40f, px,py);
		if ((366.91f - py) * (368.40f - py) < 0.0f) {
			f32 c_x = 379.01f + (py - 366.91f) * (380.00f - 379.01f) / (368.40f - 366.91f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 380.00f,368.40f, 381.62f,371.00f, px,py);
		if ((368.40f - py) * (371.00f - py) < 0.0f) {
			f32 c_x = 380.00f + (py - 368.40f) * (381.62f - 380.00f) / (371.00f - 368.40f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 381.62f,371.00f, 383.06f,373.86f, px,py);
		if ((371.00f - py) * (373.86f - py) < 0.0f) {
			f32 c_x = 381.62f + (py - 371.00f) * (383.06f - 381.62f) / (373.86f - 371.00f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 383.06f,373.86f, 383.54f,376.17f, px,py);
		if ((373.86f - py) * (376.17f - py) < 0.0f) {
			f32 c_x = 383.06f + (py - 373.86f) * (383.54f - 383.06f) / (376.17f - 373.86f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 383.54f,376.17f, 383.29f,376.66f, px,py);
		if ((376.17f - py) * (376.66f - py) < 0.0f) {
			f32 c_x = 383.54f + (py - 376.17f) * (383.29f - 383.54f) / (376.66f - 376.17f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 383.29f,376.66f, 382.82f,377.00f, px,py);
		if ((376.66f - py) * (377.00f - py) < 0.0f) {
			f32 c_x = 383.29f + (py - 376.66f) * (382.82f - 383.29f) / (377.00f - 376.66f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 382.82f,377.00f, 382.22f,377.23f, px,py);
		if ((377.00f - py) * (377.23f - py) < 0.0f) {
			f32 c_x = 382.82f + (py - 377.00f) * (382.22f - 382.82f) / (377.23f - 377.00f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 382.22f,377.23f, 381.63f,377.37f, px,py);
		if ((377.23f - py) * (377.37f - py) < 0.0f) {
			f32 c_x = 382.22f + (py - 377.23f) * (381.63f - 382.22f) / (377.37f - 377.23f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 381.63f,377.37f, 380.21f,377.50f, px,py);
		if ((377.37f - py) * (377.50f - py) < 0.0f) {
			f32 c_x = 381.63f + (py - 377.37f) * (380.21f - 381.63f) / (377.50f - 377.37f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 380.21f,377.50f, 378.79f,377.50f, px,py);
		if ((377.50f - py) * (377.50f - py) < 0.0f) {
			f32 c_x = 380.21f + (py - 377.50f) * (378.79f - 380.21f) / (377.50f - 377.50f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 378.79f,377.50f, 377.35f,377.45f, px,py);
		if ((377.50f - py) * (377.45f - py) < 0.0f) {
			f32 c_x = 378.79f + (py - 377.50f) * (377.35f - 378.79f) / (377.45f - 377.50f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 377.35f,377.45f, 375.92f,377.42f, px,py);
		if ((377.45f - py) * (377.42f - py) < 0.0f) {
			f32 c_x = 377.35f + (py - 377.45f) * (375.92f - 377.35f) / (377.42f - 377.45f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 375.92f,377.42f, 368.17f,376.68f, px,py);
		if ((377.42f - py) * (376.68f - py) < 0.0f) {
			f32 c_x = 375.92f + (py - 377.42f) * (368.17f - 375.92f) / (376.68f - 377.42f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 368.17f,376.68f, 360.45f,375.69f, px,py);
		if ((376.68f - py) * (375.69f - py) < 0.0f) {
			f32 c_x = 368.17f + (py - 376.68f) * (360.45f - 368.17f) / (375.69f - 376.68f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 360.45f,375.69f, 352.75f,374.46f, px,py);
		if ((375.69f - py) * (374.46f - py) < 0.0f) {
			f32 c_x = 360.45f + (py - 375.69f) * (352.75f - 360.45f) / (374.46f - 375.69f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 352.75f,374.46f, 345.10f,373.02f, px,py);
		if ((374.46f - py) * (373.02f - py) < 0.0f) {
			f32 c_x = 352.75f + (py - 374.46f) * (345.10f - 352.75f) / (373.02f - 374.46f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 345.10f,373.02f, 343.06f,372.62f, px,py);
		if ((373.02f - py) * (372.62f - py) < 0.0f) {
			f32 c_x = 345.10f + (py - 373.02f) * (343.06f - 345.10f) / (372.62f - 373.02f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 343.06f,372.62f, 341.01f,372.22f, px,py);
		if ((372.62f - py) * (372.22f - py) < 0.0f) {
			f32 c_x = 343.06f + (py - 372.62f) * (341.01f - 343.06f) / (372.22f - 372.62f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 341.01f,372.22f, 338.99f,371.74f, px,py);
		if ((372.22f - py) * (371.74f - py) < 0.0f) {
			f32 c_x = 341.01f + (py - 372.22f) * (338.99f - 341.01f) / (371.74f - 372.22f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 338.99f,371.74f, 337.01f,371.13f, px,py);
		if ((371.74f - py) * (371.13f - py) < 0.0f) {
			f32 c_x = 338.99f + (py - 371.74f) * (337.01f - 338.99f) / (371.13f - 371.74f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 337.01f,371.13f, 335.71f,370.49f, px,py);
		if ((371.13f - py) * (370.49f - py) < 0.0f) {
			f32 c_x = 337.01f + (py - 371.13f) * (335.71f - 337.01f) / (370.49f - 371.13f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 335.71f,370.49f, 334.23f,369.60f, px,py);
		if ((370.49f - py) * (369.60f - py) < 0.0f) {
			f32 c_x = 335.71f + (py - 370.49f) * (334.23f - 335.71f) / (369.60f - 370.49f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 334.23f,369.60f, 333.26f,368.89f, px,py);
		if ((369.60f - py) * (368.89f - py) < 0.0f) {
			f32 c_x = 334.23f + (py - 369.60f) * (333.26f - 334.23f) / (368.89f - 369.60f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 333.26f,368.89f, 333.44f,368.82f, px,py);
		if ((368.89f - py) * (368.82f - py) < 0.0f) {
			f32 c_x = 333.26f + (py - 368.89f) * (333.44f - 333.26f) / (368.82f - 368.89f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 333.44f,368.82f, 336.59f,370.18f, px,py);
		if ((368.82f - py) * (370.18f - py) < 0.0f) {
			f32 c_x = 333.44f + (py - 368.82f) * (336.59f - 333.44f) / (370.18f - 368.82f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 336.59f,370.18f, 339.68f,371.66f, px,py);
		if ((370.18f - py) * (371.66f - py) < 0.0f) {
			f32 c_x = 336.59f + (py - 370.18f) * (339.68f - 336.59f) / (371.66f - 370.18f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 339.68f,371.66f, 342.76f,373.18f, px,py);
		if ((371.66f - py) * (373.18f - py) < 0.0f) {
			f32 c_x = 339.68f + (py - 371.66f) * (342.76f - 339.68f) / (373.18f - 371.66f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 342.76f,373.18f, 345.84f,374.68f, px,py);
		if ((373.18f - py) * (374.68f - py) < 0.0f) {
			f32 c_x = 342.76f + (py - 373.18f) * (345.84f - 342.76f) / (374.68f - 373.18f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 345.84f,374.68f, 343.85f,373.60f, px,py);
		if ((374.68f - py) * (373.60f - py) < 0.0f) {
			f32 c_x = 345.84f + (py - 374.68f) * (343.85f - 345.84f) / (373.60f - 374.68f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 343.85f,373.60f, 339.48f,371.22f, px,py);
		if ((373.60f - py) * (371.22f - py) < 0.0f) {
			f32 c_x = 343.85f + (py - 373.60f) * (339.48f - 343.85f) / (371.22f - 373.60f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 339.48f,371.22f, 335.10f,368.83f, px,py);
		if ((371.22f - py) * (368.83f - py) < 0.0f) {
			f32 c_x = 339.48f + (py - 371.22f) * (335.10f - 339.48f) / (368.83f - 371.22f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 335.10f,368.83f, 333.11f,367.75f, px,py);
		if ((368.83f - py) * (367.75f - py) < 0.0f) {
			f32 c_x = 335.10f + (py - 368.83f) * (333.11f - 335.10f) / (367.75f - 368.83f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 333.11f,367.75f, 335.90f,370.25f, px,py);
		if ((367.75f - py) * (370.25f - py) < 0.0f) {
			f32 c_x = 333.11f + (py - 367.75f) * (335.90f - 333.11f) / (370.25f - 367.75f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 335.90f,370.25f, 338.68f,372.77f, px,py);
		if ((370.25f - py) * (372.77f - py) < 0.0f) {
			f32 c_x = 335.90f + (py - 370.25f) * (338.68f - 335.90f) / (372.77f - 370.25f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 338.68f,372.77f, 341.49f,375.25f, px,py);
		if ((372.77f - py) * (375.25f - py) < 0.0f) {
			f32 c_x = 338.68f + (py - 372.77f) * (341.49f - 338.68f) / (375.25f - 372.77f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 341.49f,375.25f, 344.37f,377.64f, px,py);
		if ((375.25f - py) * (377.64f - py) < 0.0f) {
			f32 c_x = 341.49f + (py - 375.25f) * (344.37f - 341.49f) / (377.64f - 375.25f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 344.37f,377.64f, 346.76f,378.72f, px,py);
		if ((377.64f - py) * (378.72f - py) < 0.0f) {
			f32 c_x = 344.37f + (py - 377.64f) * (346.76f - 344.37f) / (378.72f - 377.64f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 346.76f,378.72f, 350.05f,379.51f, px,py);
		if ((378.72f - py) * (379.51f - py) < 0.0f) {
			f32 c_x = 346.76f + (py - 378.72f) * (350.05f - 346.76f) / (379.51f - 378.72f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 350.05f,379.51f, 353.09f,380.03f, px,py);
		if ((379.51f - py) * (380.03f - py) < 0.0f) {
			f32 c_x = 350.05f + (py - 379.51f) * (353.09f - 350.05f) / (380.03f - 379.51f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 353.09f,380.03f, 354.73f,380.27f, px,py);
		if ((380.03f - py) * (380.27f - py) < 0.0f) {
			f32 c_x = 353.09f + (py - 380.03f) * (354.73f - 353.09f) / (380.27f - 380.03f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 354.73f,380.27f, 362.69f,381.63f, px,py);
		if ((380.27f - py) * (381.63f - py) < 0.0f) {
			f32 c_x = 354.73f + (py - 380.27f) * (362.69f - 354.73f) / (381.63f - 380.27f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 362.69f,381.63f, 370.66f,382.91f, px,py);
		if ((381.63f - py) * (382.91f - py) < 0.0f) {
			f32 c_x = 362.69f + (py - 381.63f) * (370.66f - 362.69f) / (382.91f - 381.63f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 370.66f,382.91f, 378.65f,384.09f, px,py);
		if ((382.91f - py) * (384.09f - py) < 0.0f) {
			f32 c_x = 370.66f + (py - 382.91f) * (378.65f - 370.66f) / (384.09f - 382.91f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 378.65f,384.09f, 386.65f,385.16f, px,py);
		if ((384.09f - py) * (385.16f - py) < 0.0f) {
			f32 c_x = 378.65f + (py - 384.09f) * (386.65f - 378.65f) / (385.16f - 384.09f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 386.65f,385.16f, 388.44f,385.17f, px,py);
		if ((385.16f - py) * (385.17f - py) < 0.0f) {
			f32 c_x = 386.65f + (py - 385.16f) * (388.44f - 386.65f) / (385.17f - 385.16f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 388.44f,385.17f, 390.25f,385.25f, px,py);
		if ((385.17f - py) * (385.25f - py) < 0.0f) {
			f32 c_x = 388.44f + (py - 385.17f) * (390.25f - 388.44f) / (385.25f - 385.17f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 390.25f,385.25f, 392.03f,385.20f, px,py);
		if ((385.25f - py) * (385.20f - py) < 0.0f) {
			f32 c_x = 390.25f + (py - 385.25f) * (392.03f - 390.25f) / (385.20f - 385.25f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 392.03f,385.20f, 393.77f,384.85f, px,py);
		if ((385.20f - py) * (384.85f - py) < 0.0f) {
			f32 c_x = 392.03f + (py - 385.20f) * (393.77f - 392.03f) / (384.85f - 385.20f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 393.77f,384.85f, 395.74f,383.47f, px,py);
		if ((384.85f - py) * (383.47f - py) < 0.0f) {
			f32 c_x = 393.77f + (py - 384.85f) * (395.74f - 393.77f) / (383.47f - 384.85f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 395.74f,383.47f, 396.05f,381.57f, px,py);
		if ((383.47f - py) * (381.57f - py) < 0.0f) {
			f32 c_x = 395.74f + (py - 383.47f) * (396.05f - 395.74f) / (381.57f - 383.47f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 396.05f,381.57f, 395.38f,379.53f, px,py);
		if ((381.57f - py) * (379.53f - py) < 0.0f) {
			f32 c_x = 396.05f + (py - 381.57f) * (395.38f - 396.05f) / (379.53f - 381.57f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 395.38f,379.53f, 394.44f,377.72f, px,py);
		if ((379.53f - py) * (377.72f - py) < 0.0f) {
			f32 c_x = 395.38f + (py - 379.53f) * (394.44f - 395.38f) / (377.72f - 379.53f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 394.44f,377.72f, 393.56f,376.25f, px,py);
		if ((377.72f - py) * (376.25f - py) < 0.0f) {
			f32 c_x = 394.44f + (py - 377.72f) * (393.56f - 394.44f) / (376.25f - 377.72f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 393.56f,376.25f, 392.61f,374.83f, px,py);
		if ((376.25f - py) * (374.83f - py) < 0.0f) {
			f32 c_x = 393.56f + (py - 376.25f) * (392.61f - 393.56f) / (374.83f - 376.25f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 392.61f,374.83f, 391.61f,373.42f, px,py);
		if ((374.83f - py) * (373.42f - py) < 0.0f) {
			f32 c_x = 392.61f + (py - 374.83f) * (391.61f - 392.61f) / (373.42f - 374.83f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 391.61f,373.42f, 390.64f,372.01f, px,py);
		if ((373.42f - py) * (372.01f - py) < 0.0f) {
			f32 c_x = 391.61f + (py - 373.42f) * (390.64f - 391.61f) / (372.01f - 373.42f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 390.64f,372.01f, 387.35f,367.10f, px,py);
		if ((372.01f - py) * (367.10f - py) < 0.0f) {
			f32 c_x = 390.64f + (py - 372.01f) * (387.35f - 390.64f) / (367.10f - 372.01f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 387.35f,367.10f, 385.93f,364.97f, px,py);
		if ((367.10f - py) * (364.97f - py) < 0.0f) {
			f32 c_x = 387.35f + (py - 367.10f) * (385.93f - 387.35f) / (364.97f - 367.10f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 385.93f,364.97f, 384.52f,362.72f, px,py);
		if ((364.97f - py) * (362.72f - py) < 0.0f) {
			f32 c_x = 385.93f + (py - 364.97f) * (384.52f - 385.93f) / (362.72f - 364.97f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 384.52f,362.72f, 381.25f,357.46f, px,py);
		if ((362.72f - py) * (357.46f - py) < 0.0f) {
			f32 c_x = 384.52f + (py - 362.72f) * (381.25f - 384.52f) / (357.46f - 362.72f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 381.25f,357.46f, 379.27f,353.62f, px,py);
		if ((357.46f - py) * (353.62f - py) < 0.0f) {
			f32 c_x = 381.25f + (py - 357.46f) * (379.27f - 381.25f) / (353.62f - 357.46f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 379.27f,353.62f, 377.11f,348.73f, px,py);
		if ((353.62f - py) * (348.73f - py) < 0.0f) {
			f32 c_x = 379.27f + (py - 353.62f) * (377.11f - 379.27f) / (348.73f - 353.62f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 377.11f,348.73f, 375.96f,343.67f, px,py);
		if ((348.73f - py) * (343.67f - py) < 0.0f) {
			f32 c_x = 377.11f + (py - 348.73f) * (375.96f - 377.11f) / (343.67f - 348.73f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 375.96f,343.67f, 377.03f,339.32f, px,py);
		if ((343.67f - py) * (339.32f - py) < 0.0f) {
			f32 c_x = 375.96f + (py - 343.67f) * (377.03f - 375.96f) / (339.32f - 343.67f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 377.03f,339.32f, 378.56f,337.98f, px,py);
		if ((339.32f - py) * (337.98f - py) < 0.0f) {
			f32 c_x = 377.03f + (py - 339.32f) * (378.56f - 377.03f) / (337.98f - 339.32f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 378.56f,337.98f, 380.63f,337.07f, px,py);
		if ((337.98f - py) * (337.07f - py) < 0.0f) {
			f32 c_x = 378.56f + (py - 337.98f) * (380.63f - 378.56f) / (337.07f - 337.98f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 380.63f,337.07f, 382.84f,336.51f, px,py);
		if ((337.07f - py) * (336.51f - py) < 0.0f) {
			f32 c_x = 380.63f + (py - 337.07f) * (382.84f - 380.63f) / (336.51f - 337.07f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 382.84f,336.51f, 384.78f,336.22f, px,py);
		if ((336.51f - py) * (336.22f - py) < 0.0f) {
			f32 c_x = 382.84f + (py - 336.51f) * (384.78f - 382.84f) / (336.22f - 336.51f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 384.78f,336.22f, 385.74f,336.15f, px,py);
		if ((336.22f - py) * (336.15f - py) < 0.0f) {
			f32 c_x = 384.78f + (py - 336.22f) * (385.74f - 384.78f) / (336.15f - 336.22f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 385.74f,336.15f, 386.70f,336.16f, px,py);
		if ((336.15f - py) * (336.16f - py) < 0.0f) {
			f32 c_x = 385.74f + (py - 336.15f) * (386.70f - 385.74f) / (336.16f - 336.15f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 386.70f,336.16f, 387.66f,336.18f, px,py);
		if ((336.16f - py) * (336.18f - py) < 0.0f) {
			f32 c_x = 386.70f + (py - 336.16f) * (387.66f - 386.70f) / (336.18f - 336.16f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 387.66f,336.18f, 388.63f,336.20f, px,py);
		if ((336.18f - py) * (336.20f - py) < 0.0f) {
			f32 c_x = 387.66f + (py - 336.18f) * (388.63f - 387.66f) / (336.20f - 336.18f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 388.63f,336.20f, 391.73f,336.80f, px,py);
		if ((336.20f - py) * (336.80f - py) < 0.0f) {
			f32 c_x = 388.63f + (py - 336.20f) * (391.73f - 388.63f) / (336.80f - 336.20f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 391.73f,336.80f, 391.39f,336.29f, px,py);
		if ((336.80f - py) * (336.29f - py) < 0.0f) {
			f32 c_x = 391.73f + (py - 336.80f) * (391.39f - 391.73f) / (336.29f - 336.80f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 391.39f,336.29f, 387.61f,334.14f, px,py);
		if ((336.29f - py) * (334.14f - py) < 0.0f) {
			f32 c_x = 391.39f + (py - 336.29f) * (387.61f - 391.39f) / (334.14f - 336.29f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 387.61f,334.14f, 380.39f,329.82f, px,py);
		if ((334.14f - py) * (329.82f - py) < 0.0f) {
			f32 c_x = 387.61f + (py - 334.14f) * (380.39f - 387.61f) / (329.82f - 334.14f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 380.39f,329.82f, 380.38f,329.80f, px,py);
		if ((329.82f - py) * (329.80f - py) < 0.0f) {
			f32 c_x = 380.39f + (py - 329.82f) * (380.38f - 380.39f) / (329.80f - 329.82f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 380.38f,329.80f, 380.69f,329.99f, px,py);
		if ((329.80f - py) * (329.99f - py) < 0.0f) {
			f32 c_x = 380.38f + (py - 329.80f) * (380.69f - 380.38f) / (329.99f - 329.80f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 380.69f,329.99f, 381.06f,330.28f, px,py);
		if ((329.99f - py) * (330.28f - py) < 0.0f) {
			f32 c_x = 380.69f + (py - 329.99f) * (381.06f - 380.69f) / (330.28f - 329.99f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 381.06f,330.28f, 381.27f,330.60f, px,py);
		if ((330.28f - py) * (330.60f - py) < 0.0f) {
			f32 c_x = 381.06f + (py - 330.28f) * (381.27f - 381.06f) / (330.60f - 330.28f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 381.27f,330.60f, 381.01f,331.86f, px,py);
		if ((330.60f - py) * (331.86f - py) < 0.0f) {
			f32 c_x = 381.27f + (py - 330.60f) * (381.01f - 381.27f) / (331.86f - 330.60f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 381.01f,331.86f, 380.22f,333.25f, px,py);
		if ((331.86f - py) * (333.25f - py) < 0.0f) {
			f32 c_x = 381.01f + (py - 331.86f) * (380.22f - 381.01f) / (333.25f - 331.86f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 380.22f,333.25f, 379.29f,334.47f, px,py);
		if ((333.25f - py) * (334.47f - py) < 0.0f) {
			f32 c_x = 380.22f + (py - 333.25f) * (379.29f - 380.22f) / (334.47f - 333.25f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 379.29f,334.47f, 378.63f,335.24f, px,py);
		if ((334.47f - py) * (335.24f - py) < 0.0f) {
			f32 c_x = 379.29f + (py - 334.47f) * (378.63f - 379.29f) / (335.24f - 334.47f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 378.63f,335.24f, 377.70f,336.23f, px,py);
		if ((335.24f - py) * (336.23f - py) < 0.0f) {
			f32 c_x = 378.63f + (py - 335.24f) * (377.70f - 378.63f) / (336.23f - 335.24f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 377.70f,336.23f, 376.74f,337.19f, px,py);
		if ((336.23f - py) * (337.19f - py) < 0.0f) {
			f32 c_x = 377.70f + (py - 336.23f) * (376.74f - 377.70f) / (337.19f - 336.23f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 376.74f,337.19f, 375.77f,338.14f, px,py);
		if ((337.19f - py) * (338.14f - py) < 0.0f) {
			f32 c_x = 376.74f + (py - 337.19f) * (375.77f - 376.74f) / (338.14f - 337.19f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 375.77f,338.14f, 374.81f,339.10f, px,py);
		if ((338.14f - py) * (339.10f - py) < 0.0f) {
			f32 c_x = 375.77f + (py - 338.14f) * (374.81f - 375.77f) / (339.10f - 338.14f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 374.81f,339.10f, 370.01f,343.64f, px,py);
		if ((339.10f - py) * (343.64f - py) < 0.0f) {
			f32 c_x = 374.81f + (py - 339.10f) * (370.01f - 374.81f) / (343.64f - 339.10f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 370.01f,343.64f, 365.18f,348.12f, px,py);
		if ((343.64f - py) * (348.12f - py) < 0.0f) {
			f32 c_x = 370.01f + (py - 343.64f) * (365.18f - 370.01f) / (348.12f - 343.64f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 365.18f,348.12f, 360.30f,352.56f, px,py);
		if ((348.12f - py) * (352.56f - py) < 0.0f) {
			f32 c_x = 365.18f + (py - 348.12f) * (360.30f - 365.18f) / (352.56f - 348.12f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 360.30f,352.56f, 355.38f,356.97f, px,py);
		if ((352.56f - py) * (356.97f - py) < 0.0f) {
			f32 c_x = 360.30f + (py - 352.56f) * (355.38f - 360.30f) / (356.97f - 352.56f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 355.38f,356.97f, 352.12f,359.87f, px,py);
		if ((356.97f - py) * (359.87f - py) < 0.0f) {
			f32 c_x = 355.38f + (py - 356.97f) * (352.12f - 355.38f) / (359.87f - 356.97f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 352.12f,359.87f, 347.97f,363.53f, px,py);
		if ((359.87f - py) * (363.53f - py) < 0.0f) {
			f32 c_x = 352.12f + (py - 359.87f) * (347.97f - 352.12f) / (363.53f - 359.87f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 347.97f,363.53f, 343.78f,367.20f, px,py);
		if ((363.53f - py) * (367.20f - py) < 0.0f) {
			f32 c_x = 347.97f + (py - 363.53f) * (343.78f - 347.97f) / (367.20f - 363.53f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 343.78f,367.20f, 340.37f,370.13f, px,py);
		if ((367.20f - py) * (370.13f - py) < 0.0f) {
			f32 c_x = 343.78f + (py - 367.20f) * (340.37f - 343.78f) / (370.13f - 367.20f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 340.37f,370.13f, 339.03f,371.25f, px,py);
		if ((370.13f - py) * (371.25f - py) < 0.0f) {
			f32 c_x = 340.37f + (py - 370.13f) * (339.03f - 340.37f) / (371.25f - 370.13f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 339.03f,371.25f, 337.67f,372.36f, px,py);
		if ((371.25f - py) * (372.36f - py) < 0.0f) {
			f32 c_x = 339.03f + (py - 371.25f) * (337.67f - 339.03f) / (372.36f - 371.25f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 337.67f,372.36f, 336.31f,373.46f, px,py);
		if ((372.36f - py) * (373.46f - py) < 0.0f) {
			f32 c_x = 337.67f + (py - 372.36f) * (336.31f - 337.67f) / (373.46f - 372.36f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 336.31f,373.46f, 334.95f,374.56f, px,py);
		if ((373.46f - py) * (374.56f - py) < 0.0f) {
			f32 c_x = 336.31f + (py - 373.46f) * (334.95f - 336.31f) / (374.56f - 373.46f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 334.95f,374.56f, 331.65f,376.35f, px,py);
		if ((374.56f - py) * (376.35f - py) < 0.0f) {
			f32 c_x = 334.95f + (py - 374.56f) * (331.65f - 334.95f) / (376.35f - 374.56f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 331.65f,376.35f, 331.73f,377.34f, px,py);
		if ((376.35f - py) * (377.34f - py) < 0.0f) {
			f32 c_x = 331.65f + (py - 376.35f) * (331.73f - 331.65f) / (377.34f - 376.35f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 331.73f,377.34f, 335.10f,379.04f, px,py);
		if ((377.34f - py) * (379.04f - py) < 0.0f) {
			f32 c_x = 331.73f + (py - 377.34f) * (335.10f - 331.73f) / (379.04f - 377.34f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 335.10f,379.04f, 341.69f,382.94f, px,py);
		if ((379.04f - py) * (382.94f - py) < 0.0f) {
			f32 c_x = 335.10f + (py - 379.04f) * (341.69f - 335.10f) / (382.94f - 379.04f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 341.69f,382.94f, 341.76f,383.02f, px,py);
		if ((382.94f - py) * (383.02f - py) < 0.0f) {
			f32 c_x = 341.69f + (py - 382.94f) * (341.76f - 341.69f) / (383.02f - 382.94f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 341.76f,383.02f, 340.96f,382.54f, px,py);
		if ((383.02f - py) * (382.54f - py) < 0.0f) {
			f32 c_x = 341.76f + (py - 383.02f) * (340.96f - 341.76f) / (382.54f - 383.02f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 340.96f,382.54f, 339.85f,381.81f, px,py);
		if ((382.54f - py) * (381.81f - py) < 0.0f) {
			f32 c_x = 340.96f + (py - 382.54f) * (339.85f - 340.96f) / (381.81f - 382.54f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 339.85f,381.81f, 338.96f,381.12f, px,py);
		if ((381.81f - py) * (381.12f - py) < 0.0f) {
			f32 c_x = 339.85f + (py - 381.81f) * (338.96f - 339.85f) / (381.12f - 381.81f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 338.96f,381.12f, 335.83f,377.29f, px,py);
		if ((381.12f - py) * (377.29f - py) < 0.0f) {
			f32 c_x = 338.96f + (py - 381.12f) * (335.83f - 338.96f) / (377.29f - 381.12f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 335.83f,377.29f, 333.49f,372.93f, px,py);
		if ((377.29f - py) * (372.93f - py) < 0.0f) {
			f32 c_x = 335.83f + (py - 377.29f) * (333.49f - 335.83f) / (372.93f - 377.29f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 333.49f,372.93f, 331.67f,368.30f, px,py);
		if ((372.93f - py) * (368.30f - py) < 0.0f) {
			f32 c_x = 333.49f + (py - 372.93f) * (331.67f - 333.49f) / (368.30f - 372.93f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 331.67f,368.30f, 330.08f,363.65f, px,py);
		if ((368.30f - py) * (363.65f - py) < 0.0f) {
			f32 c_x = 331.67f + (py - 368.30f) * (330.08f - 331.67f) / (363.65f - 368.30f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 330.08f,363.65f, 329.40f,360.89f, px,py);
		if ((363.65f - py) * (360.89f - py) < 0.0f) {
			f32 c_x = 330.08f + (py - 363.65f) * (329.40f - 330.08f) / (360.89f - 363.65f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 329.40f,360.89f, 328.69f,358.13f, px,py);
		if ((360.89f - py) * (358.13f - py) < 0.0f) {
			f32 c_x = 329.40f + (py - 360.89f) * (328.69f - 329.40f) / (358.13f - 360.89f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 328.69f,358.13f, 328.02f,355.37f, px,py);
		if ((358.13f - py) * (355.37f - py) < 0.0f) {
			f32 c_x = 328.69f + (py - 358.13f) * (328.02f - 328.69f) / (355.37f - 358.13f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 328.02f,355.37f, 327.43f,352.59f, px,py);
		if ((355.37f - py) * (352.59f - py) < 0.0f) {
			f32 c_x = 328.02f + (py - 355.37f) * (327.43f - 328.02f) / (352.59f - 355.37f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 327.43f,352.59f, 325.18f,336.42f, px,py);
		if ((352.59f - py) * (336.42f - py) < 0.0f) {
			f32 c_x = 327.43f + (py - 352.59f) * (325.18f - 327.43f) / (336.42f - 352.59f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 325.18f,336.42f, 324.54f,319.94f, px,py);
		if ((336.42f - py) * (319.94f - py) < 0.0f) {
			f32 c_x = 325.18f + (py - 336.42f) * (324.54f - 325.18f) / (319.94f - 336.42f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 324.54f,319.94f, 325.78f,303.52f, px,py);
		if ((319.94f - py) * (303.52f - py) < 0.0f) {
			f32 c_x = 324.54f + (py - 319.94f) * (325.78f - 324.54f) / (303.52f - 319.94f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 325.78f,303.52f, 329.16f,287.55f, px,py);
		if ((303.52f - py) * (287.55f - py) < 0.0f) {
			f32 c_x = 325.78f + (py - 303.52f) * (329.16f - 325.78f) / (287.55f - 303.52f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 329.16f,287.55f, 330.28f,284.26f, px,py);
		if ((287.55f - py) * (284.26f - py) < 0.0f) {
			f32 c_x = 329.16f + (py - 287.55f) * (330.28f - 329.16f) / (284.26f - 287.55f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 330.28f,284.26f, 331.59f,281.04f, px,py);
		if ((284.26f - py) * (281.04f - py) < 0.0f) {
			f32 c_x = 330.28f + (py - 284.26f) * (331.59f - 330.28f) / (281.04f - 284.26f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 331.59f,281.04f, 332.98f,277.84f, px,py);
		if ((281.04f - py) * (277.84f - py) < 0.0f) {
			f32 c_x = 331.59f + (py - 281.04f) * (332.98f - 331.59f) / (277.84f - 281.04f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 332.98f,277.84f, 334.33f,274.64f, px,py);
		if ((277.84f - py) * (274.64f - py) < 0.0f) {
			f32 c_x = 332.98f + (py - 277.84f) * (334.33f - 332.98f) / (274.64f - 277.84f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 334.33f,274.64f, 337.52f,270.91f, px,py);
		if ((274.64f - py) * (270.91f - py) < 0.0f) {
			f32 c_x = 334.33f + (py - 274.64f) * (337.52f - 334.33f) / (270.91f - 274.64f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 337.52f,270.91f, 339.99f,266.82f, px,py);
		if ((270.91f - py) * (266.82f - py) < 0.0f) {
			f32 c_x = 337.52f + (py - 270.91f) * (339.99f - 337.52f) / (266.82f - 270.91f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 339.99f,266.82f, 338.81f,263.10f, px,py);
		if ((266.82f - py) * (263.10f - py) < 0.0f) {
			f32 c_x = 339.99f + (py - 266.82f) * (338.81f - 339.99f) / (263.10f - 266.82f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 338.81f,263.10f, 331.04f,260.54f, px,py);
		if ((263.10f - py) * (260.54f - py) < 0.0f) {
			f32 c_x = 338.81f + (py - 263.10f) * (331.04f - 338.81f) / (260.54f - 263.10f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 331.04f,260.54f, 330.35f,261.10f, px,py);
		if ((260.54f - py) * (261.10f - py) < 0.0f) {
			f32 c_x = 331.04f + (py - 260.54f) * (330.35f - 331.04f) / (261.10f - 260.54f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 330.35f,261.10f, 330.98f,262.82f, px,py);
		if ((261.10f - py) * (262.82f - py) < 0.0f) {
			f32 c_x = 330.35f + (py - 261.10f) * (330.98f - 330.35f) / (262.82f - 261.10f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 330.98f,262.82f, 332.03f,265.02f, px,py);
		if ((262.82f - py) * (265.02f - py) < 0.0f) {
			f32 c_x = 330.98f + (py - 262.82f) * (332.03f - 330.98f) / (265.02f - 262.82f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 332.03f,265.02f, 332.61f,267.02f, px,py);
		if ((265.02f - py) * (267.02f - py) < 0.0f) {
			f32 c_x = 332.03f + (py - 265.02f) * (332.61f - 332.03f) / (267.02f - 265.02f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 332.61f,267.02f, 332.55f,269.98f, px,py);
		if ((267.02f - py) * (269.98f - py) < 0.0f) {
			f32 c_x = 332.61f + (py - 267.02f) * (332.55f - 332.61f) / (269.98f - 267.02f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 332.55f,269.98f, 332.29f,272.94f, px,py);
		if ((269.98f - py) * (272.94f - py) < 0.0f) {
			f32 c_x = 332.55f + (py - 269.98f) * (332.29f - 332.55f) / (272.94f - 269.98f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 332.29f,272.94f, 331.90f,275.89f, px,py);
		if ((272.94f - py) * (275.89f - py) < 0.0f) {
			f32 c_x = 332.29f + (py - 272.94f) * (331.90f - 332.29f) / (275.89f - 272.94f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 331.90f,275.89f, 331.41f,278.82f, px,py);
		if ((275.89f - py) * (278.82f - py) < 0.0f) {
			f32 c_x = 331.90f + (py - 275.89f) * (331.41f - 331.90f) / (278.82f - 275.89f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 331.41f,278.82f, 329.49f,288.05f, px,py);
		if ((278.82f - py) * (288.05f - py) < 0.0f) {
			f32 c_x = 331.41f + (py - 278.82f) * (329.49f - 331.41f) / (288.05f - 278.82f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 329.49f,288.05f, 327.25f,296.27f, px,py);
		if ((288.05f - py) * (296.27f - py) < 0.0f) {
			f32 c_x = 329.49f + (py - 288.05f) * (327.25f - 329.49f) / (296.27f - 288.05f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 327.25f,296.27f, 324.68f,304.47f, px,py);
		if ((296.27f - py) * (304.47f - py) < 0.0f) {
			f32 c_x = 327.25f + (py - 296.27f) * (324.68f - 327.25f) / (304.47f - 296.27f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 324.68f,304.47f, 321.72f,313.63f, px,py);
		if ((304.47f - py) * (313.63f - py) < 0.0f) {
			f32 c_x = 324.68f + (py - 304.47f) * (321.72f - 324.68f) / (313.63f - 304.47f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 321.72f,313.63f, 319.64f,318.85f, px,py);
		if ((313.63f - py) * (318.85f - py) < 0.0f) {
			f32 c_x = 321.72f + (py - 313.63f) * (319.64f - 321.72f) / (318.85f - 313.63f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 319.64f,318.85f, 317.60f,324.09f, px,py);
		if ((318.85f - py) * (324.09f - py) < 0.0f) {
			f32 c_x = 319.64f + (py - 318.85f) * (317.60f - 319.64f) / (324.09f - 318.85f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 317.60f,324.09f, 315.49f,329.30f, px,py);
		if ((324.09f - py) * (329.30f - py) < 0.0f) {
			f32 c_x = 317.60f + (py - 324.09f) * (315.49f - 317.60f) / (329.30f - 324.09f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 315.49f,329.30f, 313.20f,334.43f, px,py);
		if ((329.30f - py) * (334.43f - py) < 0.0f) {
			f32 c_x = 315.49f + (py - 329.30f) * (313.20f - 315.49f) / (334.43f - 329.30f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 313.20f,334.43f, 308.40f,343.96f, px,py);
		if ((334.43f - py) * (343.96f - py) < 0.0f) {
			f32 c_x = 313.20f + (py - 334.43f) * (308.40f - 313.20f) / (343.96f - 334.43f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 308.40f,343.96f, 303.17f,353.07f, px,py);
		if ((343.96f - py) * (353.07f - py) < 0.0f) {
			f32 c_x = 308.40f + (py - 343.96f) * (303.17f - 308.40f) / (353.07f - 343.96f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 303.17f,353.07f, 297.36f,361.81f, px,py);
		if ((353.07f - py) * (361.81f - py) < 0.0f) {
			f32 c_x = 303.17f + (py - 353.07f) * (297.36f - 303.17f) / (361.81f - 353.07f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 297.36f,361.81f, 290.85f,370.23f, px,py);
		if ((361.81f - py) * (370.23f - py) < 0.0f) {
			f32 c_x = 297.36f + (py - 361.81f) * (290.85f - 297.36f) / (370.23f - 361.81f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 290.85f,370.23f, 286.75f,374.82f, px,py);
		if ((370.23f - py) * (374.82f - py) < 0.0f) {
			f32 c_x = 290.85f + (py - 370.23f) * (286.75f - 290.85f) / (374.82f - 370.23f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 286.75f,374.82f, 282.42f,378.95f, px,py);
		if ((374.82f - py) * (378.95f - py) < 0.0f) {
			f32 c_x = 286.75f + (py - 374.82f) * (282.42f - 286.75f) / (378.95f - 374.82f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 282.42f,378.95f, 277.75f,382.63f, px,py);
		if ((378.95f - py) * (382.63f - py) < 0.0f) {
			f32 c_x = 282.42f + (py - 378.95f) * (277.75f - 282.42f) / (382.63f - 378.95f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 277.75f,382.63f, 272.60f,385.86f, px,py);
		if ((382.63f - py) * (385.86f - py) < 0.0f) {
			f32 c_x = 277.75f + (py - 382.63f) * (272.60f - 277.75f) / (385.86f - 382.63f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 272.60f,385.86f, 271.40f,386.42f, px,py);
		if ((385.86f - py) * (386.42f - py) < 0.0f) {
			f32 c_x = 272.60f + (py - 385.86f) * (271.40f - 272.60f) / (386.42f - 385.86f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 271.40f,386.42f, 270.15f,386.87f, px,py);
		if ((386.42f - py) * (386.87f - py) < 0.0f) {
			f32 c_x = 271.40f + (py - 386.42f) * (270.15f - 271.40f) / (386.87f - 386.42f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 270.15f,386.87f, 268.88f,387.28f, px,py);
		if ((386.87f - py) * (387.28f - py) < 0.0f) {
			f32 c_x = 270.15f + (py - 386.87f) * (268.88f - 270.15f) / (387.28f - 386.87f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 268.88f,387.28f, 267.62f,387.71f, px,py);
		if ((387.28f - py) * (387.71f - py) < 0.0f) {
			f32 c_x = 268.88f + (py - 387.28f) * (267.62f - 268.88f) / (387.71f - 387.28f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 267.62f,387.71f, 266.82f,387.79f, px,py);
		if ((387.71f - py) * (387.79f - py) < 0.0f) {
			f32 c_x = 267.62f + (py - 387.71f) * (266.82f - 267.62f) / (387.79f - 387.71f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 266.82f,387.79f, 266.01f,387.89f, px,py);
		if ((387.79f - py) * (387.89f - py) < 0.0f) {
			f32 c_x = 266.82f + (py - 387.79f) * (266.01f - 266.82f) / (387.89f - 387.79f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 266.01f,387.89f, 265.21f,387.97f, px,py);
		if ((387.89f - py) * (387.97f - py) < 0.0f) {
			f32 c_x = 266.01f + (py - 387.89f) * (265.21f - 266.01f) / (387.97f - 387.89f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 265.21f,387.97f, 264.41f,387.97f, px,py);
		if ((387.97f - py) * (387.97f - py) < 0.0f) {
			f32 c_x = 265.21f + (py - 387.97f) * (264.41f - 265.21f) / (387.97f - 387.97f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 264.41f,387.97f, 263.67f,387.80f, px,py);
		if ((387.97f - py) * (387.80f - py) < 0.0f) {
			f32 c_x = 264.41f + (py - 387.97f) * (263.67f - 264.41f) / (387.80f - 387.97f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 263.67f,387.80f, 262.82f,387.51f, px,py);
		if ((387.80f - py) * (387.51f - py) < 0.0f) {
			f32 c_x = 263.67f + (py - 387.80f) * (262.82f - 263.67f) / (387.51f - 387.80f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 262.82f,387.51f, 262.22f,387.30f, px,py);
		if ((387.51f - py) * (387.30f - py) < 0.0f) {
			f32 c_x = 262.82f + (py - 387.51f) * (262.22f - 262.82f) / (387.30f - 387.51f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 262.22f,387.30f, 262.25f,387.40f, px,py);
		if ((387.30f - py) * (387.40f - py) < 0.0f) {
			f32 c_x = 262.22f + (py - 387.30f) * (262.25f - 262.22f) / (387.40f - 387.30f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 262.25f,387.40f, 264.89f,389.10f, px,py);
		if ((387.40f - py) * (389.10f - py) < 0.0f) {
			f32 c_x = 262.25f + (py - 387.40f) * (264.89f - 262.25f) / (389.10f - 387.40f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 264.89f,389.10f, 267.60f,390.71f, px,py);
		if ((389.10f - py) * (390.71f - py) < 0.0f) {
			f32 c_x = 264.89f + (py - 389.10f) * (267.60f - 264.89f) / (390.71f - 389.10f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 267.60f,390.71f, 270.33f,392.28f, px,py);
		if ((390.71f - py) * (392.28f - py) < 0.0f) {
			f32 c_x = 267.60f + (py - 390.71f) * (270.33f - 267.60f) / (392.28f - 390.71f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 270.33f,392.28f, 273.06f,393.86f, px,py);
		if ((392.28f - py) * (393.86f - py) < 0.0f) {
			f32 c_x = 270.33f + (py - 392.28f) * (273.06f - 270.33f) / (393.86f - 392.28f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 273.06f,393.86f, 273.11f,393.87f, px,py);
		if ((393.86f - py) * (393.87f - py) < 0.0f) {
			f32 c_x = 273.06f + (py - 393.86f) * (273.11f - 273.06f) / (393.87f - 393.86f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 273.11f,393.87f, 272.74f,393.63f, px,py);
		if ((393.87f - py) * (393.63f - py) < 0.0f) {
			f32 c_x = 273.11f + (py - 393.87f) * (272.74f - 273.11f) / (393.63f - 393.87f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 272.74f,393.63f, 272.20f,393.29f, px,py);
		if ((393.63f - py) * (393.29f - py) < 0.0f) {
			f32 c_x = 272.74f + (py - 393.63f) * (272.20f - 272.74f) / (393.29f - 393.63f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 272.20f,393.29f, 271.75f,393.01f, px,py);
		if ((393.29f - py) * (393.01f - py) < 0.0f) {
			f32 c_x = 272.20f + (py - 393.29f) * (271.75f - 272.20f) / (393.01f - 393.29f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 271.75f,393.01f, 264.46f,388.59f, px,py);
		if ((393.01f - py) * (388.59f - py) < 0.0f) {
			f32 c_x = 271.75f + (py - 393.01f) * (264.46f - 271.75f) / (388.59f - 393.01f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 264.46f,388.59f, 261.36f,386.62f, px,py);
		if ((388.59f - py) * (386.62f - py) < 0.0f) {
			f32 c_x = 264.46f + (py - 388.59f) * (261.36f - 264.46f) / (386.62f - 388.59f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 261.36f,386.62f, 259.68f,385.67f, px,py);
		if ((386.62f - py) * (385.67f - py) < 0.0f) {
			f32 c_x = 261.36f + (py - 386.62f) * (259.68f - 261.36f) / (385.67f - 386.62f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 259.68f,385.67f, 256.63f,384.32f, px,py);
		if ((385.67f - py) * (384.32f - py) < 0.0f) {
			f32 c_x = 259.68f + (py - 385.67f) * (256.63f - 259.68f) / (384.32f - 385.67f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 256.63f,384.32f, 254.01f,383.18f, px,py);
		if ((384.32f - py) * (383.18f - py) < 0.0f) {
			f32 c_x = 256.63f + (py - 384.32f) * (254.01f - 256.63f) / (383.18f - 384.32f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 254.01f,383.18f, 253.86f,383.25f, px,py);
		if ((383.18f - py) * (383.25f - py) < 0.0f) {
			f32 c_x = 254.01f + (py - 383.18f) * (253.86f - 254.01f) / (383.25f - 383.18f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 253.86f,383.25f, 256.84f,384.99f, px,py);
		if ((383.25f - py) * (384.99f - py) < 0.0f) {
			f32 c_x = 253.86f + (py - 383.25f) * (256.84f - 253.86f) / (384.99f - 383.25f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 256.84f,384.99f, 263.62f,388.87f, px,py);
		if ((384.99f - py) * (388.87f - py) < 0.0f) {
			f32 c_x = 256.84f + (py - 384.99f) * (263.62f - 256.84f) / (388.87f - 384.99f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 263.62f,388.87f, 263.74f,388.93f, px,py);
		if ((388.87f - py) * (388.93f - py) < 0.0f) {
			f32 c_x = 263.62f + (py - 388.87f) * (263.74f - 263.62f) / (388.93f - 388.87f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 263.74f,388.93f, 262.69f,388.30f, px,py);
		if ((388.93f - py) * (388.30f - py) < 0.0f) {
			f32 c_x = 263.74f + (py - 388.93f) * (262.69f - 263.74f) / (388.30f - 388.93f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 262.69f,388.30f, 261.20f,387.36f, px,py);
		if ((388.30f - py) * (387.36f - py) < 0.0f) {
			f32 c_x = 262.69f + (py - 388.30f) * (261.20f - 262.69f) / (387.36f - 388.30f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 261.20f,387.36f, 259.97f,386.51f, px,py);
		if ((387.36f - py) * (386.51f - py) < 0.0f) {
			f32 c_x = 261.20f + (py - 387.36f) * (259.97f - 261.20f) / (386.51f - 387.36f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 259.97f,386.51f, 257.82f,384.65f, px,py);
		if ((386.51f - py) * (384.65f - py) < 0.0f) {
			f32 c_x = 259.97f + (py - 386.51f) * (257.82f - 259.97f) / (384.65f - 386.51f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 257.82f,384.65f, 255.90f,382.65f, px,py);
		if ((384.65f - py) * (382.65f - py) < 0.0f) {
			f32 c_x = 257.82f + (py - 384.65f) * (255.90f - 257.82f) / (382.65f - 384.65f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 255.90f,382.65f, 254.22f,380.43f, px,py);
		if ((382.65f - py) * (380.43f - py) < 0.0f) {
			f32 c_x = 255.90f + (py - 382.65f) * (254.22f - 255.90f) / (380.43f - 382.65f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 254.22f,380.43f, 252.78f,377.96f, px,py);
		if ((380.43f - py) * (377.96f - py) < 0.0f) {
			f32 c_x = 254.22f + (py - 380.43f) * (252.78f - 254.22f) / (377.96f - 380.43f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 252.78f,377.96f, 252.11f,376.45f, px,py);
		if ((377.96f - py) * (376.45f - py) < 0.0f) {
			f32 c_x = 252.78f + (py - 377.96f) * (252.11f - 252.78f) / (376.45f - 377.96f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 252.11f,376.45f, 251.57f,374.89f, px,py);
		if ((376.45f - py) * (374.89f - py) < 0.0f) {
			f32 c_x = 252.11f + (py - 376.45f) * (251.57f - 252.11f) / (374.89f - 376.45f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 251.57f,374.89f, 251.06f,373.31f, px,py);
		if ((374.89f - py) * (373.31f - py) < 0.0f) {
			f32 c_x = 251.57f + (py - 374.89f) * (251.06f - 251.57f) / (373.31f - 374.89f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 251.06f,373.31f, 250.53f,371.74f, px,py);
		if ((373.31f - py) * (371.74f - py) < 0.0f) {
			f32 c_x = 251.06f + (py - 373.31f) * (250.53f - 251.06f) / (371.74f - 373.31f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 250.53f,371.74f, 250.44f,369.93f, px,py);
		if ((371.74f - py) * (369.93f - py) < 0.0f) {
			f32 c_x = 250.53f + (py - 371.74f) * (250.44f - 250.53f) / (369.93f - 371.74f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 250.44f,369.93f, 250.30f,368.12f, px,py);
		if ((369.93f - py) * (368.12f - py) < 0.0f) {
			f32 c_x = 250.44f + (py - 369.93f) * (250.30f - 250.44f) / (368.12f - 369.93f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 250.30f,368.12f, 250.24f,366.31f, px,py);
		if ((368.12f - py) * (366.31f - py) < 0.0f) {
			f32 c_x = 250.30f + (py - 368.12f) * (250.24f - 250.30f) / (366.31f - 368.12f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 250.24f,366.31f, 250.39f,364.51f, px,py);
		if ((366.31f - py) * (364.51f - py) < 0.0f) {
			f32 c_x = 250.24f + (py - 366.31f) * (250.39f - 250.24f) / (364.51f - 366.31f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 250.39f,364.51f, 251.45f,360.43f, px,py);
		if ((364.51f - py) * (360.43f - py) < 0.0f) {
			f32 c_x = 250.39f + (py - 364.51f) * (251.45f - 250.39f) / (360.43f - 364.51f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 251.45f,360.43f, 253.15f,356.63f, px,py);
		if ((360.43f - py) * (356.63f - py) < 0.0f) {
			f32 c_x = 251.45f + (py - 360.43f) * (253.15f - 251.45f) / (356.63f - 360.43f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 253.15f,356.63f, 255.38f,353.11f, px,py);
		if ((356.63f - py) * (353.11f - py) < 0.0f) {
			f32 c_x = 253.15f + (py - 356.63f) * (255.38f - 253.15f) / (353.11f - 356.63f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 255.38f,353.11f, 258.04f,349.86f, px,py);
		if ((353.11f - py) * (349.86f - py) < 0.0f) {
			f32 c_x = 255.38f + (py - 353.11f) * (258.04f - 255.38f) / (349.86f - 353.11f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 258.04f,349.86f, 259.42f,348.44f, px,py);
		if ((349.86f - py) * (348.44f - py) < 0.0f) {
			f32 c_x = 258.04f + (py - 349.86f) * (259.42f - 258.04f) / (348.44f - 349.86f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 259.42f,348.44f, 260.90f,347.12f, px,py);
		if ((348.44f - py) * (347.12f - py) < 0.0f) {
			f32 c_x = 259.42f + (py - 348.44f) * (260.90f - 259.42f) / (347.12f - 348.44f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 260.90f,347.12f, 262.46f,345.89f, px,py);
		if ((347.12f - py) * (345.89f - py) < 0.0f) {
			f32 c_x = 260.90f + (py - 347.12f) * (262.46f - 260.90f) / (345.89f - 347.12f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 262.46f,345.89f, 264.08f,344.75f, px,py);
		if ((345.89f - py) * (344.75f - py) < 0.0f) {
			f32 c_x = 262.46f + (py - 345.89f) * (264.08f - 262.46f) / (344.75f - 345.89f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 264.08f,344.75f, 265.73f,344.15f, px,py);
		if ((344.75f - py) * (344.15f - py) < 0.0f) {
			f32 c_x = 264.08f + (py - 344.75f) * (265.73f - 264.08f) / (344.15f - 344.75f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 265.73f,344.15f, 267.70f,343.78f, px,py);
		if ((344.15f - py) * (343.78f - py) < 0.0f) {
			f32 c_x = 265.73f + (py - 344.15f) * (267.70f - 265.73f) / (343.78f - 344.15f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 267.70f,343.78f, 269.21f,343.27f, px,py);
		if ((343.78f - py) * (343.27f - py) < 0.0f) {
			f32 c_x = 267.70f + (py - 343.78f) * (269.21f - 267.70f) / (343.27f - 343.78f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 269.21f,343.27f, 269.51f,342.25f, px,py);
		if ((343.27f - py) * (342.25f - py) < 0.0f) {
			f32 c_x = 269.21f + (py - 343.27f) * (269.51f - 269.21f) / (342.25f - 343.27f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 269.51f,342.25f, 267.88f,339.90f, px,py);
		if ((342.25f - py) * (339.90f - py) < 0.0f) {
			f32 c_x = 269.51f + (py - 342.25f) * (267.88f - 269.51f) / (339.90f - 342.25f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 267.88f,339.90f, 265.48f,338.13f, px,py);
		if ((339.90f - py) * (338.13f - py) < 0.0f) {
			f32 c_x = 267.88f + (py - 339.90f) * (265.48f - 267.88f) / (338.13f - 339.90f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 265.48f,338.13f, 262.76f,336.59f, px,py);
		if ((338.13f - py) * (336.59f - py) < 0.0f) {
			f32 c_x = 265.48f + (py - 338.13f) * (262.76f - 265.48f) / (336.59f - 338.13f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 262.76f,336.59f, 260.20f,334.93f, px,py);
		if ((336.59f - py) * (334.93f - py) < 0.0f) {
			f32 c_x = 262.76f + (py - 336.59f) * (260.20f - 262.76f) / (334.93f - 336.59f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 260.20f,334.93f, 261.23f,335.50f, px,py);
		if ((334.93f - py) * (335.50f - py) < 0.0f) {
			f32 c_x = 260.20f + (py - 334.93f) * (261.23f - 260.20f) / (335.50f - 334.93f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 261.23f,335.50f, 261.65f,335.92f, px,py);
		if ((335.50f - py) * (335.92f - py) < 0.0f) {
			f32 c_x = 261.23f + (py - 335.50f) * (261.65f - 261.23f) / (335.92f - 335.50f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 261.65f,335.92f, 261.51f,336.64f, px,py);
		if ((335.92f - py) * (336.64f - py) < 0.0f) {
			f32 c_x = 261.65f + (py - 335.92f) * (261.51f - 261.65f) / (336.64f - 335.92f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 261.51f,336.64f, 260.85f,338.10f, px,py);
		if ((336.64f - py) * (338.10f - py) < 0.0f) {
			f32 c_x = 261.51f + (py - 336.64f) * (260.85f - 261.51f) / (338.10f - 336.64f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 260.85f,338.10f, 260.38f,339.03f, px,py);
		if ((338.10f - py) * (339.03f - py) < 0.0f) {
			f32 c_x = 260.85f + (py - 338.10f) * (260.38f - 260.85f) / (339.03f - 338.10f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 260.38f,339.03f, 259.86f,339.93f, px,py);
		if ((339.03f - py) * (339.93f - py) < 0.0f) {
			f32 c_x = 260.38f + (py - 339.03f) * (259.86f - 260.38f) / (339.93f - 339.03f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 259.86f,339.93f, 259.32f,340.82f, px,py);
		if ((339.93f - py) * (340.82f - py) < 0.0f) {
			f32 c_x = 259.86f + (py - 339.93f) * (259.32f - 259.86f) / (340.82f - 339.93f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 259.32f,340.82f, 258.77f,341.71f, px,py);
		if ((340.82f - py) * (341.71f - py) < 0.0f) {
			f32 c_x = 259.32f + (py - 340.82f) * (258.77f - 259.32f) / (341.71f - 340.82f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 258.77f,341.71f, 255.78f,346.46f, px,py);
		if ((341.71f - py) * (346.46f - py) < 0.0f) {
			f32 c_x = 258.77f + (py - 341.71f) * (255.78f - 258.77f) / (346.46f - 341.71f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 255.78f,346.46f, 252.66f,351.12f, px,py);
		if ((346.46f - py) * (351.12f - py) < 0.0f) {
			f32 c_x = 255.78f + (py - 346.46f) * (252.66f - 255.78f) / (351.12f - 346.46f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 252.66f,351.12f, 249.46f,355.73f, px,py);
		if ((351.12f - py) * (355.73f - py) < 0.0f) {
			f32 c_x = 252.66f + (py - 351.12f) * (249.46f - 252.66f) / (355.73f - 351.12f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 249.46f,355.73f, 246.22f,360.31f, px,py);
		if ((355.73f - py) * (360.31f - py) < 0.0f) {
			f32 c_x = 249.46f + (py - 355.73f) * (246.22f - 249.46f) / (360.31f - 355.73f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 246.22f,360.31f, 243.04f,364.56f, px,py);
		if ((360.31f - py) * (364.56f - py) < 0.0f) {
			f32 c_x = 246.22f + (py - 360.31f) * (243.04f - 246.22f) / (364.56f - 360.31f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 243.04f,364.56f, 239.88f,368.74f, px,py);
		if ((364.56f - py) * (368.74f - py) < 0.0f) {
			f32 c_x = 243.04f + (py - 364.56f) * (239.88f - 243.04f) / (368.74f - 364.56f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 239.88f,368.74f, 236.64f,372.86f, px,py);
		if ((368.74f - py) * (372.86f - py) < 0.0f) {
			f32 c_x = 239.88f + (py - 368.74f) * (236.64f - 239.88f) / (372.86f - 368.74f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 236.64f,372.86f, 233.22f,376.92f, px,py);
		if ((372.86f - py) * (376.92f - py) < 0.0f) {
			f32 c_x = 236.64f + (py - 372.86f) * (233.22f - 236.64f) / (376.92f - 372.86f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 233.22f,376.92f, 231.60f,378.74f, px,py);
		if ((376.92f - py) * (378.74f - py) < 0.0f) {
			f32 c_x = 233.22f + (py - 376.92f) * (231.60f - 233.22f) / (378.74f - 376.92f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 231.60f,378.74f, 229.96f,380.54f, px,py);
		if ((378.74f - py) * (380.54f - py) < 0.0f) {
			f32 c_x = 231.60f + (py - 378.74f) * (229.96f - 231.60f) / (380.54f - 378.74f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 229.96f,380.54f, 228.26f,382.29f, px,py);
		if ((380.54f - py) * (382.29f - py) < 0.0f) {
			f32 c_x = 229.96f + (py - 380.54f) * (228.26f - 229.96f) / (382.29f - 380.54f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 228.26f,382.29f, 226.48f,383.95f, px,py);
		if ((382.29f - py) * (383.95f - py) < 0.0f) {
			f32 c_x = 228.26f + (py - 382.29f) * (226.48f - 228.26f) / (383.95f - 382.29f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 226.48f,383.95f, 224.73f,384.95f, px,py);
		if ((383.95f - py) * (384.95f - py) < 0.0f) {
			f32 c_x = 226.48f + (py - 383.95f) * (224.73f - 226.48f) / (384.95f - 383.95f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 224.73f,384.95f, 222.68f,385.76f, px,py);
		if ((384.95f - py) * (385.76f - py) < 0.0f) {
			f32 c_x = 224.73f + (py - 384.95f) * (222.68f - 224.73f) / (385.76f - 384.95f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 222.68f,385.76f, 221.05f,386.72f, px,py);
		if ((385.76f - py) * (386.72f - py) < 0.0f) {
			f32 c_x = 222.68f + (py - 385.76f) * (221.05f - 222.68f) / (386.72f - 385.76f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 221.05f,386.72f, 220.55f,388.15f, px,py);
		if ((386.72f - py) * (388.15f - py) < 0.0f) {
			f32 c_x = 221.05f + (py - 386.72f) * (220.55f - 221.05f) / (388.15f - 386.72f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 220.55f,388.15f, 221.73f,390.37f, px,py);
		if ((388.15f - py) * (390.37f - py) < 0.0f) {
			f32 c_x = 220.55f + (py - 388.15f) * (221.73f - 220.55f) / (390.37f - 388.15f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 221.73f,390.37f, 223.90f,392.04f, px,py);
		if ((390.37f - py) * (392.04f - py) < 0.0f) {
			f32 c_x = 221.73f + (py - 390.37f) * (223.90f - 221.73f) / (392.04f - 390.37f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 223.90f,392.04f, 226.37f,393.57f, px,py);
		if ((392.04f - py) * (393.57f - py) < 0.0f) {
			f32 c_x = 223.90f + (py - 392.04f) * (226.37f - 223.90f) / (393.57f - 392.04f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 226.37f,393.57f, 228.47f,395.37f, px,py);
		if ((393.57f - py) * (395.37f - py) < 0.0f) {
			f32 c_x = 226.37f + (py - 393.57f) * (228.47f - 226.37f) / (395.37f - 393.57f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 228.47f,395.37f, 228.44f,395.61f, px,py);
		if ((395.37f - py) * (395.61f - py) < 0.0f) {
			f32 c_x = 228.47f + (py - 395.37f) * (228.44f - 228.47f) / (395.61f - 395.37f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 228.44f,395.61f, 227.41f,395.03f, px,py);
		if ((395.61f - py) * (395.03f - py) < 0.0f) {
			f32 c_x = 228.44f + (py - 395.61f) * (227.41f - 228.44f) / (395.03f - 395.61f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 227.41f,395.03f, 225.99f,394.11f, px,py);
		if ((395.03f - py) * (394.11f - py) < 0.0f) {
			f32 c_x = 227.41f + (py - 395.03f) * (225.99f - 227.41f) / (394.11f - 395.03f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 225.99f,394.11f, 224.77f,393.36f, px,py);
		if ((394.11f - py) * (393.36f - py) < 0.0f) {
			f32 c_x = 225.99f + (py - 394.11f) * (224.77f - 225.99f) / (393.36f - 394.11f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 224.77f,393.36f, 223.85f,392.36f, px,py);
		if ((393.36f - py) * (392.36f - py) < 0.0f) {
			f32 c_x = 224.77f + (py - 393.36f) * (223.85f - 224.77f) / (392.36f - 393.36f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 223.85f,392.36f, 222.93f,391.36f, px,py);
		if ((392.36f - py) * (391.36f - py) < 0.0f) {
			f32 c_x = 223.85f + (py - 392.36f) * (222.93f - 223.85f) / (391.36f - 392.36f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 222.93f,391.36f, 222.01f,390.35f, px,py);
		if ((391.36f - py) * (390.35f - py) < 0.0f) {
			f32 c_x = 222.93f + (py - 391.36f) * (222.01f - 222.93f) / (390.35f - 391.36f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 222.01f,390.35f, 221.14f,389.31f, px,py);
		if ((390.35f - py) * (389.31f - py) < 0.0f) {
			f32 c_x = 222.01f + (py - 390.35f) * (221.14f - 222.01f) / (389.31f - 390.35f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 221.14f,389.31f, 219.18f,386.76f, px,py);
		if ((389.31f - py) * (386.76f - py) < 0.0f) {
			f32 c_x = 221.14f + (py - 389.31f) * (219.18f - 221.14f) / (386.76f - 389.31f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 219.18f,386.76f, 216.92f,383.64f, px,py);
		if ((386.76f - py) * (383.64f - py) < 0.0f) {
			f32 c_x = 219.18f + (py - 386.76f) * (216.92f - 219.18f) / (383.64f - 386.76f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 216.92f,383.64f, 214.74f,380.50f, px,py);
		if ((383.64f - py) * (380.50f - py) < 0.0f) {
			f32 c_x = 216.92f + (py - 383.64f) * (214.74f - 216.92f) / (380.50f - 383.64f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 214.74f,380.50f, 213.01f,377.88f, px,py);
		if ((380.50f - py) * (377.88f - py) < 0.0f) {
			f32 c_x = 214.74f + (py - 380.50f) * (213.01f - 214.74f) / (377.88f - 380.50f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 213.01f,377.88f, 212.04f,376.33f, px,py);
		if ((377.88f - py) * (376.33f - py) < 0.0f) {
			f32 c_x = 213.01f + (py - 377.88f) * (212.04f - 213.01f) / (376.33f - 377.88f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 212.04f,376.33f, 211.10f,374.76f, px,py);
		if ((376.33f - py) * (374.76f - py) < 0.0f) {
			f32 c_x = 212.04f + (py - 376.33f) * (211.10f - 212.04f) / (374.76f - 376.33f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 211.10f,374.76f, 210.18f,373.18f, px,py);
		if ((374.76f - py) * (373.18f - py) < 0.0f) {
			f32 c_x = 211.10f + (py - 374.76f) * (210.18f - 211.10f) / (373.18f - 374.76f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 210.18f,373.18f, 209.27f,371.59f, px,py);
		if ((373.18f - py) * (371.59f - py) < 0.0f) {
			f32 c_x = 210.18f + (py - 373.18f) * (209.27f - 210.18f) / (371.59f - 373.18f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 209.27f,371.59f, 208.62f,370.22f, px,py);
		if ((371.59f - py) * (370.22f - py) < 0.0f) {
			f32 c_x = 209.27f + (py - 371.59f) * (208.62f - 209.27f) / (370.22f - 371.59f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 208.62f,370.22f, 208.05f,368.80f, px,py);
		if ((370.22f - py) * (368.80f - py) < 0.0f) {
			f32 c_x = 208.62f + (py - 370.22f) * (208.05f - 208.62f) / (368.80f - 370.22f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 208.05f,368.80f, 207.38f,367.46f, px,py);
		if ((368.80f - py) * (367.46f - py) < 0.0f) {
			f32 c_x = 208.05f + (py - 368.80f) * (207.38f - 208.05f) / (367.46f - 368.80f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 207.38f,367.46f, 206.45f,366.31f, px,py);
		if ((367.46f - py) * (366.31f - py) < 0.0f) {
			f32 c_x = 207.38f + (py - 367.46f) * (206.45f - 207.38f) / (366.31f - 367.46f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 206.45f,366.31f, 203.05f,363.48f, px,py);
		if ((366.31f - py) * (363.48f - py) < 0.0f) {
			f32 c_x = 206.45f + (py - 366.31f) * (203.05f - 206.45f) / (363.48f - 366.31f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 203.05f,363.48f, 199.45f,360.91f, px,py);
		if ((363.48f - py) * (360.91f - py) < 0.0f) {
			f32 c_x = 203.05f + (py - 363.48f) * (199.45f - 203.05f) / (360.91f - 363.48f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 199.45f,360.91f, 195.76f,358.42f, px,py);
		if ((360.91f - py) * (358.42f - py) < 0.0f) {
			f32 c_x = 199.45f + (py - 360.91f) * (195.76f - 199.45f) / (358.42f - 360.91f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 195.76f,358.42f, 192.12f,355.89f, px,py);
		if ((358.42f - py) * (355.89f - py) < 0.0f) {
			f32 c_x = 195.76f + (py - 358.42f) * (192.12f - 195.76f) / (355.89f - 358.42f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 192.12f,355.89f, 191.02f,356.70f, px,py);
		if ((355.89f - py) * (356.70f - py) < 0.0f) {
			f32 c_x = 192.12f + (py - 355.89f) * (191.02f - 192.12f) / (356.70f - 355.89f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 191.02f,356.70f, 190.68f,357.14f, px,py);
		if ((356.70f - py) * (357.14f - py) < 0.0f) {
			f32 c_x = 191.02f + (py - 356.70f) * (190.68f - 191.02f) / (357.14f - 356.70f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 190.68f,357.14f, 190.51f,357.99f, px,py);
		if ((357.14f - py) * (357.99f - py) < 0.0f) {
			f32 c_x = 190.68f + (py - 357.14f) * (190.51f - 190.68f) / (357.99f - 357.14f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 190.51f,357.99f, 189.94f,360.03f, px,py);
		if ((357.99f - py) * (360.03f - py) < 0.0f) {
			f32 c_x = 190.51f + (py - 357.99f) * (189.94f - 190.51f) / (360.03f - 357.99f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 189.94f,360.03f, 189.50f,361.33f, px,py);
		if ((360.03f - py) * (361.33f - py) < 0.0f) {
			f32 c_x = 189.94f + (py - 360.03f) * (189.50f - 189.94f) / (361.33f - 360.03f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 189.50f,361.33f, 189.05f,362.63f, px,py);
		if ((361.33f - py) * (362.63f - py) < 0.0f) {
			f32 c_x = 189.50f + (py - 361.33f) * (189.05f - 189.50f) / (362.63f - 361.33f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 189.05f,362.63f, 188.58f,363.92f, px,py);
		if ((362.63f - py) * (363.92f - py) < 0.0f) {
			f32 c_x = 189.05f + (py - 362.63f) * (188.58f - 189.05f) / (363.92f - 362.63f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 188.58f,363.92f, 188.07f,365.19f, px,py);
		if ((363.92f - py) * (365.19f - py) < 0.0f) {
			f32 c_x = 188.58f + (py - 363.92f) * (188.07f - 188.58f) / (365.19f - 363.92f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 188.07f,365.19f, 185.61f,370.42f, px,py);
		if ((365.19f - py) * (370.42f - py) < 0.0f) {
			f32 c_x = 188.07f + (py - 365.19f) * (185.61f - 188.07f) / (370.42f - 365.19f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 185.61f,370.42f, 182.74f,375.40f, px,py);
		if ((370.42f - py) * (375.40f - py) < 0.0f) {
			f32 c_x = 185.61f + (py - 370.42f) * (182.74f - 185.61f) / (375.40f - 370.42f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 182.74f,375.40f, 179.42f,380.09f, px,py);
		if ((375.40f - py) * (380.09f - py) < 0.0f) {
			f32 c_x = 182.74f + (py - 375.40f) * (179.42f - 182.74f) / (380.09f - 375.40f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 179.42f,380.09f, 175.59f,384.42f, px,py);
		if ((380.09f - py) * (384.42f - py) < 0.0f) {
			f32 c_x = 179.42f + (py - 380.09f) * (175.59f - 179.42f) / (384.42f - 380.09f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 175.59f,384.42f, 174.23f,385.51f, px,py);
		if ((384.42f - py) * (385.51f - py) < 0.0f) {
			f32 c_x = 175.59f + (py - 384.42f) * (174.23f - 175.59f) / (385.51f - 384.42f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 174.23f,385.51f, 172.89f,386.64f, px,py);
		if ((385.51f - py) * (386.64f - py) < 0.0f) {
			f32 c_x = 174.23f + (py - 385.51f) * (172.89f - 174.23f) / (386.64f - 385.51f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 172.89f,386.64f, 171.51f,387.69f, px,py);
		if ((386.64f - py) * (387.69f - py) < 0.0f) {
			f32 c_x = 172.89f + (py - 386.64f) * (171.51f - 172.89f) / (387.69f - 386.64f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 171.51f,387.69f, 170.02f,388.55f, px,py);
		if ((387.69f - py) * (388.55f - py) < 0.0f) {
			f32 c_x = 171.51f + (py - 387.69f) * (170.02f - 171.51f) / (388.55f - 387.69f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 170.02f,388.55f, 168.53f,388.73f, px,py);
		if ((388.55f - py) * (388.73f - py) < 0.0f) {
			f32 c_x = 170.02f + (py - 388.55f) * (168.53f - 170.02f) / (388.73f - 388.55f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 168.53f,388.73f, 166.76f,388.57f, px,py);
		if ((388.73f - py) * (388.57f - py) < 0.0f) {
			f32 c_x = 168.53f + (py - 388.73f) * (166.76f - 168.53f) / (388.57f - 388.73f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 166.76f,388.57f, 165.40f,388.57f, px,py);
		if ((388.57f - py) * (388.57f - py) < 0.0f) {
			f32 c_x = 166.76f + (py - 388.57f) * (165.40f - 166.76f) / (388.57f - 388.57f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 165.40f,388.57f, 165.14f,389.20f, px,py);
		if ((388.57f - py) * (389.20f - py) < 0.0f) {
			f32 c_x = 165.40f + (py - 388.57f) * (165.14f - 165.40f) / (389.20f - 388.57f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 165.14f,389.20f, 166.43f,391.08f, px,py);
		if ((389.20f - py) * (391.08f - py) < 0.0f) {
			f32 c_x = 165.14f + (py - 389.20f) * (166.43f - 165.14f) / (391.08f - 389.20f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 166.43f,391.08f, 168.24f,392.60f, px,py);
		if ((391.08f - py) * (392.60f - py) < 0.0f) {
			f32 c_x = 166.43f + (py - 391.08f) * (168.24f - 166.43f) / (392.60f - 391.08f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 168.24f,392.60f, 170.38f,393.64f, px,py);
		if ((392.60f - py) * (393.64f - py) < 0.0f) {
			f32 c_x = 168.24f + (py - 392.60f) * (170.38f - 168.24f) / (393.64f - 392.60f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 170.38f,393.64f, 172.62f,394.10f, px,py);
		if ((393.64f - py) * (394.10f - py) < 0.0f) {
			f32 c_x = 170.38f + (py - 393.64f) * (172.62f - 170.38f) / (394.10f - 393.64f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 172.62f,394.10f, 173.02f,393.66f, px,py);
		if ((394.10f - py) * (393.66f - py) < 0.0f) {
			f32 c_x = 172.62f + (py - 394.10f) * (173.02f - 172.62f) / (393.66f - 394.10f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 173.02f,393.66f, 172.17f,392.47f, px,py);
		if ((393.66f - py) * (392.47f - py) < 0.0f) {
			f32 c_x = 173.02f + (py - 393.66f) * (172.17f - 173.02f) / (392.47f - 393.66f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 172.17f,392.47f, 170.94f,390.94f, px,py);
		if ((392.47f - py) * (390.94f - py) < 0.0f) {
			f32 c_x = 172.17f + (py - 392.47f) * (170.94f - 172.17f) / (390.94f - 392.47f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 170.94f,390.94f, 170.18f,389.49f, px,py);
		if ((390.94f - py) * (389.49f - py) < 0.0f) {
			f32 c_x = 170.94f + (py - 390.94f) * (170.18f - 170.94f) / (389.49f - 390.94f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 170.18f,389.49f, 169.97f,385.38f, px,py);
		if ((389.49f - py) * (385.38f - py) < 0.0f) {
			f32 c_x = 170.18f + (py - 389.49f) * (169.97f - 170.18f) / (385.38f - 389.49f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 169.97f,385.38f, 170.77f,381.77f, px,py);
		if ((385.38f - py) * (381.77f - py) < 0.0f) {
			f32 c_x = 169.97f + (py - 385.38f) * (170.77f - 169.97f) / (381.77f - 385.38f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 170.77f,381.77f, 172.20f,378.27f, px,py);
		if ((381.77f - py) * (378.27f - py) < 0.0f) {
			f32 c_x = 170.77f + (py - 381.77f) * (172.20f - 170.77f) / (378.27f - 381.77f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 172.20f,378.27f, 173.88f,374.49f, px,py);
		if ((378.27f - py) * (374.49f - py) < 0.0f) {
			f32 c_x = 172.20f + (py - 378.27f) * (173.88f - 172.20f) / (374.49f - 378.27f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 173.88f,374.49f, 175.51f,372.21f, px,py);
		if ((374.49f - py) * (372.21f - py) < 0.0f) {
			f32 c_x = 173.88f + (py - 374.49f) * (175.51f - 173.88f) / (372.21f - 374.49f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 175.51f,372.21f, 177.10f,369.91f, px,py);
		if ((372.21f - py) * (369.91f - py) < 0.0f) {
			f32 c_x = 175.51f + (py - 372.21f) * (177.10f - 175.51f) / (369.91f - 372.21f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 177.10f,369.91f, 178.75f,367.65f, px,py);
		if ((369.91f - py) * (367.65f - py) < 0.0f) {
			f32 c_x = 177.10f + (py - 369.91f) * (178.75f - 177.10f) / (367.65f - 369.91f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 178.75f,367.65f, 180.53f,365.50f, px,py);
		if ((367.65f - py) * (365.50f - py) < 0.0f) {
			f32 c_x = 178.75f + (py - 367.65f) * (180.53f - 178.75f) / (365.50f - 367.65f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 180.53f,365.50f, 187.08f,359.00f, px,py);
		if ((365.50f - py) * (359.00f - py) < 0.0f) {
			f32 c_x = 180.53f + (py - 365.50f) * (187.08f - 180.53f) / (359.00f - 365.50f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 187.08f,359.00f, 194.49f,353.37f, px,py);
		if ((359.00f - py) * (353.37f - py) < 0.0f) {
			f32 c_x = 187.08f + (py - 359.00f) * (194.49f - 187.08f) / (353.37f - 359.00f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 194.49f,353.37f, 202.64f,348.95f, px,py);
		if ((353.37f - py) * (348.95f - py) < 0.0f) {
			f32 c_x = 194.49f + (py - 353.37f) * (202.64f - 194.49f) / (348.95f - 353.37f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 202.64f,348.95f, 211.42f,346.13f, px,py);
		if ((348.95f - py) * (346.13f - py) < 0.0f) {
			f32 c_x = 202.64f + (py - 348.95f) * (211.42f - 202.64f) / (346.13f - 348.95f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 211.42f,346.13f, 211.91f,346.05f, px,py);
		if ((346.13f - py) * (346.05f - py) < 0.0f) {
			f32 c_x = 211.42f + (py - 346.13f) * (211.91f - 211.42f) / (346.05f - 346.13f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 211.91f,346.05f, 212.40f,346.00f, px,py);
		if ((346.05f - py) * (346.00f - py) < 0.0f) {
			f32 c_x = 211.91f + (py - 346.05f) * (212.40f - 211.91f) / (346.00f - 346.05f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 212.40f,346.00f, 212.89f,345.96f, px,py);
		if ((346.00f - py) * (345.96f - py) < 0.0f) {
			f32 c_x = 212.40f + (py - 346.00f) * (212.89f - 212.40f) / (345.96f - 346.00f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 212.89f,345.96f, 213.38f,345.92f, px,py);
		if ((345.96f - py) * (345.92f - py) < 0.0f) {
			f32 c_x = 212.89f + (py - 345.96f) * (213.38f - 212.89f) / (345.92f - 345.96f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 213.38f,345.92f, 201.20f,337.28f, px,py);
		if ((345.92f - py) * (337.28f - py) < 0.0f) {
			f32 c_x = 213.38f + (py - 345.92f) * (201.20f - 213.38f) / (337.28f - 345.92f);
			if (px < c_x) c_par = !c_par;
		}
		f32 c_sd;
		if (c_par) { c_sd = -c_d; } else { c_sd = c_d; }
		f32 c_w = s_max(__builtin_spirv_fwidth(px), 1.0e-5f);
		c_cov = s_max(c_cov, s_smoothstep(c_w, -c_w, c_sd));
	}
	{
		f32 c_d = 1.0e30f;
		_Bool c_par = 0;
		c_d = s_chain(c_d, 388.39f,327.87f, 388.54f,328.69f, px,py);
		if ((327.87f - py) * (328.69f - py) < 0.0f) {
			f32 c_x = 388.39f + (py - 327.87f) * (388.54f - 388.39f) / (328.69f - 327.87f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 388.54f,328.69f, 388.70f,329.50f, px,py);
		if ((328.69f - py) * (329.50f - py) < 0.0f) {
			f32 c_x = 388.54f + (py - 328.69f) * (388.70f - 388.54f) / (329.50f - 328.69f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 388.70f,329.50f, 388.85f,330.32f, px,py);
		if ((329.50f - py) * (330.32f - py) < 0.0f) {
			f32 c_x = 388.70f + (py - 329.50f) * (388.85f - 388.70f) / (330.32f - 329.50f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 388.85f,330.32f, 388.95f,331.15f, px,py);
		if ((330.32f - py) * (331.15f - py) < 0.0f) {
			f32 c_x = 388.85f + (py - 330.32f) * (388.95f - 388.85f) / (331.15f - 330.32f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 388.95f,331.15f, 389.29f,336.95f, px,py);
		if ((331.15f - py) * (336.95f - py) < 0.0f) {
			f32 c_x = 388.95f + (py - 331.15f) * (389.29f - 388.95f) / (336.95f - 331.15f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 389.29f,336.95f, 389.48f,343.78f, px,py);
		if ((336.95f - py) * (343.78f - py) < 0.0f) {
			f32 c_x = 389.29f + (py - 336.95f) * (389.48f - 389.29f) / (343.78f - 336.95f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 389.48f,343.78f, 389.56f,350.32f, px,py);
		if ((343.78f - py) * (350.32f - py) < 0.0f) {
			f32 c_x = 389.48f + (py - 343.78f) * (389.56f - 389.48f) / (350.32f - 343.78f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 389.56f,350.32f, 389.56f,355.28f, px,py);
		if ((350.32f - py) * (355.28f - py) < 0.0f) {
			f32 c_x = 389.56f + (py - 350.32f) * (389.56f - 389.56f) / (355.28f - 350.32f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 389.56f,355.28f, 389.50f,360.66f, px,py);
		if ((355.28f - py) * (360.66f - py) < 0.0f) {
			f32 c_x = 389.56f + (py - 355.28f) * (389.50f - 389.56f) / (360.66f - 355.28f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 389.50f,360.66f, 389.41f,366.04f, px,py);
		if ((360.66f - py) * (366.04f - py) < 0.0f) {
			f32 c_x = 389.50f + (py - 360.66f) * (389.41f - 389.50f) / (366.04f - 360.66f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 389.41f,366.04f, 389.28f,371.42f, px,py);
		if ((366.04f - py) * (371.42f - py) < 0.0f) {
			f32 c_x = 389.41f + (py - 366.04f) * (389.28f - 389.41f) / (371.42f - 366.04f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 389.28f,371.42f, 389.13f,376.80f, px,py);
		if ((371.42f - py) * (376.80f - py) < 0.0f) {
			f32 c_x = 389.28f + (py - 371.42f) * (389.13f - 389.28f) / (376.80f - 371.42f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 389.13f,376.80f, 388.70f,390.54f, px,py);
		if ((376.80f - py) * (390.54f - py) < 0.0f) {
			f32 c_x = 389.13f + (py - 376.80f) * (388.70f - 389.13f) / (390.54f - 376.80f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 388.70f,390.54f, 388.28f,400.10f, px,py);
		if ((390.54f - py) * (400.10f - py) < 0.0f) {
			f32 c_x = 388.70f + (py - 390.54f) * (388.28f - 388.70f) / (400.10f - 390.54f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 388.28f,400.10f, 387.74f,409.59f, px,py);
		if ((400.10f - py) * (409.59f - py) < 0.0f) {
			f32 c_x = 388.28f + (py - 400.10f) * (387.74f - 388.28f) / (409.59f - 400.10f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 387.74f,409.59f, 386.92f,423.10f, px,py);
		if ((409.59f - py) * (423.10f - py) < 0.0f) {
			f32 c_x = 387.74f + (py - 409.59f) * (386.92f - 387.74f) / (423.10f - 409.59f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 386.92f,423.10f, 386.04f,434.51f, px,py);
		if ((423.10f - py) * (434.51f - py) < 0.0f) {
			f32 c_x = 386.92f + (py - 423.10f) * (386.04f - 386.92f) / (434.51f - 423.10f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 386.04f,434.51f, 385.24f,445.92f, px,py);
		if ((434.51f - py) * (445.92f - py) < 0.0f) {
			f32 c_x = 386.04f + (py - 434.51f) * (385.24f - 386.04f) / (445.92f - 434.51f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 385.24f,445.92f, 384.37f,457.33f, px,py);
		if ((445.92f - py) * (457.33f - py) < 0.0f) {
			f32 c_x = 385.24f + (py - 445.92f) * (384.37f - 385.24f) / (457.33f - 445.92f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 384.37f,457.33f, 383.25f,468.72f, px,py);
		if ((457.33f - py) * (468.72f - py) < 0.0f) {
			f32 c_x = 384.37f + (py - 457.33f) * (383.25f - 384.37f) / (468.72f - 457.33f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 383.25f,468.72f, 382.86f,470.10f, px,py);
		if ((468.72f - py) * (470.10f - py) < 0.0f) {
			f32 c_x = 383.25f + (py - 468.72f) * (382.86f - 383.25f) / (470.10f - 468.72f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 382.86f,470.10f, 382.28f,471.53f, px,py);
		if ((470.10f - py) * (471.53f - py) < 0.0f) {
			f32 c_x = 382.86f + (py - 470.10f) * (382.28f - 382.86f) / (471.53f - 470.10f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 382.28f,471.53f, 381.98f,472.84f, px,py);
		if ((471.53f - py) * (472.84f - py) < 0.0f) {
			f32 c_x = 382.28f + (py - 471.53f) * (381.98f - 382.28f) / (472.84f - 471.53f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 381.98f,472.84f, 382.45f,473.87f, px,py);
		if ((472.84f - py) * (473.87f - py) < 0.0f) {
			f32 c_x = 381.98f + (py - 472.84f) * (382.45f - 381.98f) / (473.87f - 472.84f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 382.45f,473.87f, 385.44f,475.67f, px,py);
		if ((473.87f - py) * (475.67f - py) < 0.0f) {
			f32 c_x = 382.45f + (py - 473.87f) * (385.44f - 382.45f) / (475.67f - 473.87f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 385.44f,475.67f, 388.78f,476.85f, px,py);
		if ((475.67f - py) * (476.85f - py) < 0.0f) {
			f32 c_x = 385.44f + (py - 475.67f) * (388.78f - 385.44f) / (476.85f - 475.67f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 388.78f,476.85f, 392.27f,477.79f, px,py);
		if ((476.85f - py) * (477.79f - py) < 0.0f) {
			f32 c_x = 388.78f + (py - 476.85f) * (392.27f - 388.78f) / (477.79f - 476.85f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 392.27f,477.79f, 395.68f,478.86f, px,py);
		if ((477.79f - py) * (478.86f - py) < 0.0f) {
			f32 c_x = 392.27f + (py - 477.79f) * (395.68f - 392.27f) / (478.86f - 477.79f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 395.68f,478.86f, 383.05f,471.62f, px,py);
		if ((478.86f - py) * (471.62f - py) < 0.0f) {
			f32 c_x = 395.68f + (py - 478.86f) * (383.05f - 395.68f) / (471.62f - 478.86f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 383.05f,471.62f, 385.80f,473.96f, px,py);
		if ((471.62f - py) * (473.96f - py) < 0.0f) {
			f32 c_x = 383.05f + (py - 471.62f) * (385.80f - 383.05f) / (473.96f - 471.62f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 385.80f,473.96f, 388.46f,476.45f, px,py);
		if ((473.96f - py) * (476.45f - py) < 0.0f) {
			f32 c_x = 385.80f + (py - 473.96f) * (388.46f - 385.80f) / (476.45f - 473.96f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 388.46f,476.45f, 391.28f,478.63f, px,py);
		if ((476.45f - py) * (478.63f - py) < 0.0f) {
			f32 c_x = 388.46f + (py - 476.45f) * (391.28f - 388.46f) / (478.63f - 476.45f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 391.28f,478.63f, 394.47f,479.99f, px,py);
		if ((478.63f - py) * (479.99f - py) < 0.0f) {
			f32 c_x = 391.28f + (py - 478.63f) * (394.47f - 391.28f) / (479.99f - 478.63f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 394.47f,479.99f, 395.18f,479.54f, px,py);
		if ((479.99f - py) * (479.54f - py) < 0.0f) {
			f32 c_x = 394.47f + (py - 479.99f) * (395.18f - 394.47f) / (479.54f - 479.99f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 395.18f,479.54f, 394.85f,477.96f, px,py);
		if ((479.54f - py) * (477.96f - py) < 0.0f) {
			f32 c_x = 395.18f + (py - 479.54f) * (394.85f - 395.18f) / (477.96f - 479.54f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 394.85f,477.96f, 394.14f,475.92f, px,py);
		if ((477.96f - py) * (475.92f - py) < 0.0f) {
			f32 c_x = 394.85f + (py - 477.96f) * (394.14f - 394.85f) / (475.92f - 477.96f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 394.14f,475.92f, 393.71f,474.10f, px,py);
		if ((475.92f - py) * (474.10f - py) < 0.0f) {
			f32 c_x = 394.14f + (py - 475.92f) * (393.71f - 394.14f) / (474.10f - 475.92f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 393.71f,474.10f, 393.64f,471.20f, px,py);
		if ((474.10f - py) * (471.20f - py) < 0.0f) {
			f32 c_x = 393.71f + (py - 474.10f) * (393.64f - 393.71f) / (471.20f - 474.10f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 393.64f,471.20f, 393.66f,468.29f, px,py);
		if ((471.20f - py) * (468.29f - py) < 0.0f) {
			f32 c_x = 393.64f + (py - 471.20f) * (393.66f - 393.64f) / (468.29f - 471.20f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 393.66f,468.29f, 393.68f,465.38f, px,py);
		if ((468.29f - py) * (465.38f - py) < 0.0f) {
			f32 c_x = 393.66f + (py - 468.29f) * (393.68f - 393.66f) / (465.38f - 468.29f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 393.68f,465.38f, 393.64f,462.48f, px,py);
		if ((465.38f - py) * (462.48f - py) < 0.0f) {
			f32 c_x = 393.68f + (py - 465.38f) * (393.64f - 393.68f) / (462.48f - 465.38f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 393.64f,462.48f, 389.94f,352.21f, px,py);
		if ((462.48f - py) * (352.21f - py) < 0.0f) {
			f32 c_x = 393.64f + (py - 462.48f) * (389.94f - 393.64f) / (352.21f - 462.48f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 389.94f,352.21f, 390.08f,344.48f, px,py);
		if ((352.21f - py) * (344.48f - py) < 0.0f) {
			f32 c_x = 389.94f + (py - 352.21f) * (390.08f - 389.94f) / (344.48f - 352.21f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 390.08f,344.48f, 392.19f,386.87f, px,py);
		if ((344.48f - py) * (386.87f - py) < 0.0f) {
			f32 c_x = 390.08f + (py - 344.48f) * (392.19f - 390.08f) / (386.87f - 344.48f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 392.19f,386.87f, 394.41f,426.97f, px,py);
		if ((386.87f - py) * (426.97f - py) < 0.0f) {
			f32 c_x = 392.19f + (py - 386.87f) * (394.41f - 392.19f) / (426.97f - 386.87f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 394.41f,426.97f, 394.98f,414.79f, px,py);
		if ((426.97f - py) * (414.79f - py) < 0.0f) {
			f32 c_x = 394.41f + (py - 426.97f) * (394.98f - 394.41f) / (414.79f - 426.97f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 394.98f,414.79f, 395.52f,403.93f, px,py);
		if ((414.79f - py) * (403.93f - py) < 0.0f) {
			f32 c_x = 394.98f + (py - 414.79f) * (395.52f - 394.98f) / (403.93f - 414.79f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 395.52f,403.93f, 396.15f,393.07f, px,py);
		if ((403.93f - py) * (393.07f - py) < 0.0f) {
			f32 c_x = 395.52f + (py - 403.93f) * (396.15f - 395.52f) / (393.07f - 403.93f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 396.15f,393.07f, 397.01f,380.87f, px,py);
		if ((393.07f - py) * (380.87f - py) < 0.0f) {
			f32 c_x = 396.15f + (py - 393.07f) * (397.01f - 396.15f) / (380.87f - 393.07f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 397.01f,380.87f, 397.94f,369.58f, px,py);
		if ((380.87f - py) * (369.58f - py) < 0.0f) {
			f32 c_x = 397.01f + (py - 380.87f) * (397.94f - 397.01f) / (369.58f - 380.87f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 397.94f,369.58f, 398.68f,362.20f, px,py);
		if ((369.58f - py) * (362.20f - py) < 0.0f) {
			f32 c_x = 397.94f + (py - 369.58f) * (398.68f - 397.94f) / (362.20f - 369.58f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 398.68f,362.20f, 399.52f,355.22f, px,py);
		if ((362.20f - py) * (355.22f - py) < 0.0f) {
			f32 c_x = 398.68f + (py - 362.20f) * (399.52f - 398.68f) / (355.22f - 362.20f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 399.52f,355.22f, 400.76f,345.09f, px,py);
		if ((355.22f - py) * (345.09f - py) < 0.0f) {
			f32 c_x = 399.52f + (py - 355.22f) * (400.76f - 399.52f) / (345.09f - 355.22f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 400.76f,345.09f, 401.27f,340.88f, px,py);
		if ((345.09f - py) * (340.88f - py) < 0.0f) {
			f32 c_x = 400.76f + (py - 345.09f) * (401.27f - 400.76f) / (340.88f - 345.09f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 401.27f,340.88f, 401.51f,338.81f, px,py);
		if ((340.88f - py) * (338.81f - py) < 0.0f) {
			f32 c_x = 401.27f + (py - 340.88f) * (401.51f - 401.27f) / (338.81f - 340.88f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 401.51f,338.81f, 401.64f,337.20f, px,py);
		if ((338.81f - py) * (337.20f - py) < 0.0f) {
			f32 c_x = 401.51f + (py - 338.81f) * (401.64f - 401.51f) / (337.20f - 338.81f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 401.64f,337.20f, 401.80f,334.37f, px,py);
		if ((337.20f - py) * (334.37f - py) < 0.0f) {
			f32 c_x = 401.64f + (py - 337.20f) * (401.80f - 401.64f) / (334.37f - 337.20f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 401.80f,334.37f, 388.39f,327.87f, px,py);
		if ((334.37f - py) * (327.87f - py) < 0.0f) {
			f32 c_x = 401.80f + (py - 334.37f) * (388.39f - 401.80f) / (327.87f - 334.37f);
			if (px < c_x) c_par = !c_par;
		}
		f32 c_sd;
		if (c_par) { c_sd = -c_d; } else { c_sd = c_d; }
		f32 c_w = s_max(__builtin_spirv_fwidth(px), 1.0e-5f);
		c_cov = s_max(c_cov, s_smoothstep(c_w, -c_w, c_sd));
	}
	{
		f32 c_d = 1.0e30f;
		_Bool c_par = 0;
		c_d = s_chain(c_d, 402.21f,347.67f, 405.31f,347.56f, px,py);
		if ((347.67f - py) * (347.56f - py) < 0.0f) {
			f32 c_x = 402.21f + (py - 347.67f) * (405.31f - 402.21f) / (347.56f - 347.67f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 405.31f,347.56f, 408.42f,347.64f, px,py);
		if ((347.56f - py) * (347.64f - py) < 0.0f) {
			f32 c_x = 405.31f + (py - 347.56f) * (408.42f - 405.31f) / (347.64f - 347.56f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 408.42f,347.64f, 411.52f,347.87f, px,py);
		if ((347.64f - py) * (347.87f - py) < 0.0f) {
			f32 c_x = 408.42f + (py - 347.64f) * (411.52f - 408.42f) / (347.87f - 347.64f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 411.52f,347.87f, 414.61f,348.24f, px,py);
		if ((347.87f - py) * (348.24f - py) < 0.0f) {
			f32 c_x = 411.52f + (py - 347.87f) * (414.61f - 411.52f) / (348.24f - 347.87f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 414.61f,348.24f, 415.62f,348.37f, px,py);
		if ((348.24f - py) * (348.37f - py) < 0.0f) {
			f32 c_x = 414.61f + (py - 348.24f) * (415.62f - 414.61f) / (348.37f - 348.24f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 415.62f,348.37f, 416.63f,348.51f, px,py);
		if ((348.37f - py) * (348.51f - py) < 0.0f) {
			f32 c_x = 415.62f + (py - 348.37f) * (416.63f - 415.62f) / (348.51f - 348.37f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 416.63f,348.51f, 417.63f,348.68f, px,py);
		if ((348.51f - py) * (348.68f - py) < 0.0f) {
			f32 c_x = 416.63f + (py - 348.51f) * (417.63f - 416.63f) / (348.68f - 348.51f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 417.63f,348.68f, 418.62f,348.91f, px,py);
		if ((348.68f - py) * (348.91f - py) < 0.0f) {
			f32 c_x = 417.63f + (py - 348.68f) * (418.62f - 417.63f) / (348.91f - 348.68f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 418.62f,348.91f, 419.45f,349.19f, px,py);
		if ((348.91f - py) * (349.19f - py) < 0.0f) {
			f32 c_x = 418.62f + (py - 348.91f) * (419.45f - 418.62f) / (349.19f - 348.91f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 419.45f,349.19f, 420.26f,349.53f, px,py);
		if ((349.19f - py) * (349.53f - py) < 0.0f) {
			f32 c_x = 419.45f + (py - 349.19f) * (420.26f - 419.45f) / (349.53f - 349.19f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 420.26f,349.53f, 421.06f,349.90f, px,py);
		if ((349.53f - py) * (349.90f - py) < 0.0f) {
			f32 c_x = 420.26f + (py - 349.53f) * (421.06f - 420.26f) / (349.90f - 349.53f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 421.06f,349.90f, 421.86f,350.26f, px,py);
		if ((349.90f - py) * (350.26f - py) < 0.0f) {
			f32 c_x = 421.06f + (py - 349.90f) * (421.86f - 421.06f) / (350.26f - 349.90f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 421.86f,350.26f, 419.44f,348.92f, px,py);
		if ((350.26f - py) * (348.92f - py) < 0.0f) {
			f32 c_x = 421.86f + (py - 350.26f) * (419.44f - 421.86f) / (348.92f - 350.26f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 419.44f,348.92f, 417.04f,347.50f, px,py);
		if ((348.92f - py) * (347.50f - py) < 0.0f) {
			f32 c_x = 419.44f + (py - 348.92f) * (417.04f - 419.44f) / (347.50f - 348.92f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 417.04f,347.50f, 414.58f,346.25f, px,py);
		if ((347.50f - py) * (346.25f - py) < 0.0f) {
			f32 c_x = 417.04f + (py - 347.50f) * (414.58f - 417.04f) / (346.25f - 347.50f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 414.58f,346.25f, 411.98f,345.44f, px,py);
		if ((346.25f - py) * (345.44f - py) < 0.0f) {
			f32 c_x = 414.58f + (py - 346.25f) * (411.98f - 414.58f) / (345.44f - 346.25f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 411.98f,345.44f, 411.67f,345.69f, px,py);
		if ((345.44f - py) * (345.69f - py) < 0.0f) {
			f32 c_x = 411.98f + (py - 345.44f) * (411.67f - 411.98f) / (345.69f - 345.44f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 411.67f,345.69f, 412.06f,346.52f, px,py);
		if ((345.69f - py) * (346.52f - py) < 0.0f) {
			f32 c_x = 411.67f + (py - 345.69f) * (412.06f - 411.67f) / (346.52f - 345.69f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 412.06f,346.52f, 412.69f,347.60f, px,py);
		if ((346.52f - py) * (347.60f - py) < 0.0f) {
			f32 c_x = 412.06f + (py - 346.52f) * (412.69f - 412.06f) / (347.60f - 346.52f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 412.69f,347.60f, 413.07f,348.59f, px,py);
		if ((347.60f - py) * (348.59f - py) < 0.0f) {
			f32 c_x = 412.69f + (py - 347.60f) * (413.07f - 412.69f) / (348.59f - 347.60f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 413.07f,348.59f, 413.13f,349.57f, px,py);
		if ((348.59f - py) * (349.57f - py) < 0.0f) {
			f32 c_x = 413.07f + (py - 348.59f) * (413.13f - 413.07f) / (349.57f - 348.59f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 413.13f,349.57f, 413.10f,350.55f, px,py);
		if ((349.57f - py) * (350.55f - py) < 0.0f) {
			f32 c_x = 413.13f + (py - 349.57f) * (413.10f - 413.13f) / (350.55f - 349.57f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 413.10f,350.55f, 412.99f,351.53f, px,py);
		if ((350.55f - py) * (351.53f - py) < 0.0f) {
			f32 c_x = 413.10f + (py - 350.55f) * (412.99f - 413.10f) / (351.53f - 350.55f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 412.99f,351.53f, 412.79f,352.49f, px,py);
		if ((351.53f - py) * (352.49f - py) < 0.0f) {
			f32 c_x = 412.99f + (py - 351.53f) * (412.79f - 412.99f) / (352.49f - 351.53f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 412.79f,352.49f, 411.35f,356.00f, px,py);
		if ((352.49f - py) * (356.00f - py) < 0.0f) {
			f32 c_x = 412.79f + (py - 352.49f) * (411.35f - 412.79f) / (356.00f - 352.49f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 411.35f,356.00f, 409.22f,358.54f, px,py);
		if ((356.00f - py) * (358.54f - py) < 0.0f) {
			f32 c_x = 411.35f + (py - 356.00f) * (409.22f - 411.35f) / (358.54f - 356.00f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 409.22f,358.54f, 406.52f,360.57f, px,py);
		if ((358.54f - py) * (360.57f - py) < 0.0f) {
			f32 c_x = 409.22f + (py - 358.54f) * (406.52f - 409.22f) / (360.57f - 358.54f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 406.52f,360.57f, 403.38f,362.53f, px,py);
		if ((360.57f - py) * (362.53f - py) < 0.0f) {
			f32 c_x = 406.52f + (py - 360.57f) * (403.38f - 406.52f) / (362.53f - 360.57f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 403.38f,362.53f, 400.40f,363.86f, px,py);
		if ((362.53f - py) * (363.86f - py) < 0.0f) {
			f32 c_x = 403.38f + (py - 362.53f) * (400.40f - 403.38f) / (363.86f - 362.53f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 400.40f,363.86f, 397.35f,365.04f, px,py);
		if ((363.86f - py) * (365.04f - py) < 0.0f) {
			f32 c_x = 400.40f + (py - 363.86f) * (397.35f - 400.40f) / (365.04f - 363.86f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 397.35f,365.04f, 394.24f,366.02f, px,py);
		if ((365.04f - py) * (366.02f - py) < 0.0f) {
			f32 c_x = 397.35f + (py - 365.04f) * (394.24f - 397.35f) / (366.02f - 365.04f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 394.24f,366.02f, 391.06f,366.75f, px,py);
		if ((366.02f - py) * (366.75f - py) < 0.0f) {
			f32 c_x = 394.24f + (py - 366.02f) * (391.06f - 394.24f) / (366.75f - 366.02f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 391.06f,366.75f, 390.50f,366.85f, px,py);
		if ((366.75f - py) * (366.85f - py) < 0.0f) {
			f32 c_x = 391.06f + (py - 366.75f) * (390.50f - 391.06f) / (366.85f - 366.75f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 390.50f,366.85f, 389.93f,366.94f, px,py);
		if ((366.85f - py) * (366.94f - py) < 0.0f) {
			f32 c_x = 390.50f + (py - 366.85f) * (389.93f - 390.50f) / (366.94f - 366.85f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 389.93f,366.94f, 389.37f,366.99f, px,py);
		if ((366.94f - py) * (366.99f - py) < 0.0f) {
			f32 c_x = 389.93f + (py - 366.94f) * (389.37f - 389.93f) / (366.99f - 366.94f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 389.37f,366.99f, 388.80f,366.99f, px,py);
		if ((366.99f - py) * (366.99f - py) < 0.0f) {
			f32 c_x = 389.37f + (py - 366.99f) * (388.80f - 389.37f) / (366.99f - 366.99f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 388.80f,366.99f, 388.45f,366.89f, px,py);
		if ((366.99f - py) * (366.89f - py) < 0.0f) {
			f32 c_x = 388.80f + (py - 366.99f) * (388.45f - 388.80f) / (366.89f - 366.99f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 388.45f,366.89f, 388.06f,366.71f, px,py);
		if ((366.89f - py) * (366.71f - py) < 0.0f) {
			f32 c_x = 388.45f + (py - 366.89f) * (388.06f - 388.45f) / (366.71f - 366.89f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 388.06f,366.71f, 387.79f,366.56f, px,py);
		if ((366.71f - py) * (366.56f - py) < 0.0f) {
			f32 c_x = 388.06f + (py - 366.71f) * (387.79f - 388.06f) / (366.56f - 366.71f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 387.79f,366.56f, 387.81f,366.57f, px,py);
		if ((366.56f - py) * (366.57f - py) < 0.0f) {
			f32 c_x = 387.79f + (py - 366.56f) * (387.81f - 387.79f) / (366.57f - 366.56f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 387.81f,366.57f, 390.99f,368.40f, px,py);
		if ((366.57f - py) * (368.40f - py) < 0.0f) {
			f32 c_x = 387.81f + (py - 366.57f) * (390.99f - 387.81f) / (368.40f - 366.57f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 390.99f,368.40f, 394.17f,370.21f, px,py);
		if ((368.40f - py) * (370.21f - py) < 0.0f) {
			f32 c_x = 390.99f + (py - 368.40f) * (394.17f - 390.99f) / (370.21f - 368.40f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 394.17f,370.21f, 397.36f,372.01f, px,py);
		if ((370.21f - py) * (372.01f - py) < 0.0f) {
			f32 c_x = 394.17f + (py - 370.21f) * (397.36f - 394.17f) / (372.01f - 370.21f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 397.36f,372.01f, 400.54f,373.81f, px,py);
		if ((372.01f - py) * (373.81f - py) < 0.0f) {
			f32 c_x = 397.36f + (py - 372.01f) * (400.54f - 397.36f) / (373.81f - 372.01f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 400.54f,373.81f, 400.84f,373.48f, px,py);
		if ((373.81f - py) * (373.48f - py) < 0.0f) {
			f32 c_x = 400.54f + (py - 373.81f) * (400.84f - 400.54f) / (373.48f - 373.81f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 400.84f,373.48f, 401.13f,373.14f, px,py);
		if ((373.48f - py) * (373.14f - py) < 0.0f) {
			f32 c_x = 400.84f + (py - 373.48f) * (401.13f - 400.84f) / (373.14f - 373.48f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 401.13f,373.14f, 401.43f,372.81f, px,py);
		if ((373.14f - py) * (372.81f - py) < 0.0f) {
			f32 c_x = 401.13f + (py - 373.14f) * (401.43f - 401.13f) / (372.81f - 373.14f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 401.43f,372.81f, 401.73f,372.47f, px,py);
		if ((372.81f - py) * (372.47f - py) < 0.0f) {
			f32 c_x = 401.43f + (py - 372.81f) * (401.73f - 401.43f) / (372.47f - 372.81f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 401.73f,372.47f, 399.79f,371.29f, px,py);
		if ((372.47f - py) * (371.29f - py) < 0.0f) {
			f32 c_x = 401.73f + (py - 372.47f) * (399.79f - 401.73f) / (371.29f - 372.47f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 399.79f,371.29f, 395.55f,368.69f, px,py);
		if ((371.29f - py) * (368.69f - py) < 0.0f) {
			f32 c_x = 399.79f + (py - 371.29f) * (395.55f - 399.79f) / (368.69f - 371.29f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 395.55f,368.69f, 391.30f,366.09f, px,py);
		if ((368.69f - py) * (366.09f - py) < 0.0f) {
			f32 c_x = 395.55f + (py - 368.69f) * (391.30f - 395.55f) / (366.09f - 368.69f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 391.30f,366.09f, 389.37f,364.91f, px,py);
		if ((366.09f - py) * (364.91f - py) < 0.0f) {
			f32 c_x = 391.30f + (py - 366.09f) * (389.37f - 391.30f) / (364.91f - 366.09f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 389.37f,364.91f, 388.91f,365.34f, px,py);
		if ((364.91f - py) * (365.34f - py) < 0.0f) {
			f32 c_x = 389.37f + (py - 364.91f) * (388.91f - 389.37f) / (365.34f - 364.91f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 388.91f,365.34f, 388.45f,365.76f, px,py);
		if ((365.34f - py) * (365.76f - py) < 0.0f) {
			f32 c_x = 388.91f + (py - 365.34f) * (388.45f - 388.91f) / (365.76f - 365.34f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 388.45f,365.76f, 387.99f,366.19f, px,py);
		if ((365.76f - py) * (366.19f - py) < 0.0f) {
			f32 c_x = 388.45f + (py - 365.76f) * (387.99f - 388.45f) / (366.19f - 365.76f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 387.99f,366.19f, 387.53f,366.61f, px,py);
		if ((366.19f - py) * (366.61f - py) < 0.0f) {
			f32 c_x = 387.99f + (py - 366.19f) * (387.53f - 387.99f) / (366.61f - 366.19f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 387.53f,366.61f, 390.56f,368.85f, px,py);
		if ((366.61f - py) * (368.85f - py) < 0.0f) {
			f32 c_x = 387.53f + (py - 366.61f) * (390.56f - 387.53f) / (368.85f - 366.61f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 390.56f,368.85f, 393.57f,371.10f, px,py);
		if ((368.85f - py) * (371.10f - py) < 0.0f) {
			f32 c_x = 390.56f + (py - 368.85f) * (393.57f - 390.56f) / (371.10f - 368.85f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 393.57f,371.10f, 396.60f,373.31f, px,py);
		if ((371.10f - py) * (373.31f - py) < 0.0f) {
			f32 c_x = 393.57f + (py - 371.10f) * (396.60f - 393.57f) / (373.31f - 371.10f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 396.60f,373.31f, 399.70f,375.44f, px,py);
		if ((373.31f - py) * (375.44f - py) < 0.0f) {
			f32 c_x = 396.60f + (py - 373.31f) * (399.70f - 396.60f) / (375.44f - 373.31f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 399.70f,375.44f, 399.92f,375.50f, px,py);
		if ((375.44f - py) * (375.50f - py) < 0.0f) {
			f32 c_x = 399.70f + (py - 375.44f) * (399.92f - 399.70f) / (375.50f - 375.44f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 399.92f,375.50f, 400.16f,375.46f, px,py);
		if ((375.50f - py) * (375.46f - py) < 0.0f) {
			f32 c_x = 399.92f + (py - 375.50f) * (400.16f - 399.92f) / (375.46f - 375.50f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 400.16f,375.46f, 400.42f,375.36f, px,py);
		if ((375.46f - py) * (375.36f - py) < 0.0f) {
			f32 c_x = 400.16f + (py - 375.46f) * (400.42f - 400.16f) / (375.36f - 375.46f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 400.42f,375.36f, 400.66f,375.28f, px,py);
		if ((375.36f - py) * (375.28f - py) < 0.0f) {
			f32 c_x = 400.42f + (py - 375.36f) * (400.66f - 400.42f) / (375.28f - 375.36f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 400.66f,375.28f, 401.18f,375.15f, px,py);
		if ((375.28f - py) * (375.15f - py) < 0.0f) {
			f32 c_x = 400.66f + (py - 375.28f) * (401.18f - 400.66f) / (375.15f - 375.28f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 401.18f,375.15f, 401.69f,375.02f, px,py);
		if ((375.15f - py) * (375.02f - py) < 0.0f) {
			f32 c_x = 401.18f + (py - 375.15f) * (401.69f - 401.18f) / (375.02f - 375.15f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 401.69f,375.02f, 402.19f,374.88f, px,py);
		if ((375.02f - py) * (374.88f - py) < 0.0f) {
			f32 c_x = 401.69f + (py - 375.02f) * (402.19f - 401.69f) / (374.88f - 375.02f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 402.19f,374.88f, 402.70f,374.73f, px,py);
		if ((374.88f - py) * (374.73f - py) < 0.0f) {
			f32 c_x = 402.19f + (py - 374.88f) * (402.70f - 402.19f) / (374.73f - 374.88f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 402.70f,374.73f, 405.79f,373.70f, px,py);
		if ((374.73f - py) * (373.70f - py) < 0.0f) {
			f32 c_x = 402.70f + (py - 374.73f) * (405.79f - 402.70f) / (373.70f - 374.73f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 405.79f,373.70f, 408.83f,372.55f, px,py);
		if ((373.70f - py) * (372.55f - py) < 0.0f) {
			f32 c_x = 405.79f + (py - 373.70f) * (408.83f - 405.79f) / (372.55f - 373.70f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 408.83f,372.55f, 411.82f,371.27f, px,py);
		if ((372.55f - py) * (371.27f - py) < 0.0f) {
			f32 c_x = 408.83f + (py - 372.55f) * (411.82f - 408.83f) / (371.27f - 372.55f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 411.82f,371.27f, 414.75f,369.86f, px,py);
		if ((371.27f - py) * (369.86f - py) < 0.0f) {
			f32 c_x = 411.82f + (py - 371.27f) * (414.75f - 411.82f) / (369.86f - 371.27f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 414.75f,369.86f, 415.94f,369.14f, px,py);
		if ((369.86f - py) * (369.14f - py) < 0.0f) {
			f32 c_x = 414.75f + (py - 369.86f) * (415.94f - 414.75f) / (369.14f - 369.86f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 415.94f,369.14f, 417.13f,368.43f, px,py);
		if ((369.14f - py) * (368.43f - py) < 0.0f) {
			f32 c_x = 415.94f + (py - 369.14f) * (417.13f - 415.94f) / (368.43f - 369.14f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 417.13f,368.43f, 418.31f,367.70f, px,py);
		if ((368.43f - py) * (367.70f - py) < 0.0f) {
			f32 c_x = 417.13f + (py - 368.43f) * (418.31f - 417.13f) / (367.70f - 368.43f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 418.31f,367.70f, 419.43f,366.88f, px,py);
		if ((367.70f - py) * (366.88f - py) < 0.0f) {
			f32 c_x = 418.31f + (py - 367.70f) * (419.43f - 418.31f) / (366.88f - 367.70f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 419.43f,366.88f, 422.09f,364.36f, px,py);
		if ((366.88f - py) * (364.36f - py) < 0.0f) {
			f32 c_x = 419.43f + (py - 366.88f) * (422.09f - 419.43f) / (364.36f - 366.88f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 422.09f,364.36f, 424.08f,361.53f, px,py);
		if ((364.36f - py) * (361.53f - py) < 0.0f) {
			f32 c_x = 422.09f + (py - 364.36f) * (424.08f - 422.09f) / (361.53f - 364.36f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 424.08f,361.53f, 425.32f,358.31f, px,py);
		if ((361.53f - py) * (358.31f - py) < 0.0f) {
			f32 c_x = 424.08f + (py - 361.53f) * (425.32f - 424.08f) / (358.31f - 361.53f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 425.32f,358.31f, 425.75f,354.66f, px,py);
		if ((358.31f - py) * (354.66f - py) < 0.0f) {
			f32 c_x = 425.32f + (py - 358.31f) * (425.75f - 425.32f) / (354.66f - 358.31f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 425.75f,354.66f, 425.78f,353.64f, px,py);
		if ((354.66f - py) * (353.64f - py) < 0.0f) {
			f32 c_x = 425.75f + (py - 354.66f) * (425.78f - 425.75f) / (353.64f - 354.66f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 425.78f,353.64f, 425.78f,352.60f, px,py);
		if ((353.64f - py) * (352.60f - py) < 0.0f) {
			f32 c_x = 425.78f + (py - 353.64f) * (425.78f - 425.78f) / (352.60f - 353.64f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 425.78f,352.60f, 425.60f,351.64f, px,py);
		if ((352.60f - py) * (351.64f - py) < 0.0f) {
			f32 c_x = 425.78f + (py - 352.60f) * (425.60f - 425.78f) / (351.64f - 352.60f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 425.60f,351.64f, 425.08f,350.87f, px,py);
		if ((351.64f - py) * (350.87f - py) < 0.0f) {
			f32 c_x = 425.60f + (py - 351.64f) * (425.08f - 425.60f) / (350.87f - 351.64f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 425.08f,350.87f, 421.71f,348.27f, px,py);
		if ((350.87f - py) * (348.27f - py) < 0.0f) {
			f32 c_x = 425.08f + (py - 350.87f) * (421.71f - 425.08f) / (348.27f - 350.87f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 421.71f,348.27f, 418.10f,345.98f, px,py);
		if ((348.27f - py) * (345.98f - py) < 0.0f) {
			f32 c_x = 421.71f + (py - 348.27f) * (418.10f - 421.71f) / (345.98f - 348.27f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 418.10f,345.98f, 414.41f,343.81f, px,py);
		if ((345.98f - py) * (343.81f - py) < 0.0f) {
			f32 c_x = 418.10f + (py - 345.98f) * (414.41f - 418.10f) / (343.81f - 345.98f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 414.41f,343.81f, 410.76f,341.58f, px,py);
		if ((343.81f - py) * (341.58f - py) < 0.0f) {
			f32 c_x = 414.41f + (py - 343.81f) * (410.76f - 414.41f) / (341.58f - 343.81f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 410.76f,341.58f, 409.94f,341.31f, px,py);
		if ((341.58f - py) * (341.31f - py) < 0.0f) {
			f32 c_x = 410.76f + (py - 341.58f) * (409.94f - 410.76f) / (341.31f - 341.58f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 409.94f,341.31f, 409.13f,341.03f, px,py);
		if ((341.31f - py) * (341.03f - py) < 0.0f) {
			f32 c_x = 409.94f + (py - 341.31f) * (409.13f - 409.94f) / (341.03f - 341.31f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 409.13f,341.03f, 408.31f,340.77f, px,py);
		if ((341.03f - py) * (340.77f - py) < 0.0f) {
			f32 c_x = 409.13f + (py - 341.03f) * (408.31f - 409.13f) / (340.77f - 341.03f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 408.31f,340.77f, 407.48f,340.56f, px,py);
		if ((340.77f - py) * (340.56f - py) < 0.0f) {
			f32 c_x = 408.31f + (py - 340.77f) * (407.48f - 408.31f) / (340.56f - 340.77f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 407.48f,340.56f, 406.50f,340.37f, px,py);
		if ((340.56f - py) * (340.37f - py) < 0.0f) {
			f32 c_x = 407.48f + (py - 340.56f) * (406.50f - 407.48f) / (340.37f - 340.56f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 406.50f,340.37f, 405.50f,340.23f, px,py);
		if ((340.37f - py) * (340.23f - py) < 0.0f) {
			f32 c_x = 406.50f + (py - 340.37f) * (405.50f - 406.50f) / (340.23f - 340.37f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 405.50f,340.23f, 404.51f,340.11f, px,py);
		if ((340.23f - py) * (340.11f - py) < 0.0f) {
			f32 c_x = 405.50f + (py - 340.23f) * (404.51f - 405.50f) / (340.11f - 340.23f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 404.51f,340.11f, 403.51f,340.00f, px,py);
		if ((340.11f - py) * (340.00f - py) < 0.0f) {
			f32 c_x = 404.51f + (py - 340.11f) * (403.51f - 404.51f) / (340.00f - 340.11f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 403.51f,340.00f, 400.17f,339.62f, px,py);
		if ((340.00f - py) * (339.62f - py) < 0.0f) {
			f32 c_x = 403.51f + (py - 340.00f) * (400.17f - 403.51f) / (339.62f - 340.00f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 400.17f,339.62f, 396.83f,339.31f, px,py);
		if ((339.62f - py) * (339.31f - py) < 0.0f) {
			f32 c_x = 400.17f + (py - 339.62f) * (396.83f - 400.17f) / (339.31f - 339.62f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 396.83f,339.31f, 393.48f,339.07f, px,py);
		if ((339.31f - py) * (339.07f - py) < 0.0f) {
			f32 c_x = 396.83f + (py - 339.31f) * (393.48f - 396.83f) / (339.07f - 339.31f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 393.48f,339.07f, 390.13f,338.89f, px,py);
		if ((339.07f - py) * (338.89f - py) < 0.0f) {
			f32 c_x = 393.48f + (py - 339.07f) * (390.13f - 393.48f) / (338.89f - 339.07f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 390.13f,338.89f, 402.21f,347.67f, px,py);
		if ((338.89f - py) * (347.67f - py) < 0.0f) {
			f32 c_x = 390.13f + (py - 338.89f) * (402.21f - 390.13f) / (347.67f - 338.89f);
			if (px < c_x) c_par = !c_par;
		}
		f32 c_sd;
		if (c_par) { c_sd = -c_d; } else { c_sd = c_d; }
		f32 c_w = s_max(__builtin_spirv_fwidth(px), 1.0e-5f);
		c_cov = s_max(c_cov, s_smoothstep(c_w, -c_w, c_sd));
	}
	{
		f32 c_d = 1.0e30f;
		_Bool c_par = 0;
		c_d = s_chain(c_d, 435.61f,334.52f, 436.22f,342.92f, px,py);
		if ((334.52f - py) * (342.92f - py) < 0.0f) {
			f32 c_x = 435.61f + (py - 334.52f) * (436.22f - 435.61f) / (342.92f - 334.52f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 436.22f,342.92f, 437.37f,351.27f, px,py);
		if ((342.92f - py) * (351.27f - py) < 0.0f) {
			f32 c_x = 436.22f + (py - 342.92f) * (437.37f - 436.22f) / (351.27f - 342.92f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 437.37f,351.27f, 438.92f,359.56f, px,py);
		if ((351.27f - py) * (359.56f - py) < 0.0f) {
			f32 c_x = 437.37f + (py - 351.27f) * (438.92f - 437.37f) / (359.56f - 351.27f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 438.92f,359.56f, 440.77f,367.78f, px,py);
		if ((359.56f - py) * (367.78f - py) < 0.0f) {
			f32 c_x = 438.92f + (py - 359.56f) * (440.77f - 438.92f) / (367.78f - 359.56f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 440.77f,367.78f, 441.26f,369.75f, px,py);
		if ((367.78f - py) * (369.75f - py) < 0.0f) {
			f32 c_x = 440.77f + (py - 367.78f) * (441.26f - 440.77f) / (369.75f - 367.78f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 441.26f,369.75f, 441.79f,371.72f, px,py);
		if ((369.75f - py) * (371.72f - py) < 0.0f) {
			f32 c_x = 441.26f + (py - 369.75f) * (441.79f - 441.26f) / (371.72f - 369.75f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 441.79f,371.72f, 442.33f,373.68f, px,py);
		if ((371.72f - py) * (373.68f - py) < 0.0f) {
			f32 c_x = 441.79f + (py - 371.72f) * (442.33f - 441.79f) / (373.68f - 371.72f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 442.33f,373.68f, 442.86f,375.65f, px,py);
		if ((373.68f - py) * (375.65f - py) < 0.0f) {
			f32 c_x = 442.33f + (py - 373.68f) * (442.86f - 442.33f) / (375.65f - 373.68f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 442.86f,375.65f, 443.41f,377.13f, px,py);
		if ((375.65f - py) * (377.13f - py) < 0.0f) {
			f32 c_x = 442.86f + (py - 375.65f) * (443.41f - 442.86f) / (377.13f - 375.65f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 443.41f,377.13f, 443.93f,378.62f, px,py);
		if ((377.13f - py) * (378.62f - py) < 0.0f) {
			f32 c_x = 443.41f + (py - 377.13f) * (443.93f - 443.41f) / (378.62f - 377.13f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 443.93f,378.62f, 444.51f,380.08f, px,py);
		if ((378.62f - py) * (380.08f - py) < 0.0f) {
			f32 c_x = 443.93f + (py - 378.62f) * (444.51f - 443.93f) / (380.08f - 378.62f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 444.51f,380.08f, 445.25f,381.46f, px,py);
		if ((380.08f - py) * (381.46f - py) < 0.0f) {
			f32 c_x = 444.51f + (py - 380.08f) * (445.25f - 444.51f) / (381.46f - 380.08f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 445.25f,381.46f, 449.50f,385.09f, px,py);
		if ((381.46f - py) * (385.09f - py) < 0.0f) {
			f32 c_x = 445.25f + (py - 381.46f) * (449.50f - 445.25f) / (385.09f - 381.46f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 449.50f,385.09f, 455.54f,387.54f, px,py);
		if ((385.09f - py) * (387.54f - py) < 0.0f) {
			f32 c_x = 449.50f + (py - 385.09f) * (455.54f - 449.50f) / (387.54f - 385.09f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 455.54f,387.54f, 461.44f,388.91f, px,py);
		if ((387.54f - py) * (388.91f - py) < 0.0f) {
			f32 c_x = 455.54f + (py - 387.54f) * (461.44f - 455.54f) / (388.91f - 387.54f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 461.44f,388.91f, 465.30f,389.31f, px,py);
		if ((388.91f - py) * (389.31f - py) < 0.0f) {
			f32 c_x = 461.44f + (py - 388.91f) * (465.30f - 461.44f) / (389.31f - 388.91f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 465.30f,389.31f, 467.00f,388.71f, px,py);
		if ((389.31f - py) * (388.71f - py) < 0.0f) {
			f32 c_x = 465.30f + (py - 389.31f) * (467.00f - 465.30f) / (388.71f - 389.31f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 467.00f,388.71f, 468.37f,387.31f, px,py);
		if ((388.71f - py) * (387.31f - py) < 0.0f) {
			f32 c_x = 467.00f + (py - 388.71f) * (468.37f - 467.00f) / (387.31f - 388.71f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 468.37f,387.31f, 469.59f,385.58f, px,py);
		if ((387.31f - py) * (385.58f - py) < 0.0f) {
			f32 c_x = 468.37f + (py - 387.31f) * (469.59f - 468.37f) / (385.58f - 387.31f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 469.59f,385.58f, 470.83f,383.96f, px,py);
		if ((385.58f - py) * (383.96f - py) < 0.0f) {
			f32 c_x = 469.59f + (py - 385.58f) * (470.83f - 469.59f) / (383.96f - 385.58f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 470.83f,383.96f, 473.61f,380.83f, px,py);
		if ((383.96f - py) * (380.83f - py) < 0.0f) {
			f32 c_x = 470.83f + (py - 383.96f) * (473.61f - 470.83f) / (380.83f - 383.96f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 473.61f,380.83f, 476.29f,377.55f, px,py);
		if ((380.83f - py) * (377.55f - py) < 0.0f) {
			f32 c_x = 473.61f + (py - 380.83f) * (476.29f - 473.61f) / (377.55f - 380.83f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 476.29f,377.55f, 478.90f,374.22f, px,py);
		if ((377.55f - py) * (374.22f - py) < 0.0f) {
			f32 c_x = 476.29f + (py - 377.55f) * (478.90f - 476.29f) / (374.22f - 377.55f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 478.90f,374.22f, 481.46f,370.91f, px,py);
		if ((374.22f - py) * (370.91f - py) < 0.0f) {
			f32 c_x = 478.90f + (py - 374.22f) * (481.46f - 478.90f) / (370.91f - 374.22f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 481.46f,370.91f, 484.45f,366.98f, px,py);
		if ((370.91f - py) * (366.98f - py) < 0.0f) {
			f32 c_x = 481.46f + (py - 370.91f) * (484.45f - 481.46f) / (366.98f - 370.91f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 484.45f,366.98f, 487.32f,362.97f, px,py);
		if ((366.98f - py) * (362.97f - py) < 0.0f) {
			f32 c_x = 484.45f + (py - 366.98f) * (487.32f - 484.45f) / (362.97f - 366.98f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 487.32f,362.97f, 490.23f,358.98f, px,py);
		if ((362.97f - py) * (358.98f - py) < 0.0f) {
			f32 c_x = 487.32f + (py - 362.97f) * (490.23f - 487.32f) / (358.98f - 362.97f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 490.23f,358.98f, 493.30f,355.12f, px,py);
		if ((358.98f - py) * (355.12f - py) < 0.0f) {
			f32 c_x = 490.23f + (py - 358.98f) * (493.30f - 490.23f) / (355.12f - 358.98f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 493.30f,355.12f, 491.38f,353.98f, px,py);
		if ((355.12f - py) * (353.98f - py) < 0.0f) {
			f32 c_x = 493.30f + (py - 355.12f) * (491.38f - 493.30f) / (353.98f - 355.12f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 491.38f,353.98f, 487.16f,351.48f, px,py);
		if ((353.98f - py) * (351.48f - py) < 0.0f) {
			f32 c_x = 491.38f + (py - 353.98f) * (487.16f - 491.38f) / (351.48f - 353.98f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 487.16f,351.48f, 482.93f,348.98f, px,py);
		if ((351.48f - py) * (348.98f - py) < 0.0f) {
			f32 c_x = 487.16f + (py - 351.48f) * (482.93f - 487.16f) / (348.98f - 351.48f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 482.93f,348.98f, 481.02f,347.85f, px,py);
		if ((348.98f - py) * (347.85f - py) < 0.0f) {
			f32 c_x = 482.93f + (py - 348.98f) * (481.02f - 482.93f) / (347.85f - 348.98f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 481.02f,347.85f, 478.45f,352.02f, px,py);
		if ((347.85f - py) * (352.02f - py) < 0.0f) {
			f32 c_x = 481.02f + (py - 347.85f) * (478.45f - 481.02f) / (352.02f - 347.85f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 478.45f,352.02f, 475.94f,356.23f, px,py);
		if ((352.02f - py) * (356.23f - py) < 0.0f) {
			f32 c_x = 478.45f + (py - 352.02f) * (475.94f - 478.45f) / (356.23f - 352.02f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 475.94f,356.23f, 473.35f,360.39f, px,py);
		if ((356.23f - py) * (360.39f - py) < 0.0f) {
			f32 c_x = 475.94f + (py - 356.23f) * (473.35f - 475.94f) / (360.39f - 356.23f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 473.35f,360.39f, 470.56f,364.42f, px,py);
		if ((360.39f - py) * (364.42f - py) < 0.0f) {
			f32 c_x = 473.35f + (py - 360.39f) * (470.56f - 473.35f) / (364.42f - 360.39f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 470.56f,364.42f, 468.02f,367.78f, px,py);
		if ((364.42f - py) * (367.78f - py) < 0.0f) {
			f32 c_x = 470.56f + (py - 364.42f) * (468.02f - 470.56f) / (367.78f - 364.42f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 468.02f,367.78f, 465.51f,371.01f, px,py);
		if ((367.78f - py) * (371.01f - py) < 0.0f) {
			f32 c_x = 468.02f + (py - 367.78f) * (465.51f - 468.02f) / (371.01f - 367.78f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 465.51f,371.01f, 462.85f,374.13f, px,py);
		if ((371.01f - py) * (374.13f - py) < 0.0f) {
			f32 c_x = 465.51f + (py - 371.01f) * (462.85f - 465.51f) / (374.13f - 371.01f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 462.85f,374.13f, 459.89f,377.14f, px,py);
		if ((374.13f - py) * (377.14f - py) < 0.0f) {
			f32 c_x = 462.85f + (py - 374.13f) * (459.89f - 462.85f) / (377.14f - 374.13f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 459.89f,377.14f, 458.17f,378.21f, px,py);
		if ((377.14f - py) * (378.21f - py) < 0.0f) {
			f32 c_x = 459.89f + (py - 377.14f) * (458.17f - 459.89f) / (378.21f - 377.14f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 458.17f,378.21f, 456.18f,379.11f, px,py);
		if ((378.21f - py) * (379.11f - py) < 0.0f) {
			f32 c_x = 458.17f + (py - 378.21f) * (456.18f - 458.17f) / (379.11f - 378.21f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 456.18f,379.11f, 454.57f,380.15f, px,py);
		if ((379.11f - py) * (380.15f - py) < 0.0f) {
			f32 c_x = 456.18f + (py - 379.11f) * (454.57f - 456.18f) / (380.15f - 379.11f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 454.57f,380.15f, 454.03f,381.65f, px,py);
		if ((380.15f - py) * (381.65f - py) < 0.0f) {
			f32 c_x = 454.57f + (py - 380.15f) * (454.03f - 454.57f) / (381.65f - 380.15f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 454.03f,381.65f, 455.06f,383.97f, px,py);
		if ((381.65f - py) * (383.97f - py) < 0.0f) {
			f32 c_x = 454.03f + (py - 381.65f) * (455.06f - 454.03f) / (383.97f - 381.65f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 455.06f,383.97f, 457.09f,385.82f, px,py);
		if ((383.97f - py) * (385.82f - py) < 0.0f) {
			f32 c_x = 455.06f + (py - 383.97f) * (457.09f - 455.06f) / (385.82f - 383.97f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 457.09f,385.82f, 459.40f,387.58f, px,py);
		if ((385.82f - py) * (387.58f - py) < 0.0f) {
			f32 c_x = 457.09f + (py - 385.82f) * (459.40f - 457.09f) / (387.58f - 385.82f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 459.40f,387.58f, 461.27f,389.61f, px,py);
		if ((387.58f - py) * (389.61f - py) < 0.0f) {
			f32 c_x = 459.40f + (py - 387.58f) * (461.27f - 459.40f) / (389.61f - 387.58f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 461.27f,389.61f, 460.03f,389.28f, px,py);
		if ((389.61f - py) * (389.28f - py) < 0.0f) {
			f32 c_x = 461.27f + (py - 389.61f) * (460.03f - 461.27f) / (389.28f - 389.61f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 460.03f,389.28f, 455.93f,385.67f, px,py);
		if ((389.28f - py) * (385.67f - py) < 0.0f) {
			f32 c_x = 460.03f + (py - 389.28f) * (455.93f - 460.03f) / (385.67f - 389.28f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 455.93f,385.67f, 452.77f,381.90f, px,py);
		if ((385.67f - py) * (381.90f - py) < 0.0f) {
			f32 c_x = 455.93f + (py - 385.67f) * (452.77f - 455.93f) / (381.90f - 385.67f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 452.77f,381.90f, 454.32f,381.10f, px,py);
		if ((381.90f - py) * (381.10f - py) < 0.0f) {
			f32 c_x = 452.77f + (py - 381.90f) * (454.32f - 452.77f) / (381.10f - 381.90f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 454.32f,381.10f, 453.71f,379.12f, px,py);
		if ((381.10f - py) * (379.12f - py) < 0.0f) {
			f32 c_x = 454.32f + (py - 381.10f) * (453.71f - 454.32f) / (379.12f - 381.10f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 453.71f,379.12f, 453.08f,377.14f, px,py);
		if ((379.12f - py) * (377.14f - py) < 0.0f) {
			f32 c_x = 453.71f + (py - 379.12f) * (453.08f - 453.71f) / (377.14f - 379.12f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 453.08f,377.14f, 452.48f,375.16f, px,py);
		if ((377.14f - py) * (375.16f - py) < 0.0f) {
			f32 c_x = 453.08f + (py - 377.14f) * (452.48f - 453.08f) / (375.16f - 377.14f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 452.48f,375.16f, 451.93f,373.16f, px,py);
		if ((375.16f - py) * (373.16f - py) < 0.0f) {
			f32 c_x = 452.48f + (py - 375.16f) * (451.93f - 452.48f) / (373.16f - 375.16f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 451.93f,373.16f, 451.38f,370.93f, px,py);
		if ((373.16f - py) * (370.93f - py) < 0.0f) {
			f32 c_x = 451.93f + (py - 373.16f) * (451.38f - 451.93f) / (370.93f - 373.16f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 451.38f,370.93f, 450.87f,368.69f, px,py);
		if ((370.93f - py) * (368.69f - py) < 0.0f) {
			f32 c_x = 451.38f + (py - 370.93f) * (450.87f - 451.38f) / (368.69f - 370.93f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 450.87f,368.69f, 450.40f,366.43f, px,py);
		if ((368.69f - py) * (366.43f - py) < 0.0f) {
			f32 c_x = 450.87f + (py - 368.69f) * (450.40f - 450.87f) / (366.43f - 368.69f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 450.40f,366.43f, 449.97f,364.17f, px,py);
		if ((366.43f - py) * (364.17f - py) < 0.0f) {
			f32 c_x = 450.40f + (py - 366.43f) * (449.97f - 450.40f) / (364.17f - 366.43f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 449.97f,364.17f, 449.05f,358.54f, px,py);
		if ((364.17f - py) * (358.54f - py) < 0.0f) {
			f32 c_x = 449.97f + (py - 364.17f) * (449.05f - 449.97f) / (358.54f - 364.17f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 449.05f,358.54f, 448.45f,352.86f, px,py);
		if ((358.54f - py) * (352.86f - py) < 0.0f) {
			f32 c_x = 449.05f + (py - 358.54f) * (448.45f - 449.05f) / (352.86f - 358.54f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 448.45f,352.86f, 448.32f,347.15f, px,py);
		if ((352.86f - py) * (347.15f - py) < 0.0f) {
			f32 c_x = 448.45f + (py - 352.86f) * (448.32f - 448.45f) / (347.15f - 352.86f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 448.32f,347.15f, 448.84f,341.47f, px,py);
		if ((347.15f - py) * (341.47f - py) < 0.0f) {
			f32 c_x = 448.32f + (py - 347.15f) * (448.84f - 448.32f) / (341.47f - 347.15f);
			if (px < c_x) c_par = !c_par;
		}
		c_d = s_chain(c_d, 448.84f,341.47f, 435.61f,334.52f, px,py);
		if ((341.47f - py) * (334.52f - py) < 0.0f) {
			f32 c_x = 448.84f + (py - 341.47f) * (435.61f - 448.84f) / (334.52f - 341.47f);
			if (px < c_x) c_par = !c_par;
		}
		f32 c_sd;
		if (c_par) { c_sd = -c_d; } else { c_sd = c_d; }
		f32 c_w = s_max(__builtin_spirv_fwidth(px), 1.0e-5f);
		c_cov = s_max(c_cov, s_smoothstep(c_w, -c_w, c_sd));
	}
	return c_cov;
}

/* ── vertex stage: one triangle that covers the screen ───────────────────── */

_Vertex
void vs_main(
	_Input
	_VertexIndex
	int* in_idx,

	_Output
	_Position
	f32x4* out_pos,

	_Location0
	_Output
	f32x2* out_uv
) {
	f32x4 c_pos;
	f32x2 c_uv;
	int c_i = *in_idx;
	if(c_i == 0) {
		c_pos[0] = -1.0f; c_pos[1] = -1.0f;
		c_uv[0] = 0.0f;   c_uv[1] = 0.0f;
	} else if(c_i == 1) {
		c_pos[0] = 3.0f;  c_pos[1] = -1.0f;
		c_uv[0] = 2.0f;   c_uv[1] = 0.0f;
	} else {
		c_pos[0] = -1.0f; c_pos[1] = 3.0f;
		c_uv[0] = 0.0f;   c_uv[1] = 2.0f;
	}
	c_pos[2] = 0.0f;
	c_pos[3] = 1.0f;
	*out_pos = c_pos;
	*out_uv = c_uv;
	return;
}

/* ── fragment stage: the svg, reconstructed by sdf ───────────────────────── */

__execmode0("7")
_Fragment
void fs_main(
	_Location0
	_Input
	f32x2* in_uv,

	_Location0
	_Output
	f32x4* out_color
) {
	f32x2 c_uv = *in_uv;
	f32x3 c_rgb;
	f32x4 c_out;
	f32 c_u = c_uv[0];
	f32 c_v = c_uv[1];

	/* the aa band: one screen pixel in svg units. */
	f32 c_w = s_aa_width(c_u * 512.0f);

	/* map into the 512x512 svg box. */
	f32 c_px = c_u * 512.0f;
	f32 c_py = c_v * 512.0f;

	/* 1. halftone field: white diamonds on black. */
	{
		f32 c_hole = s_halftone(c_px, c_py);
		c_rgb = s_rgb(c_hole, c_hole, c_hole);
	}

	/* 2. group g94, back to front. */
	{
		/* violet band `#8686bf` (path96). */
		f32x3 c_c = s_rgb(0.52549f, 0.52549f, 0.74902f);
		c_rgb = s_paint_sdf(c_rgb, s_poly_sdf(4,
			-0.218064f, -0.975935f, -245.881613f,
			-0.787510f, 0.616302f, -154.517830f,
			0.218064f, 0.975935f, -556.162850f,
			0.386945f, -0.922103f, 60.781684f,
			0.f,0.f,0.f, 0.f,0.f,0.f, c_px, c_py), c_c, c_w);
	}
	{
		/* light-violet `#afafde` (path98). */
		f32x3 c_c = s_rgb(0.68627f, 0.68627f, 0.87059f);
		c_rgb = s_paint_sdf(c_rgb, s_poly_sdf(4,
			-0.916360f, 0.400355f, -235.911608f,
			-0.850174f, 0.526502f, -170.207776f,
			-0.305240f, 0.952276f, -432.551033f,
			0.787510f, -0.616302f, 154.517830f,
			0.f,0.f,0.f, 0.f,0.f,0.f, c_px, c_py), c_c, c_w);
	}
	{
		/* dark bottom strip `#353564` (path94). */
		f32x3 c_c = s_rgb(0.20784f, 0.20784f, 0.39216f);
		c_rgb = s_paint_sdf(c_rgb, s_poly_sdf(4,
			-0.305240f, 0.952276f, -432.551033f,
			-0.218064f, -0.975935f, 497.012439f,
			-0.043920f, -0.999035f, 428.810104f,
			0.218064f, 0.975935f, -556.162850f,
			0.f,0.f,0.f, 0.f,0.f,0.f, c_px, c_py), c_c, c_w);
	}
	{
		/* the gradient wedge (path95): #4d4d9f -> transparent. */
		f32 c_t = (-0.974206f) * (c_px - 408.573176f) + (-0.225662f) * (c_py - 309.993230f);
		f32 c_tn = s_clamp01(1.0f - c_t / 639.544191f);
		f32x3 c_c = s_rgb(0.30196f, 0.30196f, 0.62353f);
		f32 c_d = s_poly_sdf(4,
			-0.803095f, 0.595851f, -312.642838f,
			-0.548721f, 0.836005f, -97.724342f,
			0.043920f, 0.999035f, -428.810104f,
			0.386945f, -0.922103f, 60.781684f,
			0.f,0.f,0.f, 0.f,0.f,0.f, c_px, c_py);
		f32 c_cov = s_smoothstep(c_w, -c_w, c_d);
		c_rgb = s_over(c_rgb, c_c, c_cov * (1.0f - c_tn));
	}
	{
		/* light slab `#e9e9ff` (path99). */
		f32x3 c_c = s_rgb(0.91373f, 0.91373f, 1.00000f);
		c_rgb = s_paint_sdf(c_rgb, s_poly_sdf(4,
			-0.218064f, -0.975935f, -392.322738f,
			-0.850174f, 0.526502f, -170.207776f,
			0.218064f, 0.975935f, -497.012439f,
			0.548721f, -0.836005f, 97.724342f,
			0.f,0.f,0.f, 0.f,0.f,0.f, c_px, c_py), c_c, c_w);
	}

	/* 3. the `#aclspv` handwriting, black. */
	{
		f32x3 c_ink = s_rgb(0.0f, 0.0f, 0.0f);
		f32 c_cov = s_script_cov(c_px, c_py);
		c_rgb = s_over(c_rgb, c_ink, c_cov);
	}

	/* 4. group g103 (the top chip), back to front. */
	{
		/* light `#e9e9ff` (path108). */
		f32x3 c_c = s_rgb(0.91373f, 0.91373f, 1.00000f);
		c_rgb = s_paint_sdf(c_rgb, s_poly_sdf(4,
			0.218064f, 0.975935f, -283.288939f,
			-0.967584f, 0.252549f, -202.189477f,
			-0.218064f, -0.975935f, 184.254261f,
			0.152629f, -0.988284f, 8.704738f,
			0.f,0.f,0.f, 0.f,0.f,0.f, c_px, c_py), c_c, c_w);
	}
	{
		/* dark `#353564` (path103). */
		f32x3 c_c = s_rgb(0.20784f, 0.20784f, 0.39216f);
		c_rgb = s_paint_sdf(c_rgb, s_poly_sdf(4,
			-0.930914f, 0.365239f, -221.731246f,
			0.218064f, 0.975935f, -184.254261f,
			0.540285f, 0.841482f, -326.658807f,
			-0.218064f, -0.975935f, 136.049905f,
			0.f,0.f,0.f, 0.f,0.f,0.f, c_px, c_py), c_c, c_w);
	}
	{
		/* dark `#4d4d9f` (path104). */
		f32x3 c_c = s_rgb(0.30196f, 0.30196f, 0.62353f);
		c_rgb = s_paint_sdf(c_rgb, s_poly_sdf(4,
			0.354498f, 0.935057f, -379.850582f,
			-0.152629f, 0.988284f, -8.704738f,
			-0.540285f, -0.841482f, 326.658807f,
			0.038337f, -0.999265f, -16.175922f,
			0.f,0.f,0.f, 0.f,0.f,0.f, c_px, c_py), c_c, c_w);
	}
	{
		/* light stripe `#d7d7ff` (path106). */
		f32x3 c_c = s_rgb(0.84314f, 0.84314f, 1.00000f);
		c_rgb = s_paint_sdf(c_rgb, s_poly_sdf(4,
			-0.893367f, 0.449328f, -255.502377f,
			0.218064f, 0.975935f, -283.288939f,
			0.354498f, 0.935057f, -379.850582f,
			-0.218064f, -0.975935f, 242.728407f,
			0.f,0.f,0.f, 0.f,0.f,0.f, c_px, c_py), c_c, c_w);
	}
	{
		/* violet `#8686bf` (path105). */
		f32x3 c_c = s_rgb(0.52549f, 0.52549f, 0.74902f);
		c_rgb = s_paint_sdf(c_rgb, s_poly_sdf(4,
			0.218064f, 0.975935f, -242.728407f,
			-0.974252f, 0.225460f, -204.287778f,
			-0.218064f, -0.975935f, 136.049905f,
			0.038337f, -0.999265f, -16.175922f,
			0.f,0.f,0.f, 0.f,0.f,0.f, c_px, c_py), c_c, c_w);
	}

	c_out[0] = c_rgb[0];
	c_out[1] = c_rgb[1];
	c_out[2] = c_rgb[2];
	c_out[3] = 1.0f;
	*out_color = c_out;
	return;
}
