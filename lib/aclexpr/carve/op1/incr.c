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

#include "./incr.h"

#include <aclty.h>
#include <aclval.h>
#include <aclcur/common.h>
#include <aclexpr/carve/ptr.h>
#include <aclexpr/curreg.h>
#include <aclconst/specop.h>

#include <aclutil/emitx.h>

#if	1

	aclspv_bool_t aclexpr_carve1_incr(
			struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
			aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
			aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
			aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 1),
			aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 1),
			acltrl_t			ae2fcc_arg_sarr_restrict(r_ltrl, 1)
			)  {
		const aclspv_id_t	REG = aclexpr_curreg_find(
				clang_getCanonicalCursor(clang_getCursorDefinition(rdwr_lst_extra->m_cursor))
				, rdwr_data->m_ctx
				);

		acltrl_t LTRL = {0, };
		aclspv_id_t	V;

		aclspv_wrd_t	O = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_OPCODE];

		rdwr_prv_extra->m_state0 |= (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_NOPURE;

		ae2f_ifnezerr_strict(!REG) {
			err_puts("[carve1::incr] no register for the lvalue.");
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}

		/** `++p` / `--p` on a pointer is pointer arithmetic: a fatal error in
		 * the logical addressing model. */
		if(aclexpr_ptr_arith_fatal(rdwr_lst_extra->m_type_original, rdwr_data->m_ctx)) {
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}

		/** `++p` | `--p` on a POINTER: a step by ONE element, which only a
		 * physical model defines (the logical one refused above). */
		{
			const aclty_t* ae2f_restrict p_ty
				= aclty_find(rdwr_lst_extra->m_type_original, rdwr_data->m_ctx);

			if(p_ty && p_ty->m_class == ACLTY_PTR) {
				aclspv_id_t		ONE;
				aclspv_id_t		TY_I32;
				aclspv_id_t		P;

				ae2f_ifezerr(TY_I32 = aclty_mk_default(ACLSPV_ID_I32
							, rdwr_data->m_ctx))
					return ACLEXPR_CARVE_NO;

				ae2f_ifezerr(ONE = aclutil_mk_constant_val_id(1u
							, rdwr_data->m_ctx))
					return ACLEXPR_CARVE_NO;

				switch(O) {
					case ACLEXPR_OP1_PREINC:
					case ACLEXPR_OP1_POSTINC:
						break;

					case ACLEXPR_OP1_PREDEC:
					case ACLEXPR_OP1_POSTDEC:
						ae2f_ifezerr(ONE = aclcur_cfg_op1(
									0, SpvOpSNegate, TY_I32, ONE
									, rdwr_data->m_ctx))
							return ACLEXPR_CARVE_NO;
						break;

					default:
						return ACLEXPR_CARVE_NO;
				}

				ae2f_ifezerr(V = aclcur_load_reg(REG, rdwr_data->m_ctx, &LTRL)) {
					err_puts("[carve1::incr] reading the lvalue has been failed.");
					return ACLEXPR_CARVE_NO;
				}

				ae2f_ifezerr(P = aclcur_cfg_op2(
							0
							, SpvOpPtrAccessChain
							, rdwr_lst_extra->m_type_original
							, V
							, ONE
							, rdwr_data->m_ctx))
					return ACLEXPR_CARVE_NO;

				*rdwr_prv_extra = *rdwr_lst_extra;
				rdwr_prv_extra->m_mask_literal = ACLTRL_MASK_RT;

				switch(O) {
					case ACLEXPR_OP1_PREINC:
					case ACLEXPR_OP1_PREDEC:
						*rdwr_prv_idval = P;
						break;

					default:
						*rdwr_prv_idval = V;
						break;
				}

				ae2f_ifezerr(aclcur_store_reg(REG, P, rdwr_data->m_ctx))
					return ACLEXPR_CARVE_NO;

				return ACLEXPR_CARVE_OK;
			}
		}

		/** `++` | `--` need an INTEGER SCALAR l-value: c has no increment for
		 * a float, and none for a VECTOR either — `++v` and `++a[i]` on a
		 * vector are both rejected by the frontend. the increment lane is the
		 * place that would otherwise accept them, so the rule lives here and
		 * is reported rather than trusted. */
		{
			const aclspv_id_t TY_V
				= rdwr_lst_extra->m_type_original;

			if(!aclty_is_sclr(TY_V) || !aclty_is_sclr_int(TY_V)) {
				err_puts("[carve1::incr] `++` | `--` take an integer SCALAR: "
						"a float has no increment, and neither has a vector");
				_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
				return ACLEXPR_CARVE_NO;
			}
		}

		*rdwr_prv_extra = *rdwr_lst_extra;

		ae2f_ifezerr(V = aclcur_load_reg(REG, rdwr_data->m_ctx, &LTRL)) {
			err_puts("[carve1::incr] reading the lvalue has been failed.");
			return ACLEXPR_CARVE_NO;
		}

		if(rdwr_lst_extra->m_mask_literal & (aclspv_wrd_t)ACLTRL_LTRL) {
			switch(O) {
				case ACLEXPR_OP1_PREDEC:
					r_ltrl->m_api_uintmax = LTRL.m_api_uintmax - 1;
					break;
				case ACLEXPR_OP1_PREINC:
					r_ltrl->m_api_uintmax = LTRL.m_api_uintmax + 1;
					break;
				case ACLEXPR_OP1_POSTDEC:
					r_ltrl->m_api_uintmax = LTRL.m_api_uintmax--;
					break;
				case ACLEXPR_OP1_POSTINC:
					r_ltrl->m_api_uintmax = LTRL.m_api_uintmax++;
					break;
				default:
					ae2f_unreachable();
			}

			ae2f_ifezerr(*rdwr_prv_idval = aclval_cfg_by_enum(
						LTRL.m_api_uintmax, rdwr_data->m_ctx
						, (enum ACLSPV_ID_)rdwr_lst_extra->m_type_original
						)) { 
				err_puts("[carve1::incr] getting value from cursor has been failed.");
				return ACLEXPR_CARVE_NO;
			}

			ae2f_ifezerr(aclcur_store_reg(
						REG, *rdwr_prv_idval, rdwr_data->m_ctx)) {
				err_puts("[carve1::incr] storing the incremented value has been failed.");
				return ACLEXPR_CARVE_NO;
			}

			return ACLEXPR_CARVE_OK;
		} else {
			const aclspv_wrd_t	LM = rdwr_lst_extra->m_mask_literal;
			aclspv_wrd_t		RO;

			const struct aclutil_cxtp_veccfg_t VCFG = aclty_get_veccfg(
					rdwr_lst_extra->m_type_original
					, rdwr_data->m_ctx);

			const aclspv_id_t	ONE = aclval_cfg_by_enum(
					1u, rdwr_data->m_ctx
					, (enum ACLSPV_ID_)VCFG.m_ty_elm
					);
			aclspv_id_t	VP = rdwr_data->m_ctx->m_id++;
			aclspv_id_t	ONE_CASTED;

			switch(O) {
				case ACLEXPR_OP1_PREINC:
				case ACLEXPR_OP1_POSTINC:
					RO = SpvOpIAdd;
					break;

				case ACLEXPR_OP1_POSTDEC:
				case ACLEXPR_OP1_PREDEC:
					RO = SpvOpISub;
					break;

				default:
					return ACLEXPR_CARVE_NO;
			}

			switch(aclexpr_arithmetic_cast_non_literal(
						ONE, VCFG.m_ty_elm, LM
						, &ONE_CASTED, rdwr_lst_extra->m_type_original
						, rdwr_data->m_ctx)) {
				default:
				case ACLEXPR_RET_NOT_THE_CASE:
				case ACLEXPR_RET_FAILURE:
				case ACLEXPR_RET_SUCCESS_LITERAL:
					return ACLEXPR_CARVE_NO;

				case ACLEXPR_RET_SUCCESS:
					rdwr_prv_extra->m_mask_literal &= ACLTRL_RT;
					ae2f_ifezerr(VP = aclcur_cfg_op2(
								VP, (enum SpvOp_)RO
								, rdwr_lst_extra->m_type_original
								, V, ONE_CASTED
								, rdwr_data->m_ctx))
						return ACLEXPR_CARVE_NO;
					break;

				case ACLEXPR_RET_SUCCESS_CONSTANT:
					{
						aclspv_wrd_t B[6]; 

						B[0] = aclspv_opcode_to_wrd(SpvOpSpecConstantOp, 5);
						B[1] = rdwr_lst_extra->m_type_original;
						B[2] = VP;
						B[3] = RO;
						B[4] = V;
						B[5] = ONE_CASTED;

						rdwr_prv_extra->m_mask_literal &= ACLTRL_CONST;

						ae2f_ifezerr(aclconst_specop(
									B
									, sizeof(B) / sizeof(B[0])
									, rdwr_data->m_ctx))
							return ACLEXPR_CARVE_NO;
					}
					break;
			}

			switch(O) {
				case ACLEXPR_OP1_PREINC:
				case ACLEXPR_OP1_PREDEC:
					*rdwr_prv_idval = VP;
					break;

				case ACLEXPR_OP1_POSTDEC:
				case ACLEXPR_OP1_POSTINC:
					*rdwr_prv_idval = V;
					break;
				default:
					return ACLEXPR_CARVE_NO;
			}

			ae2f_ifezerr(aclcur_store_reg(
						REG, VP, rdwr_data->m_ctx))
				return ACLEXPR_CARVE_NO;

			return ACLEXPR_CARVE_OK;
		}
	}

#endif
