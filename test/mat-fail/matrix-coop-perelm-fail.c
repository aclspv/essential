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

/** the shape `OpCooperativeMatrixPerElementOpEXT` fixes:
 *
 *   - the result type MATCHES the operand's — the op walks a matrix, it does
 *     not reshape one
 *   - the function takes (32-bit row, 32-bit column, component) and returns
 *     the component
 *   - pass-through operands are not supported yet, so a function with extra
 *     parameters is refused rather than called with nothing bound
 * */

/** the function takes four parameters but the call passes nothing through:
 * its parameters do not match the operands. */

/** compile `s_head + c_kernel`; the flag decides whether the frontend or the
 * compiler is the one asked. */
static aclspv_compile_t s_build(
		const char* c_path
		, const aclspv_bool_t	c_kill
		) {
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
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL
		| (c_kill ? ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS : (aclspv_flag32_t)0);
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-perelm-fail] init failed\n", stderr);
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

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-perelm-res.c", 0);
	printf("aclspv_compile result type: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-perelm-fail] the result was allowed to reshape the matrix\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-perelm-row.c", 1);
	printf("aclspv_compile row parameter: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-perelm-fail] a float row was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-perelm-elem.c", 1);
	printf("aclspv_compile element parameter: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-perelm-fail] an integer element was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-perelm-extra.c", 0);
	printf("aclspv_compile pass-through: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-perelm-fail] a function with an unbound parameter was accepted\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
