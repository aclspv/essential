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

/** a cooperative matrix cannot be an interface variable.
 *
 * it is opaque, so SPIR-V allows it only in Function or Private storage, or as
 * a function parameter — never as an entry point's buffer variable, not even
 * inside a struct. the pointer that would name such storage is refused.
 *
 * the way in is a plain element array in the buffer plus a cooperative load,
 * which is a different feature; until then this must be a diagnostic rather
 * than a module spirv-val rejects.
 * */

int main(void) {
	const char*		ARG[] = {__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-storage.c", ACLTEST_DEV_INC, ACLTEST_BUILD_INC};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-storage] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 5, 0);

	if(!CTX.m_err) {
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);
	}

	RET = CTX.m_err;
	free(spirv);
	aclspv_fini_ctx(&CTX);

	printf("cooperative interface variable compile: %d\n", (int)RET);

	if(RET == ACLSPV_COMPILE_OK) {
		fputs("[matrix-coop-storage] a cooperative matrix was accepted in a buffer\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
