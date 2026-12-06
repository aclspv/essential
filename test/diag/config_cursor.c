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

static aclspv_bool_t s_vk_check(
		const char* ae2f_restrict	rd_name,
		aclspv_bool_t			c_require_enabled,
		aclspv_usrcfg_vkext_client_t	c_client
		) {
	(void)c_require_enabled;
	(void)c_client;

	if(!rd_name)
		return 1;

	return strcmp(rd_name, "SPV_KHR_vulkan_memory_model") ? 1 : 0;
}

static aclspv_bool_t s_vk_tryadd(
		const char* ae2f_restrict	rd_name,
		aclspv_bool_t			c_require_enabled,
		aclspv_usrcfg_vkext_client_t	c_client
		) {
	(void)rd_name;
	(void)c_require_enabled;
	(void)c_client;
	return 1;
}

int main(void) {
	x_aclspv_ctx*		ctx;
	aclspv_usrcfg_t		cfg;
	x_aclspv_diag*		d;
	const aclspv_diagelm_t*	e;
	aclspv_diagelm_idx_t	k;
	aclspv_wrd_t		ncfg;

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_mdl_mem = SpvMemoryModelVulkan;
	cfg.m_mdl_addr = SpvAddressingModelLogical;
	cfg.m_flag0 = ACLSPV_CTX_FLAG0_EXPLICIT_EXTENSION;
	cfg.m_vk_ext_req_check = s_vk_check;
	cfg.m_vk_ext_req_tryadd = s_vk_tryadd;

	ctx = aclspv_ctx_make(&cfg);
	CHECK(ctx);
	CHECK(aclspv_add_extension_from_ctx(ctx
				, "SPV_KHR_vulkan_memory_model"));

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
			"void k(AC(\"aclspv_storage_class(12)\") S* out) {\n"
			"    out->m = 1;\n"
			"}\n";
		aclspv_compile_t	RET;

		file.Filename = "main.c";
		file.Contents = src;
		file.Length = (unsigned long)strlen(src);

		RET = aclspv_ctx_build3(ctx, &file, 1, ARG, 1, 0);
		CHECK(aclspv_compile_is_abort(RET));
	}

	ncfg = 0;
	for(k = 0; k < aclspv_diag_getnum_elm(d); ++k) {
		e = aclspv_diag_getelm(d, k);
		if(!e || e->m_class != ACLSPV_DIAG_CLASS_CONFIG)
			continue;

		if(e->m_code != ACLSPV_DIAG_CODE_NOIMPL_EXTENSION)
			continue;

		CHECK(e->m_file != (aclspv_diag_pathidx_t)0xFFFFFFFFu);
		CHECK(e->m_begin_line > (aclspv_diag_pos_t)0);
		CHECK(e->m_begin_col > (aclspv_diag_pos_t)0);
		++ncfg;
	}
	CHECK(ncfg == (aclspv_wrd_t)1);

	ctx->m_err = ACLSPV_COMPILE_OK;
	CHECK(aclspv_ctx_change_diag(0, ctx) == d);
	aclspv_diag_free(d);
	aclspv_ctx_free(ctx);

	return 0;
}
