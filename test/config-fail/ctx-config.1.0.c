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

/** the addressing/memory model pair, and the workgroup-size rule.
 *
 * an invalid pair is rejected by INIT, before a source is parsed. a GLCompute
 * entry point without a workgroup size is rejected by BUILD.
 * */

static int s_init(
		const aclspv_wrd_t	c_mem,
		const aclspv_wrd_t	c_addr,
		const aclspv_compile_t	c_expect
		) {
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		cfg;
	aclspv_compile_t	RET;

	memset(&CTX, 0, sizeof(CTX));
	memset(&cfg, 0, sizeof(cfg));
	cfg.m_mdl_mem = c_mem;
	cfg.m_mdl_addr = c_addr;

	RET = aclspv_init_ctx(&CTX, &cfg);
	printf("init mem=%u addr=%u -> %d\n"
			, (unsigned)c_mem, (unsigned)c_addr, (int)RET);

	if(RET == ACLSPV_COMPILE_OK)
		aclspv_fini_ctx(&CTX);

	if(RET != c_expect) {
		fprintf(stderr, "[ctx-config] expected %d, got %d\n"
				, (int)c_expect, (int)RET);
		return 1;
	}

	return 0;
}

static int s_build_without_wrkgroup(void) {
	struct CXUnsavedFile	files[1];
	const char*		ARG[] = {"main.c"};
	const char*		SRC =
		"#define AC(a) __attribute__((annotate(a)))\n"
		"AC(\"aclspv_execmodel(5)\")\n"
		"void k(void) { }\n";
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		cfg;
	aclspv_compile_t	RET;

	memset(&CTX, 0, sizeof(CTX));
	memset(&cfg, 0, sizeof(cfg));
	cfg.m_mdl_mem = SpvMemoryModelVulkan;
	cfg.m_mdl_addr = SpvAddressingModelLogical;

	RET = aclspv_init_ctx(&CTX, &cfg);
	if(RET) {
		fprintf(stderr, "[ctx-config] init failed: %d\n", (int)RET);
		return 1;
	}

	files[0].Contents = SRC;
	files[0].Filename = "main.c";
	files[0].Length = (unsigned long)strlen(SRC);

	RET = aclspv_ctx_build3(&CTX, files, 1, ARG, 1, 0);
	aclspv_fini_ctx(&CTX);

	printf("build glcompute without workgroup -> %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_WORKGROUP_SIZE_MISSING) {
		fprintf(stderr, "[ctx-config] expected %d, got %d\n"
				, (int)ACLSPV_COMPILE_WORKGROUP_SIZE_MISSING
				, (int)RET);
		return 1;
	}

	return 0;
}

static int s_ocl_version(void) {
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		cfg;
	aclspv_compile_t	RET;

	memset(&CTX, 0, sizeof(CTX));
	memset(&cfg, 0, sizeof(cfg));
	cfg.m_mdl_mem = SpvMemoryModelOpenCL;
	cfg.m_mdl_addr = SpvAddressingModelPhysical64;

	RET = aclspv_init_ctx(&CTX, &cfg);
	if(RET) {
		fprintf(stderr, "[ctx-config] ocl init failed: %d\n", (int)RET);
		return 1;
	}

	if(CTX.m_usrcfg.m_ver_ocl != aclspv_ver_ocl2(1, 2)) {
		fprintf(stderr, "[ctx-config] default OpenCL version is %u, expected 1.2\n"
				, (unsigned)CTX.m_usrcfg.m_ver_ocl);
		aclspv_fini_ctx(&CTX);
		return 1;
	}

	aclspv_fini_ctx(&CTX);

	memset(&CTX, 0, sizeof(CTX));
	memset(&cfg, 0, sizeof(cfg));
	cfg.m_mdl_mem = SpvMemoryModelOpenCL;
	cfg.m_mdl_addr = SpvAddressingModelPhysical64;
	cfg.m_ver_ocl = aclspv_ver_ocl2(2, 0);

	RET = aclspv_init_ctx(&CTX, &cfg);
	if(RET) {
		fprintf(stderr, "[ctx-config] ocl 2.0 init failed: %d\n", (int)RET);
		return 1;
	}

	if(CTX.m_usrcfg.m_ver_ocl != aclspv_ver_ocl2(2, 0)) {
		fprintf(stderr, "[ctx-config] explicit OpenCL version was not preserved\n");
		aclspv_fini_ctx(&CTX);
		return 1;
	}

	aclspv_fini_ctx(&CTX);
	return 0;
}

int main(void) {
	int FAIL = 0;

	/* shader memory models only take Logical */
	FAIL |= s_init(SpvMemoryModelVulkan, SpvAddressingModelPhysical64,
			ACLSPV_COMPILE_INVALID_MDL_COMBO);
	FAIL |= s_init(SpvMemoryModelVulkan, SpvAddressingModelPhysical32,
			ACLSPV_COMPILE_INVALID_MDL_COMBO);
	FAIL |= s_init(SpvMemoryModelSimple, SpvAddressingModelPhysical64,
			ACLSPV_COMPILE_INVALID_MDL_COMBO);
	FAIL |= s_init(SpvMemoryModelGLSL450, SpvAddressingModelPhysical32,
			ACLSPV_COMPILE_INVALID_MDL_COMBO);

	/* OpenCL only takes Physical32/64 */
	FAIL |= s_init(SpvMemoryModelOpenCL, SpvAddressingModelLogical,
			ACLSPV_COMPILE_INVALID_MDL_COMBO);
	FAIL |= s_init(SpvMemoryModelOpenCL,
			SpvAddressingModelPhysicalStorageBuffer64,
			ACLSPV_COMPILE_INVALID_MDL_COMBO);

	/* PSB64 is Vulkan's physical model */
	FAIL |= s_init(SpvMemoryModelSimple,
			SpvAddressingModelPhysicalStorageBuffer64,
			ACLSPV_COMPILE_INVALID_MDL_COMBO);
	FAIL |= s_init(SpvMemoryModelVulkan,
			SpvAddressingModelPhysicalStorageBuffer64,
			ACLSPV_COMPILE_OK);

	/* the valid pairs */
	FAIL |= s_init(SpvMemoryModelOpenCL, SpvAddressingModelPhysical64,
			ACLSPV_COMPILE_OK);
	FAIL |= s_init(SpvMemoryModelVulkan, SpvAddressingModelLogical,
			ACLSPV_COMPILE_OK);

	/* Max/none fall back to Simple + Logical */
	FAIL |= s_init(SpvMemoryModelMax, SpvAddressingModelMax,
			ACLSPV_COMPILE_OK);

	FAIL |= s_build_without_wrkgroup();
	FAIL |= s_ocl_version();

	return FAIL ? EXIT_FAILURE : EXIT_SUCCESS;
}
