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

#ifndef aclcxtp_struct_mbr_h
#define aclcxtp_struct_mbr_h

#include "../struct.h"

aclty_t* aclty_struct_add_mbr(
		aclty_t* ae2f_restrict rdwr_struct,
		aclspv_id_t c_id,
		h_aclspv_ctx_t h_ctx);

/** add one member to a struct.
 *
 * c_row is the member DECLARATION's matrix major order (`aclspv_rowmgr`): the
 * memory shape of a matrix is a decoration of the member, not of the type, so
 * it enters here — the same place the member's Offset is decided. it is 0 for
 * every non-matrix member, and for a column-major matrix.
 * */
typedef aclty_t* aclty_add_struct_mbr_t(
		aclty_t* ae2f_restrict rdwr_struct,
		aclspv_id_t c_id,
		const aclspv_bool_t c_row,
		h_aclspv_ctx_t h_ctx);


aclty_add_struct_mbr_t		aclty_add_struct_mbr_std430,
				aclty_add_struct_mbr_std140,
				aclty_add_struct_mbr_un;

aclty_t* aclty_add_struct_mbr_std430(
		aclty_t* ae2f_restrict rdwr_struct,
		aclspv_id_t c_id,
		const aclspv_bool_t c_row,
		h_aclspv_ctx_t h_ctx);

/** add one member under the STD140 rules.
 *
 * the member's OFFSET is the struct's size so far, aligned up to the struct's
 * alignment (which grows to take this member's in). a struct | array | matrix
 * member is aligned to 16, which is what pads `f32x3` to a 16-byte slot, while
 * a scalar or a `vec2` keeps the alignment its type carries. the rule is LOCAL
 * to this layout: the member type's own alignment is never rewritten, so the
 * same type can also sit in a std430 struct. `c_row` is the member's RowMajor,
 * for the matrices.
 *
 * @return the new member node, or 0. */
aclty_t* aclty_add_struct_mbr_std140(
		aclty_t* ae2f_restrict rdwr_struct,
		aclspv_id_t c_id,
		const aclspv_bool_t c_row,
		h_aclspv_ctx_t h_ctx);

/** non-grow (union) */
aclty_t* aclty_add_struct_mbr_un(
		aclty_t* ae2f_restrict rdwr_struct,
		aclspv_id_t c_id,
		const aclspv_bool_t c_row,
		h_aclspv_ctx_t h_ctx);


ae2f_ccpure aclty_t* aclty_get_struct_mbr(
		aclty_t* ae2f_restrict rdwr_struct,
		aclspv_wrd_t c_idx,
		h_aclspv_ctx_t h_ctx);

aclty_t* aclty_cfg_struct_mdcr(aclty_t* ae2f_restrict rdwr_mbr, SpvDecoration c_decor, h_aclspv_ctx_t h_ctx);
aclty_t* aclty_cfg_struct_mdcr1(aclspv_id_t c_id, SpvDecoration c_decor, h_aclspv_ctx_t h_ctx);
void aclty_free_struct_mbr(aclty_t* ae2f_restrict fini, h_aclspv_ctx_t h_ctx);

#endif
