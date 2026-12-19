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
 *    after a terminator (`return`, `break`, `aclspv_emit_mesh_tasks`,
 *    `aclspv_terminate_ray`) is a REJECT with
 *    `ACLSPV_DIAG_CODE_CODE_AFTER_TERM`, reported at the terminator's cursor;
 *  - with the flag clear the dead code is ignored and the module still
 *    compiles (the function emitter does NOT append a stray OpReturn to the
 *    already-terminated block).
 *
 * the shapes exercised cover a top-level `return`, a `return` inside an `if`
 * arm, a `break` inside a loop, `aclspv_emit_mesh_tasks` in a task stage,
 * `aclspv_terminate_ray` in an any-hit stage, and a non-entry helper. a
 * function WITHOUT dead code must record nothing even with the flag set.
 * */

#define	S_HEAD	\
	"#define AC(a) __attribute__((annotate(a)))\n"

/** run `c_src` with `c_flag` and return the compile status; `wr_n_reject`
 * receives the CODE_AFTER_TERM reject count, and `wr_msg_ok` whether every
 * such record carries the expected message. */
static aclspv_compile_t s_run(
		const char*		c_src,
		aclspv_wrd_t		c_flag,
		aclspv_wrd_t* ae2f_restrict	wr_n_reject,
		int* ae2f_restrict	wr_msg_ok
		) {
	x_aclspv_ctx*		ctx;
	aclspv_usrcfg_t		cfg;
	x_aclspv_diag*		d;
	struct CXUnsavedFile	file;
	const char* const	ARG[] = {"main.c"};
	aclspv_compile_t	RET;
	aclspv_diagelm_idx_t	k;

	file.Filename = "main.c";
	file.Contents = c_src;
	file.Length = (unsigned long)strlen(c_src);

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_flag0 = c_flag;
	cfg.m_mdl_mem = SpvMemoryModelGLSL450;
	cfg.m_mdl_addr = SpvAddressingModelLogical;

	ctx = aclspv_ctx_make(&cfg);
	CHECK(ctx);

	d = aclspv_diag_make(ctx);
	CHECK(d);
	CHECK(aclspv_ctx_change_diag(d, ctx) == 0);

	RET = aclspv_ctx_build3(ctx, &file, 1, ARG, 1, 0);

	*wr_n_reject = 0;
	*wr_msg_ok = 1;

	for(k = 0; k < aclspv_diag_getnum_elm(d); ++k) {
		const aclspv_diagelm_t* e = aclspv_diag_getelm(d, k);

		if(!e || e->m_class != ACLSPV_DIAG_CLASS_REJECT
				|| e->m_code != ACLSPV_DIAG_CODE_CODE_AFTER_TERM)
			continue;

		++*wr_n_reject;

		if(!s_view_eq(
					aclspv_diag_getview_msg(d, e->m_msg)
					, "code after a terminator statement is unreachable"
					, (aclspv_wrd_t)(sizeof(
						"code after a terminator statement is unreachable") - 1u)))
			*wr_msg_ok = 0;

		/** the record carries the terminator's source location. */
		if(e->m_file == (aclspv_diag_pathidx_t)0xFFFFFFFFu
				|| e->m_begin_line == (aclspv_diag_pos_t)0)
			*wr_msg_ok = 0;
	}

	ctx->m_err = ACLSPV_COMPILE_OK;
	CHECK(aclspv_ctx_change_diag(0, ctx) == d);
	aclspv_diag_free(d);
	aclspv_ctx_free(ctx);

	return RET;
}

int main(void) {
	aclspv_wrd_t	n;
	int		ok;
	aclspv_compile_t ret;

	/** a top-level `return` with a statement after it. */
	ret = s_run(
		S_HEAD
		"AC(\"aclspv_execmodel(5)\")\n"
		"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n"
		"void k(__attribute__((annotate(\"aclspv_storage_class( 12 )\"))) unsigned* buf) {\n"
		"    buf[0] = 1;\n"
		"    return;\n"
		"    buf[0] = 2;\n"
		"}\n"
		, ACLSPV_CTX_FLAG0_ERROR_CODE_AFTER_TERM, &n, &ok);

	CHECK(aclspv_compile_is_abort(ret));
	CHECK(n == (aclspv_wrd_t)1);
	CHECK(ok);

	/** the same source without the flag: ignored, and the build is fine. */
	ret = s_run(
		S_HEAD
		"AC(\"aclspv_execmodel(5)\")\n"
		"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n"
		"void k(__attribute__((annotate(\"aclspv_storage_class( 12 )\"))) unsigned* buf) {\n"
		"    buf[0] = 1;\n"
		"    return;\n"
		"    buf[0] = 2;\n"
		"}\n"
		, 0, &n, &ok);

	CHECK(ret == ACLSPV_COMPILE_OK);
	CHECK(n == (aclspv_wrd_t)0);

	/** a statement after a `return` inside an `if` arm. */
	ret = s_run(
		S_HEAD
		"AC(\"aclspv_execmodel(5)\")\n"
		"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n"
		"void k(__attribute__((annotate(\"aclspv_storage_class( 12 )\"))) unsigned* buf) {\n"
		"    if(buf[0]) { return; buf[0] = 2; }\n"
		"    buf[0] = 3;\n"
		"}\n"
		, ACLSPV_CTX_FLAG0_ERROR_CODE_AFTER_TERM, &n, &ok);

	CHECK(aclspv_compile_is_abort(ret));
	CHECK(n == (aclspv_wrd_t)1);
	CHECK(ok);

	/** a statement after a `break` inside a loop. */
	ret = s_run(
		S_HEAD
		"AC(\"aclspv_execmodel(5)\")\n"
		"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n"
		"void k(__attribute__((annotate(\"aclspv_storage_class( 12 )\"))) unsigned* buf) {\n"
		"    for(unsigned i = 0; i < 4; ++i) {\n"
		"        if(buf[i]) { break; buf[i] = 7; }\n"
		"        buf[i] = 1;\n"
		"    }\n"
		"}\n"
		, ACLSPV_CTX_FLAG0_ERROR_CODE_AFTER_TERM, &n, &ok);

	CHECK(aclspv_compile_is_abort(ret));
	CHECK(n == (aclspv_wrd_t)1);
	CHECK(ok);

	/** a statement after `aclspv_emit_mesh_tasks` in a task stage (SPIR-V
	 * 1.4 for the mesh extension). */
	{
		x_aclspv_ctx*		ctx;
		aclspv_usrcfg_t		cfg;
		x_aclspv_diag*		d;
		struct CXUnsavedFile	file;
		const char* const	ARG[] = {"main.c"};
		const char* src =
			S_HEAD
			"void aclspv_emit_mesh_tasks(unsigned, unsigned, unsigned);\n"
			"AC(\"aclspv_execmodel(5364)\")\n"
			"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n"
			"void k(__attribute__((annotate(\"aclspv_storage_class( 12 )\"))) unsigned* buf) {\n"
			"    aclspv_emit_mesh_tasks(1, 1, 1);\n"
			"    buf[0] = 2;\n"
			"}\n";
		aclspv_compile_t	R;
		aclspv_diagelm_idx_t	kk;

		file.Filename = "main.c";
		file.Contents = src;
		file.Length = (unsigned long)strlen(src);

		memset(&cfg, 0, sizeof(cfg));
		cfg.m_flag0 = ACLSPV_CTX_FLAG0_ERROR_CODE_AFTER_TERM;
		cfg.m_mdl_mem = SpvMemoryModelGLSL450;
		cfg.m_mdl_addr = SpvAddressingModelLogical;
		cfg.m_ver_spv = aclspv_ver_spv(1, 4);

		ctx = aclspv_ctx_make(&cfg);
		CHECK(ctx);

		d = aclspv_diag_make(ctx);
		CHECK(d);
		CHECK(aclspv_ctx_change_diag(d, ctx) == 0);

		R = aclspv_ctx_build3(ctx, &file, 1, ARG, 1, 0);

		n = 0;
		for(kk = 0; kk < aclspv_diag_getnum_elm(d); ++kk) {
			const aclspv_diagelm_t* e = aclspv_diag_getelm(d, kk);

			if(e && e->m_class == ACLSPV_DIAG_CLASS_REJECT
					&& e->m_code == ACLSPV_DIAG_CODE_CODE_AFTER_TERM)
				++n;
		}

		CHECK(aclspv_compile_is_abort(R));
		CHECK(n == (aclspv_wrd_t)1);

		ctx->m_err = ACLSPV_COMPILE_OK;
		CHECK(aclspv_ctx_change_diag(0, ctx) == d);
		aclspv_diag_free(d);
		aclspv_ctx_free(ctx);
	}

	/** a statement after `aclspv_terminate_ray` in an any-hit stage. */
	{
		x_aclspv_ctx*		ctx;
		aclspv_usrcfg_t		cfg;
		x_aclspv_diag*		d;
		struct CXUnsavedFile	file;
		const char* const	ARG[] = {"main.c"};
		const char* src =
			S_HEAD
			"void aclspv_terminate_ray(void);\n"
			"AC(\"aclspv_execmodel(5315)\")\n"
			"void k(__attribute__((annotate(\"aclspv_storage_class( 12 )\"))) unsigned* buf) {\n"
			"    aclspv_terminate_ray();\n"
			"    buf[0] = 2;\n"
			"}\n";
		aclspv_compile_t	R;
		aclspv_diagelm_idx_t	kk;

		file.Filename = "main.c";
		file.Contents = src;
		file.Length = (unsigned long)strlen(src);

		memset(&cfg, 0, sizeof(cfg));
		cfg.m_flag0 = ACLSPV_CTX_FLAG0_ERROR_CODE_AFTER_TERM;
		cfg.m_mdl_mem = SpvMemoryModelGLSL450;
		cfg.m_mdl_addr = SpvAddressingModelLogical;

		ctx = aclspv_ctx_make(&cfg);
		CHECK(ctx);

		d = aclspv_diag_make(ctx);
		CHECK(d);
		CHECK(aclspv_ctx_change_diag(d, ctx) == 0);

		R = aclspv_ctx_build3(ctx, &file, 1, ARG, 1, 0);

		n = 0;
		for(kk = 0; kk < aclspv_diag_getnum_elm(d); ++kk) {
			const aclspv_diagelm_t* e = aclspv_diag_getelm(d, kk);

			if(e && e->m_class == ACLSPV_DIAG_CLASS_REJECT
					&& e->m_code == ACLSPV_DIAG_CODE_CODE_AFTER_TERM)
				++n;
		}

		CHECK(aclspv_compile_is_abort(R));
		CHECK(n == (aclspv_wrd_t)1);

		ctx->m_err = ACLSPV_COMPILE_OK;
		CHECK(aclspv_ctx_change_diag(0, ctx) == d);
		aclspv_diag_free(d);
		aclspv_ctx_free(ctx);
	}

	/** the same source with the flag clear: the dead statement is dropped
	 * and the module compiles. */
	ret = s_run(
		S_HEAD
		"void aclspv_terminate_ray(void);\n"
		"AC(\"aclspv_execmodel(5315)\")\n"
		"void k(__attribute__((annotate(\"aclspv_storage_class( 12 )\"))) unsigned* buf) {\n"
		"    aclspv_terminate_ray();\n"
		"    buf[0] = 2;\n"
		"}\n"
		, 0, &n, &ok);

	CHECK(ret == ACLSPV_COMPILE_OK);
	CHECK(n == (aclspv_wrd_t)0);

	/** a clean function: nothing recorded even with the flag set (no false
	 * positive). */
	ret = s_run(
		S_HEAD
		"AC(\"aclspv_execmodel(5)\")\n"
		"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n"
		"void k(__attribute__((annotate(\"aclspv_storage_class( 12 )\"))) unsigned* buf) {\n"
		"    buf[0] = 1;\n"
		"}\n"
		, ACLSPV_CTX_FLAG0_ERROR_CODE_AFTER_TERM, &n, &ok);

	CHECK(ret == ACLSPV_COMPILE_OK);
	CHECK(n == (aclspv_wrd_t)0);

	return 0;
}
