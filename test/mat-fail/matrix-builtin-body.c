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

/** an `aclspv_`-prefixed function must have no body.
 *
 * the prefix is reserved to the compiler's own lowering, so a body under it
 * would be a second, competing definition of a lowered call. the name may be
 * declared for its signature; the implementation is the compiler's.
 * */

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/mat-fail/matrix-builtin-body.c", ACLTEST_DEV_INC, ACLTEST_BUILD_INC};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-builtin-body] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 5, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	RET = CTX.m_err;
	free(spirv);
	aclspv_fini_ctx(&CTX);

	printf("lowered function with a body compile: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_UNHANDLED) {
		fprintf(stderr, "[matrix-builtin-body] want %d, got %d\n"
				, (int)ACLSPV_COMPILE_UNHANDLED, (int)RET);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
