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

#ifndef	aclutil_fnref_h
#define	aclutil_fnref_h

#include <aclspv.h>
#include <aclsym/fn.h>
#include <aclctx/err.h>
#include <util/log.h>

/** the `OpFunction` id of the function an argument NAMES, or 0.
 *
 * some instructions take a FUNCTION as an operand — a cooperative reduce's
 * combiner, a per-element op — which spir-v spells as the callee's
 * `OpFunction` id, not as a value. c passes it as a plain name, so the
 * argument cursor is a `DeclRefExpr` to a `FunctionDecl`.
 *
 * the id may only be taken when the symbol is CALLABLE: its body is out, it was
 * declared an import, or its id was reserved for a body on its way. the body
 * order is the scheduler's — `aclemit_bodies` counts this reference as a use,
 * so the body is emitted before this one.
 *
 * @param c_arg the argument expression (a `DeclRefExpr`, possibly wrapped)
 * */
ae2f_inline_f static aclspv_id_t aclutil_fnref_id(
		const CXCursor		c_arg,
		const h_aclspv_ctx_t	h_ctx
		) {
	const CXCursor	CALLEE = clang_getCursorReferenced(c_arg);
	aclsym_fn_t*	ae2f_restrict p_sym;

	unless(clang_getCursorKind(CALLEE) == CXCursor_FunctionDecl) {
		err_puts("[fnref] the operand does not name a function");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return 0;
	}

	ae2f_ifezerr(p_sym = aclsym_fn_find(CALLEE, h_ctx)) {
		err_puts("[fnref] the function has no symbol");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return 0;
	}

	unless(p_sym->m_flag0 & ACLSYM_FN_FLAG0_CALLABLE) {
		err_puts("[fnref] the function is not nameable yet: its body has not been emitted");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return 0;
	}

	return p_sym->m_id;
}

#endif
