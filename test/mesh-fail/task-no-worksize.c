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

/** a task entry point with no workgroup size.
 * spir-v has no default for it, so the module is refused. */

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/mesh-fail/task-no-worksize.c", ACLTEST_DEV_INC, ACLTEST_BUILD_INC};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_mdl_mem = SpvMemoryModelGLSL450;
	usrcfg.m_mdl_addr = SpvAddressingModelLogical;
	/** SPIR-V 1.4: the mesh stages' floor. otherwise the refusal would be
	 * the version gate rather than the missing workgroup size this test is
	 * about. */
	usrcfg.m_ver_spv = aclspv_ver_spv(1, 4);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[task-no-worksize] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 5, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);
	free(spirv);

	printf("aclspv_compile: %d\n", (int)RET);

	if(!RET) {
		fputs("[task-no-worksize] a task entry point without a workgroup size was emitted\n", stderr);
		return EXIT_FAILURE;
	}

	/** the refusal is the stage's own rule, not the version gate: the
	 * context is at SPIR-V 1.4, so `NOIMPL_V_MESH_EXEC` cannot be it. build
	 * is the completion point and carries a REJECT as an abort. */
	if(RET != ACLSPV_COMPILE_UNHANDLED) {
		fputs("[task-no-worksize] refused for the wrong reason\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
