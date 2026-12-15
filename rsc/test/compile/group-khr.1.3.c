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
 * See the License for the full text, including LLVM Exceptions.
 */

#include <aclspv/entrypoint.h>
#include <aclspv/flt.h>
#include <aclspv/int.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>
#include <aclspv/worksize.h>

typedef _Bool b32;
typedef u32 __attribute__((ext_vector_type(4))) u32x4;

u32 aclspv_grp_imul(u32 e, u32 op, u32 v);
f32 aclspv_grp_fmul(u32 e, u32 op, f32 v);
u32 aclspv_grp_bitwise_and(u32 e, u32 op, u32 v);
u32 aclspv_grp_bitwise_or(u32 e, u32 op, u32 v);
u32 aclspv_grp_bitwise_xor(u32 e, u32 op, u32 v);
b32 aclspv_grp_logical_and(u32 e, u32 op, b32 v);
b32 aclspv_grp_logical_or(u32 e, u32 op, b32 v);
b32 aclspv_grp_logical_xor(u32 e, u32 op, b32 v);

u32x4 aclspv_grp_ballot_khr(b32 p);
u32 aclspv_grp_first_invocation_khr(u32 v);
u32 aclspv_grp_read_invocation_khr(u32 v, u32 i);
b32 aclspv_grp_all_khr(b32 p);
b32 aclspv_grp_any_khr(b32 p);
b32 aclspv_grp_all_equal_khr(b32 p);

__worksize("#1", "#1", "#1")
_GLCompute
void t_group_khr(_Workgroup u32* w) {
    u32 v = *w;
    b32 p = v != 0;
    u32x4 m = aclspv_grp_ballot_khr(p);
    u32 acc = 0;
    acc += aclspv_grp_imul(2, 0, v);
    acc += (u32)aclspv_grp_fmul(2, 0, (f32)v);
    acc += aclspv_grp_bitwise_and(2, 0, v);
    acc += aclspv_grp_bitwise_or(2, 0, v);
    acc += aclspv_grp_bitwise_xor(2, 0, v);
    acc += (u32)aclspv_grp_logical_and(2, 0, p);
    acc += (u32)aclspv_grp_logical_or(2, 0, p);
    acc += (u32)aclspv_grp_logical_xor(2, 0, p);
    acc += aclspv_grp_first_invocation_khr(v);
    acc += aclspv_grp_read_invocation_khr(v, 0);
    acc += (u32)aclspv_grp_all_khr(p);
    acc += (u32)aclspv_grp_any_khr(p);
    acc += (u32)aclspv_grp_all_equal_khr(p);
    *w = acc + m[0];
}
