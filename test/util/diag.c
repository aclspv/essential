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
#include <aclspv/diag.h>

#include <stdio.h>
#include <string.h>

#define	CHECK(c)	do { \
	if(!(c)) { \
		fprintf(stderr, "check failed: %s:%d\n", __FILE__, __LINE__); \
		return 1; \
	} \
} while(0)

static int s_view_eq(aclspv_diag_strview_t v, const char* rd, aclspv_wrd_t c_num) {
	return v.m_p
		&& v.m_sz == c_num
		&& !memcmp(v.m_p, rd, (size_t)c_num);
}

static aclspv_diag_pathidx_t s_diag_pushpath(x_aclspv_diag* d, const char* rd, aclspv_wrd_t c) {
	aclspv_diag_strview_t v;
	v.m_sz = c;
	v.m_p = rd;

	return aclspv_diag_pushpath(d, v);
}

int main(void) {
	x_aclspv_ctx*		ctx;
	aclspv_usrcfg_t		cfg;
	x_aclspv_diag*		d;
	aclspv_diagelm_t	seed;
	aclspv_diag_strview_t	msg;
	aclspv_diag_pathidx_t	p0, p1, p2;
	aclspv_diagelm_idx_t	i0, i1;
	aclspv_diagelm_idx_t	k;
	aclspv_wrd_t		ncfg;
	const aclspv_diagelm_t*	e0;
	const aclspv_diagelm_t*	e1;
	const aclspv_diag_path_t* path;

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_mdl_mem = SpvMemoryModelVulkan;
	cfg.m_mdl_addr = SpvAddressingModelLogical;

	ctx = aclspv_ctx_make(&cfg);
	CHECK(ctx);

	d = aclspv_diag_make(ctx);
	CHECK(d);

	CHECK(aclspv_ctx_get_diag(ctx) == 0);
	CHECK(aclspv_ctx_change_diag(d, ctx) == 0);
	CHECK(aclspv_ctx_get_diag(ctx) == d);

	/* the pipeline records its first abort into the attached handle. */
	{
		struct CXUnsavedFile	file;
		const char* const	ARG[] = {"main.c"};
		const char*		src =
			"#define AC(a) __attribute__((annotate(a)))\n"
			"AC(\"aclspv_execmodel(5)\")\n"
			"void k(void) { }\n";

		file.Filename = "main.c";
		file.Contents = src;
		file.Length = (unsigned long)strlen(src);

		CHECK(aclspv_ctx_build3(ctx, &file, 1, ARG, 1, 0)
				== ACLSPV_COMPILE_WORKGROUP_SIZE_MISSING);
	}

	CHECK(aclspv_diag_getnum_elm(d) >= (aclspv_diagelm_idx_t)1);

	e0 = aclspv_diag_getelm(d, (aclspv_diagelm_idx_t)0);
	CHECK(e0);
	CHECK(e0->m_class == ACLSPV_DIAG_CLASS_ABORT);
	CHECK(e0->m_code == ACLSPV_DIAG_CODE_ABORTED);
	CHECK(e0->m_file == (aclspv_diag_pathidx_t)0xFFFFFFFFu);

	CHECK(s_view_eq(
				aclspv_diag_getview_msg(d, e0->m_msg)
				, "a GLCompute entry point must declare a workgroup size"
				, (aclspv_wrd_t)(sizeof("a GLCompute entry point must declare a workgroup size") - 1u)));

	ctx->m_err = ACLSPV_COMPILE_OK;
	CHECK(aclspv_ctx_change_diag(0, ctx) == d);
	CHECK(aclspv_ctx_get_diag(ctx) == 0);

	aclspv_diag_clear(d);

	/* a config issue is recorded with its detail and only raises CONFIG. */
	CHECK(aclspv_ctx_change_diag(d, ctx) == 0);
	{
		struct CXUnsavedFile	file;
		const char* const	ARG[] = {"main.c"};
		const char*		src =
			"#define AC(a) __attribute__((annotate(a)))\n"
			"AC(\"aclspv_execmodel(5)\")\n"
			"AC(\"aclspv_wrkgroup_size_id(&0, 1, 1)\")\n"
			"void k0(void) { }\n"
			"AC(\"aclspv_execmodel(5)\")\n"
			"AC(\"aclspv_wrkgroup_size_id(&0, 1, 1)\")\n"
			"void k1(void) { }\n";

		file.Filename = "main.c";
		file.Contents = src;
		file.Length = (unsigned long)strlen(src);

		CHECK(aclspv_ctx_build3(ctx, &file, 1, ARG, 1, 0)
				== ACLSPV_COMPILE_CONFIG);
	}

	ncfg = 0;
	for(k = 0; k < aclspv_diag_getnum_elm(d); ++k) {
		e0 = aclspv_diag_getelm(d, k);
		if(e0 && e0->m_class == ACLSPV_DIAG_CLASS_CONFIG) {
			printf("[diag] config %u:%u code=%u\n"
					, (unsigned)e0->m_begin_line
					, (unsigned)e0->m_begin_col
					, (unsigned)e0->m_code);
			CHECK(e0->m_code == ACLSPV_DIAG_CODE_NOIMPL_V_WRKGROUP_SIZE);
			CHECK(e0->m_file != (aclspv_diag_pathidx_t)0xFFFFFFFFu);
			CHECK(e0->m_begin_line > (aclspv_diag_pos_t)0);
			++ncfg;
		}
	}
	CHECK(ncfg == (aclspv_wrd_t)2);

	ctx->m_err = ACLSPV_COMPILE_OK;
	CHECK(aclspv_ctx_change_diag(0, ctx) == d);

	aclspv_diag_clear(d);

	/* path interning is append-only and unique. */
	p0 = s_diag_pushpath(d, "main.c", 6);
	p1 = s_diag_pushpath(d, "main.c", 6);
	p2 = s_diag_pushpath(d, "aux.h", 5);

	CHECK(p0 == p1);
	CHECK(p0 != p2);
	CHECK(aclspv_diag_getnum_path(d) == (aclspv_diag_pathidx_t)2);

	path = aclspv_diag_getpath(d, p0);
	CHECK(path);
	CHECK(s_view_eq(aclspv_diag_getview_path(d, path->m_name), "main.c", 6));

	memset(&seed, 0, sizeof(seed));
	seed.m_file = p0;
	seed.m_begin_line = 1;
	seed.m_begin_col = 1;
	seed.m_end_line = 1;
	seed.m_end_col = 2;
	seed.m_severity = ACLSPV_DIAG_SEVERITY_ERR;
	seed.m_class = ACLSPV_DIAG_CLASS_COLLECT;
	seed.m_code = (aclspv_diag_code_t)1;
	seed.m_parent = (aclspv_diagelm_idx_t)0xFFFFFFFFu;

	msg.m_p = "hello";
	msg.m_sz = 5;

	i0 = aclspv_diag_pushelm(d, &seed, msg);
	CHECK(i0 == (aclspv_diagelm_idx_t)0);
	CHECK(aclspv_diag_getnum_elm(d) == (aclspv_diagelm_idx_t)1);

	seed.m_file = p2;
	seed.m_begin_line = 2;
	seed.m_begin_col = 3;
	seed.m_end_line = 2;
	seed.m_end_col = 4;

	i1 = aclspv_diag_pushelm(d, &seed, msg);
	CHECK(i1 == (aclspv_diagelm_idx_t)1);
	CHECK(aclspv_diag_getnum_elm(d) == (aclspv_diagelm_idx_t)2);

	e0 = aclspv_diag_getelm(d, i0);
	e1 = aclspv_diag_getelm(d, i1);
	CHECK(e0 && e1);

	/* the same message is interned once. */
	CHECK(e0->m_msg.m_off == e1->m_msg.m_off);
	CHECK(e0->m_msg.m_num == e1->m_msg.m_num);
	CHECK(s_view_eq(aclspv_diag_getview_msg(d, e0->m_msg), "hello", 5));

	CHECK(aclspv_diag_getelm(d, (aclspv_diagelm_idx_t)2) == 0);
	CHECK(aclspv_diag_getpath(d, (aclspv_diag_pathidx_t)2) == 0);
	CHECK(aclspv_diag_getelm(d, (aclspv_diagelm_idx_t)0xFFFFFFFFu) == 0);

	/* a parent must name an earlier element. */
	seed.m_parent = (aclspv_diagelm_idx_t)2;
	CHECK(aclspv_diag_pushelm(d, &seed, msg) == (aclspv_diagelm_idx_t)0xFFFFFFFFu);

	/* an invalid path index is rejected. */
	seed.m_parent = (aclspv_diagelm_idx_t)0xFFFFFFFFu;
	seed.m_file = (aclspv_diag_pathidx_t)2;
	CHECK(aclspv_diag_pushelm(d, &seed, msg) == (aclspv_diagelm_idx_t)0xFFFFFFFFu);

	/* a fatal flag freezes the mutating API while the handle is attached. */
	CHECK(aclspv_ctx_change_diag(d, ctx) == 0);
	seed.m_file = p0;
	ctx->m_err = ACLSPV_COMPILE_ALLOC_FAILED;
	CHECK(s_diag_pushpath(d, "main.c", 6) == (aclspv_diag_pathidx_t)0xFFFFFFFFu);
	CHECK(aclspv_diag_pushelm(d, &seed, msg) == (aclspv_diagelm_idx_t)0xFFFFFFFFu);
	ctx->m_err = ACLSPV_COMPILE_OK;
	CHECK(aclspv_ctx_change_diag(0, ctx) == d);

	/* clear_elm keeps the path table. */
	aclspv_diag_clear_elm(d);
	CHECK(aclspv_diag_getnum_elm(d) == (aclspv_diagelm_idx_t)0);
	CHECK(aclspv_diag_getnum_path(d) == (aclspv_diag_pathidx_t)2);

	/* clear_path is legal once no element names a path. */
	aclspv_diag_clear_path(d);
	CHECK(aclspv_diag_getnum_path(d) == (aclspv_diag_pathidx_t)0);

	aclspv_diag_clear(d);
	CHECK(aclspv_diag_getnum_elm(d) == (aclspv_diagelm_idx_t)0);
	CHECK(aclspv_diag_getnum_path(d) == (aclspv_diag_pathidx_t)0);

	aclspv_diag_free(d);
	aclspv_ctx_free(ctx);

	return 0;
}
