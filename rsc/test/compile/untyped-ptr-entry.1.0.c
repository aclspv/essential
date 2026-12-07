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

#include <aclspv/storage_class.h>
#include <aclspv/entrypoint.h>

typedef unsigned int u32;
typedef int i32;
struct s_buf { u32 m[4]; }
    __attribute__((annotate("aclspv_untyped_ptr(12)")));
struct s_buf aclspv_untyped_access_chain(struct s_buf, i32);
u32 aclspv_atom_add(struct s_buf, u32, u32, u32) __attribute__((overloadable));
__attribute__((annotate("aclspv_execmode0(7)")))
_Fragment
void main_untyped(
    _StorageBuffer struct s_buf p,
    _Output u32* out
) {
    i32 t = 0;
    *out = aclspv_atom_add(aclspv_untyped_access_chain(p, t), 2, 0x108, 1);
}
