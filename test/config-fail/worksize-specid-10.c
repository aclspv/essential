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

/**
 * `aclspv-dev/worksize.h` with a `&` operand, at SPIR-V 1.0.
 *
 * the `&` makes an operand a specialization-constant id, and a spec-id
 * workgroup size is declared from SPIR-V 1.2 on. the compiler must refuse this
 * source at 1.0 — and accept the SAME source at 1.2, which is what tells the
 * refusal apart from an unrelated failure.
 * */

static aclspv_compile_t s_compile(
		const aclspv_wrd_t		c_ver
		) {
	const char*		ARG[] = {
		__ACLSPV_RSC_DIR "/test/config-fail/worksize-specid-10.c",
		ACLTEST_DEV_INC, ACLTEST_BUILD_INC
	};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelGLSL450;
	usrcfg.m_ver_spv	= c_ver;

	if(aclspv_init_ctx(&CTX, &usrcfg))
		return CTX.m_err;

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 5, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);
	free(spirv);

	return RET;
}

int main(void) {
	aclspv_compile_t	RET_OK;
	aclspv_compile_t	RET_BAD;

	/** at 1.2 the `&` form is legal, so this source compiles. */
	RET_OK = s_compile(aclspv_ver_spv(1, 2));

	printf("spir-v 1.2 compile: %d\n", (int)RET_OK);

	if(RET_OK != ACLSPV_COMPILE_OK) {
		fputs("[hdr-worksize-specid] the & form is legal at spir-v 1.2, "
				"but it was refused\n", stderr);
		return EXIT_FAILURE;
	}

	/** at 1.0 it is not, and the refusal must be the CONFIG the guard raises. */
	RET_BAD = s_compile(aclspv_ver_spv(1, 0));

	printf("spir-v 1.0 compile: %d\n", (int)RET_BAD);

	if(RET_BAD == ACLSPV_COMPILE_OK) {
		fputs("[hdr-worksize-specid] a spec-id workgroup size was accepted "
				"at spir-v 1.0\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
