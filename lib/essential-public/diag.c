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

#include <aclspv.h>
#include <aclspv/diag.h>

#include <aclmem.h>
#include <aclcfg/init.h>

#include <string.h>
#include <ae2f/c90/stdbool.h>

ACLSPV_ABI_LINK aclspv_bool_t aclspv_diag_init(
		h_aclspv_diag_t		init,
		h_aclspv_ctx_t		h
		) {
	ae2f_ifnezerr_strict(!init || !h)
		return 1;

	aclmemzero(init, sizeof(*init));
	init->m_ctx = h;
	init->m_usrcfg = s_setup_usrcfg(h->m_usrcfg);

	/** the vectors allocate from the copied usrcfg. the ctx is kept only as
	 * an optional fatal-flag sink. */
	aclmem_init2(&init->m_elm, &init->m_usrcfg);
	aclmem_init2(&init->m_msgstr, &init->m_usrcfg);
	aclmem_init2(&init->m_pathstr, &init->m_usrcfg);
	aclmem_init2(&init->m_path, &init->m_usrcfg);

	init->m_elm.m_ctx = h;
	init->m_msgstr.m_ctx = h;
	init->m_pathstr.m_ctx = h;
	init->m_path.m_ctx = h;

	return 0;
}

ACLSPV_ABI_LINK void aclspv_diag_setctx(h_aclspv_diag_t init, h_aclspv_ctx_t h_opt) {
	ae2f_ifezerr(init) return;

	init->m_ctx = h_opt;
	init->m_elm.m_ctx = h_opt;
	init->m_msgstr.m_ctx = h_opt;
	init->m_pathstr.m_ctx = h_opt;
	init->m_path.m_ctx = h_opt;
}

static void s_ctx_diag_push(h_aclspv_ctx_t h, aclspv_compile_t c) {
	aclspv_diagelm_t	seed;
	aclspv_diag_strview_t	msg;
	aclspv_diag_class_t	cls;

	if(!h || !h->m_diag || h->m_in_diag_push) return;

	if(aclspv_compile_is_abort(c))
		cls = ACLSPV_DIAG_CLASS_ABORT;
	else if(aclspv_compile_is_reject(c))
		cls = ACLSPV_DIAG_CLASS_REJECT;
	else
		return;

	/** the hook itself may fail to allocate and raise ALLOC_FAILED through
	 * the same error path; the flag stops the nested record. */
	h->m_in_diag_push = 1;

	aclmemzero(&seed, sizeof(seed));
	seed.m_file = (aclspv_diag_pathidx_t)0xFFFFFFFFu;
	seed.m_severity = ACLSPV_DIAG_SEVERITY_ERR;
	seed.m_class = cls;
	seed.m_code = cls == ACLSPV_DIAG_CLASS_ABORT
		? ACLSPV_DIAG_CODE_ABORTED
		: ACLSPV_DIAG_CODE_NONE;
	seed.m_parent = (aclspv_diagelm_idx_t)0xFFFFFFFFu;

	msg.m_p = 0;
	msg.m_sz = 0;

	(void)aclspv_diag_pushelm(h->m_diag, &seed, msg);

	h->m_in_diag_push = 0;
}

ACLSPV_ABI_LINK x_aclspv_diag* aclspv_ctx_change_diag(h_aclspv_diag_t h_diag, h_aclspv_ctx_t h_ctx) {
	x_aclspv_diag* old;

	ae2f_ifezerr(h_ctx) return 0;

	old = h_ctx->m_diag;

	if(old && old != h_diag)
		aclspv_diag_setctx(old, 0);

	h_ctx->m_diag = h_diag;
	h_ctx->m_diag_push = h_diag ? s_ctx_diag_push : 0;
	h_ctx->m_in_diag_push = 0;

	if(h_diag)
		aclspv_diag_setctx(h_diag, h_ctx);

	return old;
}

ACLSPV_ABI_LINK x_aclspv_diag* aclspv_ctx_get_diag(h_aclspv_ctx_t h_ctx) {
	return h_ctx ? h_ctx->m_diag : 0;
}

ACLSPV_ABI_LINK void aclspv_diag_fini(h_aclspv_diag_t fini_opt) {
	ae2f_ifezerr(fini_opt)		return;

	aclmem_fini(&fini_opt->m_elm);
	aclmem_fini(&fini_opt->m_msgstr);
	aclmem_fini(&fini_opt->m_pathstr);
	aclmem_fini(&fini_opt->m_path);

	aclmemzero(fini_opt, sizeof(*fini_opt));
}

ACLSPV_ABI_LINK void aclspv_diag_free(h_aclspv_diag_t dispose_opt) {
	aclspv_usrcfg_t		cfg;
	void*			base;
	aclspv_wrd_t		sz;

	ae2f_ifezerr(dispose_opt)	return;

	/** capture the allocator and the block before fini zeroes the struct. */
	cfg = dispose_opt->m_usrcfg;
	base = dispose_opt->m_ctx_base;
	sz = dispose_opt->m_ctx_size;

	aclspv_diag_fini(dispose_opt);

	if(base)
		cfg.m_free(base, sz, cfg.m_usrdata);
}

ACLSPV_ABI_LINK ae2f_retnew1(aclspv_diag_free) x_aclspv_diag* aclspv_diag_make(h_aclspv_ctx_t h) {
	x_aclspv_diag*		d;
	void*			base;
	void*			mem;
	aclspv_wrd_t		sz;

	ae2f_ifezerr(h)		return 0;

	base = h->m_usrcfg.m_malloc(
			sizeof(*d)
			, &sz
			, &mem
			, h->m_usrcfg.m_usrdata);
	ae2f_ifezerr(base) {
		if(h) _aclctx_err(h, ACLSPV_COMPILE_ALLOC_FAILED);
		return 0;
	}

	d = (x_aclspv_diag*)mem;
	if(!d)			d = (x_aclspv_diag*)base;

	ae2f_ifnezerr_strict(aclspv_diag_init(d, h)) {
		h->m_usrcfg.m_free(base, sz, h->m_usrcfg.m_usrdata);
		return 0;
	}

	d->m_ctx_base = base;
	d->m_ctx_size = sz;

	return d;
}

ACLSPV_ABI_LINK void aclspv_diag_clear_elm(h_aclspv_diag_t h) {
	ae2f_ifezerr(h)
		return;

	h->m_num_elm = 0;
}

ACLSPV_ABI_LINK void aclspv_diag_clear_elm_str(h_aclspv_diag_t h) {
	ae2f_ifezerr(h)
		return;

	h->m_num_elm = 0;
	h->m_num_msgstr = 0;
}

ACLSPV_ABI_LINK void aclspv_diag_clear_path(h_aclspv_diag_t h) {
	/** documented precondition: an element names a path. */
	ae2f_ifnezerr_strict(!h || h->m_num_elm)
		return;

	h->m_num_path = 0;
}

ACLSPV_ABI_LINK void aclspv_diag_clear_path_str(h_aclspv_diag_t h) {
	/** documented precondition: an element names a path. */
	ae2f_ifnezerr_strict(!h || h->m_num_elm)
		return;

	h->m_num_path = 0;
	h->m_num_pathstr = 0;
}

ACLSPV_ABI_LINK void aclspv_diag_clear(h_aclspv_diag_t h) {
	ae2f_ifezerr(h)
		return;

	h->m_num_elm = 0;
	h->m_num_msgstr = 0;
	h->m_num_path = 0;
	h->m_num_pathstr = 0;
}

ACLSPV_ABI_LINK ae2f_ccpure aclspv_diagelm_idx_t aclspv_diag_getnum_elm(
		const x_aclspv_diag* ae2f_restrict rd
		) {
	ae2f_ifezerr(rd)
		return (aclspv_diagelm_idx_t)0;

	return (aclspv_diagelm_idx_t)rd->m_num_elm;
}

ACLSPV_ABI_LINK ae2f_ccpure aclspv_diag_pathidx_t aclspv_diag_getnum_path(
		const x_aclspv_diag* ae2f_restrict rd
		) {
	ae2f_ifezerr(rd)
		return (aclspv_diag_pathidx_t)0;

	return (aclspv_diag_pathidx_t)rd->m_num_path;
}

ACLSPV_ABI_LINK ae2f_ccpure const aclspv_diagelm_t* aclspv_diag_getelm(
		const x_aclspv_diag* ae2f_restrict rd,
		aclspv_diagelm_idx_t c_idx
		) {
	ae2f_ifnezerr_strict(!rd
			|| c_idx == (aclspv_diagelm_idx_t)0xFFFFFFFFu
			|| c_idx >= rd->m_num_elm)
		return 0;

	return &((const aclspv_diagelm_t*)rd->m_elm.m_p)[c_idx];
}

ACLSPV_ABI_LINK ae2f_ccpure const aclspv_diag_path_t* aclspv_diag_getpath(
		const x_aclspv_diag* ae2f_restrict rd,
		aclspv_diag_pathidx_t c_idx
		) {
	ae2f_ifnezerr_strict(!rd
			|| c_idx == (aclspv_diag_pathidx_t)0xFFFFFFFFu
			|| c_idx >= rd->m_num_path)
		return 0;

	return &((const aclspv_diag_path_t*)rd->m_path.m_p)[c_idx];
}

ACLSPV_ABI_LINK ae2f_ccpure aclspv_diag_strview_t aclspv_diag_getview_msg(
		const x_aclspv_diag* ae2f_restrict rd,
		aclspv_diag_str_t c_str
		) {
	aclspv_diag_strview_t ret;

	ret.m_p = 0;
	ret.m_sz = 0;

	ae2f_ifnezerr_strict(!rd || !c_str.m_num)		return ret;
	ae2f_ifnezerr_strict(c_str.m_off > rd->m_num_msgstr)	return ret;
	ae2f_ifnezerr_strict(c_str.m_num > rd->m_num_msgstr - c_str.m_off)
		return ret;

	ret.m_p = (const char*)rd->m_msgstr.m_p + c_str.m_off;
	ret.m_sz = c_str.m_num;

	return ret;
}

ACLSPV_ABI_LINK ae2f_ccpure aclspv_diag_strview_t aclspv_diag_getview_path(
		const x_aclspv_diag* ae2f_restrict rd,
		aclspv_diag_str_t c_str
		) {
	aclspv_diag_strview_t ret;

	ret.m_p = 0;
	ret.m_sz = 0;

	ae2f_ifnezerr_strict(!rd || !c_str.m_num)		return ret;
	ae2f_ifnezerr_strict(c_str.m_off > rd->m_num_pathstr)	return ret;
	ae2f_ifnezerr_strict(c_str.m_num > rd->m_num_pathstr - c_str.m_off)
		return ret;

	ret.m_p = (const char*)rd->m_pathstr.m_p + c_str.m_off;
	ret.m_sz = c_str.m_num;

	return ret;
}

/** 
 * returns the offset into the arena.
 * on failure the arena and its used size are left untouched, and
 * 0xffffffff is returned.
 * */
static aclspv_diag_stroff_t acldiag_cfgview(
		const aclspv_diag_strview_t c,
		x_aclspv_vec* ae2f_restrict rdwr,
		aclspv_diag_stroff_t* ae2f_restrict rdwr_sz
		) {
	/** a fatal flag means an earlier allocation failed: do not touch the
	 * arena any more. */
	ae2f_ifnezerr_strict(rdwr->m_ctx && aclspv_compile_is_abort(rdwr->m_ctx->m_err))
		return (aclspv_diag_stroff_t)0xFFFFFFFFu;

	/** nothing to intern: the empty string is length 0 wherever it sits. */
	if(!c.m_sz)		return *rdwr_sz;

	/** read the arena from the end: recently added strings repeat. */
	if(c.m_sz <= *rdwr_sz) {
		aclspv_wrd_t i;
		for(i = *rdwr_sz - c.m_sz + 1; i-- > 0; ) {
			if(!memcmp(
						(const char*)rdwr->m_p + i,
						c.m_p,
						(size_t)c.m_sz)) {
				/** found. no allocation is needed. */
				return i;
			}
		}
	}

	/** not found: append it at the current end. */

	ae2f_ifnezerr_strict(c.m_sz > (aclspv_wrd_t)0xFFFFFFFFu - *rdwr_sz)
		return (aclspv_diag_stroff_t)0xFFFFFFFFu;

	ae2f_ifnezerr_strict(aclmem_cgrow(rdwr, *rdwr_sz + c.m_sz))
		return (aclspv_diag_stroff_t)0xFFFFFFFFu;

	aclmemcpy(
			(char*)rdwr->m_p + *rdwr_sz,
			c.m_p,
			c.m_sz);

	return (*rdwr_sz += c.m_sz) - c.m_sz;
}

ACLSPV_ABI_LINK aclspv_diagelm_idx_t aclspv_diag_pushelm(
		h_aclspv_diag_t		h,
		const aclspv_diagelm_seed_t* ae2f_restrict	rd_elm,
		aclspv_diag_strview_t				c_msg
		) {
	aclspv_diag_str_t	str;
	aclspv_diagelm_t*	elm;
	aclspv_wrd_t		sz_elm;

	ae2f_ifnezerr_strict(!h || !rd_elm)	return (aclspv_diagelm_idx_t)0xFFFFFFFFu;

	/** an abort freezes the list: the abort record itself is pushed before
	 * the caller raises m_err. */
	ae2f_ifnezerr_strict(h->m_ctx && aclspv_compile_is_abort(h->m_ctx->m_err))
		return (aclspv_diagelm_idx_t)0xFFFFFFFFu;

	ae2f_ifnezerr_strict(rd_elm->m_file != (aclspv_diag_pathidx_t)0xFFFFFFFFu
			&& rd_elm->m_file >= h->m_num_path)
		return (aclspv_diagelm_idx_t)0xFFFFFFFFu;

	ae2f_ifnezerr_strict(rd_elm->m_parent != (aclspv_diagelm_idx_t)0xFFFFFFFFu
			&& rd_elm->m_parent >= h->m_num_elm)
		return (aclspv_diagelm_idx_t)0xFFFFFFFFu;

	ae2f_ifnezerr_strict(!c_msg.m_p && c_msg.m_sz)
		return (aclspv_diagelm_idx_t)0xFFFFFFFFu;

	ae2f_ifnezerr_strict(h->m_num_elm == (aclspv_wrd_t)0xFFFFFFFFu)
		return (aclspv_diagelm_idx_t)0xFFFFFFFFu;
	ae2f_ifnezerr_strict((h->m_num_elm + 1) > (aclspv_wrd_t)0xFFFFFFFFu / (aclspv_wrd_t)sizeof(aclspv_diagelm_t))
		return (aclspv_diagelm_idx_t)0xFFFFFFFFu;

	str.m_off = 0;
	str.m_num = c_msg.m_sz;

	ae2f_ifnezerr_strict(0xFFFFFFFFu == (str.m_off = acldiag_cfgview(c_msg, &h->m_msgstr, &h->m_num_msgstr)))
		return (aclspv_diagelm_idx_t)0xFFFFFFFFu;

	sz_elm = (h->m_num_elm + 1) * (aclspv_wrd_t)sizeof(aclspv_diagelm_t);
	ae2f_ifnezerr_strict(aclmem_cgrow(&h->m_elm, sz_elm))
		return (aclspv_diagelm_idx_t)0xFFFFFFFFu;

	elm = &((aclspv_diagelm_t*)h->m_elm.m_p)[h->m_num_elm];
	*elm = *rd_elm;
	elm->m_msg = str;

	(void)++h->m_num_elm;
	return (aclspv_diagelm_idx_t)(h->m_num_elm - 1);
}

ACLSPV_ABI_LINK aclspv_diag_pathidx_t aclspv_diag_pushpath(
		h_aclspv_diag_t		h,
		aclspv_diag_strview_t	c
		) {
	aclspv_wrd_t		i;
	aclspv_wrd_t		off;
	aclspv_diag_path_t*	p;

	if(!h || !c.m_p || !c.m_sz)
		return (aclspv_diag_pathidx_t)0xFFFFFFFFu;

	ae2f_ifnezerr_strict(h->m_ctx && aclspv_compile_is_abort(h->m_ctx->m_err))
		return (aclspv_diag_pathidx_t)0xFFFFFFFFu;

	/** append-only unique: read from the end, reuse the first match. */
	for(i = h->m_num_path; i-- > 0; ) {
		p = &((aclspv_diag_path_t*)h->m_path.m_p)[i];

		if(p->m_name.m_num == c.m_sz
				&& !memcmp(
					(const char*)h->m_pathstr.m_p + p->m_name.m_off,
					c.m_p,
					(size_t)c.m_sz))
			return (aclspv_diag_pathidx_t)i;
	}

	if(h->m_num_path == (aclspv_wrd_t)0xFFFFFFFFu)
		return (aclspv_diag_pathidx_t)0xFFFFFFFFu;
	if((h->m_num_path + 1) > (aclspv_wrd_t)0xFFFFFFFFu / (aclspv_wrd_t)sizeof(aclspv_diag_path_t))
		return (aclspv_diag_pathidx_t)0xFFFFFFFFu;
	if(c.m_sz > (aclspv_wrd_t)0xFFFFFFFFu - h->m_num_pathstr)
		return (aclspv_diag_pathidx_t)0xFFFFFFFFu;

	ae2f_ifnezerr_strict(0xFFFFFFFFu == (off = acldiag_cfgview(c, &h->m_pathstr, &h->m_num_pathstr)))
		return (aclspv_diag_pathidx_t)0xFFFFFFFFu;

	ae2f_ifnezerr_strict(aclmem_cgrow(
				&h->m_path,
				(h->m_num_path + 1) * (aclspv_wrd_t)sizeof(aclspv_diag_path_t)))
		return (aclspv_diag_pathidx_t)0xFFFFFFFFu;

	p = &((aclspv_diag_path_t*)h->m_path.m_p)[h->m_num_path];
	p->m_name.m_off = off;
	p->m_name.m_num = c.m_sz;

	(void)++h->m_num_path;

	return (aclspv_diag_pathidx_t)(h->m_num_path - 1);
}
