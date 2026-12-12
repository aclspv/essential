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

/** the shader behind test/compile/ra-coal-same-block.1.0.c.
 *
 * `t` and `u` are SCOPED locals whose whole value is a copy of a runtime
 * value. the value flow unifies each copy, so the STORE node is the only
 * residue — and with the RA pass on, coalescing kills it.
 *
 * every operand is a runtime load, so nothing folds and the copies stay
 * visible in the graph.
 * */
_Vertex
void entry(_Input i32* in, _Output i32* out)
{
    i32 x = in[0];
    i32 t = x;
    i32 y = t + 1;
    i32 u = y;
    i32 z = u + 2;

    *out = z;
}
