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

#include <acltest/srcdir.h>
#include <acltest/spirv.h>

/**
 * statements after a terminator (`return`, `aclspv_emit_mesh_tasks`).
 *
 * with `ACLSPV_CTX_FLAG0_ERROR_CODE_AFTER_TERM` CLEAR the dead code is ignored:
 * the module compiles and stays valid. the validator step is the real check
 * (no `OpReturn` outside a block); the driver additionally counts the
 * top-level terminators so a fall-off return is visibly absent.
 */

/** how many instructions with opcode `c_op` the module carries. */
static unsigned s_count_op(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_op
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			break;

		if((unsigned)(rd[i] & 0xFFFFu) == c_op)
			++n;

		i += wc;
	}

	return n;
}

int main(void);

int main(void) {
	const char*		ARG[] = {
		__ACLSPV_RSC_DIR "/test/compile/dead-code.1.0.c",
		ACLTEST_DEV_INC, ACLTEST_BUILD_INC
	};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	unsigned		n_ret;
	unsigned		n_emit;
	unsigned		n_term;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelGLSL450;
	usrcfg.m_mdl_addr	= SpvAddressingModelLogical;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 4);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[dead-code.1.0] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 5, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[dead-code.1.0] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[dead-code.1.0] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	n_ret = s_count_op(spirv, count, (unsigned)SpvOpReturn);
	n_emit = s_count_op(spirv, count, (unsigned)SpvOpEmitMeshTasksEXT);
	n_term = s_count_op(spirv, count, (unsigned)SpvOpTerminateRayKHR);

	printf("ret=%u emit=%u term=%u\n", n_ret, n_emit, n_term);

	/** one OpReturn: the `return;` of the first entry point. the second
	 * entry point ends in the emit, so it has none. a fall-off return added
	 * after either terminator would make this 2. */
	if(n_ret != 1) {
		fprintf(stderr, "[dead-code.1.0] OpReturn count: %u, expected 1\n"
				, n_ret);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(n_emit != 1) {
		fprintf(stderr, "[dead-code.1.0] OpEmitMeshTasksEXT count: %u, expected 1\n"
				, n_emit);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(n_term != 1) {
		fprintf(stderr, "[dead-code.1.0] OpTerminateRayKHR count: %u, expected 1\n"
				, n_term);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[dead-code.1.0] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
