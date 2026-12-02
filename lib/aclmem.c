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

#include "./aclmem.h"

aclspv_bool_t aclmem_calloc(x_aclspv_vec* ae2f_restrict	h,
		aclspv_wrd_t			c_sz
		) {
	aclspv_bool_t		ret;
	ae2f_ifezerr(h)		return 1;

	ae2f_ifneznrm(h->m_sz_real >= c_sz) {
		h->m_sz = c_sz;
		ret	= 0;
	} else {
		void* ae2f_restrict	base;
		void* ae2f_restrict	mem;
		aclspv_wrd_t		sz_real;

		ret = !(base = h->m_ctx->m_usrcfg.m_malloc(
					c_sz
					, &sz_real
					, &mem
					, h->m_ctx->m_usrcfg.m_usrdata
					));

		h->m_ctx->m_usrcfg.m_free(h->m_base, h->m_sz_real
				, h->m_ctx->m_usrcfg.m_usrdata);

		ae2f_ifnezerr_strict(ret) {
			_aclctx_err(h->m_ctx, ACLSPV_COMPILE_ALLOC_FAILED);
			return 1;
		}

		h->m_sz		= c_sz;
		h->m_sz_real	= sz_real;
		h->m_base	= base;
		h->m_p		= mem;
	}

	return ret;
}

aclspv_bool_t aclmem_cgrow(x_aclspv_vec* ae2f_restrict	h,
		aclspv_wrd_t			c_sz
		) {
	aclspv_bool_t		ret;
	ae2f_ifezerr(h)		return 1;

	ae2f_ifezerr(h->m_base)
		return aclmem_calloc(h, c_sz);

	ae2f_ifneznrm(h->m_sz_real >= c_sz) {
		h->m_sz = c_sz;
		ret	= 0;
	} else {
		void* ae2f_restrict	base;
		void* ae2f_restrict	mem;
		aclspv_wrd_t		sz_real;

		ret = !(base = h->m_ctx->m_usrcfg.m_malloc(
					c_sz
					, &sz_real
					, &mem
					, h->m_ctx->m_usrcfg.m_usrdata
					));

		ae2f_ifnezerr_strict(ret) {
			_aclctx_err(h->m_ctx, ACLSPV_COMPILE_ALLOC_FAILED);
			return 1;
		}

		aclmemcpy(mem, h->m_p, h->m_sz);

		h->m_ctx->m_usrcfg.m_free(h->m_base, h->m_sz_real
				, h->m_ctx->m_usrcfg.m_usrdata);

		h->m_sz		= c_sz;
		h->m_sz_real	= sz_real;
		h->m_base	= base;
		h->m_p		= mem;
	}

	return ret;
}

void		aclmem_init(
		x_aclspv_vec* ae2f_restrict	fini,
		h_aclspv_ctx_t			h_ctx
		) {
	ae2f_ifezerr(fini)	return;

	unless(h_ctx) {
		if(fini->m_base) fini->m_ctx->m_usrcfg.m_free(
				fini->m_base
				, fini->m_sz_real
				, fini->m_ctx->m_usrcfg.m_usrdata
				);
	}

	fini->m_base	= 0;
	fini->m_p	= 0;
	fini->m_sz	= 0;
	fini->m_sz_real	= 0;
	fini->m_ctx	= h_ctx;
}
