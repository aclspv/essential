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
#include <aclcfg/init.h>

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

		ret = !(base = h->m_usrcfg.m_malloc(
					c_sz
					, &sz_real
					, &mem
					, h->m_usrcfg.m_usrdata
					));

		h->m_usrcfg.m_free(h->m_base, h->m_sz_real
				, h->m_usrcfg.m_usrdata);

		ae2f_ifnezerr_strict(ret) {
			if(h->m_ctx) _aclctx_err(h->m_ctx, ACLSPV_COMPILE_ALLOC_FAILED);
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
		aclspv_wrd_t		want	= c_sz;

		/** amortise the copy: ask the allocator for at least twice the
		 * current real allocation, so repeated appends reallocate on
		 * geometrically fewer occasions. the logical size stays c_sz;
		 * m_sz_real records what the allocator actually granted. the
		 * bound keeps `want` from wrapping past 32 bits. */
		if(h->m_sz_real < (aclspv_wrd_t)0x80000000u) {
			const aclspv_wrd_t	dbl = h->m_sz_real * 2u;

			if(dbl > want)
				want = dbl;
		}

		ret = !(base = h->m_usrcfg.m_malloc(
					want
					, &sz_real
					, &mem
					, h->m_usrcfg.m_usrdata
					));

		ae2f_ifnezerr_strict(ret) {
			if(h->m_ctx) _aclctx_err(h->m_ctx, ACLSPV_COMPILE_ALLOC_FAILED);
			return 1;
		}

		aclmemcpy(mem, h->m_p, h->m_sz);

		h->m_usrcfg.m_free(h->m_base, h->m_sz_real
				, h->m_usrcfg.m_usrdata);

		h->m_sz		= c_sz;
		h->m_sz_real	= sz_real;
		h->m_base	= base;
		h->m_p		= mem;
	}

	return ret;
}

void aclmem_init2(x_aclspv_vec* ae2f_restrict init, const aclspv_usrcfg_t* ae2f_restrict rd_opt) {
	ae2f_ifezerr(init)	return;

	if(rd_opt) {
		init->m_usrcfg	= aclcfg_setup_usrcfg(*rd_opt);
	}
	else {
		if(init->m_base) init->m_usrcfg.m_free(
				init->m_base
				, init->m_sz_real
				, init->m_usrcfg.m_usrdata
				);
	}

	init->m_base	= 0;
	init->m_p	= 0;
	init->m_sz	= 0;
	init->m_sz_real	= 0;
	init->m_ctx	= 0;
}
