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
#include <stdio.h>
#include <stdlib.h>

#include <acltest/onefile.h>
#include <acltest/compile.h>
#include <acltest/spirv.h>

/**
 * the SPLIT control barrier, from `SPV_EXT_split_barrier`:
 *
 *   aclspv_ctlbar_arrive(e, m, s) -> OpControlBarrierArriveEXT
 *   aclspv_ctlbar_wait(e, m, s)   -> OpControlBarrierWaitEXT
 *
 * `aclspv_ctlbar` broken in two. both are `[op|4][execution][memory][semantics]`
 * with no Result Type and no Result, and both take their words as CONSTANTS.
 *
 * the case checks:
 *   - both instructions exist with a word count of 4 and the expected words.
 *   - the module declares `SplitBarrierEXT` and `SPV_EXT_split_barrier`.
 *   - `aclspv_ctlbar_arrive` is not read as `aclspv_ctlbar` (a prefix match
 *     would have emitted OpControlBarrier instead): no OpControlBarrier.
 *   - the declared prototypes did not become imports: one OpFunction.
 * */
static const char s_src_split[] =
"typedef unsigned int u32;\n"
"void aclspv_ctlbar_arrive(u32 e, u32 m, u32 s);\n"
"void aclspv_ctlbar_wait(u32 e, u32 m, u32 s);\n"
"__attribute__((annotate(\"aclspv_wrkgroup_size(1, 1, 1)\")))\n"
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n"
"void t_split(\n"
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) u32* out\n"
") {\n"
"    u32 v = *out;\n"
"    aclspv_ctlbar_arrive(2, 2, 264);\n"
"    *out = v;\n"
"    aclspv_ctlbar_wait(2, 2, 264);\n"
"}\n";

/** the words of the first instruction with opcode `c_op`, or -1 when there is
 * none or its word count is not `c_wr`. */
static int s_first_op(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_op,
		aclspv_wrd_t* ae2f_restrict	r_wr,
		unsigned		c_wr
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		unsigned j;

		if(!wc || i + wc > c)
			return -1;

		if((unsigned)(rd[i] & 0xffff) == c_op) {
			if(wc != c_wr)
				return -1;

			for(j = 0; j < c_wr; ++j)
				r_wr[j] = rd[i + j];

			return 0;
		}

		i += wc;
	}

	return -1;
}

/** the value of `c_id` as an OpConstant of a 32-bit unsigned integer.
 *
 * returns 0 and stores the value when it is exactly that, -1 otherwise. a
 * barrier operand emitted as a literal word instead of an id would land here
 * as an unresolvable id, which is what this rejects.
 * */
static int s_const_u32(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		aclspv_wrd_t		c_id,
		aclspv_wrd_t* ae2f_restrict	r_val
		) {
	aclspv_wrdcount_t	i = 5;
	aclspv_wrd_t		ty = 0;

	if(!c_id)
		return -1;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return -1;

		/** OpTypeInt [op|4][result][width][signedness] */
		if(op == (unsigned)SpvOpTypeInt && wc == 4
				&& rd[i + 2] == 32u && rd[i + 3] == 0u)
			ty = rd[i + 1];

		/** OpConstant [op|4][result type][result][value] */
		if(op == (unsigned)SpvOpConstant && wc == 4
				&& rd[i + 2] == c_id) {
			if(!ty || rd[i + 1] != ty)
				return -1;

			*r_val = rd[i + 3];
			return 0;
		}

		i += wc;
	}

	return -1;
}

/** `c_num` operands of `WR` (from index 1) must be the given values. */
static int s_check_operands(
		const char*		c_what,
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		const aclspv_wrd_t*	WR,
		unsigned		c_num,
		const aclspv_wrd_t*	c_want
		) {
	unsigned i;

	for(i = 0; i < c_num; ++i) {
		aclspv_wrd_t VAL;

		if(s_const_u32(rd, c, WR[1 + i], &VAL) != 0) {
			fprintf(stderr
					, "[split] %s operand %u is not an unsigned constant\n"
					, c_what, i);
			return -1;
		}

		if(VAL != c_want[i]) {
			fprintf(stderr
					, "[split] %s operand %u is %u, expected %u\n"
					, c_what, i, (unsigned)VAL, (unsigned)c_want[i]);
			return -1;
		}
	}

	return 0;
}

/** 1 when the module declares `c_ext` with `OpExtension`. */
static int s_has_extension(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		const char*		c_ext
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == (unsigned)SpvOpExtension) {
			const char* const STR = (const char*)&rd[i + 1];
			const aclspv_wrdcount_t MAX = (wc - 1u) * 4u;
			aclspv_wrdcount_t j = 0;

			while(j < MAX && c_ext[j] && STR[j] == c_ext[j])
				++j;

			if(j < MAX && !c_ext[j] && !STR[j])
				return 1;
		}

		i += wc;
	}

	return 0;
}

/** 1 when the module declares capability `c_cap`. */
static int s_has_capability(
		const aclspv_wrd_t*	rd,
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

int main(void);

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	unsigned		c_arr;
	unsigned		c_wait;
	unsigned		c_ctl;
	unsigned		c_fn;
	aclspv_wrd_t		WR[4];

	/** the words written at the call sites, in instruction order. */
	static const aclspv_wrd_t WORDS[] = { 2u, 2u, 264u };

	acltestcfg();

	files[0].Contents	= s_src_split;
	files[0].Filename	= "main.c";
	files[0].Length		= sizeof(s_src_split) - 1;

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	RET = dbg_aclspv_compile(
			files
			, 2
			, ARG
			, 1
			, &count
			, &spirv
			, 0
			, 0
			);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[split] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[split] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[split] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	c_arr	= acltest_spirv_count_op(spirv, count, (unsigned)SpvOpControlBarrierArriveEXT);
	c_wait	= acltest_spirv_count_op(spirv, count, (unsigned)SpvOpControlBarrierWaitEXT);
	c_ctl	= acltest_spirv_count_op(spirv, count, (unsigned)SpvOpControlBarrier);
	c_fn	= acltest_spirv_count_op(spirv, count, (unsigned)SpvOpFunction);

	printf("arrive=%u wait=%u ctlbar=%u fn=%u\n", c_arr, c_wait, c_ctl, c_fn);

	if(c_arr != 1 || c_wait != 1 || c_ctl != 0) {
		fprintf(stderr
				, "[split] arrive %u, wait %u, ctlbar %u (expected 1, 1, 0)\n"
				, c_arr, c_wait, c_ctl);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_capability(spirv, count, (unsigned)SpvCapabilitySplitBarrierEXT)) {
		fputs("[split] no SplitBarrierEXT capability\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_extension(spirv, count, "SPV_EXT_split_barrier")) {
		fputs("[split] SPV_EXT_split_barrier extension is not declared\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the declared prototypes must not have become imports. */
	if(c_fn != 1) {
		fprintf(stderr
				, "[split] functions: %u, expected 1 (the entry point)\n"
				, c_fn);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_first_op(spirv, count
				, (unsigned)SpvOpControlBarrierArriveEXT, WR, 4) != 0) {
		fputs("[split] OpControlBarrierArriveEXT is not [op|4][3 words]\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_check_operands("OpControlBarrierArriveEXT", spirv, count, WR, 3, WORDS) != 0) {
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_first_op(spirv, count
				, (unsigned)SpvOpControlBarrierWaitEXT, WR, 4) != 0) {
		fputs("[split] OpControlBarrierWaitEXT is not [op|4][3 words]\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_check_operands("OpControlBarrierWaitEXT", spirv, count, WR, 3, WORDS) != 0) {
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[split] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
