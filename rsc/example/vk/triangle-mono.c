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

#include <aclspv/entrypoint.h>
#include <aclspv/flt.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>

#define f32x4    __vec(f32, 4)
#define f32x3    __vec(f32, 3)
#define f32x2    __vec(f32, 2)

_Vertex
void vs_main(
    _Input
    __attribute__((annotate("aclspv_bltin(42)")))
    int* in_vertidx,

    _Output
    __attribute__((annotate("aclspv_bltin(0)")))
    f32x4* out_pos,

    __attribute__((annotate("aclspv_location(0)")))
    _Output
    f32x3* out_color
) {
    if( *in_vertidx == 0 ) {
        f32x4 pos4 = { 0.f, 0.f - 0.5f, 0.f, 1.f };
        f32x3 clr = { 1.f, 0.f, 0.f };
        *out_pos = pos4;
        *out_color = clr;
    } else if( *in_vertidx == 1 ) {
        f32x4 pos4 = { 0.5f, 0.5f, 0.f, 1.f };
        f32x3 clr = { 0.f, 1.f, 0.f };
        *out_pos = pos4;
        *out_color = clr;
    } else if( *in_vertidx == 2 ) {
        f32x4 pos4 = { 0.f - 0.5f, 0.5f, 0.f, 1.f };
        f32x3 clr = { 0.f, 0.f, 1.f };
        *out_pos = pos4;
        *out_color = clr;
    }
}

__attribute__((annotate("aclspv_execmode0(7)")))
_Fragment
void fs_main(
    __attribute__((annotate("aclspv_location(0)")))
    _Input
    f32x3* in_color,

    __attribute__((annotate("aclspv_location(0)")))
    _Output
    f32x4* out_color
) {
    f32x3 clr = *in_color;
    f32x4 out = { clr[0], clr[1], clr[2], 1.0f };
    *out_color = out;
}
