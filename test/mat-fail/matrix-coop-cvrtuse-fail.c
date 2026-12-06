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

/** every rule `SPV_EXT_cooperative_matrix_maintenance1` puts on
 * `OpCooperativeMatrixConvertUseEXT` is checked, and a violation is refused
 * rather than emitted:
 *
 *   - the component is shared (or an integer differing only in signedness)
 *   - the SCOPE matches
 *   - the USE direction is accumulator <-> A | B
 *   - without the transpose decoration the shape is equal, with it mirrored
 *   - a transposing conversion takes an accumulator and produces A | B
 * */

/* each kernel is compiled on its own; the placeholder above is replaced. */

/** the extension relaxes a SIGNEDNESS difference and nothing more: a component
 * of another kind — or of another bit width — is what the component conversion
 * of <<aclspv_matcvrt,`aclspv_matcvrt`>> is for. */

/** compile `s_head + c_kernel` and report the result. */
static aclspv_compile_t s_build(const char* c_path) {
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	const char*		ARG[3];
	aclspv_compile_t	RET;

	ARG[0] = c_path;
	ARG[1] = "-I";
	ARG[2] = __ACLSPV_RSC_DIR "/inc";

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-cvrtuse-fail] init failed\n", stderr);
		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 3, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);
	free(spirv);

	return RET;
}

int main(void) {
	aclspv_compile_t RET;

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-cvrtuse-use.c");
	printf("aclspv_compile use direction: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrtuse-fail] an accumulator converted into an accumulator\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-cvrtuse-scope.c");
	printf("aclspv_compile scope: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrtuse-fail] two scopes were mixed\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-cvrtuse-tr-shape.c");
	printf("aclspv_compile transposing shape: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrtuse-fail] a transposing conversion did not mirror the shape\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-cvrtuse-tr-use.c");
	printf("aclspv_compile transposing use: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrtuse-fail] a transposing conversion produced an accumulator\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-cvrtuse-component.c");
	printf("aclspv_compile component: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-cvrtuse-fail] a component of another kind was "
				"converted by the use conversion\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
