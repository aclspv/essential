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

/**
 * code after a terminator statement.
 *
 * the termination analysis (aclcur/ra/term.c) owns the answer:
 *  - with `ACLSPV_CTX_FLAG0_ERROR_CODE_AFTER_TERM` set, a statement written
 *    after `return` is a REJECT with `ACLSPV_DIAG_CODE_CODE_AFTER_TERM`;
 *  - with the flag clear the dead code is ignored and the module still
 *    compiles (the function emitter does NOT append a stray OpReturn to the
 *    already-terminated block).
 * */

static const char* const s_src =
	"#define AC(a) __attribute__((annotate(a)))\n"
	"AC(\"aclspv_execmodel(5)\")\n"
	"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n"
	"void k(__attribute__((annotate(\"aclspv_storage_class( 12 )\"))) unsigned* buf) {\n"
	"    buf[0] = 1;\n"
	"    return;\n"
	"    buf[0] = 2;\n"
	"}\n";

static aclspv_wrd_t s_count(
		x_aclspv_diag*				d,
		aclspv_diag_code_t			c_code
		) {
	const aclspv_diagelm_t*	e;
	aclspv_diagelm_idx_t	k;
	aclspv_wrd_t		n = 0;

	for(k = 0; k < aclspv_diag_getnum_elm(d); ++k) {
		e = aclspv_diag_getelm(d, k);
		if(e && e->m_class == ACLSPV_DIAG_CLASS_REJECT
				&& e->m_code == c_code)
			++n;
	}

	return n;
}

int main(void) {
	x_aclspv_ctx*		ctx;
	aclspv_usrcfg_t		cfg;
	x_aclspv_diag*		d;
	struct CXUnsavedFile	file;
	const char* const	ARG[] = {"main.c"};
	aclspv_compile_t	RET;

	file.Filename = "main.c";
	file.Contents = s_src;
	file.Length = (unsigned long)strlen(s_src);

	/** the flag set: the dead statement is a reject. */
	memset(&cfg, 0, sizeof(cfg));
	cfg.m_flag0 = ACLSPV_CTX_FLAG0_ERROR_CODE_AFTER_TERM;
	cfg.m_mdl_mem = SpvMemoryModelGLSL450;
	cfg.m_mdl_addr = SpvAddressingModelLogical;

	ctx = aclspv_ctx_make(&cfg);
	CHECK(ctx);

	d = aclspv_diag_make(ctx);
	CHECK(d);
	CHECK(aclspv_ctx_change_diag(d, ctx) == 0);

	RET = aclspv_ctx_build3(ctx, &file, 1, ARG, 1, 0);

	CHECK(aclspv_compile_is_abort(RET));
	CHECK(s_count(d, ACLSPV_DIAG_CODE_CODE_AFTER_TERM) == (aclspv_wrd_t)1);

	ctx->m_err = ACLSPV_COMPILE_OK;
	CHECK(aclspv_ctx_change_diag(0, ctx) == d);
	aclspv_diag_free(d);
	aclspv_ctx_free(ctx);

	/** the flag clear: ignored, and the module is still valid. */
	memset(&cfg, 0, sizeof(cfg));
	cfg.m_mdl_mem = SpvMemoryModelGLSL450;
	cfg.m_mdl_addr = SpvAddressingModelLogical;

	ctx = aclspv_ctx_make(&cfg);
	CHECK(ctx);

	d = aclspv_diag_make(ctx);
	CHECK(d);
	CHECK(aclspv_ctx_change_diag(d, ctx) == 0);

	RET = aclspv_ctx_build3(ctx, &file, 1, ARG, 1, 0);

	CHECK(RET == ACLSPV_COMPILE_OK);
	CHECK(s_count(d, ACLSPV_DIAG_CODE_CODE_AFTER_TERM) == (aclspv_wrd_t)0);

	ctx->m_err = ACLSPV_COMPILE_OK;
	CHECK(aclspv_ctx_change_diag(0, ctx) == d);
	aclspv_diag_free(d);
	aclspv_ctx_free(ctx);

	return 0;
}
