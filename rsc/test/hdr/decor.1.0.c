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

/**
 * `aclspv/decor.h`: the interface decorations.
 *
 * a location, a built-in, and an interpolation qualifier, all from the
 * reserved names. the driver checks that each reaches the module as the
 * decoration it names.
 * */

#include <aclspv/decor.h>
#include <aclspv/entrypoint.h>
#include <aclspv/flt.h>
#include <aclspv/storage_class.h>

_Vertex
void vs(
    _Input
    _VertexIndex
    i32* in_vertidx,

    _Output
    _Position
    f32* out_pos,

    _Location0
    _Output
    _Flat
    i32* out_flat,

    _Location1
    _Output
    _NoPerspective
    f32* out_np
) {
    *out_pos = (f32)*in_vertidx;
    *out_flat = *in_vertidx;
    *out_np = *out_pos;
}
