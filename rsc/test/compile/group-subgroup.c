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
typedef _Bool b32;
typedef u32 __attribute__((ext_vector_type(4))) u32x4;
b32 aclspv_subgrp_elect(u32 e);
b32 aclspv_subgrp_all(u32 e, b32 p);
b32 aclspv_subgrp_any(u32 e, b32 p);
b32 aclspv_subgrp_all_equal(u32 e, u32 v);
u32x4 aclspv_subgrp_ballot(u32 e, b32 p);
b32 aclspv_subgrp_inverse_ballot(u32 e, u32x4 m);
b32 aclspv_subgrp_ballot_bit_extract(u32 e, u32x4 m, u32 i);
u32 aclspv_subgrp_ballot_bit_count(u32 e, u32 op, u32x4 m);
u32 aclspv_subgrp_ballot_find_lsb(u32 e, u32x4 m);
u32 aclspv_subgrp_ballot_find_msb(u32 e, u32x4 m);
u32 aclspv_subgrp_broadcast(u32 e, u32 v, u32 i);
u32 aclspv_subgrp_broadcast_first(u32 e, u32 v);
u32 aclspv_subgrp_shuffle(u32 e, u32 v, u32 i);
u32 aclspv_subgrp_shuffle_xor(u32 e, u32 v, u32 m);
u32 aclspv_subgrp_shuffle_up(u32 e, u32 v, u32 d);
u32 aclspv_subgrp_shuffle_down(u32 e, u32 v, u32 d);
u32 aclspv_subgrp_iadd(u32 e, u32 op, u32 v);
f32 aclspv_subgrp_fadd(u32 e, u32 op, f32 v);
u32 aclspv_subgrp_imul(u32 e, u32 op, u32 v);
f32 aclspv_subgrp_fmul(u32 e, u32 op, f32 v);
i32 aclspv_subgrp_smin(u32 e, u32 op, i32 v);
u32 aclspv_subgrp_umin(u32 e, u32 op, u32 v);
f32 aclspv_subgrp_fmin(u32 e, u32 op, f32 v);
i32 aclspv_subgrp_smax(u32 e, u32 op, i32 v);
u32 aclspv_subgrp_umax(u32 e, u32 op, u32 v);
f32 aclspv_subgrp_fmax(u32 e, u32 op, f32 v);
u32 aclspv_subgrp_bitwise_and(u32 e, u32 op, u32 v);
u32 aclspv_subgrp_bitwise_or(u32 e, u32 op, u32 v);
u32 aclspv_subgrp_bitwise_xor(u32 e, u32 op, u32 v);
b32 aclspv_subgrp_logical_and(u32 e, u32 op, b32 v);
b32 aclspv_subgrp_logical_or(u32 e, u32 op, b32 v);
b32 aclspv_subgrp_logical_xor(u32 e, u32 op, b32 v);
u32 aclspv_subgrp_quad_broadcast(u32 e, u32 v, u32 i);
u32 aclspv_subgrp_quad_swap(u32 e, u32 v, u32 d);
b32 aclspv_subgrp_quad_all(b32 p);
b32 aclspv_subgrp_quad_any(b32 p);
u32 aclspv_subgrp_rotate(u32 e, u32 v, u32 d);
u32 aclspv_subgrp_rotate_cl(u32 e, u32 v, u32 d, u32 n);
u32 aclspv_subgrp_partition(u32 v);
__attribute__((annotate("aclspv_wrkgroup_size(1,1,1)")))
__attribute__((annotate("aclspv_execmodel(5)")))
void t_subgrp(
    __attribute__((annotate("aclspv_storage_class(4)"))) u32* w
) {
    u32 v = *w;
    b32 p = v != 0;
    u32x4 m = aclspv_subgrp_ballot(3, p);
    u32 acc = 0;
    acc += (u32)aclspv_subgrp_elect(3);
    acc += (u32)aclspv_subgrp_all(3, p);
    acc += (u32)aclspv_subgrp_any(3, p);
    acc += (u32)aclspv_subgrp_all_equal(3, v);
    acc += (u32)aclspv_subgrp_inverse_ballot(3, m);
    acc += (u32)aclspv_subgrp_ballot_bit_extract(3, m, v);
    acc += aclspv_subgrp_ballot_bit_count(3, 0, m);
    acc += aclspv_subgrp_ballot_find_lsb(3, m);
    acc += aclspv_subgrp_ballot_find_msb(3, m);
    acc += aclspv_subgrp_broadcast(3, v, 0);
    acc += aclspv_subgrp_broadcast_first(3, v);
    acc += aclspv_subgrp_shuffle(3, v, 0);
    acc += aclspv_subgrp_shuffle_xor(3, v, 1);
    acc += aclspv_subgrp_shuffle_up(3, v, 1);
    acc += aclspv_subgrp_shuffle_down(3, v, 1);
    acc += aclspv_subgrp_iadd(3, 0, v);
    acc += (u32)aclspv_subgrp_fadd(3, 0, (f32)v);
    acc += aclspv_subgrp_imul(3, 0, v);
    acc += (u32)aclspv_subgrp_fmul(3, 0, (f32)v);
    acc += (u32)aclspv_subgrp_smin(3, 0, (i32)v);
    acc += aclspv_subgrp_umin(3, 0, v);
    acc += (u32)aclspv_subgrp_fmin(3, 0, (f32)v);
    acc += (u32)aclspv_subgrp_smax(3, 0, (i32)v);
    acc += aclspv_subgrp_umax(3, 0, v);
    acc += (u32)aclspv_subgrp_fmax(3, 0, (f32)v);
    acc += aclspv_subgrp_bitwise_and(3, 0, v);
    acc += aclspv_subgrp_bitwise_or(3, 0, v);
    acc += aclspv_subgrp_bitwise_xor(3, 0, v);
    acc += (u32)aclspv_subgrp_logical_and(3, 0, p);
    acc += (u32)aclspv_subgrp_logical_or(3, 0, p);
    acc += (u32)aclspv_subgrp_logical_xor(3, 0, p);
    acc += aclspv_subgrp_quad_broadcast(3, v, 0);
    acc += aclspv_subgrp_quad_swap(3, v, 0);
    acc += (u32)aclspv_subgrp_quad_all(p);
    acc += (u32)aclspv_subgrp_quad_any(p);
    acc += aclspv_subgrp_rotate(3, v, 1);
    acc += aclspv_subgrp_rotate_cl(3, v, 1, 2);
    acc += aclspv_subgrp_partition(v);
    *w = acc + m[0] + m[1] + m[2] + m[3];
}
