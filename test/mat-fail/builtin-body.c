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

/** a reserved prefix may not carry a body.
 *
 * both `aclspv_` and `__builtin_` name functions the compiler lowers instead of
 * calling, so a definition under either prefix competes with that lowering and
 * is reported as `ACLSPV_DIAG_CODE_BUILTIN_BODY`.
 * */

static aclspv_compile_t s_compile(const char* c_path) {
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	const char*		ARG[3];


	ARG[0] = c_path;
	ARG[1] = "-I";
	ARG[2] = __ACLSPV_RSC_DIR "/inc";

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;

	if(aclspv_init_ctx(&CTX, &usrcfg))
		return CTX.m_err;

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 3, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	free(spirv);
	aclspv_fini_ctx(&CTX);

	return CTX.m_err;
}

int main(void) {
	aclspv_compile_t RET;

	RET = s_compile(__ACLSPV_RSC_DIR "/test/mat-fail/builtin-body-aclspv.c");
	printf("aclspv body compile: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_UNHANDLED) {
		fprintf(stderr, "[builtin-body] an aclspv_ body gave %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	RET = s_compile(__ACLSPV_RSC_DIR "/test/mat-fail/builtin-body-builtin.c");
	printf("__builtin_ body compile: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_UNHANDLED) {
		fprintf(stderr, "[builtin-body] a __builtin_ body gave %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
