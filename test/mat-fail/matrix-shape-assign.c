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

/** a matrix is a struct of its columns, so assigning one shape into another is
 * a c type error — and it has to be REPORTED.
 *
 * the compiler inspects the frontend's diagnostics but, by default, only prints
 * them: `ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS` is what turns one into a
 * failure. without it a `4x4` value would be assigned into a `4x3` variable and
 * the module would carry something nobody asked for, so this test pins the flag
 * on and checks both directions: the mismatch fails, the match compiles.
 * */

/** compile `s_head + c_kernel` with the frontend's errors fatal. */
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
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL
		| ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-shape-assign] init failed\n", stderr);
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

	RET = s_build(
			__ACLSPV_RSC_DIR "/test/mat-fail/matrix-shape-mismatch.c");

	printf("aclspv_compile mismatched shapes: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-shape-assign] a 4x4 was assigned into a 4x3\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(
			__ACLSPV_RSC_DIR "/test/mat-fail/matrix-shape-match.c");

	printf("aclspv_compile matched shapes: %d\n", (int)RET);

	if(RET) {
		fprintf(stderr, "[matrix-shape-assign] a same-shape assignment failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
