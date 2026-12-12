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
 * See the LICENSE file, including LLVM Exceptions.
 */

#include <aclspv/entrypoint.h>
#include <aclspv/int.h>
#include <aclspv/storage_class.h>

/** the shader behind test/compile/ra-coal-escape.1.0.c — the NEGATIVE case.
 *
 * `t`'s address escapes through `&t`, so its storage is observable and a copy
 * into it cannot be killed: the OpVariable and its OpStore must survive. `u`
 * is a plain SCOPED local whose copy is coalescible.
 *
 * the test asserts BOTH directions: the escaping variable keeps its storage,
 * and the surviving module is byte-identical with the RA pass on and off
 * (coalescing only removes stores that emit nothing).
 * */
_Vertex
void entry(_Output i32* out)
{
    i32 t = 0;
    i32* p = &t;
    i32 first = *p;
    *p = 3;
    i32 second = *p;
    i32 u = first;
    i32 sum = u + second;

    *out = sum;
}
