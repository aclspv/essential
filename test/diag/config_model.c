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

#include "./common.h"

static int s_run(
		aclspv_wrd_t		c_mem,
		aclspv_wrd_t		c_addr,
		aclspv_compile_t	c_expected,
		aclspv_diag_code_t	c_code
		) {
	x_aclspv_ctx		ctx;
	aclspv_usrcfg_t		cfg;
	x_aclspv_diag*		d;
	const aclspv_diagelm_t*	e;
	aclspv_diagelm_idx_t	k;
	aclspv_wrd_t		n;
	struct CXUnsavedFile	file;
	const char* const	ARG[] = {"main.c"};
	const char*		src = "void k(void) { }\n";
	aclspv_compile_t	RET;

	memset(&ctx, 0, sizeof(ctx));
	memset(&cfg, 0, sizeof(cfg));
	cfg.m_mdl_mem = c_mem;
	cfg.m_mdl_addr = c_addr;

	CHECK(aclspv_init_ctx(&ctx, &cfg) == c_expected);

	d = aclspv_diag_make(&ctx);
	CHECK(d);
	CHECK(aclspv_ctx_change_diag(d, &ctx) == 0);

	file.Filename = "main.c";
	file.Contents = src;
	file.Length = (unsigned long)strlen(src);

	RET = aclspv_ctx_build3(&ctx, &file, 1, ARG, 1, 0);
	CHECK(RET == c_expected);

	n = 0;
	for(k = 0; k < aclspv_diag_getnum_elm(d); ++k) {
		e = aclspv_diag_getelm(d, k);
		if(e && e->m_class == ACLSPV_DIAG_CLASS_REJECT
				&& e->m_code == c_code)
			++n;
	}
	CHECK(n == (aclspv_wrd_t)1);

	ctx.m_err = ACLSPV_COMPILE_OK;
	CHECK(aclspv_ctx_change_diag(0, &ctx) == d);
	aclspv_diag_free(d);
	aclspv_fini_ctx(&ctx);

	return 0;
}

int main(void) {
	CHECK(s_run(SpvMemoryModelVulkan, SpvAddressingModelPhysical64
				, ACLSPV_COMPILE_INVALID_MDL_COMBO
				, ACLSPV_DIAG_CODE_INVALID_MDL_COMBO) == 0);

	CHECK(s_run(SpvMemoryModelVulkan, (aclspv_wrd_t)99
				, ACLSPV_COMPILE_INVALID_ADDR_MODEL
				, ACLSPV_DIAG_CODE_INVALID_ADDR_MODEL) == 0);

	return 0;
}
