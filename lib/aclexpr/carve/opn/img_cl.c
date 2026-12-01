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

#include "./img_cl.h"

#include <aclctx/err.h>
#include <aclctx/capability.h>

#include <aclcfg/ocl.h>

#include <aclcur/opX.h>

#include <aclty.h>

/** the fixed value-operand count of one OpenCL image instruction. */
static aclspv_wrd_t s_img_cl_fixed(const enum SpvOp_ c_op) {
	switch((unsigned)c_op) {
		case (unsigned)SpvOpImageRead:		return 2;
		case (unsigned)SpvOpImageWrite:		return 3;
		case (unsigned)SpvOpSampledImage:	return 2;
		case (unsigned)SpvOpImageSampleExplicitLod: return 2;
		case (unsigned)SpvOpImageQuerySizeLod: return 2;
		default:					return 1;
	}
}

/** one OpenCL image instruction.  The image type is `ACLTY_IMG_CL`, whose
 * Sampled operand is 0 and whose access qualifier says whether the operation
 * is allowed. */
aclspv_bool_t aclexpr_carve_opn_img_cl(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + __ACLSPV_MAX_OPRND),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, __ACLSPV_MAX_OPRND + 1),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const h_aclspv_ctx_t	CTX = rdwr_data->m_ctx;
	const enum SpvOp_	OP
		= (enum SpvOp_)rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_SPECCONSTANTOP];
	const aclty_id_t	TY_RES
		= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclty_id_t	TY0
		= rdwr_lst_extra[0].m_type_original;
	const aclspv_wrd_t	NUM
		= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_NUMOPRND];
	const aclspv_wrd_t	N_FIXED = s_img_cl_fixed(OP);
	const aclspv_wrd_t	MASK = rdwr_lst_extra[NUM].m_literal.m_wrd;
	const aclty_t* ae2f_restrict	p_img;
	aclspv_id_t		OUT[4];
	unsigned char		IS_VAL[4];
	aclspv_wrd_t		n_out = 0;
	aclspv_wrd_t		i;
	aclspv_id_t		ID;

	if(OP != SpvOpImage && OP != SpvOpImageSampleExplicitLod) {
		p_img = aclty_find(TY0, CTX);

		unless(p_img && p_img->m_class == ACLTY_IMG_CL) {
			err_puts("[carve::opn::img_cl] the first operand is not an OpenCL image");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}
	}

	switch((unsigned)OP) {
		case (unsigned)SpvOpImageRead:
			if(p_img->m_info.m_img_cl.m_access != 0
					&& p_img->m_info.m_img_cl.m_access != 2) {
				err_puts("[carve::opn::img_cl] OpImageRead needs read or read-write access");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
				return ACLEXPR_CARVE_NO;
			}

			unless(TY_RES
					&& aclty_get_veccfg(TY_RES, CTX).m_num == 4) {
				err_puts("[carve::opn::img_cl] OpImageRead returns a 4-component vector");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
				return ACLEXPR_CARVE_NO;
			}

			break;

		case (unsigned)SpvOpImageWrite:
			if(p_img->m_info.m_img_cl.m_access != 1
					&& p_img->m_info.m_img_cl.m_access != 2) {
				err_puts("[carve::opn::img_cl] OpImageWrite needs write or read-write access");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
				return ACLEXPR_CARVE_NO;
			}

			if(TY_RES) {
				err_puts("[carve::opn::img_cl] OpImageWrite has no result type");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
				return ACLEXPR_CARVE_NO;
			}

			unless(aclty_get_veccfg(
						rdwr_lst_extra[2].m_type_original
						, CTX).m_num == 4) {
				err_puts("[carve::opn::img_cl] OpImageWrite takes a 4-component texel");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
				return ACLEXPR_CARVE_NO;
			}

			break;

		case (unsigned)SpvOpImage:
			{
				const aclty_t* ae2f_restrict p_si
					= aclty_find(TY0, CTX);
				const aclty_t* ae2f_restrict p_res
					= aclty_find(TY_RES, CTX);

				unless(p_si && p_si->m_class == ACLTY_SAMPLED_IMG) {
					err_puts("[carve::opn::img_cl] OpImage needs a sampled image");
					_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
					return ACLEXPR_CARVE_NO;
				}

				unless(p_res && p_res->m_class == ACLTY_IMG_CL
						&& p_si->m_info.m_sampled_img.m_img == TY_RES) {
					err_puts("[carve::opn::img_cl] the image result does not match the sampled image");
					_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
					return ACLEXPR_CARVE_NO;
				}
			}

			break;

		case (unsigned)SpvOpSampledImage:
			{
				const aclty_t* ae2f_restrict p_res
					= aclty_find(TY_RES, CTX);
				const aclty_t* ae2f_restrict p_smp
					= aclty_find(rdwr_lst_extra[1].m_type_original, CTX);

				unless(p_smp && p_smp->m_class == ACLTY_SAMPLER) {
					err_puts("[carve::opn::img_cl] OpSampledImage needs a sampler");
					_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
					return ACLEXPR_CARVE_NO;
				}

				unless(p_res && p_res->m_class == ACLTY_SAMPLED_IMG
						&& p_res->m_info.m_sampled_img.m_img == TY0) {
					err_puts("[carve::opn::img_cl] the sampled-image result does not wrap the image");
					_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
					return ACLEXPR_CARVE_NO;
				}
			}

			break;

		case (unsigned)SpvOpImageSampleExplicitLod:
			{
				const aclty_t* ae2f_restrict p_si
					= aclty_find(TY0, CTX);
				const aclty_t* ae2f_restrict p_si_img;

				unless(p_si && p_si->m_class == ACLTY_SAMPLED_IMG) {
					err_puts("[carve::opn::img_cl] explicit sampling needs a sampled image");
					_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
					return ACLEXPR_CARVE_NO;
				}

				p_si_img = aclty_find(p_si->m_info.m_sampled_img.m_img, CTX);

				unless(p_si_img && p_si_img->m_class == ACLTY_IMG_CL) {
					err_puts("[carve::opn::img_cl] explicit sampling needs an OpenCL image");
					_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
					return ACLEXPR_CARVE_NO;
				}

				if(p_si_img->m_info.m_img_cl.m_access == 1) {
					err_puts("[carve::opn::img_cl] explicit sampling cannot read a write-only image");
					_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
					return ACLEXPR_CARVE_NO;
				}

				unless(TY_RES && aclty_get_veccfg(TY_RES, CTX).m_num == 4) {
					err_puts("[carve::opn::img_cl] explicit sampling returns a 4-component vector");
					_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
					return ACLEXPR_CARVE_NO;
				}
			}

			break;

		case (unsigned)SpvOpImageQuerySizeLod:
		case (unsigned)SpvOpImageQuerySize:
		case (unsigned)SpvOpImageQueryFormat:
		case (unsigned)SpvOpImageQueryOrder:
			/** OpenCL lets Kernel reach the query instructions without the
			 * ImageQuery capability; declaring it is an OpenCL error. */
			break;

		case (unsigned)SpvOpImageQueryLevels:
			if(!aclcfg_ocl_at_least(CTX, 2, 0)) {
				err_puts("[carve::opn::img_cl] OpImageQueryLevels needs OpenCL 2.0");
				_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
				return ACLEXPR_CARVE_NO;
			}

			break;

		default:
			err_puts("[carve::opn::img_cl] unknown OpenCL image instruction");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
	}

	/** fixed value operands first, then the ImageOperands mask (a literal),
	 * then the optional operands it introduced. */
	for(i = 0; i < N_FIXED; ++i) {
		OUT[n_out] = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + i];
		IS_VAL[n_out] = 1;
		++n_out;
	}

	if(N_FIXED < NUM) {
		OUT[n_out] = MASK;
		IS_VAL[n_out] = 0;
		++n_out;
	}

	for(i = N_FIXED; i < NUM; ++i) {
		OUT[n_out] = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + i];
		IS_VAL[n_out] = 1;
		++n_out;
	}

	ae2f_ifezerr(ID = aclcur_cfg_img(
				OP
				, OP == SpvOpImageWrite ? 0 : TY_RES
				, OUT
				, n_out
				, IS_VAL
				, CTX)) {
		err_puts("[carve::opn::img_cl] the image instruction failed");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	if(OP == SpvOpImageWrite) {
		/** a write has no result: hand back the texel's shape as a void
		 * expression, like the atomic store lane. */
		*rdwr_prv_idval = rdwr_lst_scale_buf[
			ACLEXPR_OPBINCFG_END + N_FIXED - 1u];
		*rdwr_prv_extra = rdwr_lst_extra[N_FIXED - 1u];
		rdwr_prv_extra->m_type_original = ACLSPV_ID_VOID;
		rdwr_prv_extra->m_mask_literal = ACLTRL_MASK_RT;
	} else {
		*rdwr_prv_idval = ID;
		*rdwr_prv_extra = rdwr_lst_extra[0];
		rdwr_prv_extra->m_type_original = TY_RES;
		rdwr_prv_extra->m_mask_literal = 0;
	}

	rdwr_prv_extra->m_state0
		|= (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_NOPURE;

	return ACLEXPR_CARVE_OK;
}
