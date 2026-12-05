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

static const char* const s_src =
	"#define AC(a) __attribute__((annotate(a)))\n"
	"AC(\"aclspv_execmodel(5)\")\n"
	"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n"
	"void k0(void) { }\n";

static aclspv_wrd_t s_count(
		x_aclspv_diag*				d,
		aclspv_diag_code_t			c_code
		) {
	const aclspv_diagelm_t*	e;
	aclspv_diagelm_idx_t	k;
	aclspv_wrd_t		n = 0;

	for(k = 0; k < aclspv_diag_getnum_elm(d); ++k) {
		e = aclspv_diag_getelm(d, k);
		if(e && e->m_class == ACLSPV_DIAG_CLASS_CONFIG
				&& e->m_code == c_code)
			++n;
	}

	return n;
}

static int s_run(aclspv_wrd_t c_flag, aclspv_diag_code_t c_code) {
	x_aclspv_ctx*		ctx;
	aclspv_usrcfg_t		cfg;
	x_aclspv_diag*		d;
	struct CXUnsavedFile	file;
	const char* const	ARG[] = {"main.c"};
	aclspv_compile_t	RET;

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_flag0 = c_flag;
	cfg.m_mdl_mem = SpvMemoryModelVulkan;
	cfg.m_mdl_addr = SpvAddressingModelLogical;

	ctx = aclspv_ctx_make(&cfg);
	CHECK(ctx);

	d = aclspv_diag_make(ctx);
	CHECK(d);
	CHECK(aclspv_ctx_change_diag(d, ctx) == 0);

	file.Filename = "main.c";
	file.Contents = s_src;
	file.Length = (unsigned long)strlen(s_src);

	RET = aclspv_ctx_build3(ctx, &file, 1, ARG, 1, 0);
	CHECK(aclspv_compile_is_abort(RET));
	CHECK(s_count(d, c_code) >= (aclspv_wrd_t)1);

	ctx->m_err = ACLSPV_COMPILE_OK;
	CHECK(aclspv_ctx_change_diag(0, ctx) == d);
	aclspv_diag_free(d);
	aclspv_ctx_free(ctx);

	return 0;
}

int main(void) {
	CHECK(s_run(ACLSPV_CTX_FLAG0_EXPLICIT_CAPABILITY
				, ACLSPV_DIAG_CODE_NOIMPL_CAPABILITY) == 0);
	CHECK(s_run(ACLSPV_CTX_FLAG0_EXPLICIT_EXTENSION
				, ACLSPV_DIAG_CODE_NOIMPL_EXTENSION) == 0);

	return 0;
}
