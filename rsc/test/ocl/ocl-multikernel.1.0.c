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

#define AC(a) __attribute__((annotate(a)))
typedef unsigned int u32;
typedef unsigned long u64;
typedef u64 u64x3 __attribute__((ext_vector_type(3)));
AC("aclspv_execmodel(6)")
AC("aclspv_wrkgroup_size(1,1,1)")
void k0(AC("aclspv_storage_class(5)") u32 *a,
    AC("aclspv_storage_class(1)") AC("aclspv_bltin(28)") u64x3 *gid,
    AC("aclspv_storage_class(5)") u32 *b) {
    a[0] = b[0] + (u32)(*gid)[0];
}
AC("aclspv_execmodel(6)")
AC("aclspv_wrkgroup_size(2,1,1)")
void k1(AC("aclspv_storage_class(1)") AC("aclspv_bltin(27)") u64x3 *lid,
    AC("aclspv_storage_class(5)") u32 *a) {
    a[0] = (u32)(*lid)[0];
}
