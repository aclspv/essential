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

typedef float f32;
typedef f32 __attribute__((ext_vector_type(4))) f32x4;
typedef f32 __attribute__((ext_vector_type(3))) f32x3;

__attribute__((annotate("aclspv_execmodel(0)")))
void vs_main(
		/* push-constant parameter — its own block, its own layout */
		__attribute__((annotate("aclspv_storage_class(9)")))
		struct { int offset; int count; }* pc,

		/* storage-buffer arrays indexed by vertex index */
		__attribute__((annotate("aclspv_storage_class(12)")))
		const f32x4 in_pos[],

		__attribute__((annotate("aclspv_storage_class(12)")))
		const f32x3 in_color[],

		/* builtin inputs */
		__attribute__((annotate("aclspv_storage_class(1)")))
		__attribute__((annotate("aclspv_bltin(42)")))
		int* in_vertidx,

		/* builtin outputs */
		__attribute__((annotate("aclspv_storage_class(3)")))
		__attribute__((annotate("aclspv_bltin(0)")))
		f32x4* out_pos,

		/* color output (no location — defaults to 0) */
		__attribute__((annotate("aclspv_storage_class(3)")))
		f32x3* out_color
		) 
{
	int idx = *in_vertidx + pc->offset;
	*out_pos = (in_pos[idx]);
	*out_color = (in_color[idx]);
}

__attribute__((annotate("aclspv_execmode0(7)")))
__attribute__((annotate("aclspv_execmodel(4)")))
void fs_main(
		__attribute__((annotate("aclspv_storage_class(1)")))
		f32x3* in_color,

		__attribute__((annotate("aclspv_storage_class(3)")))
		f32x4* out_color
		) {
	f32x3 clr = *in_color;
	f32x4 out = { clr[0], clr[1], clr[2], 1.0f };
	*out_color = out;
}
