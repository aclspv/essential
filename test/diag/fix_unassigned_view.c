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

int main(void) {
	x_aclspv_ctx*		ctx;
	aclspv_usrcfg_t		cfg;
	x_aclspv_diag*		d;
	const aclspv_diagelm_t*	e;
	const aclspv_diag_fix_t* f;
	const aclspv_diag_edit_t* edit;
	aclspv_diagelm_idx_t	diag = (aclspv_diagelm_idx_t)0xFFFFFFFFu;
	aclspv_diag_pos_t	diag_line = 0;
	aclspv_wrd_t		k;
	aclspv_wrd_t		nfix;

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_mdl_mem = SpvMemoryModelVulkan;
	cfg.m_mdl_addr = SpvAddressingModelLogical;
	cfg.m_flag0 = ACLSPV_CTX_FLAG0_ERROR_UNASSIGNED_VAL_USED;

	ctx = aclspv_ctx_make(&cfg);
	CHECK(ctx);

	d = aclspv_diag_make(ctx);
	CHECK(d);
	CHECK(aclspv_ctx_change_diag(d, ctx) == 0);

	{
		struct CXUnsavedFile	file;
		const char* const	ARG[] = {"main.c"};
		const char*		src =
			"#define AC(a) __attribute__((annotate(a)))\n"
			"typedef int i32;\n"
			"typedef struct { i32 m; } S;\n"
			"AC(\"aclspv_execmodel(5)\")\n"
			"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n"
			"void k(AC(\"aclspv_storage_class(3)\") i32* out) {\n"
			"    S s;\n"
			"    *out = s.m;\n"
			"}\n";
		aclspv_compile_t	RET;

		file.Filename = "main.c";
		file.Contents = src;
		file.Length = (unsigned long)strlen(src);

		RET = aclspv_ctx_build3(ctx, &file, 1, ARG, 1, 0);
		CHECK(aclspv_compile_is_abort(RET));
	}

	for(k = 0; k < aclspv_diag_getnum_elm(d); ++k) {
		e = aclspv_diag_getelm(d, k);
		if(!e
				|| e->m_class != ACLSPV_DIAG_CLASS_REJECT
				|| e->m_code != ACLSPV_DIAG_CODE_UNASSIGNED_VALUE)
			continue;

		CHECK(diag == (aclspv_diagelm_idx_t)0xFFFFFFFFu);
		CHECK(e->m_file != (aclspv_diag_pathidx_t)0xFFFFFFFFu);
		CHECK(e->m_begin_line > (aclspv_diag_pos_t)0);
		diag_line = e->m_begin_line;
		diag = (aclspv_diagelm_idx_t)k;
	}
	CHECK(diag != (aclspv_diagelm_idx_t)0xFFFFFFFFu);

	nfix = 0;
	for(k = 0; k < aclspv_diag_getnum_fix(d); ++k) {
		f = aclspv_diag_getfix(d, (aclspv_diag_fixidx_t)k);
		CHECK(f);

		if(f->m_diag != diag)
			continue;

		CHECK(f->m_kind == ACLSPV_DIAG_FIX_INITIALIZE_VALUE);
		CHECK(f->m_preferred == 1);
		CHECK(f->m_edit_num == (aclspv_wrd_t)1);

		edit = aclspv_diag_getedit(d, (aclspv_diag_fixidx_t)k, 0);
		CHECK(edit);
		CHECK(edit->m_begin_line == diag_line);
		CHECK(edit->m_begin_line == edit->m_end_line);
		CHECK(edit->m_begin_col == edit->m_end_col);
		CHECK(edit->m_begin_col > (aclspv_diag_pos_t)1);
		CHECK(s_view_eq(aclspv_diag_getview_fixstr(d, edit->m_text)
					, " = {0}", 6));

		++nfix;
	}
	CHECK(nfix == (aclspv_wrd_t)1);

	ctx->m_err = ACLSPV_COMPILE_OK;
	CHECK(aclspv_ctx_change_diag(0, ctx) == d);
	aclspv_diag_free(d);
	aclspv_ctx_free(ctx);

	return 0;
}
