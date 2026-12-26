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

#include <aclspv-dev/decor.h>
#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/flt.h>
#include <aclspv-dev/geomode.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/vec.h>

/** `OutputVertices` takes a `LiteralInteger` and spir-v defines no id form of
 * it, so an `&` operand asks for something no instruction can carry. the
 * annotation is malformed and the module is refused. */

typedef __vec(f32, 4) f32x4;

_Triangles
_OutputTriangleStrip
__attribute__((annotate("aclspv_num_outvtx(\"&1\")")))
_Geometry
void t_sigil(
	_Input _Position f32x4* in_pos,
	_Output _Position f32x4* out_pos
) {
	*out_pos = *in_pos;
}
