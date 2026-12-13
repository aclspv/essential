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

/** @file aclcur/ra/split.c
 * loop vectorisation: the statically-divisible fast path (pass 2).
 *
 * see ./loopvec_i.h for the stage layout and the candidate record.
 * */

#include "./loopvec_i.h"

aclspv_compile_t	aclcur_vec_split_run(h_aclspv_ctx_t h_ctx) {
	aclcur_vec_ra_t* vec;

	if(!h_ctx)
		return ACLSPV_COMPILE_OK;

	if(!(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_RA_LOOPVEC))
		return ACLSPV_COMPILE_OK;

	/** the table the analysis pass filled. no table means the analysis did
	 * not run, and this pass has nothing to act on. */
	vec = aclcur_vec_ra(0, h_ctx);

	unless(vec)
		return ACLSPV_COMPILE_OK;

	(void)vec;

	return h_ctx->m_err;
}
