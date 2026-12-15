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
#include <aclspv/int.h>
#include <aclspv/storage_class.h>
#include <aclspv/worksize.h>

u32 aclspv_grp_shuffle_intel(u32 v, u32 i);
u32 aclspv_grp_shuffle_down_intel(u32 a, u32 b, u32 d);
u32 aclspv_grp_shuffle_up_intel(u32 a, u32 b, u32 d);
u32 aclspv_grp_shuffle_xor_intel(u32 v, u32 m);

__worksize("#1", "#1", "#1")
_GLCompute
void t_intel_shuffle(_Workgroup u32* w) {
    u32 v = *w;
    u32 a = aclspv_grp_shuffle_intel(v, 0);
    u32 b = aclspv_grp_shuffle_down_intel(v, v, 1);
    u32 c = aclspv_grp_shuffle_up_intel(v, v, 1);
    u32 d = aclspv_grp_shuffle_xor_intel(v, 1);
    *w = a + b + c + d;
}
