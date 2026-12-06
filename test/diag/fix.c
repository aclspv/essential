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
	aclspv_diagelm_t	seed;
	aclspv_diagelm_idx_t	diag;
	aclspv_diag_strview_t	msg;
	aclspv_diag_fix_seed_t	fixseed;
	aclspv_diag_edit_seed_t	edits[2];
	aclspv_diag_fixidx_t	fix0, fix1;
	const aclspv_diag_fix_t* f;
	const aclspv_diag_edit_t* e;
	aclspv_diag_strview_t	view;

	memset(&cfg, 0, sizeof(cfg));

	ctx = aclspv_ctx_make(&cfg);
	CHECK(ctx);

	d = aclspv_diag_make(ctx);
	CHECK(d);
	CHECK(aclspv_ctx_change_diag(d, ctx) == 0);

	memset(&seed, 0, sizeof(seed));
	seed.m_file = (aclspv_diag_pathidx_t)0xFFFFFFFFu;
	seed.m_begin_line = 3;
	seed.m_begin_col = 1;
	seed.m_end_line = 3;
	seed.m_end_col = 8;
	seed.m_severity = ACLSPV_DIAG_SEVERITY_ERR;
	seed.m_class = ACLSPV_DIAG_CLASS_REJECT;
	seed.m_code = ACLSPV_DIAG_CODE_WORKGROUP_SIZE_MISSING;
	seed.m_parent = (aclspv_diagelm_idx_t)0xFFFFFFFFu;

	msg.m_p = "missing";
	msg.m_sz = 7;

	diag = aclspv_diag_pushelm(d, &seed, msg);
	CHECK(diag == (aclspv_diagelm_idx_t)0);
	CHECK(aclspv_diag_getnum_fix(d) == (aclspv_wrd_t)0);

	memset(&fixseed, 0, sizeof(fixseed));
	fixseed.m_kind = ACLSPV_DIAG_FIX_INSERT_ANNOTATION;
	fixseed.m_preferred = 1;

	memset(edits, 0, sizeof(edits));
	edits[0].m_begin_line = 3;
	edits[0].m_begin_col = 1;
	edits[0].m_end_line = 3;
	edits[0].m_end_col = 1;
	edits[0].m_text.m_p = "annotate";
	edits[0].m_text.m_sz = 8;

	edits[1].m_begin_line = 3;
	edits[1].m_begin_col = 20;
	edits[1].m_end_line = 3;
	edits[1].m_end_col = 25;
	edits[1].m_text.m_p = 0;
	edits[1].m_text.m_sz = 0;

	fix0 = aclspv_diag_pushfix(d, diag, &fixseed, edits, 2);
	CHECK(fix0 == (aclspv_diag_fixidx_t)0);
	CHECK(aclspv_diag_getnum_fix(d) == (aclspv_wrd_t)1);

	f = aclspv_diag_getfix(d, fix0);
	CHECK(f);
	CHECK(f->m_diag == diag);
	CHECK(f->m_kind == ACLSPV_DIAG_FIX_INSERT_ANNOTATION);
	CHECK(f->m_preferred == 1);
	CHECK(f->m_edit_first == (aclspv_diag_editidx_t)0);
	CHECK(f->m_edit_num == (aclspv_wrd_t)2);
	CHECK(aclspv_diag_getnum_edit(d, fix0) == (aclspv_wrd_t)2);

	e = aclspv_diag_getedit(d, fix0, 0);
	CHECK(e);
	CHECK(e->m_begin_line == 3);
	CHECK(e->m_begin_col == 1);
	CHECK(e->m_end_line == 3);
	CHECK(e->m_end_col == 1);

	view = aclspv_diag_getview_fixstr(d, e->m_text);
	CHECK(s_view_eq(view, "annotate", 8));

	e = aclspv_diag_getedit(d, fix0, 1);
	CHECK(e);
	CHECK(e->m_begin_col == 20);
	CHECK(e->m_end_col == 25);
	CHECK(e->m_text.m_num == 0);

	/* the fix table is append-only; a second fix gets its own edit block. */
	fixseed.m_kind = ACLSPV_DIAG_FIX_TEXT;
	fixseed.m_preferred = 0;

	edits[0].m_begin_line = 4;
	edits[0].m_begin_col = 1;
	edits[0].m_end_line = 4;
	edits[0].m_end_col = 1;
	edits[0].m_text.m_p = "prefix";
	edits[0].m_text.m_sz = 6;

	fix1 = aclspv_diag_pushfix(d, diag, &fixseed, edits, 1);
	CHECK(fix1 == (aclspv_diag_fixidx_t)1);
	CHECK(aclspv_diag_getnum_fix(d) == (aclspv_wrd_t)2);

	f = aclspv_diag_getfix(d, fix1);
	CHECK(f);
	CHECK(f->m_diag == diag);
	CHECK(f->m_kind == ACLSPV_DIAG_FIX_TEXT);
	CHECK(f->m_preferred == 0);
	CHECK(f->m_edit_first == (aclspv_diag_editidx_t)2);
	CHECK(f->m_edit_num == (aclspv_wrd_t)1);

	e = aclspv_diag_getedit(d, fix1, 0);
	CHECK(e);
	CHECK(e->m_begin_line == 4);
	view = aclspv_diag_getview_fixstr(d, e->m_text);
	CHECK(s_view_eq(view, "prefix", 6));

	/* invalid owners and empty edit lists are rejected. */
	CHECK(aclspv_diag_pushfix(d
				, (aclspv_diagelm_idx_t)1
				, &fixseed
				, edits
				, 1) == ACLSPV_DIAG_FIXIDX_NONE);
	CHECK(aclspv_diag_pushfix(d, diag, &fixseed, edits, 0)
			== ACLSPV_DIAG_FIXIDX_NONE);

	CHECK(aclspv_diag_getfix(d, (aclspv_diag_fixidx_t)2) == 0);
	CHECK(aclspv_diag_getfix(d, ACLSPV_DIAG_FIXIDX_NONE) == 0);
	CHECK(aclspv_diag_getnum_edit(d, (aclspv_diag_fixidx_t)2)
			== (aclspv_wrd_t)0);
	CHECK(aclspv_diag_getedit(d, fix0, 2) == 0);

	/* an abort freezes the diagnostic context. */
	ctx->m_err = ACLSPV_COMPILE_ALLOC_FAILED;
	CHECK(aclspv_diag_pushfix(d, diag, &fixseed, edits, 1)
			== ACLSPV_DIAG_FIXIDX_NONE);
	ctx->m_err = ACLSPV_COMPILE_OK;

	/* dropping the elements also drops the fixes that named them. */
	aclspv_diag_clear_elm(d);
	CHECK(aclspv_diag_getnum_elm(d) == (aclspv_diagelm_idx_t)0);
	CHECK(aclspv_diag_getnum_fix(d) == (aclspv_wrd_t)0);
	CHECK(aclspv_diag_getnum_edit(d, (aclspv_diag_fixidx_t)0)
			== (aclspv_wrd_t)0);
	CHECK(aclspv_diag_getfix(d, (aclspv_diag_fixidx_t)0) == 0);
	CHECK(aclspv_diag_getedit(d, (aclspv_diag_fixidx_t)0, 0) == 0);

	aclspv_diag_clear(d);

	CHECK(aclspv_ctx_change_diag(0, ctx) == d);
	aclspv_diag_free(d);
	aclspv_ctx_free(ctx);

	return 0;
}
