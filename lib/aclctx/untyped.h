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

#ifndef	aclctx_untyped_h
#define	aclctx_untyped_h

#include <aclspv.h>
#include <aclmem.h>
#include <aclctx/err.h>

struct s_aclctx_untyped_dt {
	aclspv_id_t	m_id;
	aclty_id_t	m_ty;
};

/** record the use-site data type of an untyped pointer value. 0 on success,
 * nonzero on failure (h_ctx->m_err set). */
ae2f_unused static aclspv_bool_t aclctx_untyped_dt_set(
		h_aclspv_ctx_t		h_ctx,
		const aclspv_id_t	c_id,
		const aclty_id_t	c_ty
		) {
	struct s_aclctx_untyped_dt* ae2f_restrict p;
	aclspv_wrdcount_t i;

	unless(c_id && c_ty)
		return 1;

	p = (struct s_aclctx_untyped_dt* ae2f_restrict)
		h_ctx->m_untyped_dt.m_p;

	for(i = 0; i < h_ctx->m_num_untyped_dt; ++i) {
		if(p[i].m_id == c_id) {
			p[i].m_ty = c_ty;
			return 0;
		}
	}

	ae2f_ifnezerr_strict(s_aclmem_cgrow2(
				&h_ctx->m_untyped_dt
				, h_ctx->m_num_untyped_dt + 1
				, sizeof(*p)
				, ACLSPV_COMPILE_ALLOC_FAILED_VEC))
		return 1;

	p = (struct s_aclctx_untyped_dt* ae2f_restrict)
		h_ctx->m_untyped_dt.m_p;

	p[h_ctx->m_num_untyped_dt].m_id = c_id;
	p[h_ctx->m_num_untyped_dt].m_ty = c_ty;
	(void)++h_ctx->m_num_untyped_dt;

	return 0;
}

/** the use-site data type of an untyped pointer value, or 0 when unknown. */
ae2f_unused static aclty_id_t aclctx_untyped_dt_get(
		const h_aclspv_ctx_t	h_ctx,
		const aclspv_id_t	c_id
		) {
	const struct s_aclctx_untyped_dt* ae2f_restrict p
		= (const struct s_aclctx_untyped_dt* ae2f_restrict)
			h_ctx->m_untyped_dt.m_p;
	aclspv_wrdcount_t i;

	unless(p)
		return 0;

	for(i = h_ctx->m_num_untyped_dt; i --> 0;) {
		if(p[i].m_id == c_id)
			return p[i].m_ty;
	}

	return 0;
}

#endif
