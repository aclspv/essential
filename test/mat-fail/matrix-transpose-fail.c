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

/** a transpose's result must be the operand's MIRROR shape.
 *
 * a 3x4 operand transposes into a 4x3 matrix, so a declaration that names
 * anything else is a different operation written by mistake — it is refused
 * rather than emitted as an `OpTranspose` whose result type the instruction
 * does not agree with.
 *
 * a cooperative matrix is refused too: `OpTranspose` takes an `OpTypeMatrix`,
 * and a cooperative matrix is a different spir-v type.
 * */

/** compile `s_head + c_extra + c_kernel` and report the result. */
static aclspv_compile_t s_build(
		const char* c_path
		) {
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	const char*		ARG[3];


	ARG[0] = c_path;
	ARG[1] = "-I";
	ARG[2] = __ACLSPV_RSC_DIR "/inc";

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-transpose-fail] init failed\n", stderr);
		return ACLSPV_COMPILE_PRM_INVAL_NIL;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 3, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);
	free(spirv);

	return RET ? RET : ACLSPV_COMPILE_PRM_INVAL_NIL;
}

int main(void) {
	aclspv_compile_t RET;

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-transpose-wrong-shape.c");

	printf("aclspv_compile wrong shape: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-transpose-fail] a 3x4 operand was accepted for a 4x4 result\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-transpose-coop.c");

	printf("aclspv_compile coop: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-transpose-fail] a cooperative matrix was transposed\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
