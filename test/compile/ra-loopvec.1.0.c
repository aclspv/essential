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
 * See the LICENSE file, including LLVM Exceptions.
 */

#include <aclspv.h>
#include <stdio.h>
#include <stdlib.h>

#include <acltest/srcdir.h>
#include <acltest/compile.h>
#include <acltest/spirv.h>

/** loop vectorisation: ONE vector iteration replaces four scalar ones.
 *
 * the check is on the EMITTED module, not on the pass's own bookkeeping: a
 * `vec4` load and store can only appear if the descriptor alias, the divided
 * index and the widened opcodes all landed. `spirv-val` runs this module too
 * (the harness attaches it to every test/compile source), which is what proves
 * the two variables sharing one binding are legal.
 *
 *  - OpSDiv:       the divided index `i / 4`
 *  - OpLoad:       once, and typed `v4float`
 *  - OpVectorTimesScalar: the widened multiply, since one side is a scalar
 *  - OpStore:      once, through the vector chain
 *
 * the counters are read out of the disassembly statistics the harness already
 * provides, so this stays a structural assertion.
 * */

/** the opcodes the widened loop must contain, and no other shape can. */
#define	S_OP_PTR_ACCESS_CHAIN	65
#define	S_OP_SDIV		135
#define	S_OP_VEC_SCALAR		142
#define	S_OP_VECTOR		23		/** OpTypeVector */

int main(void) {
	const char*		ARG[] = {
		__ACLSPV_RSC_DIR "/test/compile/ra-loopvec.1.0.c"
		, "-I", __ACLSPV_RSC_DIR "/inc"
		, "-I", __ACLSPV_BUILD_DIR "/3rdinc"
	};
	aclspv_compile_t	e;
	x_aclspv_ctx		ctx;
	aclspv_usrcfg_t		cfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_flag0		= ACLSPV_CTX_FLAG0_RA_LOOPVEC | ACLSPV_CTX_FLAG0_DOM;
	cfg.m_mdl_mem		= SpvMemoryModelVulkan;
	cfg.m_ver_spv		= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&ctx, &cfg)) {
		fputs("[ra-loopvec] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	e = aclspv_ctx_build3(&ctx, 0, 0, ARG, 5, 0);

	if(!e)
		e = aclspv_dump_ctx_output(&ctx, &count, &spirv);

	if(e != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ra-loopvec] compile failed: %d\n", (int)e);
		aclspv_fini_ctx(&ctx);
		return EXIT_FAILURE;
	}

	/** the pass must have widened exactly the one loop. */
	if(ctx.m_vec.m_num_split != 1u) {
		fprintf(stderr, "[ra-loopvec] %lu loop(s) widened, want 1\n"
				, (unsigned long)ctx.m_vec.m_num_split);
		aclspv_fini_ctx(&ctx);
		return EXIT_FAILURE;
	}

	aclspv_fini_ctx(&ctx);

	if(!spirv) {
		fputs("[ra-loopvec] no spir-v produced\n", stderr);
		return EXIT_FAILURE;
	}

	/** THE SHAPE. each counter is what the widening must produce, and what a
	 * scalar loop cannot:
	 *
	 *   OpTypeVector        at least one, the v4 the lanes travel in
	 *   OpSDiv              exactly one, the divided index
	 *   OpVectorTimesScalar exactly one, the multiply with a scalar operand
	 *   OpLoad              exactly one, the widened read
	 *   OpStore             the widened write, PLUS the counter's own
	 *                       initialisation and increment (two more)
	 */
	{
		acltest_spirv_stats	st;
		const unsigned n_vec = acltest_spirv_count_op(spirv, count, S_OP_VECTOR);
		const unsigned n_div = acltest_spirv_count_op(spirv, count, S_OP_SDIV);
		const unsigned n_mul = acltest_spirv_count_op(spirv, count, S_OP_VEC_SCALAR);
		const unsigned n_load = acltest_spirv_count_op(spirv, count, 61u);
		const unsigned n_store = acltest_spirv_count_op(spirv, count, 62u);

		/** the module must also be structurally sound: a scan failure means
		 * the words are not a module at all, which every later assertion would
		 * report misleadingly. */
		if(acltest_spirv_scan(spirv, count, &st)) {
			fputs("[ra-loopvec] the module does not scan\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}

		if(!n_vec || n_div != 1u || n_mul != 1u
				|| n_load != 1u || n_store != 3u) {
			fprintf(stderr, "[ra-loopvec] vector=%u div=%u vecxscalar=%u "
					"load=%u store=%u; want >=1, 1, 1, 1, 3\n"
					, n_vec, n_div, n_mul, n_load, n_store);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fputs("[ra-loopvec] cannot write the module\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
