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

#include "./entp.h"

#include <aclspv.h>
#include <aclsym/entp.h>

#include <ae2f/cc.h>
#include <ae2f/cc/branches/naive.h>

/** the emission lane for this context: OpenCL Kernel lowering needs its own
 * entry-point shape, everything else keeps the Vulkan/shader path. */
aclemit_fndecl_entp_fn_t aclemit_fndecl_entp(h_aclspv_ctx_t h_ctx) {
	if(h_ctx && h_ctx->m_usrcfg.m_mdl_mem == (aclspv_wrd_t)SpvMemoryModelOpenCL)
		return aclemit_fndecl_entp_ocl;

	return aclemit_fndecl_entp_vk;
}

aclspv_bool_t aclemit_fndecl_entp_exists_by_mark(
		const aclspv_wrd_t	c_mark,
		h_aclspv_ctx_t		h_ctx
		) {
	aclsym_entp_t* ae2f_restrict	base;
	aclspv_wrdcount_t		i;

	ae2f_ifezerr(h_ctx)	return 0;

	base = (aclsym_entp_t* ae2f_restrict)h_ctx->m_fnlist.m_entp.m_p;

	unless(base)		return 0;

	for(i = 0; i < h_ctx->m_fnlist.m_num_entp; ++i) {
		if(base[i].m_mark == c_mark)
			return 1;
	}

	return 0;
}

aclspv_bool_t aclemit_fndecl_entp_exists(
		CXCursor		c_entp,
		h_aclspv_ctx_t		h_ctx
		) {
	return aclemit_fndecl_entp_exists_by_mark(
			(aclspv_wrd_t)clang_hashCursor(c_entp)
			, h_ctx);
}
