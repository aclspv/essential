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
 * See the License file for the full text, including LLVM Exceptions.
 */

#include <aclspv.hh>
#include <fstream>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <acltest/onefile.h>
#include <acltest/compile.h>
#include <acltest/spirv.h>

#include <ae2f/Keys.h>

/**
 * the SUBGROUP builtins (`aclspv_subgrp_*`) — SPIR-V 3.3.21, "Non-Uniform
 * Instructions".
 *
 * every one of them is `GroupNonUniform` plus a subclass, and `GroupNonUniform`
 * is introduced in spir-v 1.3, which is why this case runs at 1.3.
 *
 * what it pins:
 *
 *   - the argument order is the SPIR-V operand order, so the execution scope
 *     comes first and the `GroupOperation` word second;
 *   - the result rule the instruction declares: a bool for the votes and the
 *     ballot extraction, a four-component 32-bit vector for the ballot, a
 *     32-bit integer for the count and the two bit searches, and the value
 *     operand's own type for the shuffles, broadcasts and arithmetic forms;
 *   - the trailing `ClusterSize` is OPTIONAL and the argument count decides
 *     which form was written: `aclspv_subgrp_iadd(e, op, v)` and
 *     `aclspv_subgrp_iadd(e, op, v, n)` name the same instruction;
 *   - a quad form and a rotated cluster pull their KHR / EXT extension and
 *     capability in IMPLICITLY.
 *
 * the module is also handed to spirv-val by the test target.
 * */
static const char* const S_SRC_SUBGRP[] = {
"typedef unsigned int u32;\n",
"typedef int i32;\n",
"typedef float f32;\n",
"typedef _Bool b32;\n",
"typedef u32 __attribute__((ext_vector_type(4))) u32x4;\n",

/** ---- vote and elect ---- */
"b32 aclspv_subgrp_elect(u32 e);\n",
"b32 aclspv_subgrp_all(u32 e, b32 p);\n",
"b32 aclspv_subgrp_any(u32 e, b32 p);\n",
"b32 aclspv_subgrp_all_equal(u32 e, u32 v);\n",

/** ---- ballot ---- */
"u32x4 aclspv_subgrp_ballot(u32 e, b32 p);\n",
"b32 aclspv_subgrp_inverse_ballot(u32 e, u32x4 m);\n",
"b32 aclspv_subgrp_ballot_bit_extract(u32 e, u32x4 m, u32 i);\n",
"u32 aclspv_subgrp_ballot_bit_count(u32 e, u32 op, u32x4 m);\n",
"u32 aclspv_subgrp_ballot_find_lsb(u32 e, u32x4 m);\n",
"u32 aclspv_subgrp_ballot_find_msb(u32 e, u32x4 m);\n",

/** ---- broadcast and shuffle ---- */
"u32 aclspv_subgrp_broadcast(u32 e, u32 v, u32 i);\n",
"u32 aclspv_subgrp_broadcast_first(u32 e, u32 v);\n",
"u32 aclspv_subgrp_shuffle(u32 e, u32 v, u32 i);\n",
"u32 aclspv_subgrp_shuffle_xor(u32 e, u32 v, u32 m);\n",
"u32 aclspv_subgrp_shuffle_up(u32 e, u32 v, u32 d);\n",
"u32 aclspv_subgrp_shuffle_down(u32 e, u32 v, u32 d);\n",

/** ---- arithmetic, bitwise and logical ---- */
"u32 aclspv_subgrp_iadd(u32 e, u32 op, u32 v);\n",
"f32 aclspv_subgrp_fadd(u32 e, u32 op, f32 v);\n",
"u32 aclspv_subgrp_imul(u32 e, u32 op, u32 v);\n",
"f32 aclspv_subgrp_fmul(u32 e, u32 op, f32 v);\n",
"i32 aclspv_subgrp_smin(u32 e, u32 op, i32 v);\n",
"u32 aclspv_subgrp_umin(u32 e, u32 op, u32 v);\n",
"f32 aclspv_subgrp_fmin(u32 e, u32 op, f32 v);\n",
"i32 aclspv_subgrp_smax(u32 e, u32 op, i32 v);\n",
"u32 aclspv_subgrp_umax(u32 e, u32 op, u32 v);\n",
"f32 aclspv_subgrp_fmax(u32 e, u32 op, f32 v);\n",
"u32 aclspv_subgrp_bitwise_and(u32 e, u32 op, u32 v);\n",
"u32 aclspv_subgrp_bitwise_or(u32 e, u32 op, u32 v);\n",
"u32 aclspv_subgrp_bitwise_xor(u32 e, u32 op, u32 v);\n",
"b32 aclspv_subgrp_logical_and(u32 e, u32 op, b32 v);\n",
"b32 aclspv_subgrp_logical_or(u32 e, u32 op, b32 v);\n",
"b32 aclspv_subgrp_logical_xor(u32 e, u32 op, b32 v);\n",

/** ---- quad ---- */
"u32 aclspv_subgrp_quad_broadcast(u32 e, u32 v, u32 i);\n",
"u32 aclspv_subgrp_quad_swap(u32 e, u32 v, u32 d);\n",
"b32 aclspv_subgrp_quad_all(b32 p);\n",
"b32 aclspv_subgrp_quad_any(b32 p);\n",

/** ---- KHR / EXT ---- */
"u32 aclspv_subgrp_rotate(u32 e, u32 v, u32 d);\n",
"u32 aclspv_subgrp_rotate_cl(u32 e, u32 v, u32 d, u32 n);\n",
"u32 aclspv_subgrp_partition(u32 v);\n",

"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"void t_subgrp(\n",
"    __attribute__((annotate(\"aclspv_storage_class(4)\"))) u32* w\n",
") {\n",
"    u32 v = *w;\n",
"    b32 p = v != 0;\n",
"    u32x4 m = aclspv_subgrp_ballot(3, p);\n",
"    u32 acc = 0;\n",
"    acc += (u32)aclspv_subgrp_elect(3);\n",
"    acc += (u32)aclspv_subgrp_all(3, p);\n",
"    acc += (u32)aclspv_subgrp_any(3, p);\n",
"    acc += (u32)aclspv_subgrp_all_equal(3, v);\n",
"    acc += (u32)aclspv_subgrp_inverse_ballot(3, m);\n",
"    acc += (u32)aclspv_subgrp_ballot_bit_extract(3, m, v);\n",
"    acc += aclspv_subgrp_ballot_bit_count(3, 0, m);\n",
"    acc += aclspv_subgrp_ballot_find_lsb(3, m);\n",
"    acc += aclspv_subgrp_ballot_find_msb(3, m);\n",
"    acc += aclspv_subgrp_broadcast(3, v, 0);\n",
"    acc += aclspv_subgrp_broadcast_first(3, v);\n",
"    acc += aclspv_subgrp_shuffle(3, v, 0);\n",
"    acc += aclspv_subgrp_shuffle_xor(3, v, 1);\n",
"    acc += aclspv_subgrp_shuffle_up(3, v, 1);\n",
"    acc += aclspv_subgrp_shuffle_down(3, v, 1);\n",
"    acc += aclspv_subgrp_iadd(3, 0, v);\n",
"    acc += (u32)aclspv_subgrp_fadd(3, 0, (f32)v);\n",
"    acc += aclspv_subgrp_imul(3, 0, v);\n",
"    acc += (u32)aclspv_subgrp_fmul(3, 0, (f32)v);\n",
"    acc += (u32)aclspv_subgrp_smin(3, 0, (i32)v);\n",
"    acc += aclspv_subgrp_umin(3, 0, v);\n",
"    acc += (u32)aclspv_subgrp_fmin(3, 0, (f32)v);\n",
"    acc += (u32)aclspv_subgrp_smax(3, 0, (i32)v);\n",
"    acc += aclspv_subgrp_umax(3, 0, v);\n",
"    acc += (u32)aclspv_subgrp_fmax(3, 0, (f32)v);\n",
"    acc += aclspv_subgrp_bitwise_and(3, 0, v);\n",
"    acc += aclspv_subgrp_bitwise_or(3, 0, v);\n",
"    acc += aclspv_subgrp_bitwise_xor(3, 0, v);\n",
"    acc += (u32)aclspv_subgrp_logical_and(3, 0, p);\n",
"    acc += (u32)aclspv_subgrp_logical_or(3, 0, p);\n",
"    acc += (u32)aclspv_subgrp_logical_xor(3, 0, p);\n",
"    acc += aclspv_subgrp_quad_broadcast(3, v, 0);\n",
"    acc += aclspv_subgrp_quad_swap(3, v, 0);\n",
"    acc += (u32)aclspv_subgrp_quad_all(p);\n",
"    acc += (u32)aclspv_subgrp_quad_any(p);\n",
"    acc += aclspv_subgrp_rotate(3, v, 1);\n",
"    acc += aclspv_subgrp_rotate_cl(3, v, 1, 2);\n",
"    acc += aclspv_subgrp_partition(v);\n",
"    *w = acc + m[0] + m[1] + m[2] + m[3];\n",
"}\n"
};

/** join the source lines into one buffer. */
static char* s_join(
		const char* const*	rd_part,
		size_t			c_part
		) {
	size_t	total = 0;
	size_t	off = 0;
	size_t	i;
	char*	buf;

	for(i = 0; i < c_part; ++i)
		total += strlen(rd_part[i]);

	buf = (char*)malloc(total + 1);
	if(!buf)
		return 0;

	for(i = 0; i < c_part; ++i) {
		const size_t n = strlen(rd_part[i]);

		memcpy(&buf[off], rd_part[i], n);
		off += n;
	}

	buf[off] = '\0';
	return buf;
}

/** true when the module declares `c_cap`. */
static int s_has_capability(
		const aclspv::wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_cap
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpCapability
				&& wc == 2 && rd[i + 1] == (aclspv_wrd_t)c_cap)
			return 1;

		i += wc;
	}

	return 0;
}

/** true when the module names `c_ext` in an OpExtension. */
static int s_has_extension(
		const aclspv::wrd_t*	rd,
		aclspv_wrdcount_t	c,
		const char*		c_ext
		) {
	/** the name is a null-terminated string packed into words. */
	const aclspv_wrdcount_t LEN
		= (aclspv_wrdcount_t)((strlen(c_ext) + 1u + 3u) / 4u);
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpExtension
				&& wc == 1u + LEN) {
			const char* const S = (const char*)(const void*)&rd[i + 1];

			if(!strncmp(S, c_ext, strlen(c_ext)))
				return 1;
		}

		i += wc;
	}

	return 0;
}

/** number of `c_op` instructions whose word count is `c_wc`. */
static aclspv_wrdcount_t s_count_op_wc(
		const aclspv::wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_op,
		unsigned		c_wc
		) {
	aclspv_wrdcount_t i = 5;
	aclspv_wrdcount_t n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == c_op && wc == c_wc)
			++n;

		i += wc;
	}

	return n;
}

/** the word count of the first `c_op` instruction, or 0. */
static unsigned s_first_wc(
		const aclspv::wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_op
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == c_op)
			return wc;

		i += wc;
	}

	return 0;
}

int main(void);

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	char*			src;
	aclspv_compile_t	RET;
	aclspv::wrd_t*		spirv0 = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	unsigned		i;

	/** every instruction, with the word count SPIR-V gives it: the operand
	 * count is what "the scope is an id and the operation a literal" looks
	 * like from the outside. */
	struct {
		unsigned	m_op;
		unsigned	m_wc;
	} const INST[] = {
		/** [type][result][execution] */
		{ SpvOpGroupNonUniformElect, 4 },
		/** [type][result][execution][predicate|value] */
		{ SpvOpGroupNonUniformAll, 5 },
		{ SpvOpGroupNonUniformAny, 5 },
		{ SpvOpGroupNonUniformAllEqual, 5 },
		{ SpvOpGroupNonUniformBroadcastFirst, 5 },
		{ SpvOpGroupNonUniformInverseBallot, 5 },
		{ SpvOpGroupNonUniformBallotFindLSB, 5 },
		{ SpvOpGroupNonUniformBallotFindMSB, 5 },
		/** [type][result][execution][value][x] */
		{ SpvOpGroupNonUniformBallot, 5 },
		{ SpvOpGroupNonUniformBroadcast, 6 },
		{ SpvOpGroupNonUniformShuffle, 6 },
		{ SpvOpGroupNonUniformShuffleXor, 6 },
		{ SpvOpGroupNonUniformShuffleUp, 6 },
		{ SpvOpGroupNonUniformShuffleDown, 6 },
		{ SpvOpGroupNonUniformBallotBitExtract, 6 },
		{ SpvOpGroupNonUniformQuadBroadcast, 6 },
		{ SpvOpGroupNonUniformQuadSwap, 6 },
		/** [type][result][execution][operation][value] */
		{ SpvOpGroupNonUniformBallotBitCount, 6 },
		{ SpvOpGroupNonUniformIAdd, 6 },
		{ SpvOpGroupNonUniformFAdd, 6 },
		{ SpvOpGroupNonUniformIMul, 6 },
		{ SpvOpGroupNonUniformFMul, 6 },
		{ SpvOpGroupNonUniformSMin, 6 },
		{ SpvOpGroupNonUniformUMin, 6 },
		{ SpvOpGroupNonUniformFMin, 6 },
		{ SpvOpGroupNonUniformSMax, 6 },
		{ SpvOpGroupNonUniformUMax, 6 },
		{ SpvOpGroupNonUniformFMax, 6 },
		{ SpvOpGroupNonUniformBitwiseAnd, 6 },
		{ SpvOpGroupNonUniformBitwiseOr, 6 },
		{ SpvOpGroupNonUniformBitwiseXor, 6 },
		{ SpvOpGroupNonUniformLogicalAnd, 6 },
		{ SpvOpGroupNonUniformLogicalOr, 6 },
		{ SpvOpGroupNonUniformLogicalXor, 6 },
		/** quad control: NO execution scope */
		{ SpvOpGroupNonUniformQuadAllKHR, 4 },
		{ SpvOpGroupNonUniformQuadAnyKHR, 4 },
		/** KHR / EXT. the rotate is checked separately: the same NAME serves
		 * the plain and the clustered form, so it appears twice. */
		{ SpvOpGroupNonUniformPartitionEXT, 4 }
	};

	acltestcfg();

	src = s_join(S_SRC_SUBGRP,
			sizeof(S_SRC_SUBGRP) / sizeof(S_SRC_SUBGRP[0]));
	if(!src) {
		fputs("[subgrp] cannot join the source\n", stderr);
		return EXIT_FAILURE;
	}

	files[0].Contents	= src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	{
		aclspv::ctx CTX(aclspv::usrcfg_t()
				.flag0(ACLSPV_CTX_FLAG0_SYMBOL)
				.spirv_ver(1, 3));

		RET = CTX.build3(files, 2, ARG, 1, 0);
		free(src);

		printf("aclspv_compile: %d\n", (int)RET);

		if(RET != ACLSPV_COMPILE_OK) {
			fprintf(stderr, "[subgrp] compile failed: %d\n", (int)RET);
			return EXIT_FAILURE;
		}

		RET = CTX.dump_output(count, spirv0);
		if(RET != ACLSPV_COMPILE_OK || !spirv0) {
			fprintf(stderr, "[subgrp] dump failed: %d\n", (int)RET);
			return EXIT_FAILURE;
		}
	}

	printf("output spirv: %p, %u\n", (void*)spirv0, count);

	if(acltest_spirv_scan(spirv0, count, &stats) != 0) {
		fputs("[subgrp] malformed spir-v instruction stream\n", stderr);
		free(spirv0);
		return EXIT_FAILURE;
	}

	/** `GroupNonUniform` is the prerequisite every subclass names, so it must
	 * be there and so must the subclass the instructions need. */
	if(!s_has_capability(spirv0, count, (unsigned)SpvCapabilityGroupNonUniform)) {
		fputs("[subgrp] the module does not declare GroupNonUniform\n", stderr);
		free(spirv0);
		return EXIT_FAILURE;
	}

	{
		static const unsigned CAPS[] = {
			SpvCapabilityGroupNonUniformVote,
			SpvCapabilityGroupNonUniformBallot,
			SpvCapabilityGroupNonUniformShuffle,
			SpvCapabilityGroupNonUniformShuffleRelative,
			SpvCapabilityGroupNonUniformArithmetic,
			SpvCapabilityGroupNonUniformQuad,
			SpvCapabilityQuadControlKHR,
			SpvCapabilityGroupNonUniformRotateKHR,
			SpvCapabilityGroupNonUniformPartitionedEXT
		};

		for(i = 0; i < (unsigned)(sizeof(CAPS) / sizeof(CAPS[0])); ++i) {
			if(!s_has_capability(spirv0, count, CAPS[i])) {
				fprintf(stderr
						, "[subgrp] the module does not declare capability %u\n"
						, CAPS[i]);
				free(spirv0);
				return EXIT_FAILURE;
			}
		}
	}

	/** a KHR or EXT capability is added together with the extension that
	 * defines it; a module with one and not the other is refused. */
	{
		static const char* const EXTS[] = {
			"SPV_KHR_quad_control",
			"SPV_KHR_subgroup_rotate",
			"SPV_EXT_shader_subgroup_partitioned"
		};

		for(i = 0; i < (unsigned)(sizeof(EXTS) / sizeof(EXTS[0])); ++i) {
			if(!s_has_extension(spirv0, count, EXTS[i])) {
				fprintf(stderr
						, "[subgrp] the module does not name %s\n"
						, EXTS[i]);
				free(spirv0);
				return EXIT_FAILURE;
			}
		}
	}

	for(i = 0; i < (unsigned)(sizeof(INST) / sizeof(INST[0])); ++i) {
		const unsigned N = acltest_spirv_count_op(spirv0, count, INST[i].m_op);
		const unsigned WC = s_first_wc(spirv0, count, INST[i].m_op);

		if(N != 1) {
			fprintf(stderr, "[subgrp] opcode %u appears %u times, expected 1\n"
					, INST[i].m_op, N);
			free(spirv0);
			return EXIT_FAILURE;
		}

		if(WC != INST[i].m_wc) {
			fprintf(stderr, "[subgrp] opcode %u is [op|%u], expected [op|%u]\n"
					, INST[i].m_op, WC, INST[i].m_wc);
			free(spirv0);
			return EXIT_FAILURE;
		}
	}

	/** `aclspv_subgrp_rotate` appears twice: `(e, v, d)` and `(e, v, d, n)`.
	 * the cluster size is the only difference, so the two word counts are what
	 * says the optional operand was emitted — or not. */
	if(acltest_spirv_count_op(spirv0, count,
				(unsigned)SpvOpGroupNonUniformRotateKHR) != 2u) {
		fputs("[subgrp] the rotated forms are not two instructions\n", stderr);
		free(spirv0);
		return EXIT_FAILURE;
	}

	{
		/** [op|6][type][result][execution][value][delta], and one more for
		 * the cluster size. */
		const aclspv_wrdcount_t C6 = s_count_op_wc(spirv0, count,
				(unsigned)SpvOpGroupNonUniformRotateKHR, 6);
		const aclspv_wrdcount_t C7 = s_count_op_wc(spirv0, count,
				(unsigned)SpvOpGroupNonUniformRotateKHR, 7);

		if(C6 != 1u || C7 != 1u) {
			fprintf(stderr
					, "[subgrp] the rotated forms are [op|6]x%u and [op|7]x%u, expected 1 each\n"
					, (unsigned)C6, (unsigned)C7);
			free(spirv0);
			return EXIT_FAILURE;
		}
	}

	{
		std::ofstream ofs(ACLTEST_OUT, std::ios::binary);

		if(!ofs.is_open()) {
			fprintf(stderr, "[subgrp] cannot write %s\n", ACLTEST_OUT);
			free(spirv0);
			return EXIT_FAILURE;
		}

		ofs.write(reinterpret_cast<char*>(spirv0),
				static_cast<std::streamsize>(
					static_cast<size_t>(count) * sizeof(aclspv::wrd_t)));
	}

	free(spirv0);
	return EXIT_SUCCESS;
}
