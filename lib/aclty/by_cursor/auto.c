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

#include "./std430.h"
#include <aclctx/err.h>
#include "./std140.h"

#include "../by_cursor.h"
#include "../layout.h"

#include <aclattr/layout.h>

aclty_mk_by_cursor_default_t ae2f_ccpure aclty_mk_by_default_default(
		const h_aclspv_ctx_t h_ctx
		) {
	aclty_mk_by_cursor_default_t R;

	/** a context-specific default would be read from h_ctx here. there is
	 * none yet, so std430 is the answer the compiler has always used. this
	 * is a value to START from, never one to impose on a caller. */
	(void)h_ctx;

	R.m_storage_class	= SpvStorageClassMax;
	R.m_layout		= ACLSPV_LAYOUT_STD430;

	return R;
}

aclspv_id_t aclty_mk_by_cursor_default3(
		const CXCursor				c_cursor,
		const CXType				c_type,
		const h_aclspv_ctx_t			h_ctx,
		const aclty_mk_by_cursor_default_t	c_cfg
		) {
	aclty_layout_t layout = aclattr_get_layout(c_cursor, c_type, h_ctx);
	const aclty_mk_by_cursor_default_t d = aclty_mk_by_default_default(h_ctx);

	aclctx_err_check(h_ctx)
		return 0;

	/** the declaration wins; a caller that names a layout comes next. the
	 * default is only the FALLBACK for a context that names none — it never
	 * replaces a value the caller supplied. */
	if(layout == ACLSPV_LAYOUT_MAX)
		layout = c_cfg.m_layout;

	if(layout == ACLSPV_LAYOUT_MAX)
		layout = d.m_layout;

	/*** defualt layout is std430 */
	switch(layout) {
		default:
		case ACLSPV_LAYOUT_MAX:
			ae2f_unreachable();

		case ACLSPV_LAYOUT_STD430:
			return aclty_mk_by_cursor_std430(
					c_cursor, c_type, h_ctx, c_cfg);

		case ACLSPV_LAYOUT_STD140:
			return aclty_mk_by_cursor_std140(
					c_cursor, c_type, h_ctx, c_cfg);
	}

	ae2f_unreachable();
}


