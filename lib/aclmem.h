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

#ifndef	aclmem_h
#define aclmem_h

#include <acldef.h>
#include <aclctx/err.h>

/** 
 * when zero it succeed. 
 * does not set h_ctx.
 * */
aclspv_bool_t	aclmem_cgrow(
		x_aclspv_vec* ae2f_restrict	h,
		aclspv_wrd_t			c_sz
		);

/** 
 * when zero it succeed. 
 * does not set h_ctx.
 * */
aclspv_bool_t	aclmem_calloc(
		x_aclspv_vec* ae2f_restrict	h,
		aclspv_wrd_t			c_sz
		);

/** when zero it succeed. */
ae2f_inline_f static aclspv_bool_t	s_aclmem_cgrow2(
		x_aclspv_vec* ae2f_restrict	h,
		aclspv_wrd_t			c_elmc,
		aclspv_wrd_t			c_elml,
		enum ACLSPV_COMPILE_		c_err_in_case
		) {
	if(c_elmc && c_elml > (aclspv_wrd_t)0xFFFFFFFFu / c_elmc) {
		if(h && h->m_ctx)
			_aclctx_err(h->m_ctx, ACLSPV_COMPILE_IDX_OVERFLOW);
		return 1;
	}

	if(aclmem_cgrow(h, c_elmc * c_elml)) {
		if(h && h->m_ctx)
			_aclctx_err(h->m_ctx, (aclspv_compile_t)c_err_in_case);
		return 1;
	}

	return 0;
}

/** 1 on error. */
ae2f_inline_f static aclspv_bool_t	s_aclmem_calloc2(
		x_aclspv_vec* ae2f_restrict	h,
		aclspv_wrd_t			c_elmc,
		aclspv_wrd_t			c_elml,
		enum ACLSPV_COMPILE_		c_err_in_case
		) {
	if(c_elmc && c_elml > (aclspv_wrd_t)0xFFFFFFFFu / c_elmc) {
		if(h && h->m_ctx)
			_aclctx_err(h->m_ctx, ACLSPV_COMPILE_IDX_OVERFLOW);
		return 1;
	}

	if(aclmem_calloc(h, c_elmc * c_elml)) {
		if(h && h->m_ctx)
			_aclctx_err(h->m_ctx, (aclspv_compile_t)c_err_in_case);
		return 1;
	}

	return 0;
}

#include "./aclmem/ptr.h"
#include <ae2f/cc/expect/naive.h>

#ifndef	aclmem_cvoid_aclmem_ptr
#define aclmem_cvoid_aclmem_ptr

typedef const void aclmem_cvoid;
aclmem_ptr(aclmem_cvoid);

#endif

ae2f_ccconst ae2f_inline_f static aclspv_wrd_t aclmemremaddr(const void* c_p, aclspv_wrd_t c_a)
{
	const aclmem_cvoid_aclmem_ptr_t c = aclmem_cvoid_aclmem_ptr_to_wrd(c_p);
	return c.m_a[0] & ((c_a) - 1u);
}

void aclmem_init2(x_aclspv_vec* ae2f_restrict init, const aclspv_usrcfg_t* ae2f_restrict rd_opt);
ae2f_inline_f static void aclmem_init(x_aclspv_vec* ae2f_restrict init, h_aclspv_ctx_t h_ctx_opt) {
	ae2f_ifezerr(init) return;
	aclmem_init2(init, h_ctx_opt ? &h_ctx_opt->m_usrcfg : 0);
	init->m_ctx = h_ctx_opt;
}

void aclmemcpy(void* ae2f_restrict wr, const void* ae2f_restrict rd, aclspv_wrd_t c);
void aclmemzero(void* ae2f_restrict wr, aclspv_wrd_t c);

/** when zeroed, this is fine. */
#define		aclmem_fini(init)	aclmem_init(init, 0)

/**
 * @brief	park `rw_cur` on `rw_stck` and detach it.
 *
 * the caller keeps using `rw_cur` as a fresh, empty vector; the parked copy
 * (its buffer included) is restored by aclmem_vecstck_pop(). this is how a
 * nested expression evaluator gets its own scratch without destroying the
 * caller's.
 *
 * returns 0 on success, non-zero on allocation failure.
 * */
ae2f_inline_f static aclspv_bool_t aclmem_vecstck_push(
		x_aclspv_vec* ae2f_restrict const	rw_cur,
		x_aclspv_vec* ae2f_restrict const	rw_stck,
		aclspv_wrd_t* ae2f_restrict const	rw_num
		) {
	x_aclspv_vec* ae2f_restrict base;
	h_aclspv_ctx_t const ctx = rw_cur->m_ctx;

	ae2f_ifnezerr_strict(s_aclmem_cgrow2(
				rw_stck
				, *rw_num + 1
				, sizeof(x_aclspv_vec)
				, ACLSPV_COMPILE_ALLOC_FAILED))
		return 1;

	base = (x_aclspv_vec* ae2f_restrict)rw_stck->m_p;
	base[*rw_num] = *rw_cur;
	(void)++*rw_num;

	/** detach without freeing: the parked copy owns the buffer. */
	if(ctx) aclmem_init(rw_cur, ctx);
	else aclmem_init2(rw_cur, &rw_cur->m_usrcfg);

	return 0;
}

/** restore the pair parked by aclmem_vecstck_push(), disposing the nested
 * vector that used `rw_cur` in the meantime. a pop on an empty stack is a
 * no-op. */
ae2f_inline_f static void aclmem_vecstck_pop(
		x_aclspv_vec* ae2f_restrict const	rw_cur,
		x_aclspv_vec* ae2f_restrict const	rw_stck,
		aclspv_wrd_t* ae2f_restrict const	rw_num
		) {
	ae2f_ifezerr(*rw_num)
		return;

	aclmem_fini(rw_cur);

	(void)--*rw_num;
	*rw_cur = ((x_aclspv_vec* ae2f_restrict)rw_stck->m_p)[*rw_num];
}

#endif
