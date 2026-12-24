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
	"void k(void) { }\n";

static int s_build(x_aclspv_ctx* ctx) {
	struct CXUnsavedFile	file;
	const char* const	ARG[] = {"main.c"};
	aclspv_compile_t	RET;

	file.Filename = "main.c";
	file.Contents = s_src;
	file.Length = (unsigned long)strlen(s_src);

	RET = aclspv_ctx_build3(ctx, &file, 1, ARG, 1, 0);
	CHECK(RET == ACLSPV_COMPILE_OK);

	return 0;
}

int main(void) {
	x_aclspv_ctx*		ctx;
	aclspv_usrcfg_t		cfg;

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_mdl_mem = SpvMemoryModelVulkan;
	cfg.m_mdl_addr = SpvAddressingModelLogical;

	ctx = aclspv_ctx_make(&cfg);
	CHECK(ctx);

	CHECK(s_build(ctx) == 0);
	CHECK(ctx->m_count.m_entp > (aclspv_wrdcount_t)0);
	CHECK(ctx->m_id_rsvd > (aclspv_id_t)ACLSPV_ID_END);

	CHECK(aclspv_ctx_clear(ctx) == ACLSPV_COMPILE_OK);
	CHECK(aclspv_ctx_getstatus(ctx) == ACLSPV_COMPILE_OK);
	CHECK(ctx->m_count.m_entp == (aclspv_wrdcount_t)0);
	CHECK(ctx->m_count.m_types == (aclspv_wrdcount_t)0);
	CHECK(ctx->m_fnlist.m_num_fn == (aclspv_wrdcount_t)0);
	CHECK(ctx->m_id_rsvd == (aclspv_id_t)ACLSPV_ID_END);
	CHECK(ctx->m_id_defaults[ACLSPV_ID_I32] == (aclspv_id_t)0);

	/* the cleared context is reusable for a fresh module. */
	CHECK(s_build(ctx) == 0);
	CHECK(aclspv_ctx_clear(ctx) == ACLSPV_COMPILE_OK);

	/* a reject is recoverable; an abort is not. */
	ctx->m_err = ACLSPV_COMPILE_REJECT;
	CHECK(aclspv_ctx_clear(ctx) == ACLSPV_COMPILE_OK);

	ctx->m_err = ACLSPV_COMPILE_ABORT;
	CHECK(aclspv_ctx_clear(ctx) == ACLSPV_COMPILE_ABORT);
	ctx->m_err = ACLSPV_COMPILE_OK;

	CHECK(aclspv_ctx_clear(0) == ACLSPV_COMPILE_PRM_INVAL_NIL);

	aclspv_ctx_free(ctx);
	return 0;
}
