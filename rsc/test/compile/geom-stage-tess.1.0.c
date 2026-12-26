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
#include <aclspv-dev/int.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/vec.h>
#include <aclspv-dev/worksize.h>

/**
 * the tessellation stages.
 *
 * a control stage writes the patch's tessellation levels and states the
 * patch size; an evaluation stage reads the tessellation coordinate and
 * states its domain and spacing. the four numbers spir-v asks for are the
 * names in `aclspv-dev/geomode.h`.
 * */

typedef __vec(f32, 4) f32x4;
typedef __vec(f32, 3) f32x3;

_Triangles
_OutVertices("3")
_TessellationControl
__worksize("#3", "#1", "#1")
void t_tcs(
	_Output _TessLevelOuter f32* lvl,
	_Input _InvocationId i32* inv,
	_Input _PatchVertices i32* patch
) {
	*lvl = (f32)(*inv + *patch);
}

_Quads
_SpacingFractionalOdd
_TessellationEvaluation
void t_tes(
	_Input _TessCoord f32x3* coord,
	_Output _Position f32x4* pos
) {
	f32x3 c = *coord;
	f32x4 p = {0.0f, 0.0f, 0.0f, 1.0f};

	p[0] = c[0];
	p[1] = c[1];
	p[2] = c[2];

	*pos = p;
}
