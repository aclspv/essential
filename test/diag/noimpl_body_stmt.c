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
 * See the LICENSE file, including LLVM Exceptions.
 */

#include "./common.h"

#include <acltest/srcdir.h>

/**
 * an unknown body statement is a source rejection, not a log-and-move-on.
 *
 * the body emitter used to `warn` on a statement kind it had no lane for and
 * recurse past it, which let the statement silently vanish from the module
 * while the compile reported success. it now records a REJECT with
 * ACLSPV_DIAG_CODE_NOIMPL_BODY_STMT at the offending statement.
 */

#define	S_HEAD	\
	"#define AC(a) __attribute__((annotate(a)))\n"

static aclspv_wrd_t s_count_code(
		x_aclspv_diag*		d,
		aclspv_diag_class_t	c_class,
		aclspv_diag_code_t	c_code
		) {
	const aclspv_diagelm_t*	e;
	aclspv_diagelm_idx_t	k;
	aclspv_wrd_t		n = 0;

	for(k = 0; k < aclspv_diag_getnum_elm(d); ++k) {
		e = aclspv_diag_getelm(d, k);
		if(e && e->m_class == c_class && e->m_code == c_code)
			++n;
	}

	return n;
}

static aclspv_compile_t s_run(
		const char*		c_src,
		x_aclspv_diag**		wr_d,
		x_aclspv_ctx**		wr_ctx
		) {
	x_aclspv_ctx*		ctx;
	aclspv_usrcfg_t		cfg;
	x_aclspv_diag*		d;
	struct CXUnsavedFile	file;
	const char* const	ARG[] = {
		"main.c"
		, ACLTEST_DEV_INC
		, ACLTEST_BUILD_INC
		};
	aclspv_compile_t	RET;

	*wr_d = 0;
	*wr_ctx = 0;

	file.Filename = "main.c";
	file.Contents = c_src;
	file.Length = (unsigned long)strlen(c_src);

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_mdl_mem = SpvMemoryModelGLSL450;
	cfg.m_mdl_addr = SpvAddressingModelLogical;

	ctx = aclspv_ctx_make(&cfg);
	CHECK(ctx);

	d = aclspv_diag_make(ctx);
	CHECK(d);
	CHECK(aclspv_ctx_change_diag(d, ctx) == 0);

	RET = aclspv_ctx_build3(ctx, &file, 1, ARG, 5, 0);

	*wr_d = d;
	*wr_ctx = ctx;

	return RET;
}

int main(void) {
	x_aclspv_ctx*		ctx = 0;
	x_aclspv_diag*		d = 0;
	aclspv_compile_t	RET;

	/** a `do`/`while` loop is a statement kind the body emitter has no lane
	 * for; it must be refused, not dropped. */
	{
		const char* src =
			S_HEAD
			"AC(\"aclspv_execmodel(5)\")\n"
			"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n"
			"void k(__attribute__((annotate(\"aclspv_storage_class( 12 )\"))) unsigned* buf) {\n"
			"    do { buf[0] = 1; } while(0);\n"
			"}\n";

		RET = s_run(src, &d, &ctx);

		CHECK(ctx && d);
		CHECK(RET != ACLSPV_COMPILE_OK);
		CHECK(aclspv_compile_is_abort(RET) || aclspv_compile_is_reject(RET));
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_CODE_NOIMPL_BODY_STMT)
				== (aclspv_wrd_t)1);

		ctx->m_err = ACLSPV_COMPILE_OK;
		CHECK(aclspv_ctx_change_diag(0, ctx) == d);
		aclspv_diag_free(d);
		aclspv_ctx_free(ctx);
	}

	/** a well-formed kernel with only modelled statements stays clean. */
	{
		const char* src =
			S_HEAD
			"AC(\"aclspv_execmodel(5)\")\n"
			"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n"
			"void k2(__attribute__((annotate(\"aclspv_storage_class( 12 )\"))) unsigned* buf) {\n"
			"    for(unsigned i = 0; i < 4; ++i) buf[i] = i;\n"
			"}\n";

		RET = s_run(src, &d, &ctx);

		CHECK(ctx && d);
		CHECK(RET == ACLSPV_COMPILE_OK);
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_CODE_NOIMPL_BODY_STMT)
				== (aclspv_wrd_t)0);

		ctx->m_err = ACLSPV_COMPILE_OK;
		CHECK(aclspv_ctx_change_diag(0, ctx) == d);
		aclspv_diag_free(d);
		aclspv_ctx_free(ctx);
	}

	return 0;
}
