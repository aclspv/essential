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
 * See the License for the full text, including LLVM Exceptions.
 */

#ifndef	aclty_by_cursor_event_h
#define	aclty_by_cursor_event_h

#include <aclty.h>

#include <aclattr/event.h>
#include <aclctx/err.h>

#include <util/log.h>

/** a declaration marked `aclspv_event` is an EVENT, not the void pointer c
 * spells it as: the marker overrides the pointer shape and yields the opaque
 * `OpTypeEvent`.
 *
 * @return the event type id, or 0 when the declaration is not one.
 * */
static aclspv_id_t s_event(
		const CXType		c_ty,
		const CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx
		) {
	const CXType CANON = clang_getCanonicalType(c_ty);

	/** the marker joins c to the value with a void pointer, so only a pointer
	 * can be the bearer; every other shape is left to its own builder. */
	unless(CANON.kind == CXType_Pointer)
		return 0;

	unless(aclattr_is_event(c_cur, c_ty))
		return 0;

	unless(clang_getPointeeType(CANON).kind == CXType_Void) {
		err_puts("[cxtp::event] aclspv_event must spell a void pointer");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	return aclty_mk_event(h_ctx);
}

#endif
