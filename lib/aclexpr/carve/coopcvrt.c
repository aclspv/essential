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

#include "./coopcvrt.h"
#include "./cooprule.h"

#include <aclexpr.h>
#include <aclexpr/carve/api.h>

#include <aclty.h>
#include <aclty/simd/cls.h>
#include <aclcur/common.h>
#include <aclcur/op.h>

#include <aclutil/capability.h>
#include <aclutil/extension.h>
#include <aclutil/emitx.h>

#include <util/log.h>

/** the use values the extension names. */
enum {
	S_USE_A		= 0,
	S_USE_B		= 1,
	S_USE_ACC	= 2
};

static aclspv_wrd_t s_convert_op(
		const aclspv_id_t		c_src_comp,
		const aclspv_id_t		c_dst_comp,
		const h_aclspv_ctx_t		h_ctx
		);

/** 1 when both components are integers of ONE bit width. that is the width
 * `OpBitcast` renames, and the one the extension relaxes a use conversion
 * over. signedness is not asked here: the caller decides what it may move. */
static aclspv_bool_t s_comp_width_ok(
		const aclspv_id_t		c_a,
		const aclspv_id_t		c_b,
		const h_aclspv_ctx_t		h_ctx
		) {
	return (aclspv_bool_t)(aclty_is_simd_int(c_a, h_ctx)
			&& aclty_is_simd_int(c_b, h_ctx)
			&& aclty_get_simd_sclr_width(c_a, h_ctx)
				== aclty_get_simd_sclr_width(c_b, h_ctx));
}

/** 1 when the two component ids name ONE value type: the same id, or two
 * integer types of one width and one signedness — the spelling may take a
 * different path through the type layer and still mean the same value. */
static aclspv_bool_t s_comp_same(
		const aclspv_id_t		c_a,
		const aclspv_id_t		c_b,
		const h_aclspv_ctx_t		h_ctx
		) {
	if(c_a == c_b)
		return 1;

	return (aclspv_bool_t)(s_comp_width_ok(c_a, c_b, h_ctx)
			&& aclty_is_simd_uint(c_a, h_ctx)
				== aclty_is_simd_uint(c_b, h_ctx));
}

/** 1 when the two components are interchangeable for a use conversion: equal,
 * or — when the caller allows it — integer types differing only in
 * signedness. */
static aclspv_bool_t s_comp_ok(
		const aclspv_id_t		c_a,
		const aclspv_id_t		c_b,
		const aclcoop_cvrt_comp_t	c_component,
		const h_aclspv_ctx_t		h_ctx
		) {
	if(c_a == c_b)
		return 1;

	switch(c_component) {
		case ACLCOOP_CVRT_SAME:
			return 0;

		case ACLCOOP_CVRT_SIGNEDNESS:
			return s_comp_width_ok(c_a, c_b, h_ctx);

		case ACLCOOP_CVRT_CONVERT:
			/** whatever the instruction can carry; the opcode decides and a
			 * 0 answer refuses it. */
			return (aclspv_bool_t)(0 != s_convert_op(c_a, c_b, h_ctx));

		default:
			return 0;
	}
}

/** the opcode a component conversion names, or 0. */
static aclspv_wrd_t s_convert_op(
		const aclspv_id_t		c_src_comp,
		const aclspv_id_t		c_dst_comp,
		const h_aclspv_ctx_t		h_ctx
		) {
	const aclspv_bool_t SRC_FLT = aclty_is_simd_flt(c_src_comp, h_ctx);
	const aclspv_bool_t DST_FLT = aclty_is_simd_flt(c_dst_comp, h_ctx);

	if(SRC_FLT && DST_FLT)
		return (aclspv_wrd_t)SpvOpFConvert;

	/** across the kinds: the four `OpConvert*To*` name the direction, and
	 * their operand is the SOURCE's signedness. */
	if(SRC_FLT && !DST_FLT) {
		unless(aclty_is_simd_int(c_dst_comp, h_ctx))
			return 0;

		return (aclspv_wrd_t)(aclty_is_simd_uint(c_dst_comp, h_ctx)
				? SpvOpConvertFToU
				: SpvOpConvertFToS);
	}

	if(!SRC_FLT && DST_FLT) {
		unless(aclty_is_simd_int(c_src_comp, h_ctx))
			return 0;

		return (aclspv_wrd_t)(aclty_is_simd_uint(c_src_comp, h_ctx)
				? SpvOpConvertUToF
				: SpvOpConvertSToF);
	}

	unless(aclty_is_simd_int(c_src_comp, h_ctx)
			&& aclty_is_simd_int(c_dst_comp, h_ctx))
		return 0;

	/** a bit width change is what `OpSConvert` | `OpUConvert` carry; ONE width
	 * makes it a signedness change alone, which renames the very same bits and
	 * is `OpBitcast`. */
	if(s_comp_width_ok(c_src_comp, c_dst_comp, h_ctx))
		return (aclspv_wrd_t)SpvOpBitcast;

	return (aclspv_wrd_t)(aclty_is_simd_uint(c_dst_comp, h_ctx)
			? SpvOpUConvert
			: SpvOpSConvert);
}

aclspv_bool_t aclexpr_carve_coop_cvrtuse(
		aclspv_id_t		c_src_ty,
		aclspv_id_t		c_dst_ty,
		aclspv_id_t		c_src,
		aclspv_bool_t		c_transpose,
		aclcoop_cvrt_comp_t	c_component,
		aclspv_bool_t		c_component_op,
		aclspv_id_t* ae2f_restrict	r_id,
		h_aclspv_ctx_t		h_ctx
		) {
	const aclty_t* const ae2f_restrict P_S = aclty_find(c_src_ty, h_ctx);
	const aclty_t* const ae2f_restrict P_D = aclty_find(c_dst_ty, h_ctx);
	const aclspv_wrd_t			USE_S = P_S ? P_S->m_info.m_mat.m_coop_use : 0;
	const aclspv_wrd_t			USE_D = P_D ? P_D->m_info.m_mat.m_coop_use : 0;
	aclspv_bool_t				USE_KNOWN;
	aclspv_wrd_t				OP = SpvOpCooperativeMatrixConvertUseEXT;
	aclspv_id_t				ID;

	unless(P_S && P_S->m_class == ACLTY_MAT && P_S->m_info.m_mat.m_coop) {
		err_puts("[carve::coopcvrt] the operand is not a cooperative matrix");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	unless(P_D && P_D->m_class == ACLTY_MAT && P_D->m_info.m_mat.m_coop) {
		err_puts("[carve::coopcvrt] the declared result is not a cooperative matrix");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	unless(c_src) {
		err_puts("[carve::coopcvrt] no operand value");
		return ACLEXPR_CARVE_NO;
	}

	/** the component: the same one, or — where the surface allows it — an
	 * integer differing only in signedness. */
	unless(s_comp_ok(
				P_D->m_info.m_mat.m_type
				, P_S->m_info.m_mat.m_type
				, c_component
				, h_ctx)) {
		err_puts("[carve::coopcvrt] the component types are not interchangeable");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	/** the scope: a specialization constant settles it only against itself,
	 * see `cooprule.h`. */
	unless(aclcarve_coop_eq(
				P_D->m_info.m_mat.m_coop_scope_spec
				, P_D->m_info.m_mat.m_coop_scope
				, P_S->m_info.m_mat.m_coop_scope_spec
				, P_S->m_info.m_mat.m_coop_scope
				, "scopes", h_ctx))
		return ACLEXPR_CARVE_NO;

	/** the SHAPE does not depend on the use: it is decided here either way. */
	unless(c_transpose
			? (P_D->m_info.m_mat.m_num_rows == P_S->m_info.m_mat.m_num_cols
				&& P_D->m_info.m_mat.m_num_cols == P_S->m_info.m_mat.m_num_rows)
			: (P_D->m_info.m_mat.m_num_rows == P_S->m_info.m_mat.m_num_rows
				&& P_D->m_info.m_mat.m_num_cols == P_S->m_info.m_mat.m_num_cols)) {
		err_puts(c_transpose
				? "[carve::coopcvrt] a transposing conversion mirrors the shape"
				: "[carve::coopcvrt] the shapes differ");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
		return ACLEXPR_CARVE_NO;
	}

	/** the INSTRUCTION first: what changes decides it.
	 *
	 *  - the component is the same one: only the USE changes, and
	 *    `OpCooperativeMatrixConvertUseEXT` is the instruction for it;
	 *  - the component moves: the conversion instruction names the pair — and a
	 *    signedness change of ONE width is `OpBitcast`, which
	 *    `SPV_EXT_cooperative_matrix_maintenance1` does NOT relax. */
	if(c_component_op
			&& !s_comp_same(
				P_S->m_info.m_mat.m_type
				, P_D->m_info.m_mat.m_type
				, h_ctx)) {
		ae2f_ifezerr(OP = s_convert_op(
					P_S->m_info.m_mat.m_type
					, P_D->m_info.m_mat.m_type
					, h_ctx)) {
			err_puts("[carve::coopcvrt] no conversion instruction names this "
					"component pair");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}
	}

	if(OP == (aclspv_wrd_t)SpvOpBitcast) {
		/** it renames the same bits: the use has to be the very same one, and
		 * no transpose may ride along. */
		unless(!c_transpose) {
			err_puts("[carve::coopcvrt] a signedness-only conversion cannot "
					"transpose");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			return ACLEXPR_CARVE_NO;
		}

		unless(aclcarve_coop_eq(
					P_D->m_info.m_mat.m_coop_use_spec
					, USE_D
					, P_S->m_info.m_mat.m_coop_use_spec
					, USE_S
					, "uses", h_ctx)) {
			/** the rule only compares: it names nothing when the two sides
			 * are literals, so the refusal is spelled out here. */
			if(aclcarve_coop_both_known(
						P_D->m_info.m_mat.m_coop_use_spec
						, P_S->m_info.m_mat.m_coop_use_spec)) {
				err_puts("[carve::coopcvrt] a signedness-only conversion "
						"keeps the use: OpBitcast is not one of the "
						"conversions the extension relaxes");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
			}

			return ACLEXPR_CARVE_NO;
		}
	}
	else {
		USE_KNOWN = aclcarve_coop_both_known(
				P_D->m_info.m_mat.m_coop_use_spec
				, P_S->m_info.m_mat.m_coop_use_spec);

		if(USE_KNOWN) {
			/** the direction: an accumulator converts into A or B, the reverse too. */
			if(USE_S == S_USE_ACC) {
				unless(USE_D == S_USE_A || USE_D == S_USE_B) {
					err_puts("[carve::coopcvrt] an accumulator converts into A or B");
					_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
					return ACLEXPR_CARVE_NO;
				}
			}
			else unless(USE_D == S_USE_ACC) {
				err_puts("[carve::coopcvrt] A | B converts into an accumulator");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
				return ACLEXPR_CARVE_NO;
			}

			/** a mirroring conversion takes an accumulator and produces A or B. */
			if(c_transpose) {
				unless(USE_D == S_USE_A || USE_D == S_USE_B) {
					err_puts("[carve::coopcvrt] a transposing conversion results in A or B");
					_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
					return ACLEXPR_CARVE_NO;
				}

				unless(USE_S == S_USE_ACC) {
					err_puts("[carve::coopcvrt] a transposing conversion takes an accumulator");
					_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED_CARVE);
					return ACLEXPR_CARVE_NO;
				}
			}
		}
		else {
			/** unproven values: the pair has to name different constants, and
			 * whether they specialize to the required direction is the caller's to
			 * keep. */
			unless(aclcarve_coop_ne(
						P_D->m_info.m_mat.m_coop_use_spec, USE_D
						, P_S->m_info.m_mat.m_coop_use_spec, USE_S
						, "uses", h_ctx))
				return ACLEXPR_CARVE_NO;
		}
	}

	/** never folded: the same operand converts twice, once decorated. */
	ae2f_ifezerr(ID = aclcur_cfg_op1n(
				0
				, (enum SpvOp_)OP
				, c_dst_ty
				, c_src
				, h_ctx)) {
		err_puts("[carve::coopcvrt] the conversion could not be emitted");
		return ACLEXPR_CARVE_NO;
	}

	ae2f_ifezerr(aclutil_add_capability_by_flag(
				h_ctx, SpvCapabilityCooperativeMatrixConversionsEXT))
		return ACLEXPR_CARVE_NO;

	ae2f_ifezerr(aclutil_add_extension_by_flag(
				h_ctx, "SPV_EXT_cooperative_matrix_maintenance1"))
		return ACLEXPR_CARVE_NO;

	/** the extension decorates the INSTRUCTION: its result id carries the
	 * transpose flag. */
	if(c_transpose) {
		ae2f_ifezerr(h_ctx->m_count.m_decorate = aclutil_emitx_3(
					&h_ctx->m_section.m_decorate
					, h_ctx->m_count.m_decorate
					, SpvOpDecorate
					, ID
					, SpvDecorationCooperativeMatrixTransposeEXT))
			return ACLEXPR_CARVE_NO;
	}

	*r_id = ID;
	return ACLEXPR_CARVE_OK;
}
