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

#include "./imports.h"
#include <aclctx/err.h>
#include "./sym.h"

#include <aclemit/sync.h>

#include <aclsym/fn.h>

#include <aclty.h>

#include <aclctx/capability.h>
#include <aclutil/emitx.h>
#include <aclutil/linkage.h>
#include <aclutil/fn.h>
#include <aclutil/builtin.h>

#include <ae2f/pat/dbg.h>

/** emit the import declaration for one body-less symbol: the signature and the
 * id, no blocks, plus `LinkageAttributes Import` and the Linkage capability.
 *
 * the signature comes from the symbol, not from a cursor: the gather pass
 * recorded the declared function type (m_type_id) while the translation unit
 * was alive, and aclty interned it, so the same declaration has one entry no
 * matter which pass asks. that is what lets a build phase declare the import
 * with no source at all.
 *
 * a body that IS defined but not out yet is a different case: it only needs an
 * id, not a declaration, and gets one from aclemit_fndecl_reserve. a function
 * may carry exactly one OpFunction, and that one is its definition.
 * */
static aclspv_compile_t s_declare(
		aclsym_fn_t*		p_sym,
		x_aclspv_vec*		h_wrds,
		aclspv_wrdcount_t* ae2f_restrict	wr_count,
		h_aclspv_ctx_t		h_ctx
		) {
	aclspv_id_t			id_fn_ty;
	aclty_t* ae2f_restrict		p_fn_ty;
	aclspv_wrd_t			c_fnctrl;
	aclspv_sz_t			c;

	/** the gather's id is a comparison key in the slave context; the emit
	 * context interns the same declared type itself and gets its own id. */
	id_fn_ty = (aclspv_id_t)p_sym->m_type_id;

	ae2f_ifezerr(p_fn_ty = aclty_find(id_fn_ty, h_ctx)) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return h_ctx->m_err;
	}

	/** linkage between modules: the capability is what makes the
	 * LinkageAttributes decoration legal. */
	ae2f_ifezerr(aclctx_add_capability_by_flag(h_ctx, SpvCapabilityLinkage))
		return h_ctx->m_err;

	p_sym->m_id = h_ctx->m_id_rsvd++;

	/** name the symbol when the flag asks for it. */
	ae2f_ifnezerr(aclemit_fndecl_sym_name(p_sym, h_ctx))
		return h_ctx->m_err;

	/** a body-less function has no body to analyse: its declared promise
	 * (__attribute__((pure)) / const) is all there is, and the control mask
	 * is the only place the module can carry it. */
	c_fnctrl = 0;
	if(p_sym->m_flag0 & aclsym_fn_flag0(ACLSYM_FN_FLAG0_CONST))
		c_fnctrl |= (aclspv_wrd_t)SpvFunctionControlConstMask;
	if(p_sym->m_flag0 & aclsym_fn_flag0(ACLSYM_FN_FLAG0_PURE))
		c_fnctrl |= (aclspv_wrd_t)SpvFunctionControlPureMask;

	/** [result type][result id][control][function type], then no blocks:
	 * a declaration. the parameter types live in the OpTypeFunction. */
	c = aclutil_emitx_5(
			h_wrds
			, *wr_count
			, SpvOpFunction
			, aclty_type_id(p_fn_ty->m_info.m_fn.m_ret_id, h_ctx)
			, p_sym->m_id
			, c_fnctrl
			, aclty_type_id(id_fn_ty, h_ctx)
			);

	ae2f_ifezerr(c) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_ALLOC_FAILED);
		return h_ctx->m_err;
	}

	c = emit_opcode(
			h_wrds
			, c
			, SpvOpFunctionEnd
			, 0
			);

	ae2f_ifezerr(c) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_ALLOC_FAILED);
		return h_ctx->m_err;
	}

	*wr_count = c;

	/** OpDecorate %id LinkageAttributes "<name>" Import. */
	ae2f_ifezerr(c = aclutil_emit_linkage(
				&h_ctx->m_section.m_decorate
				, h_ctx->m_count.m_decorate
				, p_sym->m_id
				, aclsym_fn_name(p_sym, h_ctx)
				, (aclspv_wrd_t)SpvLinkageTypeImport)) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_ALLOC_FAILED);
		return h_ctx->m_err;
	}

	h_ctx->m_count.m_decorate = c;

	/** the callee now has an id in the module: call sites take the ordinary
	 * emitted path. IMPORTED, not EMITTED: no body of it is out, and a later
	 * pass that finds a definition of it must see that. */
	p_sym->m_flag0 |= aclsym_fn_flag0(ACLSYM_FN_FLAG0_IMPORTED);

	/** the module settled it as an import, so no body is owed any more. the
	 * caller may dispose every translation unit once build returns, and a
	 * cursor left here would be the only thing still reaching into one. */
	p_sym->m_fn	= clang_getNullCursor();
	p_sym->m_body	= clang_getNullCursor();

	return ACLSPV_COMPILE_OK;
}

struct s_import_ctx {
	h_aclspv_ctx_t		m_ctx;
	x_aclspv_vec*		m_wrds;
	aclspv_sz_t*		m_count;
};

static enum CXChildVisitResult s_visit(
		CXCursor		c_cur,
		ae2f_unused CXCursor	c_par,
		CXClientData		rdwr_client
		) {
	struct s_import_ctx* ae2f_restrict	rdwr_ctx = rdwr_client;
	h_aclspv_ctx_t				ctx = rdwr_ctx->m_ctx;
	CXCursor			c_callee;
	aclsym_fn_t* ae2f_restrict	p_sym;

	if(c_cur.kind != CXCursor_CallExpr)
		return CXChildVisit_Recurse;

	/** a synchronisation builtin is lowered in place: it is not a callee, so
	 * there is nothing to import for it even when a prototype declared it.
	 * this must come first, before the symbol lookup, which finds a symbol for
	 * any declared name. */
	if(aclemit_sync_is_barrier(c_cur))
		return CXChildVisit_Recurse;

	/** an `aclspv_`-prefixed name is a builtin: it is lowered in place, so a
	 * body-less declaration of it is a signature for the user's types, never
	 * an external function — importing it would put Linkage on the module for
	 * nothing. */
	{
		CXString SPL = clang_getCursorSpelling(c_cur);
		const aclspv_bool_t IS_BUILTIN
			= aclutil_is_aclspv_builtin(clang_getCString(SPL));

		clang_disposeString(SPL);

		if(IS_BUILTIN)
			return CXChildVisit_Recurse;
	}

	c_callee = clang_getCursorReferenced(c_cur);

	if(clang_Cursor_isNull(c_callee)
			|| (c_callee.kind != CXCursor_FunctionDecl
				&& !aclutil_fn_is_method(c_callee)))
		return CXChildVisit_Recurse;

	p_sym = aclsym_fn_find(c_callee, ctx);

	/** a builtin / header function, or a symbol we know: nothing to import. */
	unless(p_sym)
		return CXChildVisit_Recurse;

	/** a body in this translation unit is ordered by emission, not linked. a
	 * call site only needs its id, so reserve one when the body is not out yet
	 * — nothing is written to the module, and the definition fills the same id
	 * when the scheduler reaches it. */
	if(p_sym->m_flag0 & aclsym_fn_flag0(ACLSYM_FN_FLAG0_DEFINED)) {
		if(p_sym->m_flag0 & ACLSYM_FN_FLAG0_CALLABLE)
			return CXChildVisit_Recurse;

		ae2f_ifnezerr(aclemit_fndecl_reserve(p_sym, ctx))
			return CXChildVisit_Break;

		return CXChildVisit_Recurse;
	}

	/** an already declared one needs nothing. */
	if(p_sym->m_flag0 & ACLSYM_FN_FLAG0_NAMED)
		return CXChildVisit_Recurse;

	/** an internal-linkage function has no external definition to import:
	 * its body must exist in this translation unit. */
	if(p_sym->m_flag0 & aclsym_fn_flag0(ACLSYM_FN_FLAG0_STATIC)) {
		err_puts("a called static function has no body in this translation unit");
		_aclctx_err(ctx, ACLSPV_COMPILE_UNHANDLED);
		return CXChildVisit_Break;
	}

	ae2f_ifnezerr(s_declare(
				p_sym
				, rdwr_ctx->m_wrds
				, rdwr_ctx->m_count
				, ctx))
		return CXChildVisit_Break;

	return CXChildVisit_Recurse;
}

aclspv_compile_t aclemit_fndecl_imports(
		CXCursor		c_body,
		x_aclspv_vec*		h_wrds,
		aclspv_wrdcount_t* ae2f_restrict	wr_count,
		h_aclspv_ctx_t		h_ctx
		) {
	struct s_import_ctx cf;

	ae2f_ifezerr(h_ctx)		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	aclctx_err_check(h_ctx)	return h_ctx->m_err;

	ae2f_ifezerr(h_wrds)		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	ae2f_ifezerr(wr_count)		return ACLSPV_COMPILE_PRM_INVAL_NIL;

	cf.m_ctx	= h_ctx;
	cf.m_wrds	= h_wrds;
	cf.m_count	= wr_count;

	clang_visitChildren(c_body, s_visit, &cf);

	return h_ctx->m_err;
}

aclspv_compile_t aclemit_fndecl_reserve(
		aclsym_fn_t*		p_sym,
		h_aclspv_ctx_t		h_ctx
		) {
	ae2f_ifezerr(h_ctx)		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	aclctx_err_check(h_ctx)	return h_ctx->m_err;

	ae2f_ifezerr(p_sym)		return ACLSPV_COMPILE_PRM_INVAL_NIL;

	/** an id and nothing else: no OpFunction, no decoration. the definition
	 * writes the OpFunction when its body is carved, and a call site only ever
	 * needed the id. */
	p_sym->m_id = h_ctx->m_id_rsvd++;

	p_sym->m_flag0 |= aclsym_fn_flag0(ACLSYM_FN_FLAG0_DECLARED);

	return h_ctx->m_err;
}
