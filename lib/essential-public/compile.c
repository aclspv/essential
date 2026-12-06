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

#include <aclspv.h>
#include <string.h>

#include <util/log.h>

#include <aclemit/bodies.h>
#include <aclemit/export.h>
#include <aclsym/fn.h>
#include <aclctx/err.h>
#include <acldiag/loc.h>

#include <aclctx/capability.h>
#include <aclctx/extension.h>
#include <aclcfg/init.h>

/** init already rejects an invalid model pair, but a caller can still reach a
 * compile/build entry with such a context (or mutate the config). record a
 * REJECT there as well, then keep the abort status. */
static aclspv_bool_t s_validate_model(h_aclspv_ctx_t h_ctx) {
	const aclspv_compile_t E = aclcfg_validate_usrcfg(&h_ctx->m_usrcfg);

	if(E == ACLSPV_COMPILE_OK)
		return 0;

	/** init already raised this exact abort before a diag could exist; clear
	 * it briefly so the diag does not freeze the REJECT record, then put the
	 * abort back below. */
	if(h_ctx->m_err == E)
		h_ctx->m_err = ACLSPV_COMPILE_OK;

	if(E == ACLSPV_COMPILE_INVALID_ADDR_MODEL)
		acldiag_reject(h_ctx, ACLSPV_DIAG_CODE_INVALID_ADDR_MODEL
				, "the addressing model is not a SPIR-V model"
				, (aclspv_wrd_t)(sizeof(
						"the addressing model is not a SPIR-V model") - 1u));
	else
		acldiag_reject(h_ctx, ACLSPV_DIAG_CODE_INVALID_MDL_COMBO
				, "the addressing and memory models cannot be paired"
				, (aclspv_wrd_t)(sizeof(
						"the addressing and memory models cannot be paired") - 1u));

	_aclctx_err(h_ctx, E);
	return 1;
}

/** addressing-model and memory-model capabilities, once per context. */
static aclspv_compile_t s_setup(h_aclspv_ctx_t h_ctx) {
	switch(h_ctx->m_usrcfg.m_mdl_addr) {
		case SpvAddressingModelLogical:
		case SpvAddressingModelMax:
		default:
			break;

		case SpvAddressingModelPhysicalStorageBuffer64:
			ae2f_ifneznrm_strict(aclctx_add_capability_by_flag(
						h_ctx
						, SpvCapabilityPhysicalStorageBufferAddresses)) ;
			else ae2f_ifnezerr_strict(1) {
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return h_ctx->m_err;
			}

			ae2f_ifnezerr_strict(h_ctx->m_usrcfg.m_ver_spv < aclspv_ver_spv(1, 5)) {
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return h_ctx->m_err;
			}

			break;

		case SpvAddressingModelPhysical32:
		case SpvAddressingModelPhysical64:
			ae2f_ifneznrm_strict(aclctx_add_capability_by_flag(
						h_ctx
						, SpvCapabilityAddresses)) ;
			else ae2f_ifnezerr_strict(1) {
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return h_ctx->m_err;
			}

			break;
	}

	switch(h_ctx->m_usrcfg.m_mdl_mem) {
		case SpvMemoryModelMax:
		default:
			ae2f_unreachable();

		case SpvMemoryModelSimple:
		case SpvMemoryModelGLSL450:
			ae2f_ifneznrm_strict(aclctx_add_capability_by_flag(
						h_ctx
						, SpvCapabilityShader)) ;
			else ae2f_ifnezerr_strict(1) {
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return h_ctx->m_err;
			}

			break;

		case SpvMemoryModelOpenCL:
			ae2f_ifneznrm_strict(aclctx_add_capability_by_flag(
						h_ctx
						, SpvCapabilityKernel)) ;
			else ae2f_ifnezerr_strict(1) {
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return h_ctx->m_err;
			}

			break;

		case SpvMemoryModelVulkan:
			ae2f_ifneznrm_strict(aclctx_add_capability_by_flag(
						h_ctx
						, SpvCapabilityVulkanMemoryModel)) ;
			else ae2f_ifnezerr_strict(1) {
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return h_ctx->m_err;
			}

			/** the capability is defined by the extension: declaring it
			 * without the extension is rejected. */
			ae2f_ifneznrm_strict(aclctx_add_extension_by_flag(
						h_ctx
						, "SPV_KHR_vulkan_memory_model")) ;
			else ae2f_ifnezerr_strict(1) {
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return h_ctx->m_err;
			}

			break;
	}

	return h_ctx->m_err;
}

/** the source range a clang diagnostic names. an explicit range wins; a
 * diagnostic that only carries a location becomes a point range. */
static CXSourceRange s_diag_range(CXDiagnostic c_diag) {
	CXSourceRange range = clang_getDiagnosticRange(c_diag, 0);
	CXSourceLocation loc;

	if(!clang_Range_isNull(range))
		return range;

	loc = clang_getDiagnosticLocation(c_diag);
	return clang_getRange(loc, loc);
}

static void s_diagnostics(h_aclspv_ctx_t h_ctx, CXTranslationUnit h_tu) {
	unsigned CXTU_IDX_ERR;

	CXTU_IDX_ERR = clang_getNumDiagnostics(h_tu);

	/** every diagnostic is INSPECTED; the flags decide what is done with it.
	 * printing and killing are separate: a caller that wants a frontend error
	 * to stop the compile does not necessarily want the text. */
	while(CXTU_IDX_ERR-- && !h_ctx->m_err) {
		const CXDiagnostic DIAG = clang_getDiagnostic(h_tu, CXTU_IDX_ERR);
		enum CXDiagnosticSeverity SEVERITY = clang_getDiagnosticSeverity(DIAG);

		CXString TXT = clang_formatDiagnostic(
				DIAG
				, clang_defaultDiagnosticDisplayOptions()
				);

		if(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS)
			dbg_puts(TXT.data);

		switch(SEVERITY) {
			case CXDiagnostic_Note:
				if(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS)
					dbg_puts("NOTE");
				break;
			case CXDiagnostic_Error:
				{
					const char* const MSG = clang_getCString(TXT);

					if(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS) {
						const CXSourceRange RANGE = s_diag_range(DIAG);
						const char* const TEXT = MSG
							? MSG : "clang emitted an error diagnostic";
						const aclspv_wrd_t NUM = MSG
							? (aclspv_wrd_t)strlen(MSG)
							: (aclspv_wrd_t)(sizeof(
									"clang emitted an error diagnostic") - 1u);

						if(clang_Range_isNull(RANGE))
							acldiag_reject(h_ctx
									, ACLSPV_DIAG_CODE_DIAG_ERR
									, TEXT, NUM);
						else
							acldiag_reject_range(h_ctx, RANGE
									, ACLSPV_DIAG_CODE_DIAG_ERR
									, TEXT, NUM);
					}
				}
				if(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS)
					dbg_puts("_ERR");
				break;

			case CXDiagnostic_Warning:
				if(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS)
					dbg_puts("WARN");
				break;
			case CXDiagnostic_Ignored:
				if(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS)
					dbg_puts("IGNR");
				break;

			case CXDiagnostic_Fatal:
				{
					const char* const MSG = clang_getCString(TXT);

					if(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS) {
						const CXSourceRange RANGE = s_diag_range(DIAG);
						const char* const TEXT = MSG
							? MSG : "clang emitted a fatal diagnostic";
						const aclspv_wrd_t NUM = MSG
							? (aclspv_wrd_t)strlen(MSG)
							: (aclspv_wrd_t)(sizeof(
									"clang emitted a fatal diagnostic") - 1u);

						if(clang_Range_isNull(RANGE))
							acldiag_reject(h_ctx
									, ACLSPV_DIAG_CODE_DIAG_FTAL
									, TEXT, NUM);
						else
							acldiag_reject_range(h_ctx, RANGE
									, ACLSPV_DIAG_CODE_DIAG_FTAL
									, TEXT, NUM);
					}
				}
				if(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS)
					dbg_puts("FTAL");
				break;
			default:
				ae2f_unreachable();
		}

		clang_disposeString(TXT);
	}
}

ACLSPV_ABI_LINK aclspv_compile_t aclspv_ctx_compile(
		h_aclspv_ctx_t	h_ctx,
		CXCursor	c_cur_root
		) {
	ae2f_ifezerr(h_ctx)		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	if(s_validate_model(h_ctx)) return h_ctx->m_err;
	aclctx_err_check(h_ctx)	return h_ctx->m_err;

	/** each pass drops the symbols no translation unit can vouch for any
	 * more, and keeps the bodies this module already carries. */
	aclsym_fn_static_reset_pass(h_ctx);

	ae2f_ifnezerr(s_setup(h_ctx))
		return h_ctx->m_err;

	/** this pass is the one the build phase will close the module with, so
	 * its root is kept for aclspv_ctx_build4. */
	h_ctx->m_root_built = c_cur_root;

	/** pass 1: declarations before bodies. every file-scope function of
	 * the main file is cached with its function type and checked for a
	 * conflicting redeclaration. */
	aclctx_err_check2(h_ctx, aclsym_fn_gather(h_ctx, c_cur_root))
		return h_ctx->m_err;

	/** pass 2, compile half: every body that can be emitted now, in
	 * dependency order. a body waiting on a body-less callee is the build
	 * phase's job. */
	ae2f_ifnezerr(aclemit_compile_bodies(h_ctx, c_cur_root))
		return h_ctx->m_err;

	/** Linkage is not requested here: the compile phase cannot know whether
	 * the module will have an entry point — one may still be deferred. the
	 * build phase decides, after every body is out. */

	return h_ctx->m_err;
}

ACLSPV_ABI_LINK aclspv_compile_t aclspv_ctx_compile1(
		h_aclspv_ctx_t		h_ctx,
		CXTranslationUnit	h_tu
		) {
	ae2f_ifezerr(h_ctx)	return ACLSPV_COMPILE_PRM_INVAL_NIL;
	ae2f_ifezerr(h_tu)	return ACLSPV_COMPILE_ERR_CXTU;

	if(s_validate_model(h_ctx)) return h_ctx->m_err;
	s_diagnostics(h_ctx, h_tu);

	aclctx_err_check(h_ctx)
		return h_ctx->m_err;

	return aclspv_ctx_compile(
			h_ctx
			, clang_getTranslationUnitCursor(h_tu)
			);
}

/** the build phase is the completion point: a reject/config cannot make a
 * module, so it becomes an abort here. the diag records keep the detail. */
static aclspv_compile_t s_completion(h_aclspv_ctx_t h_ctx) {
	if(aclspv_compile_is_reject(h_ctx->m_err)
			|| aclspv_compile_is_config(h_ctx->m_err))
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);

	return h_ctx->m_err;
}

/** release every deferred body cursor, whatever the outcome.
 *
 * build is the last phase: once it returns the caller may dispose each
 * translation unit it compiled from. the cache must not still point into one.
 * a body that never got finished is already reported by the phase that tried —
 * this only lets go of the cursors. */
static aclspv_compile_t s_release(h_aclspv_ctx_t h_ctx) {
	aclsym_fn_drop_deferred(h_ctx);
	return h_ctx->m_err;
}

ACLSPV_ABI_LINK aclspv_compile_t aclspv_ctx_build(
		h_aclspv_ctx_t	h_ctx,
		CXCursor	c_cur_root
		) {
	ae2f_ifezerr(h_ctx)		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	if(s_validate_model(h_ctx)) return h_ctx->m_err;
	aclctx_err_check(h_ctx)	return h_ctx->m_err;

	if(aclspv_compile_is_reject(h_ctx->m_err)
			|| aclspv_compile_is_config(h_ctx->m_err)) {
		(void)s_completion(h_ctx);
		return s_release(h_ctx);
	}

	/** a build without a compile first runs the compile phase, which
	 * rebuilds the cache from this translation unit before it emits. */
	(void)aclspv_ctx_compile(h_ctx, c_cur_root);
	if(h_ctx->m_err) {
		(void)s_completion(h_ctx);
		return s_release(h_ctx);
	}

	/** the build half: the imports, then the deferred bodies in dependency
	 * order. */
	(void)aclemit_build_bodies(h_ctx, c_cur_root);
	if(h_ctx->m_err) {
		(void)s_completion(h_ctx);
		return s_release(h_ctx);
	}

	/** a module without any entry point is only valid under Linkage, so ask
	 * for it now that every body is out. imports and exports request it
	 * themselves; this is the last, real reason to carry it. */
	if(!h_ctx->m_count.m_entp) {
		ae2f_ifezerr(aclctx_add_capability_by_flag(
					h_ctx, SpvCapabilityLinkage))
			return h_ctx->m_err;
	}

	/** every emitted body has an id now: decorate the exports. */
	(void)aclemit_export(h_ctx);

	(void)s_completion(h_ctx);
	return s_release(h_ctx);
}

ACLSPV_ABI_LINK aclspv_compile_t aclspv_ctx_build4(
		const h_aclspv_ctx_t	h_ctx
		) {
	aclspv_bool_t		c_null_cursor;

	ae2f_ifezerr(h_ctx)		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	if(s_validate_model(h_ctx)) return h_ctx->m_err;
	aclctx_err_check(h_ctx)	return h_ctx->m_err;

	if(aclspv_compile_is_reject(h_ctx->m_err)
			|| aclspv_compile_is_config(h_ctx->m_err)) {
		(void)s_completion(h_ctx);
		return s_release(h_ctx);
	}

	c_null_cursor = (aclspv_bool_t)(
			!h_ctx->m_root_built.kind
			|| h_ctx->m_root_built.kind == CXCursor_NoDeclFound);

	/** nothing was ever compiled: closing here would seal a module no source
	 * has vouched for, and the caller would only find out downstream. */
	ae2f_ifnezerr_strict(c_null_cursor) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return s_release(h_ctx);
	}

	/** a still-pending body has exactly two causes, and they are not the same
	 * failure:
	 *
	 *  - a static body: never imported, so nothing but its own translation
	 *    unit can emit it, and the compile phase already sorted that unit's
	 *    bodies. what is left is a call cycle.
	 *
	 *  - anything else: a body no compiled source could ever settle — every
	 *    source that defines its callee has been compiled already, and the
	 *    body is still owed. nothing more can be done here; the caller decides
	 *    whether to compile the source that finishes it or accept the module
	 *    without it.
	 * */
	ae2f_ifnezerr_strict(aclemit_body_pending(h_ctx)) {
		if(aclemit_body_cyclic(h_ctx)) {
			acldiag_reject(h_ctx, ACLSPV_DIAG_CODE_RECURSIVE_CALL
					, "a static body never became emittable: a call cycle"
					, (aclspv_wrd_t)(sizeof(
							"a static body never became emittable: a call cycle") - 1u));
			return s_release(h_ctx);
		}

		acldiag_reject(h_ctx, ACLSPV_DIAG_CODE_HOST_PENDING
				, "a body is still deferred: no compiled source could "
				  "name its callee"
				, (aclspv_wrd_t)(sizeof(
						"a body is still deferred: no compiled source could "
						"name its callee") - 1u));
		_aclctx_err(h_ctx, ACLSPV_COMPILE_HOST_PENDING);
		return s_release(h_ctx);
	}

	/** nothing defers, so there is no body left to complete: what a build
	 * still owes the module is the decoration. */
	ae2f_ifezerr(aclctx_add_capability_by_flag(
				h_ctx, SpvCapabilityLinkage))
		return s_release(h_ctx);

	/** every emitted body has an id now: decorate the exports. */
	(void)aclemit_export(h_ctx);

	(void)s_completion(h_ctx);
	return s_release(h_ctx);
}

ACLSPV_ABI_LINK aclspv_compile_t aclspv_ctx_build1(
		h_aclspv_ctx_t		h_ctx,
		CXTranslationUnit	h_tu
		) {
	ae2f_ifezerr(h_ctx)	return ACLSPV_COMPILE_PRM_INVAL_NIL;
	ae2f_ifezerr(h_tu)	return ACLSPV_COMPILE_ERR_CXTU;

	if(s_validate_model(h_ctx)) return h_ctx->m_err;
	s_diagnostics(h_ctx, h_tu);

	aclctx_err_check(h_ctx)
		return h_ctx->m_err;

	return aclspv_ctx_build(
			h_ctx
			, clang_getTranslationUnitCursor(h_tu)
			);
}

ACLSPV_ABI_LINK aclspv_compile_t aclspv_ctx_build2(
		h_aclspv_ctx_t	h_ctx,
		struct CXUnsavedFile* ae2f_restrict const 	rdwr_unsaved,
		const unsigned					c_unsaved_count,
		const char* ae2f_restrict const * ae2f_restrict const	rd_argv_opt,
		const int						c_argc,
		enum CXErrorCode* ae2f_restrict				rwr_cxerr_opt,
		CXIndex							h_cxidx
		) {
	CXTranslationUnit	CXTU;

	ae2f_ifezerr(h_ctx)		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	ae2f_ifezerr(h_cxidx)		return ACLSPV_COMPILE_ERR_CXIDX;
	ae2f_ifezerr(rdwr_unsaved)	return ACLSPV_COMPILE_PRM_INVAL_NIL;

	if(s_validate_model(h_ctx)) return h_ctx->m_err;
	aclctx_err_check(h_ctx)	return h_ctx->m_err;

	if(aclspv_compile_is_reject(h_ctx->m_err)
			|| aclspv_compile_is_config(h_ctx->m_err)) {
		(void)s_completion(h_ctx);
		return s_release(h_ctx);
	}

	{
		enum CXErrorCode CXERR = clang_parseTranslationUnit2(
				h_cxidx, 0
				, (const char**)rd_argv_opt
				, c_argc
				, rdwr_unsaved, c_unsaved_count
				, CXTranslationUnit_None, &CXTU
				);

		if(rwr_cxerr_opt)	*rwr_cxerr_opt = CXERR;
	}

	ae2f_ifezerr(CXTU) {
		_aclctx_err(h_ctx, ACLSPV_COMPILE_ERR_CXTU);
		return h_ctx->m_err;
	}
	ae2f_ifeznrm(h_ctx->m_err) {
		_aclctx_err(h_ctx, aclspv_ctx_build1(h_ctx, CXTU));
		_aclctx_err_log(h_ctx);
	}

	clang_disposeTranslationUnit(CXTU);
	(void)s_completion(h_ctx);
	return h_ctx->m_err;
}

ACLSPV_ABI_LINK aclspv_compile_t aclspv_ctx_build3(
		h_aclspv_ctx_t	h_ctx,
		struct CXUnsavedFile* ae2f_restrict const 	rdwr_unsaved,
		const unsigned					c_unsaved_count,
		const char* ae2f_restrict const * ae2f_restrict const	rd_argv_opt,
		const int						c_argc,
		enum CXErrorCode* ae2f_restrict				rwr_cxerr_opt
		) {
	ae2f_ifezerr(h_ctx)		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	ae2f_ifezerr(rdwr_unsaved)	return ACLSPV_COMPILE_PRM_INVAL_NIL;
	if(s_validate_model(h_ctx)) return h_ctx->m_err;

	{
		const CXIndex CXIDX		= clang_createIndex(0, 0);
		ae2f_ifezerr(CXIDX)		{
			clang_disposeIndex(CXIDX);
			_aclctx_err(h_ctx, ACLSPV_COMPILE_ERR_CXIDX);
			return h_ctx->m_err;
		}
		_aclctx_err(h_ctx, aclspv_ctx_build2(h_ctx, rdwr_unsaved, c_unsaved_count, rd_argv_opt, c_argc, rwr_cxerr_opt, CXIDX));
		clang_disposeIndex(CXIDX);
	}

	return h_ctx->m_err;
}

ACLSPV_ABI_LINK aclspv_compile_t aclspv_ctx_getstatus(
		const x_aclspv_ctx* ae2f_restrict h_ctx
		) {
	return h_ctx ? h_ctx->m_err : ACLSPV_COMPILE_PRM_INVAL_NIL;
}
