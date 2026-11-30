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

#ifndef aclutil_cxtp_by_cursor_h
#define aclutil_cxtp_by_cursor_h

#include "./common.h"
#include "./layout.h"

typedef aclspv_id_t aclty_mk_by_cursor_t(
		const CXCursor		c_cursor,
		const CXType		c_type,
		const h_aclspv_ctx_t	h_ctx);

typedef aclty_layout_interface_t aclty_mk_by_cursor_info_t;

/* Returns the type id of type */
aclty_id_t aclty_mk_by_cursor(
		const CXCursor		c_cursor,
		const CXType		c_type,
		const h_aclspv_ctx_t	h_ctx,
		const aclty_mk_by_cursor_info_t* ae2f_restrict	rd_info
		);

/** the one entry for building a type from a cursor: it applies the declared
 * layout (std430 unless aclspv_layout says otherwise) and parses whatever
 * compound type the type needs. "default" names that default-layout path,
 * not a degraded variant.
 *
 * the cursor carries the annotations (aclspv_storage_class, aclspv_layout,
 * ...), which the clang type does not; pass the DECLARED type, not a
 * canonicalised one, or the typedef holding them is already gone. */
/** what a type is being built FOR.
 *
 * it is not a property of the type — a matrix is a matrix wherever it is built
 * — but a type may not be allowed everywhere: an opaque one (a cooperative
 * matrix) can only live in Function or Private storage, or be a function
 * parameter. this carries that context down the recursion so every type can
 * check itself, and it is a struct so a later constraint can be added without
 * another entry point.
 *
 * `SpvStorageClassMax` means "not specified". */
typedef struct {
	enum SpvStorageClass_	m_storage_class;
} aclty_mk_by_cursor_default_t;

/** the image type an `aclspv_img(...)` carrier names, even when the carrier
 * also carries `aclspv_untyped_ptr`. used for OpUntypedVariableKHR's data
 * type and OpUntypedImageTexelPointerEXT's ImageType operand. */
aclspv_id_t aclty_mk_img_by_cursor(
		const CXCursor		c_cursor,
		const CXType		c_type,
		const h_aclspv_ctx_t	h_ctx);

aclty_id_t aclty_mk_by_cursor_default3(
		const CXCursor			c_cursor,
		const CXType			c_type,
		const h_aclspv_ctx_t		h_ctx,
		const aclty_mk_by_cursor_default_t c_cfg
		);

ae2f_inline_f static aclspv_id_t aclty_mk_by_cursor_default(
		const CXCursor		c_cursor,
		const CXType		c_type,
		const h_aclspv_ctx_t	h_ctx
		) {
	{
		aclty_mk_by_cursor_default_t CFG;
		CFG.m_storage_class = SpvStorageClassMax;
		return aclty_mk_by_cursor_default3(
				c_cursor
				, c_type
				, h_ctx
				, CFG);
	}
}

ae2f_inline_f static aclty_id_t aclty_mk_by_cursor_default2(
		const CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx
		) {
	return aclty_mk_by_cursor_default(c_cur, clang_getCursorType(c_cur), h_ctx);
}

#endif

/** the use-site data type behind an `aclspv_untyped_ptr` carrier: the image
 * type of an image carrier, the single member type of a generic carrier, or
 * 0 for a plain `void*` (no data type). */
aclspv_id_t aclty_mk_untyped_data_by_cursor(
		const CXCursor		c_cursor,
		const CXType		c_type,
		const h_aclspv_ctx_t	h_ctx);
