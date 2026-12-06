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
b32 aclspv_grp_all(u32 e, b32 p);
b32 aclspv_grp_any(u32 e, b32 p);
u32 aclspv_grp_broadcast(u32 e, u32 v, u32 l);
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
__attribute__((annotate("aclspv_execmodel(5)")))
void t_grp_uniform(
    __attribute__((annotate("aclspv_storage_class(4)"))) u32* w
) {
    u32 v = *w;
    b32 a = aclspv_grp_all(2, v != 0);
    b32 b = aclspv_grp_any(2, v == 0);
    u32 c = aclspv_grp_broadcast(2, v, 0);
    *w = c + (u32)a + (u32)b;
}
