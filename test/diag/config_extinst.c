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
	aclspv_diag_strview_t	v;
	aclspv_diagelm_idx_t	j;
	aclspv_bool_t		found;

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_mdl_mem = SpvMemoryModelVulkan;
	cfg.m_mdl_addr = SpvAddressingModelLogical;
	cfg.m_flag0 = ACLSPV_CTX_FLAG0_EXPLICIT_EXTINST_IMPORT;

	ctx = aclspv_ctx_make(&cfg);
	CHECK(ctx);

	d = aclspv_diag_make(ctx);
	CHECK(d);

	CHECK(aclspv_ctx_change_diag(d, ctx) == 0);

	/* an explicit extinst import: the missing import is a CONFIG record. */
	{
		struct CXUnsavedFile	file;
		const char* const	ARG[] = {"main.c"};
		const char*		src =
			"#define AC(a) __attribute__((annotate(a)))\n"
			"typedef float f32;\n"
			"AC(\"aclspv_execmodel(5)\")\n"
			"AC(\"aclspv_wrkgroup_size(1,1,1)\")\n"
			"void t(\n"
			"    AC(\"aclspv_storage_class(3)\") f32* out\n"
			") {\n"
			"    f32 x = *out;\n"
			"    *out = __builtin_sinf(x);\n"
			"}\n";

		file.Filename = "main.c";
		file.Contents = src;
		file.Length = (unsigned long)strlen(src);

		CHECK(aclspv_ctx_build3(ctx, &file, 1, ARG, 1, 0)
				== ACLSPV_COMPILE_UNHANDLED);
	}

	{
		const char		PREFIX[] = "missing extinst import: ";
		const aclspv_wrd_t	n_prefix = (aclspv_wrd_t)(sizeof(PREFIX) - 1u);

		found = 0;
		for(j = 0; j < aclspv_diag_getnum_elm(d); ++j) {
			e = aclspv_diag_getelm(d, j);
			if(!e || e->m_class != ACLSPV_DIAG_CLASS_CONFIG)
				continue;
			if(e->m_code != ACLSPV_DIAG_CODE_NOIMPL_EXTINST)
				continue;

			CHECK(e->m_file != (aclspv_diag_pathidx_t)0xFFFFFFFFu);
			CHECK(e->m_begin_line > (aclspv_diag_pos_t)0);

			v = aclspv_diag_getview_msg(d, e->m_msg);
			CHECK(v.m_p && v.m_sz >= n_prefix);
			CHECK(!memcmp(v.m_p, PREFIX, (size_t)n_prefix));
			found = 1;
		}
		CHECK(found);
	}

	ctx->m_err = ACLSPV_COMPILE_OK;
	CHECK(aclspv_ctx_change_diag(0, ctx) == d);

	aclspv_diag_free(d);
	aclspv_ctx_free(ctx);

	return 0;
}
