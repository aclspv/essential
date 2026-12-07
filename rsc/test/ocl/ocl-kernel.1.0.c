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
#include <aclspv/storage_class.h>

#include <aclspv/int.h>
typedef u64 u64x3 __attribute__((ext_vector_type(3)));
#define AC(a) __attribute__((annotate(a)))
struct S { u32 a; };
_Kernel
AC("aclspv_wrkgroup_size(2,1,1)")
void k(
    _Input AC("aclspv_bltin(28)") u64x3 *gid,
    _Input AC("aclspv_bltin(27)") u64x3 *lid,
    _Input AC("aclspv_bltin(31)") u64x3 *gsize,
    _Input AC("aclspv_bltin(24)") u64x3 *nwg,
    _Input AC("aclspv_bltin(26)") u64x3 *wgid,
    _Input AC("aclspv_bltin(33)") u64x3 *goff,
    _Input AC("aclspv_bltin(30)") u32 *wd,
    _Input AC("aclspv_bltin(34)") u64 *glin,
    _Input AC("aclspv_bltin(29)") u64 *lidx,
    _Input AC("aclspv_bltin(25)") u64x3 lsize,
    _CrossWorkgroup u32 *out,
    _CrossWorkgroup u32 *in,
    _UniformConstant u32 *cst,
    _Workgroup u32 *local,
    u32 n,
    struct S s
) {
    out[0] = (u32)(*gid)[0] + (u32)(*lid)[1] + (u32)(*gsize)[2]
        + (u32)(*nwg)[0] + (u32)(*wgid)[0]
        + (u32)(*goff)[0] + *wd + (u32)*glin + (u32)*lidx
        + (u32)lsize[0] + in[0] + cst[0] + local[0] + n + s.a;
    out[1] = (u32)gid[0][0];
    lsize[0] = 7;
    {
        u64x3 *lp = &lsize;
        out[2] = (u32)(*lp)[0] + (u32)lsize[1];
    }
}
