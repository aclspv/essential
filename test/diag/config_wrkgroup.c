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
	const aclspv_diagelm_t*	e0;
	aclspv_diagelm_idx_t	k;
	aclspv_wrd_t		ncfg;

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_mdl_mem = SpvMemoryModelVulkan;
	cfg.m_mdl_addr = SpvAddressingModelLogical;

	ctx = aclspv_ctx_make(&cfg);
	CHECK(ctx);

	d = aclspv_diag_make(ctx);
	CHECK(d);

	CHECK(aclspv_ctx_change_diag(d, ctx) == 0);

	/* two CONFIG errors: the first must not end the pipeline. */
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
				== ACLSPV_COMPILE_ABORT_REASON_UNHANDLED);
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

	/* build completion turns a non-OK status into an abort, and dump refuses. */
	CHECK(aclspv_ctx_getstatus(ctx) == ACLSPV_COMPILE_ABORT_REASON_UNHANDLED);
	{
		aclspv_wrdcount_t	count = 123;
		aclspv_wrd_t*		out = (aclspv_wrd_t*)1;
		aclspv_wrd_t		buf[4] = {0,};

		CHECK(aclspv_dump_ctx_output(ctx, &count, &out) != ACLSPV_COMPILE_OK);
		CHECK(count == 0);
		CHECK(out == 0);

		count = 123;
		CHECK(aclspv_dump_ctx_output1(ctx, &count, buf) != ACLSPV_COMPILE_OK);
		CHECK(count == 0);
	}

	ctx->m_err = ACLSPV_COMPILE_OK;
	CHECK(aclspv_ctx_change_diag(0, ctx) == d);

	aclspv_diag_free(d);
	aclspv_ctx_free(ctx);

	return 0;
}
