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

typedef int i32;
typedef struct { i32 m_a; i32 m_b; } pair_t;
_GLCompute
__attribute__((annotate("aclspv_wrkgroup_size(1, 1, 1)")))
void t_ubo(
    __attribute__((annotate("aclspv_set(2)")))
    __attribute__((annotate("aclspv_bind_idx(5)")))
    _Uniform
    pair_t* u,
    _Output i32* out_v
) {
    *out_v = u->m_a + u->m_b;
}
