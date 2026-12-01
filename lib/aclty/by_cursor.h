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

	/** the layout the caller wants when the declaration names none.
	 * `ACLSPV_LAYOUT_MAX` means "use the context default"
	 * (`aclty_mk_by_default_default`). */
	aclty_layout_t		m_layout;

	/** the target memory model the type is built FOR. `SpvMemoryModelMax`
	 * means "inherit from h_ctx". OpenCL canonicalises the integer type ids;
	 * the other models keep the identity mapping. */
	aclspv_wrd_t		m_mdl_mem;
} aclty_mk_by_cursor_default_t;

/** the default (and initial) `aclty_mk_by_cursor_default_t` for h_ctx.
 *
 * it is a FALLBACK, not a policy: nothing here overrides a value the caller
 * or the declaration supplied. a no-input entry point starts from it, and
 * `aclty_mk_by_cursor_default3` asks it only when neither the declaration
 * nor the caller named a layout. the context is where a user configuration
 * would be read from; it is ignored for now and std430 is the default (the
 * value this code has always fallen back to). */
aclty_mk_by_cursor_default_t ae2f_ccpure aclty_mk_by_default_default(
		const h_aclspv_ctx_t h_ctx);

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
	/** the existing no-input entry: it starts from the initial value. */
	const aclty_mk_by_cursor_default_t CFG
		= aclty_mk_by_default_default(h_ctx);

	return aclty_mk_by_cursor_default3(
			c_cursor
			, c_type
			, h_ctx
			, CFG);
}

/** build the type a cursor names with an explicit by-cursor context.
 *
 * this is the entry a value-only query (`sizeof`) uses: it has no declaration
 * of its own to read a layout from, so the caller hands the context in. today
 * the only context is the default; the point of the separate entry is that a
 * later `sizeof` can pass the layout of the expression it sits in without
 * changing `aclty_mk_by_cursor_default2`'s callers. */
ae2f_inline_f static aclspv_id_t aclty_mk_by_cursor_default2_cfg(
		const CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx,
		const aclty_mk_by_cursor_default_t c_cfg
		) {
	return aclty_mk_by_cursor_default3(
			c_cur
			, clang_getCursorType(c_cur)
			, h_ctx
			, c_cfg);
}

ae2f_inline_f static aclty_id_t aclty_mk_by_cursor_default2(
		const CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx
		) {
	return aclty_mk_by_cursor_default2_cfg(
			c_cur
			, h_ctx
			, aclty_mk_by_default_default(h_ctx));
}

#endif

/** the use-site data type behind an `aclspv_untyped_ptr` carrier: the image
 * type of an image carrier, the single member type of a generic carrier, or
 * 0 for a plain `void*` (no data type). */
aclspv_id_t aclty_mk_untyped_data_by_cursor(
		const CXCursor		c_cursor,
		const CXType		c_type,
		const h_aclspv_ctx_t	h_ctx);
