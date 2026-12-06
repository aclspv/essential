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

struct PushData {
    f32 mx;
    f32 my;
    f32 aspect;
    f32 pad;
};

__attribute__((annotate("aclspv_execmodel(0)")))
void vs_main(
    __attribute__((annotate("aclspv_storage_class(9)")))
    struct PushData* pc,

    __attribute__((annotate("aclspv_storage_class(1)")))
    __attribute__((annotate("aclspv_bltin(42)")))
    int* in_vertidx,

    __attribute__((annotate("aclspv_storage_class(1)")))
    __attribute__((annotate("aclspv_bltin(43)")))
    int* in_instidx,

    __attribute__((annotate("aclspv_storage_class(3)")))
    __attribute__((annotate("aclspv_bltin(0)")))
    f32x4* out_pos,

    __attribute__((annotate("aclspv_location(0)")))
    __attribute__((annotate("aclspv_storage_class(3)")))
    f32x3* out_color,

    __attribute__((annotate("aclspv_location(1)")))
    __attribute__((annotate("aclspv_storage_class(3)")))
    f32x2* out_uv,

    __attribute__((annotate("aclspv_location(2)")))
    __attribute__((annotate("aclspv_storage_class(3)")))
    __attribute__((annotate("aclspv_flat")))
    int* out_inst
) {
    int vid = *in_vertidx;
    int iid = *in_instidx;
    *out_inst = iid;

    if (iid == 0) {
        f32x3 body_clr = { 0.98f, 0.78f, 0.20f };
        *out_color = body_clr;
        f32x2 uv0 = { 0.0f, 0.0f };
        *out_uv = uv0;
        if (vid == 0) {
            f32x4 p = { 0.0f, -0.55f, 0.0f, 1.0f };
            *out_pos = p;
        } else if (vid == 1) {
            f32x4 p = { 0.55f, 0.45f, 0.0f, 1.0f };
            *out_pos = p;
        } else {
            f32x4 p = { -0.55f, 0.45f, 0.0f, 1.0f };
            *out_pos = p;
        }
        return;
    }

    f32 cx = -0.14f;
    if (iid == 2 || iid == 4) {
        cx = 0.14f;
    }
    f32 cy = 0.05f;
    f32 radius = 0.11f;

    if (iid >= 3) {
        radius = 0.05f;
        f32 dx = pc->mx - cx;
        f32 dy = pc->my - cy;
        f32 ax = dx < 0.0f ? -dx : dx;
        f32 ay = dy < 0.0f ? -dy : dy;
        f32 m = ax > ay ? ax : ay;
        if (m > 0.045f) {
            f32 scale = 0.045f / m;
            dx = dx * scale;
            dy = dy * scale;
        }
        cx = cx + dx;
        cy = cy + dy;
        f32x3 pupil_clr = { 0.12f, 0.12f, 0.15f };
        *out_color = pupil_clr;
    } else {
        f32x3 sclera_clr = { 1.0f, 1.0f, 1.0f };
        *out_color = sclera_clr;
    }

    f32 lx = 0.0f;
    f32 ly = 0.0f;
    if (vid == 0) {
        lx = 0.0f; ly = -2.0f;
    } else if (vid == 1) {
        lx = 1.732f; ly = 1.0f;
    } else {
        lx = -1.732f; ly = 1.0f;
    }

    f32x2 uv = { lx, ly };
    *out_uv = uv;

    f32x4 eye_pos = { cx + (lx * radius) / pc->aspect, cy + (ly * radius), 0.0f, 1.0f };
    *out_pos = eye_pos;
}

__attribute__((annotate("aclspv_execmode0(7)")))
__attribute__((annotate("aclspv_execmodel(4)")))
void fs_main(
    __attribute__((annotate("aclspv_location(0)")))
    __attribute__((annotate("aclspv_storage_class(1)")))
    f32x3* in_color,

    __attribute__((annotate("aclspv_location(1)")))
    __attribute__((annotate("aclspv_storage_class(1)")))
    f32x2* in_uv,

    __attribute__((annotate("aclspv_location(2)")))
    __attribute__((annotate("aclspv_storage_class(1)")))
    __attribute__((annotate("aclspv_flat")))
    int* in_inst,

    __attribute__((annotate("aclspv_location(0)")))
    __attribute__((annotate("aclspv_storage_class(3)")))
    f32x4* out_color
) {
    f32x3 clr = *in_color;
    f32 alpha = 1.0f;

    if (*in_inst > 0) {
        f32x2 uv = *in_uv;
        f32 d2 = uv[0] * uv[0] + uv[1] * uv[1];
        if (d2 > 1.0f) {
            alpha = 0.0f;
        }
    }

    f32x4 out = { clr[0], clr[1], clr[2], alpha };
    *out_color = out;
}
