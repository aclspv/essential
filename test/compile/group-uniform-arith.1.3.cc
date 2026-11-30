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
 * the UNIFORM group builtins that carry a `GroupOperation` — SPIR-V 3.3.21:
 *
 *	iadd / fadd / fmin / umin / smin / fmax / umax / smax
 *
 * `OpGroupIAdd` and its siblings are the `Groups` capability, but their
 * `Operation` OPERAND is enabled by `Kernel` or by one of the shader
 * non-uniform capabilities — never by `Groups` alone. a shader module
 * therefore needs `GroupNonUniformArithmetic`, which drags in `GroupNonUniform`
 * and with it spir-v 1.3. that is why this case runs at 1.3 and the plain
 * `all` / `any` / `broadcast` case runs at 1.0.
 *
 * what this case pins:
 *
 *   - the argument order is the SPIR-V OPERAND order: exec, then the
 *     `GroupOperation` word, then the value;
 *   - the scope is an ID of a u32 OpConstant while the operation is a LITERAL
 *     word, so both shapes coexist in one instruction;
 *   - the module gains `Groups` AND `GroupNonUniformArithmetic`, and the
 *     arithmetic family is the instruction the call named.
 *
 * the module is also handed to spirv-val by the test target.
 * */
static const char* const S_SRC_GRP_ARITH[] = {
"typedef unsigned int u32;\n",
"typedef int i32;\n",
"typedef float f32;\n",

/** the declarations are the USER's: a lowered name is never defined. */
"u32 aclspv_grp_iadd(u32 e, u32 op, u32 x);\n",
"f32 aclspv_grp_fadd(u32 e, u32 op, f32 x);\n",
"f32 aclspv_grp_fmin(u32 e, u32 op, f32 x);\n",
"u32 aclspv_grp_umin(u32 e, u32 op, u32 x);\n",
"i32 aclspv_grp_smin(u32 e, u32 op, i32 x);\n",
"f32 aclspv_grp_fmax(u32 e, u32 op, f32 x);\n",
"u32 aclspv_grp_umax(u32 e, u32 op, u32 x);\n",
"i32 aclspv_grp_smax(u32 e, u32 op, i32 x);\n",

"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"void t_grp_arith(\n",
"    __attribute__((annotate(\"aclspv_storage_class(4)\"))) u32* w\n",
") {\n",
"    u32 v = *w;\n",
"    u32 d = aclspv_grp_iadd(2, 0, v);\n",
"    f32 e = aclspv_grp_fadd(2, 0, (f32)v);\n",
"    f32 f = aclspv_grp_fmin(2, 0, (f32)v);\n",
"    u32 g = aclspv_grp_umin(2, 1, v);\n",
"    i32 h = aclspv_grp_smin(2, 1, (i32)v);\n",
"    f32 i = aclspv_grp_fmax(2, 2, (f32)v);\n",
"    u32 j = aclspv_grp_umax(2, 2, v);\n",
"    i32 k = aclspv_grp_smax(2, 2, (i32)v);\n",
"    *w = d + g + j + (u32)h + (u32)k\n",
"        + (u32)e + (u32)f + (u32)i;\n",
"}\n"
};

/** the words of the first instruction with opcode `c_op`, or -1 when there is
 * none or its word count is not `c_wr`. */
static int s_first_op(
		const aclspv::wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_op,
		aclspv::wrd_t*		r_wr,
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
		const aclspv::wrd_t*	rd,
		aclspv_wrdcount_t	c,
		aclspv_wrd_t		c_id,
		aclspv_wrd_t*		r_val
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

		if(op == (unsigned)SpvOpTypeInt && wc == 4
				&& rd[i + 2] == 32u && rd[i + 3] == 0u)
			ty = rd[i + 1];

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

/** join the source lines into one buffer.
 *
 * strict c90 only guarantees 509 characters per string literal, so the shader
 * is assembled from an array of shorter lines at run time.
 * */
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
	aclspv::wrd_t*		spirv0 = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	aclspv::wrd_t		WR[6];
	aclspv_wrd_t		VAL;
	unsigned		i;

	/** the arithmetic family, in the order the shader names it, with the
	 * operation word each call wrote. */
	struct {
		unsigned	m_op;
		aclspv_wrd_t	m_grp_op;
	} const INST[] = {
		{ SpvOpGroupIAdd, SpvGroupOperationReduce },
		{ SpvOpGroupFAdd, SpvGroupOperationReduce },
		{ SpvOpGroupFMin, SpvGroupOperationReduce },
		{ SpvOpGroupUMin, SpvGroupOperationInclusiveScan },
		{ SpvOpGroupSMin, SpvGroupOperationInclusiveScan },
		{ SpvOpGroupFMax, SpvGroupOperationExclusiveScan },
		{ SpvOpGroupUMax, SpvGroupOperationExclusiveScan },
		{ SpvOpGroupSMax, SpvGroupOperationExclusiveScan }
	};

	acltestcfg();

	src = s_join(S_SRC_GRP_ARITH,
			sizeof(S_SRC_GRP_ARITH) / sizeof(S_SRC_GRP_ARITH[0]));
	if(!src) {
		fputs("[grp-arith] cannot join the source\n", stderr);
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
			fprintf(stderr, "[grp-arith] compile failed: %d\n", (int)RET);
			return EXIT_FAILURE;
		}

		RET = CTX.dump_output(count, spirv0);
		if(RET != ACLSPV_COMPILE_OK || !spirv0) {
			fprintf(stderr, "[grp-arith] dump failed: %d\n", (int)RET);
			return EXIT_FAILURE;
		}
	}

	printf("output spirv: %p, %u\n", (void*)spirv0, count);

	if(acltest_spirv_scan(spirv0, count, &stats) != 0) {
		fputs("[grp-arith] malformed spir-v instruction stream\n", stderr);
		free(spirv0);
		return EXIT_FAILURE;
	}

	/** `Groups` is the instruction's capability; `GroupNonUniformArithmetic`
	 * is what enables its `Operation` operand in a shader module. */
	if(acltest_spirv_count_op(spirv0, count, (unsigned)SpvOpCapability) < 1) {
		fputs("[grp-arith] the module declares no capability\n", stderr);
		free(spirv0);
		return EXIT_FAILURE;
	}

	for(i = 0; i < (unsigned)(sizeof(INST) / sizeof(INST[0])); ++i) {
		const unsigned N = acltest_spirv_count_op(spirv0, count, INST[i].m_op);

		if(N != 1) {
			fprintf(stderr, "[grp-arith] opcode %u appears %u times, expected 1\n"
					, INST[i].m_op, N);
			free(spirv0);
			return EXIT_FAILURE;
		}

		/** [op|6][type][result][execution][operation][x] */
		if(s_first_op(spirv0, count, INST[i].m_op, WR, 6) != 0) {
			fprintf(stderr, "[grp-arith] opcode %u is not [op|6]\n"
					, INST[i].m_op);
			free(spirv0);
			return EXIT_FAILURE;
		}

		if(WR[4] != INST[i].m_grp_op) {
			fprintf(stderr
					, "[grp-arith] opcode %u's operation is %u, expected the literal %u\n"
					, INST[i].m_op
					, (unsigned)WR[4]
					, (unsigned)INST[i].m_grp_op);
			free(spirv0);
			return EXIT_FAILURE;
		}

		if(s_const_u32(spirv0, count, WR[3], &VAL) != 0 || VAL != 2u) {
			fprintf(stderr
					, "[grp-arith] opcode %u's execution scope is not the u32 constant 2\n"
					, INST[i].m_op);
			free(spirv0);
			return EXIT_FAILURE;
		}
	}

	{
		std::ofstream ofs(ACLTEST_OUT, std::ios::binary);

		if(!ofs.is_open()) {
			fprintf(stderr, "[grp-arith] cannot write %s\n", ACLTEST_OUT);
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
