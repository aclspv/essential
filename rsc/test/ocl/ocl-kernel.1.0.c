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
typedef unsigned long u64;
typedef u64 u64x3 __attribute__((ext_vector_type(3)));
#define AC(a) __attribute__((annotate(a)))
struct S { u32 a; };
AC("aclspv_execmodel(6)")
AC("aclspv_wrkgroup_size(2,1,1)")
void k(
    AC("aclspv_storage_class(1)") AC("aclspv_bltin(28)") u64x3 *gid,
    AC("aclspv_storage_class(1)") AC("aclspv_bltin(27)") u64x3 *lid,
    AC("aclspv_storage_class(1)") AC("aclspv_bltin(31)") u64x3 *gsize,
    AC("aclspv_storage_class(1)") AC("aclspv_bltin(24)") u64x3 *nwg,
    AC("aclspv_storage_class(1)") AC("aclspv_bltin(26)") u64x3 *wgid,
    AC("aclspv_storage_class(1)") AC("aclspv_bltin(33)") u64x3 *goff,
    AC("aclspv_storage_class(1)") AC("aclspv_bltin(30)") u32 *wd,
    AC("aclspv_storage_class(1)") AC("aclspv_bltin(34)") u64 *glin,
    AC("aclspv_storage_class(1)") AC("aclspv_bltin(29)") u64 *lidx,
    AC("aclspv_storage_class(1)") AC("aclspv_bltin(25)") u64x3 lsize,
    AC("aclspv_storage_class(5)") u32 *out,
    AC("aclspv_storage_class(5)") u32 *in,
    AC("aclspv_storage_class(0)") u32 *cst,
    AC("aclspv_storage_class(4)") u32 *local,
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
