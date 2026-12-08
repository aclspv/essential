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
#include <aclspv/int.h>
#include <aclspv/storage_class.h>
#include <aclspv/worksize.h>

_GLCompute
__worksize("#1", "#1", "#1")
void t_pc(
    _PushConstant
    struct { i32 x; i32 pad; i32 y; }* a,
    _PushConstant
    struct { i32 z; }* b,
    _Output i32* out_v
) {
    *out_v = a->x + a->y + b->z;
}
_GLCompute
__worksize("#1", "#1", "#1")
void t_pc2(
    _PushConstant
    struct { i32 pad0; i32 only; }* c,
    _Output i32* out_v
) {
    *out_v = c->only;
}
