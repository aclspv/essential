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

#ifndef	aclexpr_visit_opn_group_h
#define	aclexpr_visit_opn_group_h

#include "../../op.h"
#include "../api.h"

#include <aclutil/scale.h>
#include <util/visitfromroot.h>
#include <aclutil/wrdemit.h>
#include <aclutil/builtin.h>

#include <aclty.h>
#include <aclmem.h>
#include <aclctx/err.h>
#include <util/log.h>

#include <string.h>

/** "this instruction carries no such argument". */
enum {
	S_GROUP_NONE	= 0xFF
};

/** one group / subgroup builtin's argument shape.
 *
 * the C argument order is the SPIR-V OPERAND ORDER, so it is not a prefix of
 * the value operands: the execution scope comes first, then the
 * `GroupOperation` word, then the values — and the scope and the word are
 * constants, not values. the three indices say where each part sits in the
 * call, which is what makes one lane serve every instruction.
 * */
struct s_group {
	/** the builtin's spelling, matched as a PREFIX (a suffix may name the
	 * user's own declaration). */
	const char*		m_name;
	enum SpvOp_		m_op;
	/** argument index of the execution scope, or S_GROUP_NONE. the scope IS
	 * a value operand (an `IdScope` is an id), so it is cascaded like one and
	 * sits at operand slot 0. */
	aclspv_wrd_t		m_i_scope;
	/** argument index of the `GroupOperation` word, or S_GROUP_NONE. */
	aclspv_wrd_t		m_i_grp_op;
	/** argument index of the FIRST value operand. */
	aclspv_wrd_t		m_i_value;
	/** value operand count, WITHOUT the optional trailing cluster size. */
	aclspv_wrd_t		m_n_value;
	/** 1 when the instruction takes the optional `ClusterSize` operand, so
	 * that one name serves both the clustered and the plain form. */
	aclspv_wrd_t		m_cluster;
	/** one of ACLEXPR_GROUP_RES_. */
	aclspv_wrd_t		m_res;
	/** one of ACLEXPR_GROUP_VAL_ per value operand. a short list is padded
	 * with `ACLEXPR_GROUP_VAL_ANY`, which is zero. */
	unsigned char		m_val[ACLEXPR_GROUP_MAX_VAL];
	/** 1 when the call is result-less (`OpGroupWaitEvents`): no result type
	 * and no result id are written, and the value operands start at slot 0. */
	aclspv_wrd_t		m_void;
};

/** the group and subgroup builtins.
 *
 * `aclspv_grp_*` are the UNIFORM group instructions — `Groups`, spir-v 1.0 —
 * and `aclspv_subgrp_*` the non-uniform (subgroup) ones from 1.3. the two
 * prefixes are distinct so a prefix match cannot confuse them.
 *
 * a name is tried LONGEST FIRST (see `s_group_find`), so `_all_equal` cannot be
 * read as `_all`, nor `_ballot_bit_count` as `_ballot`.
 *
 * columns: name, opcode, scope arg, operation arg, first value arg, value
 * count, takes a cluster size, result kind, value operand kinds.
 * */
static const struct s_group S_GROUP[] = {
	/** ---- uniform: Groups ---- */

	/** exec, predicate */
	{ "aclspv_grp_all"
		, SpvOpGroupAll
		, 0, S_GROUP_NONE, 1, 1, 0, ACLEXPR_GROUP_RES_BOOL
		, { ACLEXPR_GROUP_VAL_BOOL }, 0 },
	{ "aclspv_grp_any"
		, SpvOpGroupAny
		, 0, S_GROUP_NONE, 1, 1, 0, ACLEXPR_GROUP_RES_BOOL
		, { ACLEXPR_GROUP_VAL_BOOL }, 0 },

	/** exec, value, local id */
	{ "aclspv_grp_broadcast"
		, SpvOpGroupBroadcast
		, 0, S_GROUP_NONE, 1, 2, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY, ACLEXPR_GROUP_VAL_I32 }, 0 },

	/** ---- uniform: Kernel async copy / wait ---- */

	/** exec, dst, src, num elements, stride, event */
	{ "aclspv_grp_async_copy"
		, SpvOpGroupAsyncCopy
		, 0, S_GROUP_NONE, 1, 5, 0, ACLEXPR_GROUP_RES_EVENT
		, { ACLEXPR_GROUP_VAL_ANY
			, ACLEXPR_GROUP_VAL_ANY
			, ACLEXPR_GROUP_VAL_ANY
			, ACLEXPR_GROUP_VAL_ANY
			, ACLEXPR_GROUP_VAL_EVENT }
		, 0 },

	/** exec, num events, events list -- result-less */
	{ "aclspv_grp_wait_events"
		, SpvOpGroupWaitEvents
		, 0, S_GROUP_NONE, 1, 2, 0, ACLEXPR_GROUP_RES_NONE
		, { ACLEXPR_GROUP_VAL_ANY, ACLEXPR_GROUP_VAL_ANY }
		, 1 },

	/** exec, operation, x */
	{ "aclspv_grp_iadd"
		, SpvOpGroupIAdd
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_fadd"
		, SpvOpGroupFAdd
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_fmin"
		, SpvOpGroupFMin
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_umin"
		, SpvOpGroupUMin
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_smin"
		, SpvOpGroupSMin
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_fmax"
		, SpvOpGroupFMax
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_umax"
		, SpvOpGroupUMax
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_smax"
		, SpvOpGroupSMax
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },

	/** ---- uniform: the KHR uniform arithmetic family ----
	 *
	 * `SPV_KHR_uniform_group_instructions` extends the uniform `OpGroupIAdd`
	 * family with the multiply, bitwise and logical forms. the KHR capability
	 * is added IMPLICITLY together with the extension.
	 * */
	{ "aclspv_grp_imul"
		, SpvOpGroupIMulKHR
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_fmul"
		, SpvOpGroupFMulKHR
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_bitwise_and"
		, SpvOpGroupBitwiseAndKHR
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_bitwise_or"
		, SpvOpGroupBitwiseOrKHR
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_bitwise_xor"
		, SpvOpGroupBitwiseXorKHR
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_logical_and"
		, SpvOpGroupLogicalAndKHR
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_logical_or"
		, SpvOpGroupLogicalOrKHR
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_logical_xor"
		, SpvOpGroupLogicalXorKHR
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },

	/** ---- the legacy KHR subgroup instructions ----
	 *
	 * `SPV_KHR_shader_ballot` and `SPV_KHR_subgroup_vote` predate the
	 * non-uniform family: they take no execution scope and act on the implicit
	 * subgroup. the `_khr` suffix keeps the legacy names apart from the
	 * non-uniform `aclspv_subgrp_*` ones.
	 * */
	{ "aclspv_grp_ballot_khr"
		, SpvOpSubgroupBallotKHR
		, S_GROUP_NONE, S_GROUP_NONE, 0, 1, 0, ACLEXPR_GROUP_RES_BALLOT
		, { ACLEXPR_GROUP_VAL_BOOL }, 0 },
	{ "aclspv_grp_first_invocation_khr"
		, SpvOpSubgroupFirstInvocationKHR
		, S_GROUP_NONE, S_GROUP_NONE, 0, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_read_invocation_khr"
		, SpvOpSubgroupReadInvocationKHR
		, S_GROUP_NONE, S_GROUP_NONE, 0, 2, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY, ACLEXPR_GROUP_VAL_I32 }, 0 },
	{ "aclspv_grp_all_khr"
		, SpvOpSubgroupAllKHR
		, S_GROUP_NONE, S_GROUP_NONE, 0, 1, 0, ACLEXPR_GROUP_RES_BOOL
		, { ACLEXPR_GROUP_VAL_BOOL }, 0 },
	{ "aclspv_grp_any_khr"
		, SpvOpSubgroupAnyKHR
		, S_GROUP_NONE, S_GROUP_NONE, 0, 1, 0, ACLEXPR_GROUP_RES_BOOL
		, { ACLEXPR_GROUP_VAL_BOOL }, 0 },
	{ "aclspv_grp_all_equal_khr"
		, SpvOpSubgroupAllEqualKHR
		, S_GROUP_NONE, S_GROUP_NONE, 0, 1, 0, ACLEXPR_GROUP_RES_BOOL
		, { ACLEXPR_GROUP_VAL_BOOL }, 0 },

#if	__ACLSPV_SUPPORT_INTEL
	/** ---- INTEL vendor subgroup shuffle family ----
	 *
	 * `SPV_INTEL_subgroups` is a VENDOR extension: the build must opt into
	 * `ACLSPV_SUPPORT_INTEL` and the context into `VENDOR_INTEL`, and the
	 * caller declares the extension and capability first. */
	{ "aclspv_grp_shuffle_intel"
		, SpvOpSubgroupShuffleINTEL
		, S_GROUP_NONE, S_GROUP_NONE, 0, 2, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY, ACLEXPR_GROUP_VAL_I32 }, 0 },
	{ "aclspv_grp_shuffle_down_intel"
		, SpvOpSubgroupShuffleDownINTEL
		, S_GROUP_NONE, S_GROUP_NONE, 0, 3, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY, ACLEXPR_GROUP_VAL_ANY, ACLEXPR_GROUP_VAL_I32 }, 0 },
	{ "aclspv_grp_shuffle_up_intel"
		, SpvOpSubgroupShuffleUpINTEL
		, S_GROUP_NONE, S_GROUP_NONE, 0, 3, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY, ACLEXPR_GROUP_VAL_ANY, ACLEXPR_GROUP_VAL_I32 }, 0 },
	{ "aclspv_grp_shuffle_xor_intel"
		, SpvOpSubgroupShuffleXorINTEL
		, S_GROUP_NONE, S_GROUP_NONE, 0, 2, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY, ACLEXPR_GROUP_VAL_I32 }, 0 },
#endif

#if	__ACLSPV_SUPPORT_AMD
	/** ---- uniform, the AMD non-uniform ballot extension ----
	 *
	 * `SPV_AMD_shader_ballot` is a VENDOR extension: like Intel's, it is never
	 * added implicitly. the carve checks that the caller declared both the
	 * extension and the capability, and refuses the call otherwise. */
	{ "aclspv_grp_iadd_nonuniform"
		, SpvOpGroupIAddNonUniformAMD
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_fadd_nonuniform"
		, SpvOpGroupFAddNonUniformAMD
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_fmin_nonuniform"
		, SpvOpGroupFMinNonUniformAMD
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_umin_nonuniform"
		, SpvOpGroupUMinNonUniformAMD
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_smin_nonuniform"
		, SpvOpGroupSMinNonUniformAMD
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_fmax_nonuniform"
		, SpvOpGroupFMaxNonUniformAMD
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_umax_nonuniform"
		, SpvOpGroupUMaxNonUniformAMD
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_grp_smax_nonuniform"
		, SpvOpGroupSMaxNonUniformAMD
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
#endif

	/** ---- subgroup: vote and elect ---- */

	/** exec */
	{ "aclspv_subgrp_elect"
		, SpvOpGroupNonUniformElect
		, 0, S_GROUP_NONE, 0, 0, 0, ACLEXPR_GROUP_RES_BOOL
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },

	/** exec, predicate */
	{ "aclspv_subgrp_all"
		, SpvOpGroupNonUniformAll
		, 0, S_GROUP_NONE, 1, 1, 0, ACLEXPR_GROUP_RES_BOOL
		, { ACLEXPR_GROUP_VAL_BOOL }, 0 },
	{ "aclspv_subgrp_any"
		, SpvOpGroupNonUniformAny
		, 0, S_GROUP_NONE, 1, 1, 0, ACLEXPR_GROUP_RES_BOOL
		, { ACLEXPR_GROUP_VAL_BOOL }, 0 },

	/** exec, value */
	{ "aclspv_subgrp_all_equal"
		, SpvOpGroupNonUniformAllEqual
		, 0, S_GROUP_NONE, 1, 1, 0, ACLEXPR_GROUP_RES_BOOL
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },

	/** ---- subgroup: ballot ---- */

	/** exec, predicate */
	{ "aclspv_subgrp_ballot"
		, SpvOpGroupNonUniformBallot
		, 0, S_GROUP_NONE, 1, 1, 0, ACLEXPR_GROUP_RES_BALLOT
		, { ACLEXPR_GROUP_VAL_BOOL }, 0 },

	/** exec, value (a ballot mask) */
	{ "aclspv_subgrp_inverse_ballot"
		, SpvOpGroupNonUniformInverseBallot
		, 0, S_GROUP_NONE, 1, 1, 0, ACLEXPR_GROUP_RES_BOOL
		, { ACLEXPR_GROUP_VAL_BALLOT }, 0 },

	/** exec, value (a ballot mask), index */
	{ "aclspv_subgrp_ballot_bit_extract"
		, SpvOpGroupNonUniformBallotBitExtract
		, 0, S_GROUP_NONE, 1, 2, 0, ACLEXPR_GROUP_RES_BOOL
		, { ACLEXPR_GROUP_VAL_BALLOT, ACLEXPR_GROUP_VAL_I32 }, 0 },

	/** exec, operation, value (a ballot mask) */
	{ "aclspv_subgrp_ballot_bit_count"
		, SpvOpGroupNonUniformBallotBitCount
		, 0, 1, 2, 1, 0, ACLEXPR_GROUP_RES_I32
		, { ACLEXPR_GROUP_VAL_BALLOT }, 0 },

	/** exec, value (a ballot mask) */
	{ "aclspv_subgrp_ballot_find_lsb"
		, SpvOpGroupNonUniformBallotFindLSB
		, 0, S_GROUP_NONE, 1, 1, 0, ACLEXPR_GROUP_RES_I32
		, { ACLEXPR_GROUP_VAL_BALLOT }, 0 },
	{ "aclspv_subgrp_ballot_find_msb"
		, SpvOpGroupNonUniformBallotFindMSB
		, 0, S_GROUP_NONE, 1, 1, 0, ACLEXPR_GROUP_RES_I32
		, { ACLEXPR_GROUP_VAL_BALLOT }, 0 },

	/** ---- subgroup: broadcast and shuffle ---- */

	/** exec, value, invocation */
	{ "aclspv_subgrp_broadcast"
		, SpvOpGroupNonUniformBroadcast
		, 0, S_GROUP_NONE, 1, 2, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY, ACLEXPR_GROUP_VAL_I32 }, 0 },

	/** exec, value */
	{ "aclspv_subgrp_broadcast_first"
		, SpvOpGroupNonUniformBroadcastFirst
		, 0, S_GROUP_NONE, 1, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },

	/** exec, value, id */
	{ "aclspv_subgrp_shuffle"
		, SpvOpGroupNonUniformShuffle
		, 0, S_GROUP_NONE, 1, 2, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY, ACLEXPR_GROUP_VAL_I32 }, 0 },

	/** exec, value, mask */
	{ "aclspv_subgrp_shuffle_xor"
		, SpvOpGroupNonUniformShuffleXor
		, 0, S_GROUP_NONE, 1, 2, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY, ACLEXPR_GROUP_VAL_I32 }, 0 },

	/** exec, value, delta */
	{ "aclspv_subgrp_shuffle_up"
		, SpvOpGroupNonUniformShuffleUp
		, 0, S_GROUP_NONE, 1, 2, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY, ACLEXPR_GROUP_VAL_I32 }, 0 },
	{ "aclspv_subgrp_shuffle_down"
		, SpvOpGroupNonUniformShuffleDown
		, 0, S_GROUP_NONE, 1, 2, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY, ACLEXPR_GROUP_VAL_I32 }, 0 },

	/** ---- subgroup: arithmetic, bitwise and logical ----
	 *
	 * exec, operation, value [, cluster size]. the cluster size is what the
	 * trailing optional argument adds: the SAME name serves the plain and the
	 * clustered form, and the argument count decides which was written.
	 * */

	{ "aclspv_subgrp_iadd"
		, SpvOpGroupNonUniformIAdd
		, 0, 1, 2, 1, 1, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_subgrp_fadd"
		, SpvOpGroupNonUniformFAdd
		, 0, 1, 2, 1, 1, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_subgrp_imul"
		, SpvOpGroupNonUniformIMul
		, 0, 1, 2, 1, 1, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_subgrp_fmul"
		, SpvOpGroupNonUniformFMul
		, 0, 1, 2, 1, 1, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_subgrp_smin"
		, SpvOpGroupNonUniformSMin
		, 0, 1, 2, 1, 1, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_subgrp_umin"
		, SpvOpGroupNonUniformUMin
		, 0, 1, 2, 1, 1, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_subgrp_fmin"
		, SpvOpGroupNonUniformFMin
		, 0, 1, 2, 1, 1, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_subgrp_smax"
		, SpvOpGroupNonUniformSMax
		, 0, 1, 2, 1, 1, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_subgrp_umax"
		, SpvOpGroupNonUniformUMax
		, 0, 1, 2, 1, 1, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_subgrp_fmax"
		, SpvOpGroupNonUniformFMax
		, 0, 1, 2, 1, 1, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_subgrp_bitwise_and"
		, SpvOpGroupNonUniformBitwiseAnd
		, 0, 1, 2, 1, 1, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_subgrp_bitwise_or"
		, SpvOpGroupNonUniformBitwiseOr
		, 0, 1, 2, 1, 1, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_subgrp_bitwise_xor"
		, SpvOpGroupNonUniformBitwiseXor
		, 0, 1, 2, 1, 1, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_subgrp_logical_and"
		, SpvOpGroupNonUniformLogicalAnd
		, 0, 1, 2, 1, 1, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_subgrp_logical_or"
		, SpvOpGroupNonUniformLogicalOr
		, 0, 1, 2, 1, 1, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },
	{ "aclspv_subgrp_logical_xor"
		, SpvOpGroupNonUniformLogicalXor
		, 0, 1, 2, 1, 1, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY }, 0 },

	/** ---- subgroup: quad ----
	 *
	 * `quad_all` / `quad_any` are `SPV_KHR_quad_control`, and they carry NO
	 * execution scope: they act on the implicit quad.
	 * */

	/** exec, value, index */
	{ "aclspv_subgrp_quad_broadcast"
		, SpvOpGroupNonUniformQuadBroadcast
		, 0, S_GROUP_NONE, 1, 2, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY, ACLEXPR_GROUP_VAL_I32 }, 0 },

	/** exec, value, direction */
	{ "aclspv_subgrp_quad_swap"
		, SpvOpGroupNonUniformQuadSwap
		, 0, S_GROUP_NONE, 1, 2, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY, ACLEXPR_GROUP_VAL_I32 }, 0 },

	/** predicate */
	{ "aclspv_subgrp_quad_all"
		, SpvOpGroupNonUniformQuadAllKHR
		, S_GROUP_NONE, S_GROUP_NONE, 0, 1, 0, ACLEXPR_GROUP_RES_BOOL
		, { ACLEXPR_GROUP_VAL_BOOL }, 0 },
	{ "aclspv_subgrp_quad_any"
		, SpvOpGroupNonUniformQuadAnyKHR
		, S_GROUP_NONE, S_GROUP_NONE, 0, 1, 0, ACLEXPR_GROUP_RES_BOOL
		, { ACLEXPR_GROUP_VAL_BOOL }, 0 },

	/** ---- subgroup: KHR / EXT extensions ---- */

	/** exec, value, delta [, cluster size] -- SPV_KHR_subgroup_rotate */
	{ "aclspv_subgrp_rotate"
		, SpvOpGroupNonUniformRotateKHR
		, 0, S_GROUP_NONE, 1, 2, 1, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_ANY, ACLEXPR_GROUP_VAL_I32 }, 0 },

	/** value -- SPV_EXT_shader_subgroup_partitioned */
	{ "aclspv_subgrp_partition"
		, SpvOpGroupNonUniformPartitionEXT
		, S_GROUP_NONE, S_GROUP_NONE, 0, 1, 0, ACLEXPR_GROUP_RES_SAME
		, { ACLEXPR_GROUP_VAL_I32 }, 0 }
};

#define	S_GROUP_NUM	((aclspv_wrd_t)(sizeof(S_GROUP) / sizeof(S_GROUP[0])))

/** the builtin `c_name` names, LONGEST FIRST.
 *
 * a group name is matched by prefix so a suffix can name the user's own
 * declaration — `aclspv_subgrp_shuffle_f32` is the shuffle lane. that makes
 * the SHORTEST name the one that would win a first-match search, and
 * `aclspv_subgrp_all` would swallow `aclspv_subgrp_all_equal`. the longest
 * prefix is therefore the one taken. */
static const struct s_group* s_group_find(const char* c_name) {
	const struct s_group*	BEST = 0;
	size_t			LEN = 0;
	aclspv_wrd_t		i;

	ae2f_ifezerr(c_name) return 0;

	for(i = 0; i < S_GROUP_NUM; ++i) {
		size_t L;

		if(!aclutil_is_builtin_prefixed(c_name, S_GROUP[i].m_name))
			continue;

		L = strlen(S_GROUP[i].m_name);

		if(L > LEN) {
			LEN = L;
			BEST = &S_GROUP[i];
		}
	}

	return BEST;
}

/** fold one constant argument into a word.
 *
 * a `GroupOperation` is a LITERAL of the instruction, and the execution scope
 * has to be a constant too — spir-v says so, and a runtime expression there
 * produces a module a validator refuses. an argument that does not evaluate to
 * a word-sized integer is a rejection.
 *
 * @return 0 on success. */
static aclspv_bool_t s_group_word(
		ae2f_unused const char*		c_what,
		const CXCursor			c_arg,
		aclspv_wrd_t* ae2f_restrict	r_word,
		h_aclspv_ctx_t			h_ctx
		) {
	const CXEvalResult	EVAL = clang_Cursor_Evaluate(c_arg);
	aclspv_wrd2_t		VAL;

	if(!EVAL) {
		err_prefix();
		err_call((void), fprintf(stderr
					, "[visit::opn::group] %s is not a constant\n"
					, c_what));
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	if(clang_EvalResult_getKind(EVAL) != CXEval_Int) {
		err_prefix();
		err_call((void), fprintf(stderr
					, "[visit::opn::group] %s is not an integer\n"
					, c_what));
		clang_EvalResult_dispose(EVAL);
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	VAL = (aclspv_wrd2_t)clang_EvalResult_getAsUnsigned(EVAL);
	clang_EvalResult_dispose(EVAL);

	if(VAL > 0xFFFFFFFFu) {
		err_prefix();
		err_call((void), fprintf(stderr
					, "[visit::opn::group] %s does not fit in a word\n"
					, c_what));
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 1;
	}

	*r_word = (aclspv_wrd_t)VAL;
	return 0;
}

/** the argument index of value operand `c_i`. */

ae2f_inline_f static aclspv_wrd_t s_group_argidx(
		const struct s_group*	c_grp,
		aclspv_wrd_t		c_i
		) {
	return (aclspv_wrd_t)(c_grp->m_i_value + c_i);
}

/** `aclspv_grp_*` / `aclspv_subgrp_*` — SPIR-V 3.3.21 group and subgroup
 * instructions.
 *
 * the argument order is the SPIR-V operand order, so the execution scope comes
 * first and — for the arithmetic forms — the `GroupOperation` word second. the
 * two are not the same kind of thing: the scope is an `IdScope`, an id, so it
 * is an ordinary value operand; the operation is a LITERAL of the instruction,
 * so it is read here and rides the scale's meta extras.
 *
 * the argument shapes are the instruction's, so a call that does not match its
 * entry is ours and is refused rather than passed on.
 * */
ae2f_inline_f static aclexpr_visit_lbl_t aclexpr_visit_opn_group(
		const CXCursor				c_cur,
		struct aclexpr_visit_data* ae2f_restrict	rdwr_data,
		aclexpr_visit_lbl_t			c_lbl_success,
		aclexpr_visit_lbl_t			c_lbl_fail,
		aclexpr_visit_lbl_t			c_lbl_pass
		) {
	const struct s_group* ae2f_restrict	P;
	x_scale* ae2f_restrict			NEW_SCALE;
	aclspv_wrd_t* ae2f_restrict		VEC;
	aclspv_wrd_t				GROUPOP = ACLEXPR_GROUP_NONE;
	aclspv_wrd_t				SHAPE = 0;
	aclspv_wrd_t				NUM_VAL;
	aclspv_wrd_t				N_BASE;
	CXString				SPL;
	int					NARG;
	aclspv_wrd_t				i;

	if(c_cur.kind != CXCursor_CallExpr)
		return c_lbl_pass;

	SPL = clang_getCursorSpelling(c_cur);
	P = s_group_find(SPL.data);
	clang_disposeString(SPL);

	unless(P)
		return c_lbl_pass;

	/** the non-clustered shape is the entry's own count; the clustered form
	 * is that plus the trailing cluster size. */
	N_BASE = (aclspv_wrd_t)(P->m_n_value
			+ (aclspv_wrd_t)(P->m_i_scope != S_GROUP_NONE)
			+ (aclspv_wrd_t)(P->m_i_grp_op != S_GROUP_NONE));

	NARG = clang_Cursor_getNumArguments(c_cur);

	ae2f_ifnezerr_strict(
			(aclspv_wrd_t)NARG != N_BASE
			&& (!P->m_cluster || (aclspv_wrd_t)NARG != N_BASE + 1u)) {
		err_prefix();
		err_call((void), fprintf(stderr
					, "[visit::opn::group] %s takes %u or %u argument(s), not %d\n"
					, P->m_name
					, (unsigned)N_BASE
					, (unsigned)(N_BASE + P->m_cluster)
					, NARG));
		_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED);
		return c_lbl_fail;
	}

	/** operand slots: the scope, then the values, then the cluster size. */
	NUM_VAL = (aclspv_wrd_t)(P->m_n_value
			+ (aclspv_wrd_t)(P->m_i_scope != S_GROUP_NONE)
			+ ((aclspv_wrd_t)NARG > N_BASE ? 1u : 0u));

	if(P->m_i_scope != S_GROUP_NONE)
		SHAPE |= (aclspv_wrd_t)ACLEXPR_GROUP_SHAPE_SCOPE;

	/** the operation is a LITERAL, so it is read BEFORE the scale exists: the
	 * scale's buffer may move when a nested visit grows the vector. */
	if(P->m_i_grp_op != S_GROUP_NONE) {
		const CXCursor ARG = clang_Cursor_getArgument(c_cur, P->m_i_grp_op);

		ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG)) {
			err_puts("[visit::opn::group] the group operation is missing");
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED);
			return c_lbl_fail;
		}

		if(s_group_word("the group operation", ARG, &GROUPOP,
					rdwr_data->m_ctx))
			return c_lbl_fail;

		SHAPE |= (aclspv_wrd_t)ACLEXPR_GROUP_SHAPE_GROUPOP;
	}

	/** the scope is an id, but spir-v still demands a CONSTANT one: a runtime
	 * expression there is a module a validator refuses, so it is rejected
	 * before the scale is built and the operand is cascaded. */
	if(P->m_i_scope != S_GROUP_NONE) {
		const CXCursor ARG = clang_Cursor_getArgument(c_cur, P->m_i_scope);
		aclspv_wrd_t	WORD;

		ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG)) {
			err_puts("[visit::opn::group] the execution scope is missing");
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED);
			return c_lbl_fail;
		}

		if(s_group_word("the execution scope", ARG, &WORD,
					rdwr_data->m_ctx))
			return c_lbl_fail;
	}

	if(P->m_cluster && (aclspv_wrd_t)NARG > N_BASE)
		SHAPE |= (aclspv_wrd_t)ACLEXPR_GROUP_SHAPE_CLUSTER;

	/** `ClusterSize` paired with a `GroupOperation` is only defined for the
	 * clustered reduction, so a call that writes one and some other operation
	 * contradicts the instruction. `OpGroupNonUniformRotateKHR` takes a cluster
	 * size without any operation word, and is not constrained this way. */
	ae2f_ifnezerr_strict((SHAPE & ACLEXPR_GROUP_SHAPE_CLUSTER)
			&& (SHAPE & ACLEXPR_GROUP_SHAPE_GROUPOP)
			&& GROUPOP != (aclspv_wrd_t)SpvGroupOperationClusteredReduce) {
		err_puts("[visit::opn::group] a cluster size belongs to a clustered reduce only");
		_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED);
		return c_lbl_fail;
	}

	NEW_SCALE = mk_scale_from_vec(
			&rdwr_data->m_ctx->m_body.m_bootscale
			, (aclspv_wrd_t)(aclutil_count_to_sz(ACLEXPR_OPBINCFG_END + NUM_VAL)
				+ (sizeof(aclexpr_opbincfg_extra)
					* ((size_t)NUM_VAL + ACLEXPR_GROUP_MAX_CONST)))
			);
	ae2f_ifezerr(NEW_SCALE)
		return c_lbl_fail;

	VEC = get_buf_from_scale2(
			aclspv_wrd_t
			, &rdwr_data->m_ctx->m_body.m_bootscale
			, *NEW_SCALE);

	ae2f_ifezerr(VEC)
		return c_lbl_fail;

	VEC[ACLEXPR_OPBINCFG_NUMOPRND]		= NUM_VAL;
	VEC[ACLEXPR_OPBINCFG_SPECCONSTANTOP]	= (aclspv_wrd_t)P->m_op;
	VEC[ACLEXPR_OPBINCFG_RESID]		= 0;
	VEC[ACLEXPR_OPBINCFG_OPCODE]		= ACLEXPR_OPN_GROUP;

	aclmemzero(
			&VEC[ACLEXPR_OPBINCFG_END + NUM_VAL]
			, (aclspv_wrd_t)(sizeof(aclexpr_opbincfg_extra)
				* ((size_t)NUM_VAL + ACLEXPR_GROUP_MAX_CONST)));

	/** the constant words sit after the value operands' own extras. */
	{
		aclexpr_opbincfg_extra* ae2f_restrict const META
			= (aclexpr_opbincfg_extra* ae2f_restrict)(void*)
			&VEC[ACLEXPR_OPBINCFG_END + NUM_VAL];
		aclspv_wrd_t KINDS = 0;
		aclspv_wrd_t KINDS2 = 0;
		aclspv_wrd_t K = 0;

		/** the operand kinds are packed 8 bits apiece, operand 0 the low
		 * byte, in the order the operands sit in the scale. one word holds
		 * four kinds; the remaining ones ride KINDS2. */
#define	s_group_kind_push(k) 		do { \
			if(K < 4u) KINDS |= (aclspv_wrd_t)(k) << (8u * K); \
			else KINDS2 |= (aclspv_wrd_t)(k) << (8u * (K - 4u)); \
			++K; \
		} while(0)

		if(SHAPE & (aclspv_wrd_t)ACLEXPR_GROUP_SHAPE_SCOPE)
			s_group_kind_push(ACLEXPR_GROUP_VAL_SCOPE);

		for(i = 0; i < P->m_n_value; ++i)
			s_group_kind_push(P->m_val[i]);

		if(SHAPE & (aclspv_wrd_t)ACLEXPR_GROUP_SHAPE_CLUSTER)
			s_group_kind_push(ACLEXPR_GROUP_VAL_I32);

#undef	s_group_kind_push

		ae2fpat_assertassume_strict(K == NUM_VAL);

		META[NUM_VAL + ACLEXPR_GROUP_CONST_GROUPOP].m_literal.m_wrd = GROUPOP;
		META[NUM_VAL + ACLEXPR_GROUP_CONST_SHAPE].m_literal.m_wrd = SHAPE;
		META[NUM_VAL + ACLEXPR_GROUP_CONST_RES].m_literal.m_wrd = P->m_res;
		META[NUM_VAL + ACLEXPR_GROUP_CONST_VALKIND].m_literal.m_wrd = KINDS;
		META[NUM_VAL + ACLEXPR_GROUP_CONST_VALKIND2].m_literal.m_wrd = KINDS2;
	}

	/** a result-less instruction (`OpGroupWaitEvents`) carries no result type. */
	if(!P->m_void) {
		ae2f_ifezerr(VEC[ACLEXPR_OPBINCFG_RESTYID] = aclty_mk_by_cursor_default2(
					c_cur
					, rdwr_data->m_ctx))
			return c_lbl_fail;
	}

	/** the matching command counter, as OP_RECURSE would push for a normal
	 * operator. */
	ae2f_ifnezerr_strict(s_aclmem_cgrow2(
				&rdwr_data->m_ctx->m_body.m_cmdcountstck
				, rdwr_data->m_num_cmdcounter + 1
				, sizeof(aclexpr_cmdcounterstckelm)
				, ACLSPV_COMPILE_ALLOC_FAILED))
		return c_lbl_fail;

	(void)++rdwr_data->m_num_cmdcounter;
	((aclexpr_cmdcounterstckelm* ae2f_restrict)
	 rdwr_data->m_ctx->m_body.m_cmdcountstck.m_p)
		[rdwr_data->m_num_cmdcounter - 1].m_count_oprnd = 0;

	/** the scope first: the scale records operands in visit order, and the
	 * instruction takes it first. */
	if(SHAPE & (aclspv_wrd_t)ACLEXPR_GROUP_SHAPE_SCOPE) {
		const CXCursor ARG = clang_Cursor_getArgument(c_cur, P->m_i_scope);

		(void)aclutil_visitfromroot(ARG, aclexpr_visit, rdwr_data);

		aclctx_err_check(rdwr_data->m_ctx)
			return c_lbl_fail;
	}

	for(i = 0; i < P->m_n_value; ++i) {
		const CXCursor ARG = clang_Cursor_getArgument(
				c_cur, s_group_argidx(P, i));

		ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG)) {
			err_puts("[visit::opn::group] a group value operand is missing");
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED);
			return c_lbl_fail;
		}

		(void)aclutil_visitfromroot(ARG, aclexpr_visit, rdwr_data);

		aclctx_err_check(rdwr_data->m_ctx)
			return c_lbl_fail;
	}

	if(SHAPE & (aclspv_wrd_t)ACLEXPR_GROUP_SHAPE_CLUSTER) {
		const CXCursor ARG = clang_Cursor_getArgument(c_cur, N_BASE);

		ae2f_ifnezerr_strict(clang_Cursor_isNull(ARG)) {
			err_puts("[visit::opn::group] the cluster size is missing");
			_aclctx_err(rdwr_data->m_ctx, ACLSPV_COMPILE_UNHANDLED);
			return c_lbl_fail;
		}

		(void)aclutil_visitfromroot(ARG, aclexpr_visit, rdwr_data);

		aclctx_err_check(rdwr_data->m_ctx)
			return c_lbl_fail;
	}

	return c_lbl_success;
}

#endif
