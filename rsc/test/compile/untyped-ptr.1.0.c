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
struct s_buf { u32 m[4]; }
    __attribute__((annotate("aclspv_untyped_ptr(12)")));
struct s_buf aclspv_untyped_access_chain(struct s_buf, i32);
struct s_buf aclspv_untyped_inbounds_access_chain(struct s_buf, i32);
struct s_buf aclspv_untyped_ptr_access_chain(struct s_buf, i32, i32);
u32 aclspv_atom_add(struct s_buf, u32, u32, u32) __attribute__((overloadable));
struct s_buf get_buf(struct s_buf p) { return p; }
u32 t_chain(struct s_buf p) {
    struct s_buf r = get_buf(p);
    struct s_buf q = aclspv_untyped_access_chain(r, 0);
    struct s_buf s = aclspv_untyped_inbounds_access_chain(p, 1);
    struct s_buf t = aclspv_untyped_ptr_access_chain(p, 0, 2);
    return aclspv_atom_add(q, 2, 0x108, 1)
        + aclspv_atom_add(s, 2, 0x108, 1)
        + aclspv_atom_add(t, 2, 0x108, 1);
}
