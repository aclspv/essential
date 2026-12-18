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
 * See the LICENSE file for the full license text, including LLVM Exceptions.
 */

#include "./group.h"

#include <aclctx/err.h>
#include <aclctx/vendor.h>
#include <aclexpr/carve/util.h>

#include <aclcur/common.h>
#include <aclcur/opX.h>

#include <aclval.h>
#include <aclval/nil.h>
#include <aclty.h>

#include <aclctx/capability.h>
#include <aclctx/extension.h>

#include <aclcfg/ocl.h>
#include <acldiag/loc.h>

#include <util/log.h>

/** the non-uniform capabilities all list `GroupNonUniform` as a prerequisite,
 * so declaring one without it is a module a validator rejects. */
static aclspv_bool_t s_group_nu_cap(
		const enum SpvCapability_	c_sub,
		CXCursor			c_cur,
		h_aclspv_ctx_t			h_ctx
		) {
	ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(h_ctx, c_sub, c_cur))
		return 1;

	ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
				h_ctx, SpvCapabilityGroupNonUniform, c_cur))
		return 1;

	return 0;
}

/** add the KHR|EXT extension and capability a group instruction needs.
 *
 * KHR and EXT capabilities are added IMPLICITLY, together with the extension
 * that defines them: the instruction the caller wrote names the feature, so
 * the module already depends on it. a later `EXPLICIT_EXTENSION` /
 * `EXPLICIT_CAPABILITY` context flag still turns that into a rejection.
 *
 * @return 0 on success.
 * */
static aclspv_bool_t s_group_khr_cap(
		const char*			c_ext,
		const enum SpvCapability_	c_cap,
		CXCursor			c_cur,
		h_aclspv_ctx_t			h_ctx
		) {
	ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(h_ctx, c_ext, c_cur))
		return 1;

	ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(h_ctx, c_cap, c_cur))
		return 1;

	return 0;
}

/** add the extension and capability the PARTITIONED subgroup family needs.
 *
 * that family has two extension spellings for one thing:
 * `SPV_NV_shader_subgroup_partitioned` is the NVIDIA one and
 * `SPV_EXT_shader_subgroup_partitioned` the ratified one. they define the SAME
 * instruction (5296) and the SAME capability (5297) — the headers name the
 * enumerants `...EXT` and keep the NV names as aliases — so
 * `OpGroupNonUniformPartitionNV` is not a second instruction to lower.
 *
 * the NV spelling is a VENDOR name, so it is honoured only when the build opted
 * into it. a caller who declared it has already met the requirement, and that
 * name is left alone: only the capability is added, and it is the same number
 * either way.
 *
 * @return 0 on success. */
static aclspv_bool_t s_group_partitioned_ext(CXCursor c_cur, h_aclspv_ctx_t h_ctx) {
#if	__ACLSPV_SUPPORT_NV
	/** the NV spelling counts only when the lane is built in AND this context
	 * opted into it; otherwise the requirement is met the ordinary way. */
	if(aclctx_vendor_is_on(h_ctx
						, (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_NV)
			&& aclspv_chck_extension_from_ctx(
				h_ctx, "SPV_NV_shader_subgroup_partitioned")) {
		ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
					h_ctx
					, SpvCapabilityGroupNonUniformPartitionedEXT
					, c_cur))
			return 1;

		return 0;
	}
#endif

	return s_group_khr_cap(
			"SPV_EXT_shader_subgroup_partitioned"
			, SpvCapabilityGroupNonUniformPartitionedEXT
			, c_cur, h_ctx);
}

#if	__ACLSPV_SUPPORT_AMD
/** require the AMD vendor extension and its capability.
 *
 * a VENDOR capability is NEVER added implicitly: the caller owns the vendor
 * extension and declares it, and a missing one is a hard rejection. the check
 * is by name / id, so the caller must have declared both before the build.
 *
 * @return 0 on success.
 * */
static aclspv_bool_t s_group_amd_cap(CXCursor c_cur, h_aclspv_ctx_t h_ctx) {
	if(aclctx_vendor_require_cursor(h_ctx
						, (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_AMD
						, c_cur))
		return 1;

	unless(aclspv_chck_extension_from_ctx(h_ctx, "SPV_AMD_shader_ballot")) {
		const char MSG[] =
			"[carve::opn::group] the AMD non-uniform group extension "
			"SPV_AMD_shader_ballot was not declared by the caller";

		acldiag_config_cursor(h_ctx, c_cur, ACLSPV_DIAG_CODE_NOIMPL_EXTENSION
				, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
		return 1;
	}

	unless(aclspv_chck_capability_from_ctx(h_ctx, SpvCapabilityGroups)) {
		const char MSG[] =
			"[carve::opn::group] the Groups capability was not "
			"declared by the caller";

		acldiag_config_cursor(h_ctx, c_cur, ACLSPV_DIAG_CODE_NOIMPL_CAPABILITY
				, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
		return 1;
	}

	/** the `Reduce` enumerant of the `Operation` operand is enabled by
	 * `Kernel` or by one of the shader non-uniform capabilities, and this lane
	 * adds none of them: without one the module would be refused by a
	 * validator, so it is refused here. */
	unless(aclspv_chck_capability_from_ctx(h_ctx, SpvCapabilityKernel)
			|| aclspv_chck_capability_from_ctx(
				h_ctx, SpvCapabilityGroupNonUniformArithmetic)
			|| aclspv_chck_capability_from_ctx(
				h_ctx, SpvCapabilityGroupNonUniformBallot)) {
		{
			const char MSG[] =
				"[carve::opn::group] the AMD forms need the Operation "
				"operand's capability declared too: Kernel, "
				"GroupNonUniformArithmetic or GroupNonUniformBallot";

			acldiag_config_cursor(h_ctx, c_cur, ACLSPV_DIAG_CODE_NOIMPL_CAPABILITY
					, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
		}
		return 1;
	}

	return 0;
}
#endif

#if	__ACLSPV_SUPPORT_INTEL
/** require the INTEL vendor subgroup shuffle extension and capability.
 *
 * a VENDOR capability is NEVER added implicitly: the caller owns the vendor
 * extension and declares it, and a missing one is a hard rejection. the check
 * is by name / id, so the caller must have declared both before the build.
 *
 * @return 0 on success.
 * */
static aclspv_bool_t s_group_intel_cap(CXCursor c_cur, h_aclspv_ctx_t h_ctx) {
	if(aclctx_vendor_require_cursor(h_ctx
						, (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_INTEL
						, c_cur))
		return 1;

	unless(aclspv_chck_extension_from_ctx(h_ctx, "SPV_INTEL_subgroups")) {
		const char MSG[] =
			"[carve::opn::group] the Intel subgroup shuffle extension "
			"SPV_INTEL_subgroups was not declared by the caller";

		acldiag_config_cursor(h_ctx, c_cur, ACLSPV_DIAG_CODE_NOIMPL_EXTENSION
				, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
		return 1;
	}

	unless(aclspv_chck_capability_from_ctx(
				h_ctx, SpvCapabilitySubgroupShuffleINTEL)) {
		const char MSG[] =
			"[carve::opn::group] the Intel subgroup shuffle capability "
			"SubgroupShuffleINTEL was not declared by the caller";

		acldiag_config_cursor(h_ctx, c_cur, ACLSPV_DIAG_CODE_NOIMPL_CAPABILITY
				, MSG, (aclspv_wrd_t)(sizeof(MSG) - 1u));
		return 1;
	}

	return 0;
}
#endif

/** add whatever capability and extension the instruction needs.
 *
 * @param[out] r_needs13 whether the instruction needs spir-v 1.3. the answer
 *   belongs HERE rather than to a separate opcode test: it is exactly "this
 *   instruction is one of the non-uniform family", which is what this switch
 *   already knows. deciding it from the opcode NUMBER is wrong — the vendor
 *   instructions sit above `OpGroupNonUniformElect` and are `Groups`, 1.0.
 * @return 0 on success, nonzero on failure (h_ctx->m_err is set). */
static aclspv_bool_t s_group_caps(
		const enum SpvOp_	c_op,
		const aclspv_wrd_t	c_grp_op,
		const aclspv_bool_t	c_cluster,
		aclspv_bool_t* ae2f_restrict r_needs13,
		CXCursor		c_cur,
		h_aclspv_ctx_t		h_ctx
		) {
	/** `GroupNonUniform` is introduced in spir-v 1.3, so every instruction
	 * that needs it — or one of its subclasses, whose prerequisite it is —
	 * does. only the UNIFORM cases below clear this. */
	*r_needs13 = 1;

	/** the subject is a WORD, not the enum: `enum SpvOp_` names every
	 * instruction spir-v has, and -Wswitch-enum would demand all of them. */
	switch((aclspv_wrd_t)c_op) {
		/** the UNIFORM instructions are the `Groups` capability, which is
		 * core in spir-v 1.0: no extension defines it. */
		case (aclspv_wrd_t)SpvOpGroupAll:
		case (aclspv_wrd_t)SpvOpGroupAny:
		case (aclspv_wrd_t)SpvOpGroupBroadcast:
			*r_needs13 = 0;

			ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
						h_ctx, SpvCapabilityGroups, c_cur))
				return 1;

			return 0;

		/** the Kernel async copy and wait-events pair: `Kernel` only. */
		case (aclspv_wrd_t)SpvOpGroupAsyncCopy:
		case (aclspv_wrd_t)SpvOpGroupWaitEvents:
			*r_needs13 = 0;

			ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
						h_ctx, SpvCapabilityKernel, c_cur))
				return 1;

			return 0;

		/** the KHR uniform arithmetic: `GroupUniformArithmeticKHR` +
		 * `SPV_KHR_uniform_group_instructions`, added implicitly. its
		 * `Operation` operand still needs one of `Kernel`,
		 * `GroupNonUniformArithmetic` or `GroupNonUniformBallot` — the KHR
		 * capability alone does not enable the `GroupOperation` enumerants,
		 * so the shader route adds `GroupNonUniformArithmetic` (and with it
		 * `GroupNonUniform`, SPIR-V 1.3) exactly as the plain `OpGroupIAdd`
		 * form does. */
		case (aclspv_wrd_t)SpvOpGroupIMulKHR:
		case (aclspv_wrd_t)SpvOpGroupFMulKHR:
		case (aclspv_wrd_t)SpvOpGroupBitwiseAndKHR:
		case (aclspv_wrd_t)SpvOpGroupBitwiseOrKHR:
		case (aclspv_wrd_t)SpvOpGroupBitwiseXorKHR:
		case (aclspv_wrd_t)SpvOpGroupLogicalAndKHR:
		case (aclspv_wrd_t)SpvOpGroupLogicalOrKHR:
		case (aclspv_wrd_t)SpvOpGroupLogicalXorKHR:
			if(s_group_khr_cap(
						"SPV_KHR_uniform_group_instructions"
						, SpvCapabilityGroupUniformArithmeticKHR
						, c_cur, h_ctx))
				return 1;

			if(aclspv_chck_capability_from_ctx(h_ctx, SpvCapabilityKernel)) {
				*r_needs13 = 0;
				return 0;
			}

			return s_group_nu_cap(
					SpvCapabilityGroupNonUniformArithmetic, c_cur, h_ctx);

		/** the legacy KHR subgroup ballot family: no execution scope. */
		case (aclspv_wrd_t)SpvOpSubgroupBallotKHR:
		case (aclspv_wrd_t)SpvOpSubgroupFirstInvocationKHR:
		case (aclspv_wrd_t)SpvOpSubgroupReadInvocationKHR:
			*r_needs13 = 0;

			return s_group_khr_cap(
					"SPV_KHR_shader_ballot"
					, SpvCapabilitySubgroupBallotKHR
					, c_cur, h_ctx);

		/** the legacy KHR subgroup vote family: no execution scope. */
		case (aclspv_wrd_t)SpvOpSubgroupAllKHR:
		case (aclspv_wrd_t)SpvOpSubgroupAnyKHR:
		case (aclspv_wrd_t)SpvOpSubgroupAllEqualKHR:
			*r_needs13 = 0;

			return s_group_khr_cap(
					"SPV_KHR_subgroup_vote"
					, SpvCapabilitySubgroupVoteKHR
					, c_cur, h_ctx);

#if	__ACLSPV_SUPPORT_INTEL
		/** the INTEL vendor subgroup shuffle family: checked, never added. */
		case (aclspv_wrd_t)SpvOpSubgroupShuffleINTEL:
		case (aclspv_wrd_t)SpvOpSubgroupShuffleDownINTEL:
		case (aclspv_wrd_t)SpvOpSubgroupShuffleUpINTEL:
		case (aclspv_wrd_t)SpvOpSubgroupShuffleXorINTEL:
			*r_needs13 = 0;

			return s_group_intel_cap(c_cur, h_ctx);
#endif

		/** the uniform forms that carry a `GroupOperation` need one more: the
		 * `Reduce` enumerant is enabled by `Kernel` or one of the shader
		 * non-uniform arithmetic capabilities, never by `Groups` alone. */
		case (aclspv_wrd_t)SpvOpGroupIAdd:
		case (aclspv_wrd_t)SpvOpGroupFAdd:
		case (aclspv_wrd_t)SpvOpGroupFMin:
		case (aclspv_wrd_t)SpvOpGroupUMin:
		case (aclspv_wrd_t)SpvOpGroupSMin:
		case (aclspv_wrd_t)SpvOpGroupFMax:
		case (aclspv_wrd_t)SpvOpGroupUMax:
		case (aclspv_wrd_t)SpvOpGroupSMax:
			ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
						h_ctx, SpvCapabilityGroups, c_cur))
				return 1;

			/** `Kernel` is the opencl route and satisfies it on its own, and
			 * it is available from 1.0. a shader module takes the non-uniform
			 * capability instead, and that costs 1.3. */
			if(aclspv_chck_capability_from_ctx(h_ctx, SpvCapabilityKernel)) {
				*r_needs13 = 0;
				return 0;
			}

			return s_group_nu_cap(
					SpvCapabilityGroupNonUniformArithmetic, c_cur, h_ctx);

#if	__ACLSPV_SUPPORT_AMD
		case (aclspv_wrd_t)SpvOpGroupIAddNonUniformAMD:
		case (aclspv_wrd_t)SpvOpGroupFAddNonUniformAMD:
		case (aclspv_wrd_t)SpvOpGroupFMinNonUniformAMD:
		case (aclspv_wrd_t)SpvOpGroupUMinNonUniformAMD:
		case (aclspv_wrd_t)SpvOpGroupSMinNonUniformAMD:
		case (aclspv_wrd_t)SpvOpGroupFMaxNonUniformAMD:
		case (aclspv_wrd_t)SpvOpGroupUMaxNonUniformAMD:
		case (aclspv_wrd_t)SpvOpGroupSMaxNonUniformAMD:
			/** `Groups` for the instruction, and — because this lane adds
			 * NOTHING — the `Operation` operand's own requirement is the
			 * caller's as well. `Kernel` keeps the module at 1.0; the
			 * non-uniform route costs 1.3, exactly as it does for the
			 * non-vendor forms. */
			*r_needs13 = (aclspv_bool_t)!aclspv_chck_capability_from_ctx(
					h_ctx, SpvCapabilityKernel);

			return s_group_amd_cap(c_cur, h_ctx);
#endif

		case (aclspv_wrd_t)SpvOpGroupNonUniformElect:
			return s_group_nu_cap(
					SpvCapabilityGroupNonUniform, c_cur, h_ctx);

		case (aclspv_wrd_t)SpvOpGroupNonUniformAll:
		case (aclspv_wrd_t)SpvOpGroupNonUniformAny:
		case (aclspv_wrd_t)SpvOpGroupNonUniformAllEqual:
			return s_group_nu_cap(
					SpvCapabilityGroupNonUniformVote, c_cur, h_ctx);

		case (aclspv_wrd_t)SpvOpGroupNonUniformBroadcast:
		case (aclspv_wrd_t)SpvOpGroupNonUniformBroadcastFirst:
		case (aclspv_wrd_t)SpvOpGroupNonUniformBallot:
		case (aclspv_wrd_t)SpvOpGroupNonUniformInverseBallot:
		case (aclspv_wrd_t)SpvOpGroupNonUniformBallotBitExtract:
		case (aclspv_wrd_t)SpvOpGroupNonUniformBallotBitCount:
		case (aclspv_wrd_t)SpvOpGroupNonUniformBallotFindLSB:
		case (aclspv_wrd_t)SpvOpGroupNonUniformBallotFindMSB:
			return s_group_nu_cap(
					SpvCapabilityGroupNonUniformBallot, c_cur, h_ctx);

		case (aclspv_wrd_t)SpvOpGroupNonUniformShuffle:
		case (aclspv_wrd_t)SpvOpGroupNonUniformShuffleXor:
			return s_group_nu_cap(
					SpvCapabilityGroupNonUniformShuffle, c_cur, h_ctx);

		case (aclspv_wrd_t)SpvOpGroupNonUniformShuffleUp:
		case (aclspv_wrd_t)SpvOpGroupNonUniformShuffleDown:
			return s_group_nu_cap(
					SpvCapabilityGroupNonUniformShuffleRelative, c_cur, h_ctx);

		case (aclspv_wrd_t)SpvOpGroupNonUniformQuadBroadcast:
		case (aclspv_wrd_t)SpvOpGroupNonUniformQuadSwap:
			return s_group_nu_cap(
					SpvCapabilityGroupNonUniformQuad, c_cur, h_ctx);

		/** `SPV_KHR_quad_control`: the quad forms that carry no scope. the
		 * capability lists no non-uniform prerequisite of its own. */
		case (aclspv_wrd_t)SpvOpGroupNonUniformQuadAllKHR:
		case (aclspv_wrd_t)SpvOpGroupNonUniformQuadAnyKHR:
			return s_group_khr_cap(
					"SPV_KHR_quad_control"
					, SpvCapabilityQuadControlKHR
					, c_cur, h_ctx);

		/** `SPV_KHR_subgroup_rotate`. */
		case (aclspv_wrd_t)SpvOpGroupNonUniformRotateKHR:
			if(s_group_khr_cap(
						"SPV_KHR_subgroup_rotate"
						, SpvCapabilityGroupNonUniformRotateKHR
						, c_cur, h_ctx))
				return 1;

			/** a rotated CLUSTER is a clustered reduce's sibling. */
			if(c_cluster) {
				ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
							h_ctx
							, SpvCapabilityGroupNonUniformClustered
							, c_cur))
					return 1;
			}

			ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
						h_ctx, SpvCapabilityGroupNonUniform, c_cur))
				return 1;

			return 0;

		case (aclspv_wrd_t)SpvOpGroupNonUniformPartitionEXT:
			return s_group_partitioned_ext(c_cur, h_ctx);

		/** the arithmetic, bitwise and logical families. WHICH capability
		 * they need is decided by the operation they were given: a cluster
		 * size makes it a clustered reduction, and a partitioned operation
		 * makes it the partitioned extension — the same instruction serves
		 * all three. */
		default:
			break;
	}

	if(c_cluster) {
		return s_group_nu_cap(
				SpvCapabilityGroupNonUniformClustered, c_cur, h_ctx);
	}

	switch(c_grp_op) {
		case SpvGroupOperationPartitionedReduceEXT:
		case SpvGroupOperationPartitionedInclusiveScanEXT:
		case SpvGroupOperationPartitionedExclusiveScanEXT:
			return s_group_partitioned_ext(c_cur, h_ctx);

		default:
			return s_group_nu_cap(
					SpvCapabilityGroupNonUniformArithmetic, c_cur, h_ctx);
	}
}

/** 32-bit integer scalar, whichever signedness. */
static ae2f_ccpure aclspv_bool_t s_is_i32(const aclty_id_t c_ty) {
	return (aclspv_bool_t)(aclty_is_sclr_int(c_ty)
			&& aclty_get_sclr_width(c_ty) == 32);
}

/** the four-component 32-bit unsigned ballot mask. */
static ae2f_ccpure aclspv_bool_t s_is_ballot(
		const aclty_id_t	c_ty,
		h_aclspv_ctx_t		h_ctx
		) {
	const struct aclutil_cxtp_veccfg_t V = aclty_get_veccfg(c_ty, h_ctx);

	return (aclspv_bool_t)(V.m_num == 4u && V.m_ty_elm == ACLSPV_ID_U32);
}

/** an `OpTypeEvent`. */
static aclspv_bool_t s_is_event(
		const aclty_id_t	c_ty,
		h_aclspv_ctx_t		h_ctx
		) {
	const aclty_t* ae2f_restrict P = aclty_find(c_ty, h_ctx);

	return (aclspv_bool_t)(P && P->m_class == ACLTY_EVENT);
}

/** check one value operand against the kind its instruction declares.
 *
 * @return 0 on success.
 * */
static aclspv_bool_t s_group_val(
		const aclspv_wrd_t	c_kind,
		const aclty_id_t	c_ty,
		ae2f_unused const aclspv_wrd_t	c_idx,
		h_aclspv_ctx_t		h_ctx
		) {
	switch(c_kind) {
		case ACLEXPR_GROUP_VAL_ANY:
			return 0;

		/** a predicate: any scalar converts to a bool, so there is nothing
		 * to refuse here — the conversion below is the check. */
		case ACLEXPR_GROUP_VAL_SCOPE:
		case ACLEXPR_GROUP_VAL_BOOL:
			return 0;

		case ACLEXPR_GROUP_VAL_BALLOT:
			unless(s_is_ballot(c_ty, h_ctx)) {
				err_prefix();
				err_call((void), fprintf(stderr
							, "[carve::opn::group] operand %u is not a four-component 32-bit ballot\n"
							, (unsigned)c_idx));
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			return 0;

		/** an index, a delta, a mask, a direction or a cluster size is a
		 * 32-bit unsigned integer. the WIDTH is what cannot be converted
		 * away, so it is checked before the conversion to u32. */
		case ACLEXPR_GROUP_VAL_I32:
			unless(s_is_i32(c_ty)) {
				err_prefix();
				err_call((void), fprintf(stderr
							, "[carve::opn::group] operand %u is not a 32-bit integer\n"
							, (unsigned)c_idx));
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			return 0;

		case ACLEXPR_GROUP_VAL_EVENT:
			unless(s_is_event(c_ty, h_ctx)) {
				err_prefix();
				err_call((void), fprintf(stderr
							, "[carve::opn::group] operand %u is not an event\n"
							, (unsigned)c_idx));
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			return 0;

		default:
			err_puts("[carve::opn::group] unknown operand kind");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;
	}
}

/** check the declared result against the rule the instruction carries. */
static aclspv_bool_t s_group_result(
		const aclspv_wrd_t	c_res,
		const aclty_id_t	c_ty_res,
		const aclty_id_t	c_ty_val,
		h_aclspv_ctx_t		h_ctx
		) {
	switch(c_res) {
		case ACLEXPR_GROUP_RES_SAME:
			/** spir-v requires the result type to BE the operand's. */
			unless(c_ty_res && c_ty_res == c_ty_val) {
				err_puts("[carve::opn::group] the declared result is not the operand's type");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			return 0;

		case ACLEXPR_GROUP_RES_BOOL:
			unless(c_ty_res == ACLSPV_ID_BOOL) {
				err_puts("[carve::opn::group] the declared result is not a bool");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			return 0;

		case ACLEXPR_GROUP_RES_BALLOT:
			unless(s_is_ballot(c_ty_res, h_ctx)) {
				err_puts("[carve::opn::group] the declared result is not a four-component 32-bit ballot");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			return 0;

		case ACLEXPR_GROUP_RES_I32:
			unless(s_is_i32(c_ty_res)) {
				err_puts("[carve::opn::group] the declared result is not a 32-bit integer");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			return 0;

		case ACLEXPR_GROUP_RES_EVENT:
			unless(s_is_event(c_ty_res, h_ctx)) {
				err_puts("[carve::opn::group] the declared result is not an event");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			return 0;

		case ACLEXPR_GROUP_RES_NONE:
			return 0;

		default:
			err_puts("[carve::opn::group] unknown result rule");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;
	}
}

/** the `GroupOperation` word range check.
 *
 * the plain reductions are 0, 1 and 2, clustered is 3, and the partitioned
 * forms are 6, 7 and 8 — the numbering is SPIR-V's, so it is spelled here
 * rather than spelled out by the caller.
 *
 * @return 0 on success. */
static aclspv_bool_t s_group_op_word(
		const aclspv_wrd_t	c_grp_op,
		const aclspv_bool_t	c_cluster,
		const aclspv_bool_t	c_partitioned_ok,
		h_aclspv_ctx_t		h_ctx
		) {
	if(c_cluster) {
		unless(c_grp_op == (aclspv_wrd_t)SpvGroupOperationClusteredReduce) {
			err_puts("[carve::opn::group] a cluster size needs a clustered reduce");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;
		}

		return 0;
	}

	switch(c_grp_op) {
		case SpvGroupOperationReduce:
		case SpvGroupOperationInclusiveScan:
		case SpvGroupOperationExclusiveScan:
			return 0;

		case SpvGroupOperationPartitionedReduceEXT:
		case SpvGroupOperationPartitionedInclusiveScanEXT:
		case SpvGroupOperationPartitionedExclusiveScanEXT:
			unless(c_partitioned_ok) {
				err_puts("[carve::opn::group] this instruction has no partitioned form");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 1;
			}

			return 0;

		default:
			err_puts("[carve::opn::group] unknown group operation");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 1;
	}

	ae2f_unreachable();
}

aclspv_bool_t aclexpr_carve_opn_group(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + ACLEXPR_GROUP_MAX_VAL),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, ACLEXPR_GROUP_MAX_VAL + ACLEXPR_GROUP_MAX_CONST),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		) {
	const h_aclspv_ctx_t	CTX = CTX(rdwr_data);
	const aclspv_wrd_t	NUM_VAL
		= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_NUMOPRND];
	const enum SpvOp_	OP
		= (enum SpvOp_)rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_SPECCONSTANTOP];
	aclty_id_t		TY_RES
		= rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_RESTYID];
	const aclexpr_opbincfg_extra* ae2f_restrict const META
		= (const aclexpr_opbincfg_extra* ae2f_restrict)
		&rdwr_lst_extra[NUM_VAL];
	const aclspv_wrd_t	GROUPOP
		= META[ACLEXPR_GROUP_CONST_GROUPOP].m_literal.m_wrd;
	const aclspv_wrd_t	SHAPE
		= META[ACLEXPR_GROUP_CONST_SHAPE].m_literal.m_wrd;
	const aclspv_wrd_t	RES
		= META[ACLEXPR_GROUP_CONST_RES].m_literal.m_wrd;
	const aclspv_wrd_t	KINDS
		= META[ACLEXPR_GROUP_CONST_VALKIND].m_literal.m_wrd;
	const aclspv_wrd_t	KINDS2
		= META[ACLEXPR_GROUP_CONST_VALKIND2].m_literal.m_wrd;
	const aclspv_bool_t	HAS_SCOPE
		= (aclspv_bool_t)!!(SHAPE & (aclspv_wrd_t)ACLEXPR_GROUP_SHAPE_SCOPE);
	const aclspv_bool_t	CLUSTER
		= (aclspv_bool_t)!!(SHAPE & (aclspv_wrd_t)ACLEXPR_GROUP_SHAPE_CLUSTER);
	/** the slot the instruction's Value starts at: past the scope. */
	const aclspv_wrd_t	I_VALUE = (aclspv_wrd_t)(HAS_SCOPE ? 1u : 0u);
	aclspv_id_t		OPS[ACLEXPR_GROUP_MAX_VAL + 1];
	unsigned char		IS_VAL[ACLEXPR_GROUP_MAX_VAL + 1];
	aclspv_wrd_t		N_OPS = 0;
	aclspv_wrd_t		I;

	if(NUM_VAL > ACLEXPR_GROUP_MAX_VAL) {
		err_prefix();
		err_call((void), fprintf(stderr, "[carve::opn::group] too many value operands: %u > %u\n", (unsigned)NUM_VAL, (unsigned)ACLEXPR_GROUP_MAX_VAL));
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		return ACLEXPR_CARVE_NO;
	}

	/** each operand is checked against the instruction's own constraint and
	 * then made the type it wants, exactly as a call argument is made its
	 * parameter's.
	 *
	 * the check comes FIRST so a wrong width is refused rather than silently
	 * narrowed: the scope and the indices are u32 in the instruction but a `0`
	 * literal in c is signed, so they are converted; a ballot mask is a
	 * four-component vector, and there is no converting that. */
	for(I = 0; I < NUM_VAL; ++I) {
		const aclspv_wrd_t	KIND = I < 4u
			? ((KINDS >> (8u * I)) & 0xFFu)
			: ((KINDS2 >> (8u * (I - 4u))) & 0xFFu);
		aclspv_id_t		VAL = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + I];
		const aclty_id_t	TY = rdwr_lst_extra[I].m_type_original;
		aclty_id_t		TY_TAR = 0;

		if(KIND == (aclspv_wrd_t)ACLEXPR_GROUP_VAL_EVENT
				&& !s_is_event(TY, CTX)) {
			/* the null event: the integer literal 0, turned into
			 * OpConstantNull of the event type. */
			if((rdwr_lst_extra[I].m_mask_literal
						& (aclspv_wrd_t)ACLTRL_MASK_LTRL)
					&& rdwr_lst_extra[I].m_literal.m_api_uintmax == 0) {
				aclty_id_t TY_E = aclty_mk_event(CTX);

				unless(TY_E)
					return ACLEXPR_CARVE_NO;

				VAL = aclval_cfg_nil(TY_E, CTX);

				unless(VAL)
					return ACLEXPR_CARVE_NO;

				rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + I] = VAL;
				rdwr_lst_extra[I].m_type_original = TY_E;
				rdwr_lst_extra[I].m_mask_literal = 0;
				continue;
			}
		}

		if(s_group_val(KIND, TY, I, CTX))
			return ACLEXPR_CARVE_NO;

		switch(KIND) {
			case ACLEXPR_GROUP_VAL_SCOPE:
			case ACLEXPR_GROUP_VAL_I32:
				TY_TAR = ACLSPV_ID_U32;
				break;

			case ACLEXPR_GROUP_VAL_BOOL:
				TY_TAR = ACLSPV_ID_BOOL;
				break;

			case ACLEXPR_GROUP_VAL_ANY:
				/** only the FIRST value is the one the arithmetic, shuffle
				 * and broadcast forms echo into their result. an `AllEqual`
				 * value has no such twin, so it is left alone. */
				if(RES == (aclspv_wrd_t)ACLEXPR_GROUP_RES_SAME
						&& I == I_VALUE)
					TY_TAR = TY_RES;

				break;

			default:
				break;
		}

		if(!TY_TAR || TY_TAR == TY)
			continue;

		if(aclexpr_carve_cast_to_ty(
					TY_TAR
					, &VAL
					, &rdwr_lst_extra[I]
					, CTX)) {
			err_prefix();
			err_call((void), fprintf(stderr
						, "[carve::opn::group] operand %u cannot be made the instruction's type\n"
						, (unsigned)I));
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + I] = VAL;
	}

	/** the result rule is the instruction's; `RES_SAME` compares against the
	 * Value operand, which is the first one after the scope. a result-less
	 * instruction (`OpGroupWaitEvents`) carries no result type at all. */
	{
		const aclty_id_t TY_VAL
			= NUM_VAL > I_VALUE
				? rdwr_lst_extra[I_VALUE].m_type_original
				: 0;

		if(RES == (aclspv_wrd_t)ACLEXPR_GROUP_RES_NONE)
			TY_RES = 0;

		if(s_group_result(RES, TY_RES, TY_VAL, CTX))
			return ACLEXPR_CARVE_NO;
	}

	if(SHAPE & (aclspv_wrd_t)ACLEXPR_GROUP_SHAPE_GROUPOP) {
		if(s_group_op_word(
					GROUPOP
					, CLUSTER
					, (aclspv_bool_t)(OP != SpvOpGroupNonUniformBallotBitCount)
					, CTX))
			return ACLEXPR_CARVE_NO;
	}

	/** the capability switch also answers whether this instruction needs
	 * spir-v 1.3, and the version is the CALLER's: a module built at 1.0 is
	 * refused rather than given an instruction its header cannot describe. */
	{
		aclspv_bool_t NEEDS13;

		if(s_group_caps(OP, GROUPOP, CLUSTER, &NEEDS13
					, rdwr_lst_extra[0].m_cursor, CTX))
			return ACLEXPR_CARVE_NO;

		if(NEEDS13
				&& CTX->m_usrcfg.m_ver_spv < aclspv_ver_spv(1, 3)) {
			err_prefix();
			err_call((void), fprintf(stderr
						, "[carve::opn::group] op %u needs spir-v 1.3 or later\n"
						, (unsigned)OP));
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		if(NEEDS13
				&& CTX->m_usrcfg.m_mdl_mem
					== (aclspv_wrd_t)SpvMemoryModelOpenCL
				&& !aclcfg_ocl_at_least(CTX, 3, 0)) {
			err_puts("[carve::opn::group] the non-uniform subgroup "
					"instructions need OpenCL 3.0 for a SPIR-V 1.3 "
					"module");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}
	}

	/** the instruction's operands, in SPIR-V order: Execution, Operation,
	 * Value(s), ClusterSize. the operation is a LITERAL, which is why the
	 * mixed value / raw form is the one emitted. */
	if(HAS_SCOPE) {
		IS_VAL[N_OPS] = 1;
		OPS[N_OPS++] = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END];
	}

	if(SHAPE & (aclspv_wrd_t)ACLEXPR_GROUP_SHAPE_GROUPOP) {
		IS_VAL[N_OPS] = 0;
		OPS[N_OPS++] = GROUPOP;
	}

	for(I = I_VALUE; I < NUM_VAL; ++I) {
		IS_VAL[N_OPS] = 1;
		OPS[N_OPS++] = rdwr_lst_scale_buf[ACLEXPR_OPBINCFG_END + I];
	}

	{
		const aclspv_id_t ID = aclcur_cfg_group(
				OP, TY_RES, OPS, N_OPS, IS_VAL, CTX);

		ae2f_ifezerr(ID) {
			err_puts("[carve::opn::group] the group instruction failed");
			_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
			return ACLEXPR_CARVE_NO;
		}

		if(RES == (aclspv_wrd_t)ACLEXPR_GROUP_RES_NONE) {
			/** a result-less instruction has no result value to hand up:
			 * give back the last value operand as a void expression, the
			 * way the atomic store lane does. */
			*rdwr_prv_idval = N_OPS ? OPS[N_OPS - 1] : 0;
			*rdwr_prv_extra = rdwr_lst_extra[0];
			rdwr_prv_extra->m_type_original = ACLSPV_ID_VOID;
			rdwr_prv_extra->m_mask_literal = ACLTRL_MASK_RT;
		}
		else {
			*rdwr_prv_idval = ID;
			*rdwr_prv_extra = rdwr_lst_extra[0];
			rdwr_prv_extra->m_type_original = TY_RES;
			rdwr_prv_extra->m_mask_literal = 0;
		}

		/** a group instruction is convergence-sensitive and, for `elect`,
		 * non-deterministic: it must not be speculated into a select, folded
		 * with an equal call, or moved across a barrier. the bit is what the
		 * short-circuit and ternary lanes read to keep it in place. */
		rdwr_prv_extra->m_state0
			|= (aclspv_wrd_t)ACLEXPR_OPCFGX_STATE0_NOPURE;
	}

	return ACLEXPR_CARVE_OK;
}
