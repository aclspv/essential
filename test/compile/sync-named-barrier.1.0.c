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
 * the named-barrier builtins:
 *
 *   aclspv_nbar_init(n)        -> OpNamedBarrierInitialize   (a value)
 *   aclspv_nmembar(bar, m, s)  -> OpMemoryNamedBarrier        (a statement)
 *
 * `aclspv_nbar` is an OPAQUE type: c spells it as a void pointer carrying an
 * `annotate("aclspv_nbar")`, and the compiler emits `OpTypeNamedBarrier` for
 * it. the type is abstract — zero size — and `NamedBarrier` only exists from
 * SPIR-V 1.1, so the module version is raised for the case.
 *
 * `NamedBarrier` also requires the Kernel capability, whose modules forbid
 * SIGNED integer types. the count is read from the `u32` output pointer, so no
 * integer literal mints `OpTypeInt 32 1` — a literal `1` would, and a validator
 * rejects the module.
 *
 * the shapes checked here:
 *   - exactly one OpTypeNamedBarrier, and a NamedBarrier capability.
 *   - OpNamedBarrierInitialize [op|4][type][result][count], its Result Type
 *     being the named-barrier type.
 *   - OpMemoryNamedBarrier   [op|4][bar][scope][semantics], the first operand
 *     being the value OpNamedBarrierInitialize produced.
 *   - the declared prototypes did not become imports: one OpFunction.
 * */
static const char* const s_lines_nbar[] = {
"typedef unsigned int u32;\n",
"typedef __attribute__((annotate(\"aclspv_nbar\"))) void* aclspv_nbar;\n",
"aclspv_nbar aclspv_nbar_init(u32 n);\n",
"void aclspv_nmembar(aclspv_nbar bar, u32 m, u32 s);\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1, 1, 1)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"void t_nbar(\n",
"    __attribute__((annotate(\"aclspv_storage_class(3)\"))) u32* out\n",
") {\n",
"    u32 n = *out;\n",
"    aclspv_nbar b = aclspv_nbar_init(n);\n",
"    aclspv_nmembar(b, 2, 264);\n",
"    aclspv_nmembar(aclspv_nbar_init(n), 2, 264);\n",
"    *out = n;\n",
"}\n",
};
static char s_src_nbar[2048];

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

/** the result id of the first `c_op` instruction, or 0. */
static aclspv_wrd_t s_first_result(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_op
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == c_op) {
			/** [op][result] — the type-only instructions. */
			if(c_op == (unsigned)SpvOpTypeNamedBarrier)
				return rd[i + 1];

			/** [op][result type][result] — the value ones. */
			return wc >= 3 ? rd[i + 2] : 0;
		}

		i += wc;
	}

	return 0;
}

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
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	aclspv_wrd_t		WR_INIT[4];
	aclspv_wrd_t		WR_MEM[4];
	aclspv_wrd_t		TY_NBAR;

	acltestcfg();
	acltest_concat(s_src_nbar, s_lines_nbar, (unsigned)(sizeof(s_lines_nbar) / sizeof(s_lines_nbar[0])));

	files[0].Contents	= s_src_nbar;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(s_src_nbar);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	memset(&usrcfg, 0, sizeof(usrcfg));

	/** `NamedBarrier` is missing before SPIR-V 1.1, and the GLSL450 memory
	 * model lets the count keep its c signedness (a literal is an `int`). */
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_ver_spv = aclspv_ver_spv(1, 1);
	usrcfg.m_mdl_mem = SpvMemoryModelGLSL450;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[nbar] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	aclspv_fini_ctx(&CTX);

	{
		const aclspv_compile_t RET = CTX.m_err;
		unsigned c_fn;
		unsigned c_call;
		unsigned c_ty;
		unsigned c_init;
		unsigned c_mem;

		printf("aclspv_compile: %d\n", (int)RET);
		printf("output spirv: %p, %u\n", (void*)spirv, count);

		if(RET != ACLSPV_COMPILE_OK) {
			fprintf(stderr, "[nbar] compile failed: %d\n", (int)RET);
			return EXIT_FAILURE;
		}

		if(!spirv) {
			fputs("[nbar] compile produced no spir-v\n", stderr);
			return EXIT_FAILURE;
		}

		if(acltest_spirv_scan(spirv, count, &stats) != 0) {
			fputs("[nbar] malformed spir-v instruction stream\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}

		c_fn	= acltest_spirv_count_op(spirv, count, (unsigned)SpvOpFunction);
		c_call	= acltest_spirv_count_op(spirv, count, (unsigned)SpvOpFunctionCall);
		c_ty	= acltest_spirv_count_op(spirv, count, (unsigned)SpvOpTypeNamedBarrier);
		c_init	= acltest_spirv_count_op(spirv, count, (unsigned)SpvOpNamedBarrierInitialize);
		c_mem	= acltest_spirv_count_op(spirv, count, (unsigned)SpvOpMemoryNamedBarrier);

		printf("nbar: ty=%u init=%u mem=%u fn=%u call=%u\n"
				, c_ty, c_init, c_mem, c_fn, c_call);

		/** one named-barrier type, two initialisations, two waits. */
		if(c_ty != 1 || c_init != 2 || c_mem != 2) {
			fprintf(stderr
					, "[nbar] expected ty 1, init 2, mem 2; got %u %u %u\n"
					, c_ty, c_init, c_mem);
			free(spirv);
			return EXIT_FAILURE;
		}

		if(!s_has_capability(spirv, count, (unsigned)SpvCapabilityNamedBarrier)) {
			fputs("[nbar] no NamedBarrier capability\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}

		/** the declared prototypes must not have become imports. */
		if(c_fn != 1 || c_call != 0) {
			fprintf(stderr
					, "[nbar] functions %u, calls %u; expected 1 and 0\n"
					, c_fn, c_call);
			free(spirv);
			return EXIT_FAILURE;
		}

		TY_NBAR = s_first_result(spirv, count, (unsigned)SpvOpTypeNamedBarrier);

		if(!TY_NBAR) {
			fputs("[nbar] OpTypeNamedBarrier has no result id\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}

		/** [op|4][result type][result][subgroup count]. */
		if(s_first_op(spirv, count
					, (unsigned)SpvOpNamedBarrierInitialize, WR_INIT, 4) != 0) {
			fputs("[nbar] OpNamedBarrierInitialize is not [op|4][3 words]\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}

		if(WR_INIT[1] != TY_NBAR) {
			fprintf(stderr
					, "[nbar] OpNamedBarrierInitialize result type is %u, expected %u\n"
					, (unsigned)WR_INIT[1], (unsigned)TY_NBAR);
			free(spirv);
			return EXIT_FAILURE;
		}

		/** [op|4][named barrier][memory scope][semantics]: the FIRST operand
		 * is the value the initialisation produced, not a constant. */
		if(s_first_op(spirv, count
					, (unsigned)SpvOpMemoryNamedBarrier, WR_MEM, 4) != 0) {
			fputs("[nbar] OpMemoryNamedBarrier is not [op|4][3 words]\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}

		if(WR_MEM[1] != WR_INIT[2]) {
			fprintf(stderr
					, "[nbar] OpMemoryNamedBarrier names %u, expected the init result %u\n"
					, (unsigned)WR_MEM[1], (unsigned)WR_INIT[2]);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[nbar] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
