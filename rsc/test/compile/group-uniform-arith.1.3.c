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

typedef unsigned int u32;
typedef int i32;
typedef float f32;
u32 aclspv_grp_iadd(u32 e, u32 op, u32 x);
f32 aclspv_grp_fadd(u32 e, u32 op, f32 x);
f32 aclspv_grp_fmin(u32 e, u32 op, f32 x);
u32 aclspv_grp_umin(u32 e, u32 op, u32 x);
i32 aclspv_grp_smin(u32 e, u32 op, i32 x);
f32 aclspv_grp_fmax(u32 e, u32 op, f32 x);
u32 aclspv_grp_umax(u32 e, u32 op, u32 x);
i32 aclspv_grp_smax(u32 e, u32 op, i32 x);
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
__attribute__((annotate("aclspv_execmodel(5)")))
void t_grp_arith(
    __attribute__((annotate("aclspv_storage_class(4)"))) u32* w
) {
    u32 v = *w;
    u32 d = aclspv_grp_iadd(2, 0, v);
    f32 e = aclspv_grp_fadd(2, 0, (f32)v);
    f32 f = aclspv_grp_fmin(2, 0, (f32)v);
    u32 g = aclspv_grp_umin(2, 1, v);
    i32 h = aclspv_grp_smin(2, 1, (i32)v);
    f32 i = aclspv_grp_fmax(2, 2, (f32)v);
    u32 j = aclspv_grp_umax(2, 2, v);
    i32 k = aclspv_grp_smax(2, 2, (i32)v);
    *w = d + g + j + (u32)h + (u32)k
        + (u32)e + (u32)f + (u32)i;
}
