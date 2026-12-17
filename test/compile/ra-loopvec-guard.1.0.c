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

/** loop vectorisation with the RUNTIME GUARD and the SCALAR EPILOGUE: a loop
 * of six iterations, four lanes. one vector iteration covers 0..3; the
 * remaining two scalar iterations are the epilogue loop.
 *
 * the module is read, not the pass's bookkeeping only: two loops (two
 * OpLoopMerge), one vector multiply, one scalar copy of it, and the modulo
 * that the guard tests every vector iteration.
 *
 *  - OpLoopMerge          twice: the vector loop and the epilogue loop
 *  - OpVectorTimesScalar  once: the widened multiply
 *  - OpFMul               once: the scalar subtract... multiply of the epilogue
 *  - OpSMod               once: the guard's `iv % 4`
 *  - OpLoad               twice: the vector read and the epilogue's scalar read
 *  - OpStore              four times: init, vector write, latch update,
 *                         epilogue write
 * */

#define	S_OP_LOAD		61
#define	S_OP_STORE		62
#define	S_OP_FMUL		133
#define	S_OP_SMOD		139
#define	S_OP_LOOP_MERGE		246
#define	S_OP_VEC_SCALAR		142

int main(void) {
	const char*		ARG[] = {
		__ACLSPV_RSC_DIR "/test/compile/ra-loopvec-guard.1.0.c"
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
		fputs("[ra-loopvec-guard] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	e = aclspv_ctx_build3(&ctx, 0, 0, ARG, 5, 0);

	if(!e)
		e = aclspv_dump_ctx_output(&ctx, &count, &spirv);

	if(e != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[ra-loopvec-guard] compile failed: %d\n", (int)e);
		aclspv_fini_ctx(&ctx);
		return EXIT_FAILURE;
	}

	/** the split was exact and does not apply; the guard and the epilogue
	 * each handled the one loop. */
	if(ctx.m_vec.m_num_split != 0u || ctx.m_vec.m_num_guard != 1u
			|| ctx.m_vec.m_num_epilogue != 1u) {
		fprintf(stderr, "[ra-loopvec-guard] split=%lu guard=%lu epilogue=%lu; "
				"want 0, 1, 1\n"
				, (unsigned long)ctx.m_vec.m_num_split
				, (unsigned long)ctx.m_vec.m_num_guard
				, (unsigned long)ctx.m_vec.m_num_epilogue);
		aclspv_fini_ctx(&ctx);
		return EXIT_FAILURE;
	}

	aclspv_fini_ctx(&ctx);

	if(!spirv) {
		fputs("[ra-loopvec-guard] no spir-v produced\n", stderr);
		return EXIT_FAILURE;
	}

	{
		acltest_spirv_stats	st;
		const unsigned n_load = acltest_spirv_count_op(spirv, count, S_OP_LOAD);
		const unsigned n_store = acltest_spirv_count_op(spirv, count, S_OP_STORE);
		const unsigned n_fmul = acltest_spirv_count_op(spirv, count, S_OP_FMUL);
		const unsigned n_smod = acltest_spirv_count_op(spirv, count, S_OP_SMOD);
		const unsigned n_loop = acltest_spirv_count_op(spirv, count, S_OP_LOOP_MERGE);
		const unsigned n_vsc = acltest_spirv_count_op(spirv, count, S_OP_VEC_SCALAR);

		if(acltest_spirv_scan(spirv, count, &st)) {
			fputs("[ra-loopvec-guard] the module does not scan\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}

		if(n_loop != 2u || n_vsc != 1u || n_fmul != 1u || n_smod != 1u
				|| n_load != 2u || n_store != 4u) {
			fprintf(stderr, "[ra-loopvec-guard] loop=%u vecxscalar=%u fmul=%u "
					"smod=%u load=%u store=%u; want 2, 1, 1, 1, 2, 4\n"
					, n_loop, n_vsc, n_fmul, n_smod, n_load, n_store);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fputs("[ra-loopvec-guard] cannot write the module\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
