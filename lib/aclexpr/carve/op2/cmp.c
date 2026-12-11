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

#include "./cmp.h"

#include <aclexpr/carve/ptr.h>
#include <aclval/nil.h>
#include <aclctx/err.h>

#include <aclty.h>

#include <aclcur/common.h>

#include <aclexpr/curreg.h>
#include <aclexpr/carve/util.h>

#include <aclconst/specop.h>
#include <aclmem.h>

#include <aclutil/wrdemit.h>
#include <aclctx/capability.h>
#include <aclctx/extension.h>
#include <ae2f/cc/switchctl.h>
#include <ae2f/pat/dbg.h>

static aclspv_wrd_t s_decide_cast(aclspv_id_t c_id0, aclspv_id_t c_id1, const h_aclspv_ctx_t h_ctx) {
	aclspv_id_t cls0, cls1;

	dbg_prefix(a);
	dbg_call(fprintf, (
				stderr, "s_decide_cast(%lu, %lu)\n"
				, (unsigned long)c_id0
				, (unsigned long)c_id1
				));

	if(c_id0 == c_id1)
		return (aclspv_id_t) c_id0;

	/** one is 0? */
	unless(c_id0 && c_id1)
		return c_id0 ? c_id0 : c_id1;

	if(c_id1 > c_id0) {
		c_id0 ^= c_id1;
		c_id1 ^= c_id0;
		c_id0 ^= c_id1;
	}

	cls0 = aclty_get_simd_sclr(c_id0, h_ctx);
	cls1 = aclty_get_simd_sclr(c_id1, h_ctx);

	ae2f_ifezerr(cls0 && cls1) {
		dbg_puts("s_decide_cast 0\n");
		return 0;
	}

	if(aclty_simd_chxg_sclr(c_id0, cls1, h_ctx) != c_id1) {
		ae2f_ifneznrm(aclty_is_sclr(c_id0))
			return c_id1;
		else	return 0;
	}

	return cls0 < cls1 ? c_id1 : c_id0;
}

ae2f_inline_f static aclspv_id_t s_ty_cmp_result(
		const aclspv_id_t	c_ty,
		const h_aclspv_ctx_t	h_ctx
		) {
	return aclty_simd_chxg_sclr(c_ty, ACLSPV_ID_BOOL, h_ctx);
}

ae2f_inline_f static ae2f_ccpure aclspv_opcode_t s_cmp_to_spv(
		const aclspv_id_t	c_id,
		const aclspv_wrd_t	c_op2,
		const h_aclspv_ctx_t	h_ctx
		)
{
	aclspv_id_t ID = aclty_get_simd_sclr(c_id, h_ctx);

	/** SPV_EXT_ocp_microscaling_types defines no comparison for the FP4
	 * encoding, SPV_EXT_float8 defines none at all, and SPV_KHR_bfloat16
	 * defines none unless __ACLSPV_BF16_ARITHMETIC enables
	 * SPV_EXT_bfloat16_arithmetic. */
#if	__ACLSPV_SCLR_BF16 && !__ACLSPV_BF16_ARITHMETIC
	if(ID == ACLSPV_ID_BF16)
		return 0;
#endif
#if	__ACLSPV_SCLR_F4_E2M1
	if(ID == ACLSPV_ID_F4_E2M1)
		return 0;
#endif
#if	__ACLSPV_SCLR_F6_E2M3
	if(ID == ACLSPV_ID_F6_E2M3)
		return 0;
#endif
#if	__ACLSPV_SCLR_F6_E3M2
	if(ID == ACLSPV_ID_F6_E3M2)
		return 0;
#endif
#if	__ACLSPV_SCLR_F8_E4M3
	if(ID == ACLSPV_ID_F8_E4M3)
		return 0;
#endif
#if	__ACLSPV_SCLR_F8_E5M2
	if(ID == ACLSPV_ID_F8_E5M2)
		return 0;
#endif
#if	__ACLSPV_SCLR_F8_E8M0
	if(ID == ACLSPV_ID_F8_E8M0)
		return 0;
#endif

	switch(c_op2) {
		default:
			return 0;

		case ACLEXPR_OP2_SLT:
			if(aclty_is_sclr_int(ID))
				return SpvOpSLessThan;
			else if(aclty_is_sclr_flt(ID))
				return SpvOpFOrdLessThan;
			else return 0;

		case ACLEXPR_OP2_SLE:
			if(aclty_is_sclr_int(ID))
				return SpvOpSLessThanEqual;
			else if(aclty_is_sclr_flt(ID))
				return SpvOpFOrdLessThanEqual;
			else return 0;

		case ACLEXPR_OP2_SGT:
			if(aclty_is_sclr_int(ID))
				return SpvOpSGreaterThan;
			else if(aclty_is_sclr_flt(ID))
				return SpvOpFOrdGreaterThan;
			else return 0;

		case ACLEXPR_OP2_SGE:
			if(aclty_is_sclr_int(ID))
				return SpvOpSGreaterThanEqual;
			else if(aclty_is_sclr_flt(ID))
				return SpvOpFOrdGreaterThanEqual;
			else return 0;

		case ACLEXPR_OP2_EQ:
			if(aclty_is_sclr_int(ID))
				return SpvOpIEqual;
			else if(aclty_is_sclr_flt(ID))
				return SpvOpFOrdEqual;
			else if(ID == ACLSPV_ID_BOOL)
				return SpvOpLogicalEqual;
			else return 0;

		case ACLEXPR_OP2_NE:
			if(aclty_is_sclr_int(ID))
				return SpvOpINotEqual;
			else if(aclty_is_sclr_flt(ID))
				return SpvOpFOrdNotEqual;
			else if(ID == ACLSPV_ID_BOOL)
				return SpvOpLogicalNotEqual;
			else return 0;
	}
}

aclspv_bool_t aclexpr_carve2_cmp(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 2),
		ae2f_unused acltrl_t	ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {

	/** POINTER comparison under a physical model: two ADDRESSES compare with
	 * `OpPtrEqual` | `OpPtrNotEqual`, and an ORDER compares the element
	 * distance `OpPtrDiff` gives. a logical pointer is an abstract handle
	 * with no order, and `aclexpr_ptr_arith_fatal` refuses it there. */
	{
		const aclty_t* ae2f_restrict p_a = aclty_find(
				rdwr_lst_extra[0].m_type_original, CTX(rdwr_data));
		const aclty_t* ae2f_restrict p_b = aclty_find(
				rdwr_lst_extra[1].m_type_original, CTX(rdwr_data));
		const aclspv_bool_t A_PTR
			= (aclspv_bool_t)(p_a && p_a->m_class == ACLTY_PTR);
		const aclspv_bool_t B_PTR
			= (aclspv_bool_t)(p_b && p_b->m_class == ACLTY_PTR);

		/** a NULL POINTER CONSTANT (`q == 0`, `q != 0`): the zero is the null
		 * of the pointer's own type, so the pair becomes two addresses. */
		aclspv_wrd_t CMP_A = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];
		aclspv_wrd_t CMP_B = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1];
		aclspv_bool_t IS_PTR_CMP = (aclspv_bool_t)(A_PTR && B_PTR);

		if(!IS_PTR_CMP && A_PTR != B_PTR) {
			const aclspv_wrd_t N = A_PTR ? 1 : 0;

			if((rdwr_lst_extra[N].m_mask_literal
						& (aclspv_wrd_t)ACLTRL_MASK_LTRL)
					&& rdwr_lst_extra[N].m_literal.m_wrd == 0) {
				const aclspv_id_t TY_PTR = A_PTR
					? rdwr_lst_extra[0].m_type_original
					: rdwr_lst_extra[1].m_type_original;
				aclspv_id_t NIL;

				ae2f_ifezerr(NIL = aclval_cfg_nil(TY_PTR, CTX(rdwr_data)))
					return ACLEXPR_CARVE_NO;

				if(A_PTR)
					CMP_B = NIL;
				else	CMP_A = NIL;

				IS_PTR_CMP = 1;
			}
		}

		if(IS_PTR_CMP) {
			const aclspv_wrd_t OP
				= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE];
			aclspv_id_t ID = 0;
			aclspv_id_t TY_BOOL;
			aclspv_id_t TY_I32;

			if(aclexpr_ptr_arith_fatal(
						A_PTR ? rdwr_lst_extra[0].m_type_original
							: rdwr_lst_extra[1].m_type_original
						, CTX(rdwr_data)))
				return ACLEXPR_CARVE_NO;

			ae2f_ifezerr(TY_BOOL = aclty_mk_default(ACLSPV_ID_BOOL
						, CTX(rdwr_data)))
				return ACLEXPR_CARVE_NO;

			ae2f_ifezerr(TY_I32 = aclty_mk_default(ACLSPV_ID_I32
						, CTX(rdwr_data)))
				return ACLEXPR_CARVE_NO;

			switch(OP) {
				case ACLEXPR_OP2_EQ:
				case ACLEXPR_OP2_NE:
					ae2f_ifezerr(ID = aclcur_cfg_op2(
								0
								, (enum SpvOp_)(OP == (aclspv_wrd_t)ACLEXPR_OP2_EQ
									? SpvOpPtrEqual : SpvOpPtrNotEqual)
								, TY_BOOL
								, CMP_A
								, CMP_B
								, CTX(rdwr_data)))
						return ACLEXPR_CARVE_NO;
					break;

				case ACLEXPR_OP2_SLT:
				case ACLEXPR_OP2_SLE:
				case ACLEXPR_OP2_SGT:
				case ACLEXPR_OP2_SGE:
					{
						aclspv_id_t DIFF;
						enum SpvOp_ C;

						switch(OP) {
							default:
							case ACLEXPR_OP2_SLT:
								C = SpvOpSLessThan;
								break;
							case ACLEXPR_OP2_SLE:
								C = SpvOpSLessThanEqual;
								break;
							case ACLEXPR_OP2_SGT:
								C = SpvOpSGreaterThan;
								break;
							case ACLEXPR_OP2_SGE:
								C = SpvOpSGreaterThanEqual;
								break;
						}

						ae2f_ifezerr(DIFF = aclcur_cfg_op2(
									0, SpvOpPtrDiff, TY_I32
									, CMP_A
									, CMP_B
									, CTX(rdwr_data)))
							return ACLEXPR_CARVE_NO;

						ae2f_ifezerr(ID = aclcur_cfg_op2(
									0, C, TY_BOOL
									, DIFF
									, aclutil_mk_constant_val_id(0, CTX(rdwr_data))
									, CTX(rdwr_data)))
							return ACLEXPR_CARVE_NO;
					}
					break;

				default: {
					const char MSG[] =
						"[carve2::cmp] a pointer compares with ==, !=, "
						"<, <=, > and >= only";
					h_aclspv_ctx_t h_ctx = CTX(rdwr_data);

					if(h_ctx->m_diag)
						(void)acldiag_push_msg(
								h_ctx->m_diag
								, ACLSPV_DIAG_CLASS_REJECT
								, ACLSPV_DIAG_SEVERITY_ERR
								, ACLSPV_DIAG_CODE_POINTER_ARITHMETIC
								, (aclspv_diagelm_idx_t)0xFFFFFFFFu
								, MSG
								, (aclspv_wrd_t)(sizeof(MSG) - 1u));
					_aclctx_err(h_ctx, ACLSPV_COMPILE_REJECT);
					return ACLEXPR_CARVE_NO;
				}
			}

			rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESID]	= *rdwr_prv_idval = ID;
			rdwr_prv_extra->m_type_original		= TY_BOOL;
			rdwr_prv_extra->m_mask_literal		= ACLTRL_MASK_RT;
			return ACLEXPR_CARVE_OK;
		}
	}

	rdwr_prv_extra->m_type_original = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID] = s_decide_cast(
			rdwr_lst_extra[0].m_type_original
			, rdwr_lst_extra[1].m_type_original
			, CTX(rdwr_data)
			);

	rdwr_prv_extra->m_mask_literal = rdwr_lst_extra[0].m_mask_literal & rdwr_lst_extra[1].m_mask_literal;

	ae2f_ifezerr(rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID]) {
		err_puts("[carve2::cmp] no result type");
		err_prefix(0);
		err_call((void), fprintf(stderr, "[carve2::cmp] opcode: %u %u\n"
					, (unsigned)rdwr_lst_extra[0].m_type_original
					, (unsigned)rdwr_lst_extra[1].m_type_original));
		_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESID]	= *rdwr_prv_idval = CTX(rdwr_data)->m_id++;

	/** 
	 * casts each operand into the decided result type before emitting the
	 * compare node; the cast ids are allocated in OPITER(1) then OPITER(0)
	 * order to keep the RESID/id order identical to the old arithmetic carve.
	 * */
#define	OPITER(NUM_OPRND) \
	{										\
		{	\
			const acltrl_t OLD_LITERAL = rdwr_lst_extra[NUM_OPRND].m_literal;			\
			aclspv_id_t OLD_ID 									\
			= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + NUM_OPRND];					\
			rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + NUM_OPRND] = CTX(rdwr_data)->m_id++;		\
			\
			dbg_prefix(a);										\
			dbg_call((void), fprintf(stderr, "COMPARE CAST ON LOOP[%u]: %u %u\n"			\
						, NUM_OPRND							\
						, OLD_ID, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + NUM_OPRND]	\
						));								\
			\
			switch(aclexpr_arithmetic_cast(								\
						OLD_ID								\
						, rdwr_lst_extra[NUM_OPRND].m_type_original			\
						, rdwr_lst_extra[NUM_OPRND].m_mask_literal			\
						, OLD_LITERAL							\
						, &rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + NUM_OPRND]		\
						, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID]			\
						, &rdwr_lst_extra[NUM_OPRND].m_literal				\
						, CTX(rdwr_data)						\
						))								\
			{											\
				default:									\
				case ACLEXPR_RET_FAILURE:								\
				case ACLEXPR_RET_NOT_THE_CASE:							\
														err_puts("[carve2::arithmetic_cast] OPITER"); return ACLEXPR_CARVE_NO;							\
				\
				case ACLEXPR_RET_SUCCESS:								\
															rdwr_prv_extra->m_mask_literal &= 0;			\
				ae2f_fallthrough;							\
				case ACLEXPR_RET_SUCCESS_CONSTANT:						\
														rdwr_prv_extra->m_mask_literal &= 1;			\
				ae2f_fallthrough;							\
				case ACLEXPR_RET_SUCCESS_LITERAL:							\
															break;									\
			}											\
		}	\
		\
		dbg_prefix(i);											\
		dbg_call((void), fprintf(stderr, "deepbin2-%u[%u]{%u} and literal mask %p [%u]{%u}\n"		\
					, NUM_OPRND	\
					, *rdwr_prv_idval, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + NUM_OPRND]	\
					, (void*)&rdwr_lst_extra[NUM_OPRND].m_mask_literal				\
					, rdwr_lst_extra[NUM_OPRND].m_mask_literal					\
					, rdwr_prv_extra->m_mask_literal					\
					));										\
	}

	OPITER(1u);
	OPITER(0u);

	/** comparisons produce a bool; the const/specop templates (OpConstant /
	 * OpSpecConstantOp) cannot carry a bool result type cleanly, so a
	 * comparison is ALWAYS a runtime graph node — regardless of the
	 * operands being literal/constant foldable. */
	rdwr_prv_extra->m_mask_literal = ACLTRL_MASK_RT;

#if	__ACLSPV_SCLR_BF16 && __ACLSPV_BF16_ARITHMETIC
	/** bf16 comparisons are native through SPV_EXT_bfloat16_arithmetic. */
	if(aclty_get_simd_sclr(
				rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID]
				, CTX(rdwr_data)) == ACLSPV_ID_BF16) {
		ae2f_ifezerr(aclctx_add_extension_by_flag(
					CTX(rdwr_data), "SPV_EXT_bfloat16_arithmetic"))
			return ACLEXPR_CARVE_NO;
		ae2f_ifezerr(aclctx_add_capability_by_flag(
					CTX(rdwr_data), SpvCapabilityBFloat16ArithmeticEXT))
			return ACLEXPR_CARVE_NO;
	}
#endif

	ae2f_ifezerr(rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE] = s_cmp_to_spv(
				ACLEXPR_OPBINCFG_RESTYID[rdwr_lst_scale_buf]
				, (ACLEXPR_OPBINCFG_OPCODE[rdwr_lst_scale_buf])
				, CTX(rdwr_data)
				)) {
		/** no SPIR-V comparison for this scalar (bf16 without the EXT, fp8):
		 * hard error. */
		err_puts("[carve2::cmp] no SPIR-V comparison for this type");
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	} else {
		dbg_prefix(a);
		dbg_call((void), (fprintf(stderr, "SpvOp_[%u]\n", rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE])));
	}

	ae2f_ifnezerr_strict(rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END] >= rdwr_data->m_ctx->m_id)
		return ACLEXPR_CARVE_NO;

	ae2f_ifnezerr_strict(rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1] >= rdwr_data->m_ctx->m_id)
		return ACLEXPR_CARVE_NO;

	{
		aclspv_id_t TY_RES = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
		TY_RES = s_ty_cmp_result(TY_RES, rdwr_data->m_ctx);

		ae2f_ifezerr(aclty_mk_default(ACLSPV_ID_BOOL, rdwr_data->m_ctx))
			return ACLEXPR_CARVE_NO;

		rdwr_prv_extra->m_type_original = TY_RES;

		ae2f_ifezerr(*rdwr_prv_idval = aclcur_cfg_op2(
					rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESID]
					, (enum SpvOp_)rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE]
					, TY_RES
					, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END]
					, rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + 1]
						, rdwr_data->m_ctx))
			return ACLEXPR_CARVE_NO;
	}

	return ACLEXPR_CARVE_OK;
}

#undef	CHECK
#undef	OPITER

