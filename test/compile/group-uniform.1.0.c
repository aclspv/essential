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
#include <string.h>

#include <acltest/onefile.h>
#include <acltest/compile.h>
#include <acltest/spirv.h>

/**
 * the UNIFORM group builtins (`aclspv_grp_*`) that are `Groups` ALONE — SPIR-V
 * 3.3.21:
 *
 *	all / any / broadcast
 *
 * `Groups` is core in spir-v 1.0, so these run at the default version. the
 * arithmetic forms are NOT here: their `GroupOperation` operand is enabled by
 * `Kernel` or by the shader non-uniform capabilities, never by `Groups` alone,
 * so they need 1.3 without `Kernel` — see group-uniform-arith.1.3.cc.
 *
 * what this case pins:
 *
 *   - the argument order is the SPIR-V OPERAND order: the execution scope
 *     first, then (for the arithmetic forms) the `GroupOperation` word, then
 *     the value;
 *   - the scope is folded into an OpConstant of the u32 parameter type, i.e.
 *     an ID operand, while the `GroupOperation` stays a LITERAL word — the two
 *     sit next to each other in the instruction and are not the same kind;
 *   - the declared prototypes did not become imports: the module holds exactly
 *     the one OpFunction, the entry point.
 *
 * the module is also handed to spirv-val by the test target.
 * */
static const char* const S_SRC_GRP_UNIFORM[] = {
"typedef unsigned int u32;\n",
"typedef int i32;\n",
"typedef float f32;\n",
"typedef _Bool b32;\n",

/** the declarations are the USER's: a lowered name is never defined. */
"b32 aclspv_grp_all(u32 e, b32 p);\n",
"b32 aclspv_grp_any(u32 e, b32 p);\n",
"u32 aclspv_grp_broadcast(u32 e, u32 v, u32 l);\n",

"__attribute__((annotate(\"aclspv_wrkgroup_size(1, 1, 1)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"void t_grp_uniform(\n",
"    __attribute__((annotate(\"aclspv_storage_class(4)\"))) u32* w\n",
") {\n",
"    u32 v = *w;\n",
"    b32 a = aclspv_grp_all(2, v != 0);\n",
"    b32 b = aclspv_grp_any(2, v == 0);\n",
"    u32 c = aclspv_grp_broadcast(2, v, 0);\n",
"    *w = c + (u32)a + (u32)b;\n",
"}\n"
};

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

/** the value of `c_id` as an OpConstant of a 32-bit unsigned integer. */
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

/** true when the module declares `c_cap`. */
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

/** join the source lines into one buffer.
 *
 * strict c90 only guarantees 509 characters per string literal, so the shader
 * is assembled from an array of shorter lines at run time. */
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

int main(void);

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	char*			src;
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	aclspv_wrd_t		WR[6];
	aclspv_wrd_t		VAL;
	unsigned		i;

	/** the words written at the call sites, in module order. */
	static const unsigned OPS[] = {
		SpvOpGroupAll, SpvOpGroupAny, SpvOpGroupBroadcast
	};

	acltestcfg();

	src = s_join(S_SRC_GRP_UNIFORM,
			sizeof(S_SRC_GRP_UNIFORM) / sizeof(S_SRC_GRP_UNIFORM[0]));
	if(!src) {
		fputs("[grp] cannot join the source\n", stderr);
		return EXIT_FAILURE;
	}

	files[0].Contents	= src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(src);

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

	free(src);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[grp] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(!spirv) {
		fputs("[grp] compile produced no spir-v\n", stderr);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[grp] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the uniform instructions are the `Groups` capability, and nothing
	 * else: a non-uniform one would have come from a different prefix. */
	if(!s_has_capability(spirv, count, (unsigned)SpvCapabilityGroups)) {
		fputs("[grp] the module does not declare the Groups capability\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_has_capability(spirv, count, (unsigned)SpvCapabilityGroupNonUniform)) {
		fputs("[grp] a uniform group instruction added GroupNonUniform\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_count_op(spirv, count, (unsigned)SpvOpFunction) != 1) {
		fprintf(stderr, "[grp] functions: %u, expected 1 (the entry point)\n"
				, acltest_spirv_count_op(spirv, count, (unsigned)SpvOpFunction));
		free(spirv);
		return EXIT_FAILURE;
	}

	for(i = 0; i < (unsigned)(sizeof(OPS) / sizeof(OPS[0])); ++i) {
		if(acltest_spirv_count_op(spirv, count, OPS[i]) != 1) {
			fprintf(stderr, "[grp] opcode %u appears %u times, expected 1\n"
					, OPS[i]
					, acltest_spirv_count_op(spirv, count, OPS[i]));
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	/** `OpGroupAll`: [op|5][type][result][execution][predicate]. */
	if(s_first_op(spirv, count, (unsigned)SpvOpGroupAll, WR, 5) != 0) {
		fputs("[grp] OpGroupAll is not [op|5]\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_const_u32(spirv, count, WR[3], &VAL) != 0 || VAL != 2u) {
		fputs("[grp] OpGroupAll's execution scope is not the u32 constant 2\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** `OpGroupBroadcast`: [op|6][type][result][execution][value][local id]. */
	if(s_first_op(spirv, count, (unsigned)SpvOpGroupBroadcast, WR, 6) != 0) {
		fputs("[grp] OpGroupBroadcast is not [op|6]\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_const_u32(spirv, count, WR[3], &VAL) != 0 || VAL != 2u) {
		fputs("[grp] OpGroupBroadcast's execution scope is not the u32 constant 2\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[grp] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
