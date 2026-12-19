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
#include <acltest/compile.h>
#include <acltest/spirv.h>

/**
 * the MissKHR stage.
 *
 * `_MissKHR` selects the execution model, and the stage rules add what
 * spir-v demands and a shader must not have to spell by number:
 *  - the `RayTracingKHR` capability and its `SPV_KHR_ray_tracing` extension
 *  - no execution mode: the MissKHR stage states none
 *
 * note: the test targets are compiled with -DNDEBUG, so assert() is a
 * no-op here. every check must be an explicit branch returning failure.
 * */

/** how many OpExecutionMode instructions the module carries. */
static unsigned s_count_execmode(const aclspv_wrd_t* rd, aclspv_wrdcount_t c) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			break;

		if((unsigned)(rd[i] & 0xFFFFu) == (unsigned)SpvOpExecutionMode)
			++n;

		i += wc;
	}

	return n;
}

/** how many `BuiltIn <bltin>` decorations the module carries. */
static unsigned s_count_bltin(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_bltin
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			break;

		if((unsigned)(rd[i] & 0xFFFFu) == (unsigned)SpvOpDecorate
				&& wc >= 4
				&& (unsigned)(rd[i + 2] & 0xFFFFu)
					== (unsigned)SpvDecorationBuiltIn
				&& (unsigned)(rd[i + 3] & 0xFFFFu) == c_bltin)
			++n;

		i += wc;
	}

	return n;
}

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

/** true when the module declares `c_ext` in an OpExtension. */
static int s_has_extension(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		const char*		c_ext
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xFFFFu) == (unsigned)SpvOpExtension) {
			const char* s_name = (const char*)&rd[i + 1];

			if(!strcmp(s_name, c_ext))
				return 1;
		}

		i += wc;
	}

	return 0;
}

/** true when the module's OpEntryPoint names `c_model`. */
static int s_has_entry_model(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_model
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xFFFFu) == (unsigned)SpvOpEntryPoint
				&& wc >= 4
				&& (unsigned)(rd[i + 1] & 0xFFFFu) == c_model)
			return 1;

		i += wc;
	}

	return 0;
}

int main(void);

int main(void) {
	const char*		ARG[] = {
		__ACLSPV_RSC_DIR "/test/compile/ray-miss.1.0.c",
		ACLTEST_DEV_INC, ACLTEST_BUILD_INC
	};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelGLSL450;
	usrcfg.m_mdl_addr	= SpvAddressingModelLogical;
	/** SPV_KHR_ray_tracing is written against SPIR-V 1.0: no bound. */
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 0);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[ray-miss.1.0] init failed\n", stderr);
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
		fprintf(stderr, "[ray-miss.1.0] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[ray-miss.1.0] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!acltest_spirv_has_capability(spirv, count, SpvCapabilityRayTracingKHR)) {
		fputs("[ray-miss.1.0] the RayTracingKHR capability is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_extension(spirv, count, "SPV_KHR_ray_tracing")) {
		fputs("[ray-miss.1.0] the SPV_KHR_ray_tracing extension is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_entry_model(spirv, count, (unsigned)SpvExecutionModelMissKHR)) {
		fputs("[ray-miss.1.0] the entry point is not MissKHR\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the miss stage states no execution mode, and carries the trace ray
	 * and execute callable instructions. */
	{
		const unsigned n_em = s_count_execmode(spirv, count);
		const unsigned n_wd = s_count_bltin(spirv, count, 5322);
		const unsigned n_tr = s_count_op(spirv, count, (unsigned)SpvOpTraceRayKHR);
		const unsigned n_ec = s_count_op(spirv, count, (unsigned)SpvOpExecuteCallableKHR);
		const unsigned n_ac = s_count_op(spirv, count, (unsigned)SpvOpTypeAccelerationStructureKHR);

		printf("execmode=%u worlddir=%u trace=%u callable=%u accel=%u\n"
				, n_em, n_wd, n_tr, n_ec, n_ac);

		if(n_em != 0 || n_wd != 1 || n_tr != 1 || n_ec != 1 || n_ac != 1) {
			fputs("[ray-miss.1.0] execution modes / builtins / instructions wrong\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[ray-miss.1.0] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
