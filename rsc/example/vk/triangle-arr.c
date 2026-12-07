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
#include <aclspv/flt.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>

#define f32x4    __vec(f32, 4)
#define f32x3    __vec(f32, 3)

_Vertex
void vs_main(
		/* push-constant parameter — its own block, its own layout */
		_PushConstant
		struct { int offset; int count; }* pc,

		/* storage-buffer arrays indexed by vertex index */
		_StorageBuffer
		const f32x4 in_pos[],

		_StorageBuffer
		const f32x3 in_color[],

		/* builtin inputs */
		_Input
		__attribute__((annotate("aclspv_bltin(42)")))
		int* in_vertidx,

		/* builtin outputs */
		_Output
		__attribute__((annotate("aclspv_bltin(0)")))
		f32x4* out_pos,

		/* color output (no location — defaults to 0) */
		_Output
		f32x3* out_color
		) 
{
	int idx = *in_vertidx + pc->offset;
	*out_pos = (in_pos[idx]);
	*out_color = (in_color[idx]);
}

__attribute__((annotate("aclspv_execmode0(7)")))
_Fragment
void fs_main(
		_Input
		f32x3* in_color,

		_Output
		f32x4* out_color
		) {
	f32x3 clr = *in_color;
	f32x4 out = { clr[0], clr[1], clr[2], 1.0f };
	*out_color = out;
}
