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

#include "./atom.h"

#include <aclctx/err.h>
#include <aclctx/untyped.h>
#include <aclctx/vendor.h>
#include <aclexpr/carve/util.h>

#include <aclcur/common.h>
#include <aclcur/opX.h>

#include <aclval.h>
#include <aclty.h>

#include <aclctx/capability.h>
#include <aclctx/extension.h>

#include <aclcfg/ocl.h>
#include <acldiag/loc.h>

#include <util/log.h>

/** add the extension and the width-specific capability of a float atomic.
 *
 * 16-bit float has its own add extension; min/max shares the extension with
 * 32- and 64-bit, and only the capability changes with the width. */
static aclspv_bool_t s_float_cap(
		aclspv_wrd_t		c_width,
		enum SpvCapability_	c_cap16,
		enum SpvCapability_	c_cap32,
		enum SpvCapability_	c_cap64,
		const char*		c_ext16,
		const char*		c_ext,
		CXCursor		c_cur,
		h_aclspv_ctx_t		h_ctx
		) {
	enum SpvCapability_	cap;
	const char*		ext;

	switch(c_width) {
		case 16:
			cap = c_cap16;
			ext = c_ext16;
			break;

		case 32:
			cap = c_cap32;
			ext = c_ext;
			break;

		case 64:
			cap = c_cap64;
			ext = c_ext;
			break;

		default:
			err_puts("[carve::opn::atom] a float atomic is 16-, 32- or 64-bit only");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;
	}

	ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(h_ctx, ext, c_cur))
		return 1;

	ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(h_ctx, cap, c_cur))
		return 1;

	return 0;
}

/** the OpenCL memory-order bits.  the storage-class bits may ride along;
 * only the ordering portion is validated here. */
#define	S_ATOM_ORDER_MASK	((aclspv_wrd_t)(	\
			SpvMemorySemanticsAcquireMask		\
			| SpvMemorySemanticsReleaseMask		\
			| SpvMemorySemanticsAcquireReleaseMask	\
			| SpvMemorySemanticsSequentiallyConsistentMask))

static aclspv_bool_t s_atom_order_ok(const aclspv_wrd_t c_sem) {
	switch((unsigned)(c_sem & S_ATOM_ORDER_MASK)) {
		case (unsigned)SpvMemorySemanticsMaskNone:
		case (unsigned)SpvMemorySemanticsAcquireMask:
		case (unsigned)SpvMemorySemanticsReleaseMask:
		case (unsigned)SpvMemorySemanticsAcquireReleaseMask:
		case (unsigned)SpvMemorySemanticsSequentiallyConsistentMask:
			return 1;

		default:
			return 0;
	}
}

#if	__ACLSPV_SUPPORT_INTEL
/** the 16-bit integer atomic's Intel requirements.
 *
 * load/store/exchange take the extension alone; compare-exchange has its own
 * capability, and the arithmetic forms use Int16AtomicsINTEL. */
static aclspv_bool_t s_intel_i16(
		const enum ACLEXPR_ATOM_	c_op,
		CXCursor			c_cur,
		h_aclspv_ctx_t			h_ctx
		) {
	enum SpvCapability_ cap = (enum SpvCapability_)0;

	switch(c_op) {
		case ACLEXPR_ATOM_LOAD:
		case ACLEXPR_ATOM_STORE:
		case ACLEXPR_ATOM_EXCHANGE:
			break;

		case ACLEXPR_ATOM_COMPARE_EXCHANGE:
			cap = SpvCapabilityAtomicInt16CompareExchangeINTEL;
			break;

		case ACLEXPR_ATOM_INCREMENT:
		case ACLEXPR_ATOM_DECREMENT:
		case ACLEXPR_ATOM_ADD:
		case ACLEXPR_ATOM_SUB:
		case ACLEXPR_ATOM_MIN:
		case ACLEXPR_ATOM_MAX:
		case ACLEXPR_ATOM_AND:
		case ACLEXPR_ATOM_OR:
		case ACLEXPR_ATOM_XOR:
			cap = SpvCapabilityInt16AtomicsINTEL;
			break;

		default:
			err_puts("[carve::opn::atom] unsupported 16-bit atomic shape");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;
	}

	/** an Intel capability is NEVER added implicitly: the caller owns the
	 * vendor extension and its capabilities, and a missing one is a hard
	 * rejection. both are checked by id, so the caller must have declared
	 * them before the build. */
	unless(aclspv_chck_extension_from_ctx(h_ctx, "SPV_INTEL_16bit_atomics")) {
		const char MSG[] =
			"[carve::opn::atom] the Intel 16-bit atomics extension "
			"SPV_INTEL_16bit_atomics was not declared by the caller";

		acldiag_config_cursor(h_ctx, c_cur
				, ACLSPV_DIAG_CODE_NOIMPL_EXTENSION
				, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
		return 1;
	}

	/** load/store/exchange take the extension alone. */
	if(cap && !aclspv_chck_capability_from_ctx(h_ctx, cap)) {
		const char MSG[] =
			"[carve::opn::atom] the Intel 16-bit atomics capability "
			"was not declared by the caller";

		acldiag_config_cursor(h_ctx, c_cur
				, ACLSPV_DIAG_CODE_NOIMPL_CAPABILITY
				, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
		return 1;
	}

	return 0;
}

/** the bfloat16 atomic's Intel requirements and opcode.
 *
 * bfloat16 only has load/store/exchange, add and min/max. the add/min/max
 * instructions also need their non-Intel float-atomic extension, which is
 * added as usual; the Intel extension and capability are checked. */
static aclspv_bool_t s_intel_bf16(
		const enum ACLEXPR_ATOM_	c_op,
		enum SpvOp_* ae2f_restrict	r_op,
		CXCursor			c_cur,
		h_aclspv_ctx_t			h_ctx
		) {
	enum SpvCapability_	cap;
	const char*		ext_opt = 0;

	switch(c_op) {
		case ACLEXPR_ATOM_LOAD:
			cap = SpvCapabilityAtomicBFloat16LoadStoreINTEL;
			*r_op = SpvOpAtomicLoad;
			break;

		case ACLEXPR_ATOM_STORE:
			cap = SpvCapabilityAtomicBFloat16LoadStoreINTEL;
			*r_op = SpvOpAtomicStore;
			break;

		case ACLEXPR_ATOM_EXCHANGE:
			cap = SpvCapabilityAtomicBFloat16LoadStoreINTEL;
			*r_op = SpvOpAtomicExchange;
			break;

		case ACLEXPR_ATOM_ADD:
			cap = SpvCapabilityAtomicBFloat16AddINTEL;
			*r_op = SpvOpAtomicFAddEXT;
			ext_opt = "SPV_EXT_shader_atomic_float_add";
			break;

		case ACLEXPR_ATOM_MIN:
			cap = SpvCapabilityAtomicBFloat16MinMaxINTEL;
			*r_op = SpvOpAtomicFMinEXT;
			ext_opt = "SPV_EXT_shader_atomic_float_min_max";
			break;

		case ACLEXPR_ATOM_MAX:
			cap = SpvCapabilityAtomicBFloat16MinMaxINTEL;
			*r_op = SpvOpAtomicFMaxEXT;
			ext_opt = "SPV_EXT_shader_atomic_float_min_max";
			break;

		case ACLEXPR_ATOM_COMPARE_EXCHANGE:
		case ACLEXPR_ATOM_INCREMENT:
		case ACLEXPR_ATOM_DECREMENT:
		case ACLEXPR_ATOM_SUB:
		case ACLEXPR_ATOM_AND:
		case ACLEXPR_ATOM_OR:
		case ACLEXPR_ATOM_XOR:
		default:
			err_puts("[carve::opn::atom] bfloat16 atoms support "
					"load/store/exchange/add/min/max only");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;
	}

	unless(aclspv_chck_extension_from_ctx(h_ctx, "SPV_INTEL_16bit_atomics")) {
		const char MSG[] =
			"[carve::opn::atom] the Intel 16-bit atomics extension "
			"SPV_INTEL_16bit_atomics was not declared by the caller";

		acldiag_config_cursor(h_ctx, c_cur
				, ACLSPV_DIAG_CODE_NOIMPL_EXTENSION
				, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
		return 1;
	}

	unless(aclspv_chck_capability_from_ctx(h_ctx, cap)) {
		const char MSG[] =
			"[carve::opn::atom] the Intel bfloat16 atomics capability "
			"was not declared by the caller";

		acldiag_config_cursor(h_ctx, c_cur
				, ACLSPV_DIAG_CODE_NOIMPL_CAPABILITY
				, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
		return 1;
	}

	/** add/min/max ALSO need the non-Intel float-atomic extension, which is
	 * an ordinary one and is added as such. */
	if(ext_opt) {
		ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(
					h_ctx, ext_opt, c_cur))
			return 1;
	}

	return 0;
}
#endif

/** choose the concrete instruction and add whatever capability it needs.
 *
 * @param[out] r_op the SPIR-V opcode. on failure h_ctx->m_err is set.
 * @return 0 on success, nonzero on failure. */
static aclspv_bool_t s_atom_op(
		const enum ACLEXPR_ATOM_	c_op,
		const aclty_id_t		c_ty_poi,
		enum SpvOp_* ae2f_restrict	r_op,
		CXCursor			c_cur,
		h_aclspv_ctx_t			h_ctx
		) {
	const aclspv_wrd_t	WIDTH = (aclspv_wrd_t)aclty_get_sclr_width(c_ty_poi);
	const aclspv_bool_t	IS_INT = aclty_is_sclr_int(c_ty_poi);
	const aclspv_bool_t	IS_FLT = aclty_is_sclr_flt(c_ty_poi);
	const aclspv_bool_t	IS_SIGNED = aclty_is_sclr_sint(c_ty_poi);
	aclspv_bool_t		IS_F16 = 0;
	aclspv_bool_t		IS_BF16 = 0;

#if	__ACLSPV_SCLR_F16
	IS_F16 = (aclspv_bool_t)(c_ty_poi == ACLSPV_ID_F16);
#endif

#if	__ACLSPV_SCLR_BF16
	IS_BF16 = (aclspv_bool_t)(c_ty_poi == ACLSPV_ID_BF16);
#endif

	if(!IS_INT && !IS_FLT) {
		err_puts("[carve::opn::atom] the pointee is not an integer or float scalar");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	if(IS_INT) {
		if(WIDTH == 16) {
#if	__ACLSPV_SUPPORT_INTEL
			if(aclctx_vendor_require_cursor(h_ctx
						, (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_INTEL
						, c_cur))
			return 1;

			if(s_intel_i16(c_op, c_cur, h_ctx))
				return 1;
#else
			err_puts("[carve::opn::atom] 16-bit integer atomics require "
					"ACLSPV_SUPPORT_INTEL");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;
#endif
		} else if(WIDTH != 32 && WIDTH != 64) {
			err_puts("[carve::opn::atom] an integer atomic is 16-, 32- or 64-bit only");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;
		} else if(WIDTH == 64) {
			/** Int64 is added when the 64-bit type is made. */
			ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
						h_ctx, SpvCapabilityInt64Atomics, c_cur))
				return 1;
		}
	} else {
		if(IS_BF16) {
#if	__ACLSPV_SUPPORT_INTEL
			if(aclctx_vendor_require_cursor(h_ctx
						, (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_INTEL
						, c_cur))
			return 1;

			return s_intel_bf16(c_op, r_op, c_cur, h_ctx);
#else
			err_puts("[carve::opn::atom] bfloat16 atomics require "
					"ACLSPV_SUPPORT_INTEL");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;
#endif
		}

		if(!IS_F16 && WIDTH != 32 && WIDTH != 64) {
			err_puts("[carve::opn::atom] a float atomic is 16-, 32- or 64-bit only");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;
		}
	}

	switch(c_op) {
		case ACLEXPR_ATOM_LOAD:
			*r_op = SpvOpAtomicLoad;
			return 0;

		case ACLEXPR_ATOM_STORE:
			*r_op = SpvOpAtomicStore;
			return 0;

		case ACLEXPR_ATOM_EXCHANGE:
			*r_op = SpvOpAtomicExchange;
			return 0;

		case ACLEXPR_ATOM_COMPARE_EXCHANGE:
			/** the spec limits it to an integer scalar. */
			unless(IS_INT) {
				err_puts("[carve::opn::atom] compare-exchange is integer-only");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			*r_op = SpvOpAtomicCompareExchange;
			return 0;

		case ACLEXPR_ATOM_INCREMENT:
			unless(IS_INT) {
				err_puts("[carve::opn::atom] increment is integer-only");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			*r_op = SpvOpAtomicIIncrement;
			return 0;

		case ACLEXPR_ATOM_DECREMENT:
			unless(IS_INT) {
				err_puts("[carve::opn::atom] decrement is integer-only");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			*r_op = SpvOpAtomicIDecrement;
			return 0;

		case ACLEXPR_ATOM_ADD:
			if(IS_INT) {
				*r_op = SpvOpAtomicIAdd;
				return 0;
			}

			*r_op = SpvOpAtomicFAddEXT;
			return s_float_cap(
					WIDTH
					, SpvCapabilityAtomicFloat16AddEXT
					, SpvCapabilityAtomicFloat32AddEXT
					, SpvCapabilityAtomicFloat64AddEXT
					, "SPV_EXT_shader_atomic_float16_add"
					, "SPV_EXT_shader_atomic_float_add"
					, c_cur, h_ctx);

		case ACLEXPR_ATOM_SUB:
			unless(IS_INT) {
				err_puts("[carve::opn::atom] subtract is integer-only");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			*r_op = SpvOpAtomicISub;
			return 0;

		case ACLEXPR_ATOM_MIN:
			if(IS_INT) {
				*r_op = IS_SIGNED ? SpvOpAtomicSMin : SpvOpAtomicUMin;
				return 0;
			}

			*r_op = SpvOpAtomicFMinEXT;
			return s_float_cap(
					WIDTH
					, SpvCapabilityAtomicFloat16MinMaxEXT
					, SpvCapabilityAtomicFloat32MinMaxEXT
					, SpvCapabilityAtomicFloat64MinMaxEXT
					, "SPV_EXT_shader_atomic_float_min_max"
					, "SPV_EXT_shader_atomic_float_min_max"
					, c_cur, h_ctx);

		case ACLEXPR_ATOM_MAX:
			if(IS_INT) {
				*r_op = IS_SIGNED ? SpvOpAtomicSMax : SpvOpAtomicUMax;
				return 0;
			}

			*r_op = SpvOpAtomicFMaxEXT;
			return s_float_cap(
					WIDTH
					, SpvCapabilityAtomicFloat16MinMaxEXT
					, SpvCapabilityAtomicFloat32MinMaxEXT
					, SpvCapabilityAtomicFloat64MinMaxEXT
					, "SPV_EXT_shader_atomic_float_min_max"
					, "SPV_EXT_shader_atomic_float_min_max"
					, c_cur, h_ctx);

		case ACLEXPR_ATOM_AND:
			unless(IS_INT) {
				err_puts("[carve::opn::atom] bitwise AND is integer-only");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			*r_op = SpvOpAtomicAnd;
			return 0;

		case ACLEXPR_ATOM_OR:
			unless(IS_INT) {
				err_puts("[carve::opn::atom] bitwise OR is integer-only");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			*r_op = SpvOpAtomicOr;
			return 0;

		case ACLEXPR_ATOM_XOR:
			unless(IS_INT) {
				err_puts("[carve::opn::atom] bitwise XOR is integer-only");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			*r_op = SpvOpAtomicXor;
			return 0;

		default:
			err_puts("[carve::opn::atom] unknown atomic family");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;
	}
}

static aclspv_bool_t s_carve_atom(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + ACLEXPR_ATOM_MAX_VAL),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, ACLEXPR_ATOM_MAX_VAL + ACLEXPR_ATOM_MAX_CONST),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1),
		const aclspv_bool_t		c_cl
		) {
	const h_aclspv_ctx_t	CTX = CTX(rdwr_data);
	const aclspv_wrd_t	NUM_VAL
		= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_NUMOPRND];
	const enum ACLEXPR_ATOM_ OP
		= (enum ACLEXPR_ATOM_)rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_SPECCONSTANTOP];
	const aclspv_id_t	PTR = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];
	const aclty_id_t	TY_RES
		= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclty_id_t	TY_PTR = rdwr_lst_extra[0].m_type_original;
	const aclty_t* ae2f_restrict	P_PTR;
	aclty_id_t		TY_POI;
	enum SpvStorageClass_	STORAGE;
	enum SpvOp_		SPV_OP;
	aclspv_wrd_t		N_CONST;
	aclspv_id_t		OPS[__ACLSPV_MAX_OPRND];
	aclspv_wrd_t		N_OPS = 0;
	aclspv_wrd_t		i;

	ae2f_ifezerr(PTR) {
		err_puts("[carve::opn::atom] no pointer operand");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(P_PTR = aclty_find(TY_PTR, CTX)) {
		err_puts("[carve::opn::atom] the pointer operand has no type");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	if(P_PTR->m_class == ACLTY_PTR) {
		STORAGE = P_PTR->m_info.m_ptr.m_storage;
		TY_POI = P_PTR->m_info.m_ptr.m_type;
	} else if(P_PTR->m_class == ACLTY_UNTYPED_PTR) {
		STORAGE = P_PTR->m_info.m_untyped_ptr.m_storage;
		TY_POI = aclctx_untyped_dt_get(CTX, PTR);

		if(!TY_POI) {
			/** a declaration can still name the data type when the value
			 * arrived without passing through the side table. */
			CXCursor CUR = rdwr_lst_extra[0].m_cursor;
			CXCursor REF = clang_Cursor_isNull(CUR)
				? CUR : clang_getCursorReferenced(CUR);

			if(!clang_Cursor_isNull(REF))
				CUR = REF;

			TY_POI = aclty_mk_untyped_data_by_cursor(
					CUR, clang_getCursorType(CUR), CTX);
		}

		unless(TY_POI) {
			err_puts("[carve::opn::atom] an untyped pointer has no data type");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}
	} else {
		const char MSG[] =
			"[carve::opn::atom] the first operand is not a pointer";

		if(CTX->m_diag)
			(void)acldiag_push_msg(
					CTX->m_diag
					, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_SEVERITY_ERR
					, ACLSPV_DIAG_CODE_NOT_A_POINTER
					, (aclspv_diagelm_idx_t)0xFFFFFFFFu
					, MSG
					, (aclspv_wrd_t)(sizeof(MSG) - 1u));
		_aclctx_err(CTX, ACLSPV_COMPILE_REJECT);
		return ACLEXPR_CARVE_NO;
	}

	/** an atomic cannot target Function or Private storage under the Shader
	 * capability: the universal validation rules reject both, and so does
	 * Vulkan. the OpenCL memory model is the one that may allow them. */
	if((STORAGE == SpvStorageClassFunction
				|| STORAGE == SpvStorageClassPrivate)
			&& CTX->m_usrcfg.m_mdl_mem != SpvMemoryModelOpenCL) {
		err_puts("[carve::opn::atom] an atomic cannot target Function or Private storage");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	unless(aclty_is_sclr(TY_POI)) {
		err_puts("[carve::opn::atom] the pointee is not a scalar");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	if(c_cl) {
		/** OpenCL's atomic set is narrower than the shader lanes': the
		 * pointee must be a 32-bit integer, and the pointer must name
		 * Function, Workgroup or CrossWorkgroup storage. */
		if(!aclty_is_sclr_int(TY_POI)
				|| aclty_get_sclr_width(TY_POI) != 32) {
			err_puts("[carve::opn::atom] OpenCL atomics are 32-bit integer-only");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		if(STORAGE != SpvStorageClassFunction
				&& STORAGE != SpvStorageClassWorkgroup
				&& STORAGE != SpvStorageClassCrossWorkgroup) {
			err_puts("[carve::opn::atom] an OpenCL atomic must target Function, Workgroup or CrossWorkgroup storage");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}
	}

	/** the instruction's Result Type must be the pointee, and the call's own
	 * type is the source's statement of it. */
	if(OP != ACLEXPR_ATOM_STORE && TY_RES != TY_POI) {
		err_puts("[carve::opn::atom] the result type is not the pointee type");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	N_CONST = OP == ACLEXPR_ATOM_COMPARE_EXCHANGE ? 3u : 2u;

	if(c_cl) {
		const aclspv_wrd_t SCOPE
			= rdwr_lst_extra[NUM_VAL].m_literal.m_wrd;
		aclspv_wrd_t k;

		if(!aclcfg_ocl_at_least(CTX, 2, 0)) {
			/** OpenCL 1.2: Device scope and Relaxed order. */
			if(SCOPE != (aclspv_wrd_t)SpvScopeDevice) {
				err_puts("[carve::opn::atom] an OpenCL 1.2 atomic needs Device scope");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
				return ACLEXPR_CARVE_NO;
			}

			for(k = 1; k < N_CONST; ++k) {
				if(rdwr_lst_extra[NUM_VAL + k]
						.m_literal.m_wrd
						& S_ATOM_ORDER_MASK) {
					err_puts("[carve::opn::atom] an OpenCL 1.2 atomic needs Relaxed order");
					_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
					return ACLEXPR_CARVE_NO;
				}
			}
		} else {
			/** OpenCL 2.0: CrossDevice, Device and Workgroup; Subgroup
			 * starts at 2.1.  Invocation is not an atomic scope. */
			if(SCOPE > (aclspv_wrd_t)SpvScopeSubgroup
					|| (SCOPE == (aclspv_wrd_t)SpvScopeSubgroup
						&& !aclcfg_ocl_at_least(CTX, 2, 1))) {
				err_puts("[carve::opn::atom] invalid OpenCL atomic scope");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
				return ACLEXPR_CARVE_NO;
			}

			for(k = 1; k < N_CONST; ++k) {
				if(!s_atom_order_ok(
						rdwr_lst_extra[NUM_VAL + k]
							.m_literal.m_wrd)) {
					err_puts("[carve::opn::atom] invalid OpenCL atomic memory order");
					_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
					return ACLEXPR_CARVE_NO;
				}
			}
		}
	}

	/** the visit laid down exactly these shapes. */
	if(NUM_VAL != (aclspv_wrd_t)(OP == ACLEXPR_ATOM_STORE
				? 2u
				: (OP == ACLEXPR_ATOM_COMPARE_EXCHANGE
					? 3u
					: (OP == ACLEXPR_ATOM_LOAD
						|| OP == ACLEXPR_ATOM_INCREMENT
						|| OP == ACLEXPR_ATOM_DECREMENT
						? 1u : 2u)))) {
		err_puts("[carve::opn::atom] malformed operand count");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	if(s_atom_op(OP, TY_POI, &SPV_OP
				, rdwr_lst_extra[0].m_cursor, CTX))
		return ACLEXPR_CARVE_NO;

	/** value operands are cast to the pointee, exactly as a call argument is
	 * cast to the parameter type. the pointer (index 0) is not. */
	for(i = 1; i < NUM_VAL; ++i) {
		aclspv_id_t VAL = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + i];

		if(aclexpr_carve_cast_to_ty(
					TY_POI
					, &VAL
					, &rdwr_lst_extra[i]
					, CTX)) {
			err_puts("[carve::opn::atom] a value operand cannot be cast to the pointee");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + i] = VAL;
	}

	/** the instruction's operands: Pointer, Scope, Memory Semantics,
	 * [Unequal Memory Semantics,] Value(s). */
	OPS[N_OPS++] = PTR;

	for(i = 0; i < N_CONST; ++i) {
		aclspv_id_t C = aclval_cfg_by_enum(
				(aclspv_wrd2_t)rdwr_lst_extra[NUM_VAL + i]
					.m_literal.m_wrd
				, CTX
				, ACLSPV_ID_U32);

		ae2f_ifezerr(C) {
			err_puts("[carve::opn::atom] the scope/semantics constant failed");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		OPS[N_OPS++] = C;
	}

	for(i = 1; i < NUM_VAL; ++i)
		OPS[N_OPS++] = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + i];

	{
		const aclspv_id_t ID = aclcur_cfg_atomic(
				SPV_OP
				, OP == ACLEXPR_ATOM_STORE ? 0 : (aclty_id_t)TY_POI
				, OPS
				, N_OPS
				, CTX);

		ae2f_ifezerr(ID) {
			err_puts("[carve::opn::atom] the atomic instruction failed");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		/** an atomic access makes the register cache untrustworthy: a write
		 * changes the location, and even a load may observe another invocation's
		 * write. the target is nameable when the pointer value names a var
		 * (`&x`, an access chain over one); otherwise it may be any of them. */
		aclcur_reg_gen_wrote(aclcur_value_var(PTR, CTX), CTX);

		if(OP == ACLEXPR_ATOM_STORE) {
			/** a store has no result: hand back the value operand's shape as
			 * a void expression, like the cooperative store lane does. */
			*rdwr_prv_idval = OPS[N_OPS - 1];
			*rdwr_prv_extra = rdwr_lst_extra[1];
			rdwr_prv_extra->m_type_original = ACLSPV_ID_VOID;
			rdwr_prv_extra->m_mask_literal = ACLTRL_MASK_RT;
		}
		else {
			*rdwr_prv_idval = ID;
			*rdwr_prv_extra = rdwr_lst_extra[0];
			rdwr_prv_extra->m_type_original = TY_POI;
			rdwr_prv_extra->m_mask_literal = 0;
		}

		rdwr_prv_extra->m_state0
			|= (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_NOPURE;
	}

	return ACLEXPR_CARVE_OK;
}

aclspv_bool_t aclexpr_carve_opn_atom(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + ACLEXPR_ATOM_MAX_VAL),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, ACLEXPR_ATOM_MAX_VAL + ACLEXPR_ATOM_MAX_CONST),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	return s_carve_atom(
			rdwr_data
			, rdwr_prv_idval
			, rdwr_prv_extra
			, rdwr_lst_scale_buf
			, rdwr_lst_extra
			, r_ltrl
			, 0);
}

aclspv_bool_t aclexpr_carve_opn_atom_cl(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + ACLEXPR_ATOM_MAX_VAL),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, ACLEXPR_ATOM_MAX_VAL + ACLEXPR_ATOM_MAX_CONST),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	return s_carve_atom(
			rdwr_data
			, rdwr_prv_idval
			, rdwr_prv_extra
			, rdwr_lst_scale_buf
			, rdwr_lst_extra
			, r_ltrl
			, 1);
}
