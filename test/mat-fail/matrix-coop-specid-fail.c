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

/** the `Scope` | `Use` of a cooperative matrix spelled as a specialization
 * constant can only be checked against ITSELF:
 *
 *   - two DIFFERENT constants have unknown values, so a "must be equal" rule
 *     cannot be checked → `ACLSPV_DIAG_CODE_COOP_SPECID_UNKNOWN`, unless
 *     `ACLSPV_CTX_FLAG0_MAT_COOP_ALLOW_SPECID_DIFFERENT` says the caller owns
 *     it.
 *   - ONE constant on both sides cannot DIFFER whatever it specializes to, so a
 *     "must differ" rule is refuted outright.
 * */

static char s_src[4096];

/** compile `c_kernel` after the shared float typedef, with the frontend's own
 * complaints fatal so only the compiler's rules are asked. */
static aclspv_compile_t s_build(const char* c_path) {
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	const char*		ARG[3];
	aclspv_compile_t	RET;

	s_src[0] = 0;

	ARG[0] = c_path;
	ARG[1] = "-I";
	ARG[2] = __ACLSPV_RSC_DIR "/inc";

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL
		| ACLSPV_CTX_FLAG0_KILL_ON_DIAGNOSTICS;
	usrcfg.m_mdl_mem	= SpvMemoryModelVulkan;
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 6);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[matrix-coop-specid-fail] init failed\n", stderr);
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

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-specid-scope.c");
	printf("aclspv_compile different specids: %d\n", (int)RET);

	if(RET != ACLSPV_COMPILE_UNHANDLED) {
		fputs("[matrix-coop-specid-fail] a pair of unknown scopes was not reported\n", stderr);
		return EXIT_FAILURE;
	}

	RET = s_build(__ACLSPV_RSC_DIR "/test/mat-fail/matrix-coop-specid-use.c");
	printf("aclspv_compile one specid twice: %d\n", (int)RET);

	if(!RET) {
		fputs("[matrix-coop-specid-fail] one constant was allowed to differ from itself\n", stderr);
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
