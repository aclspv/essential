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

#ifndef	aclspv_diag_h
#define aclspv_diag_h

#include "./diag/ctx.h"
#include "./diag/elm.h"
#include "./diag/fix.h"

#include "./ctx.h"
#include "./bool.h"
#include "./link.h"

#include <ae2f/cc/fnpretty.h>

/** initialize a caller-owned diag context with a copy of `h`'s usrcfg.
 * `h` is kept only as an optional fatal-flag sink; `aclspv_diag_setctx`
 * can replace or clear it. 0 = success. */
ae2f_extern ACLSPV_ABI_LINK aclspv_bool_t aclspv_diag_init(h_aclspv_diag_t init, h_aclspv_ctx_t h);

/** attach (`h_opt`) or detach (0) the fatal-flag sink. allocation keeps
 * the usrcfg captured by init. */
ae2f_extern ACLSPV_ABI_LINK void aclspv_diag_setctx(h_aclspv_diag_t init, h_aclspv_ctx_t h_opt);

/** release the vectors. `fini_opt` may be 0. the struct itself is not
 * freed; a `make`d context also needs `aclspv_diag_free`. */
ae2f_extern ACLSPV_ABI_LINK void aclspv_diag_fini(h_aclspv_diag_t fini_opt);

/** free a `make`d context. it uses the usrcfg captured by init. */
ae2f_extern ACLSPV_ABI_LINK void aclspv_diag_free(h_aclspv_diag_t dispose_opt);

/** allocate a diag context from `h`'s allocator. the result owns a usrcfg
 * copy and must be freed with `aclspv_diag_free`. 0 = allocation failed. */
ae2f_extern ACLSPV_ABI_LINK ae2f_retnew1(aclspv_diag_free) x_aclspv_diag* aclspv_diag_make(h_aclspv_ctx_t h);

/** the clear family. each resets the count and the vector size of what it
 * drops; allocated capacity stays. */

/** drop every element, and every fix/edit that named one. messages, paths
 * and path strings stay, and every element/fix/edit index becomes invalid. */
ae2f_extern ACLSPV_ABI_LINK void aclspv_diag_clear_elm(h_aclspv_diag_t h);

/** drop every element, fix, edit and fix string, and the message arena. the
 * elements go first, so no `m_msg` reference is left behind. */
ae2f_extern ACLSPV_ABI_LINK void aclspv_diag_clear_elm_str(h_aclspv_diag_t h);

/** drop the path table. the caller must drop the elements first
 * (`aclspv_diag_clear_elm`): an element's `m_file` names a path, and a path
 * index reused by a later push would make the old element name the wrong
 * path. the path-string arena stays, and every cached path index becomes
 * invalid. */
ae2f_extern ACLSPV_ABI_LINK void aclspv_diag_clear_path(h_aclspv_diag_t h);

/** drop the path table and the path-string arena. same precondition as
 * `aclspv_diag_clear_path`: no element may still name a path, and every
 * cached path index becomes invalid. */
ae2f_extern ACLSPV_ABI_LINK void aclspv_diag_clear_path_str(h_aclspv_diag_t h);

/** drop everything: elements, fixes, edits, fix strings, messages, paths and
 * path strings. every element/fix/edit/path index becomes invalid. */
ae2f_extern ACLSPV_ABI_LINK void aclspv_diag_clear(h_aclspv_diag_t h);

/** number of elements. valid element indexes are [0, count). */
ae2f_extern ACLSPV_ABI_LINK ae2f_ccpure aclspv_diagelm_idx_t aclspv_diag_getnum_elm(const x_aclspv_diag* ae2f_restrict rd);

/** number of paths. valid path indexes are [0, count). */
ae2f_extern ACLSPV_ABI_LINK ae2f_ccpure aclspv_diag_pathidx_t aclspv_diag_getnum_path(const x_aclspv_diag* ae2f_restrict rd);

/** borrowed element at `c_idx`. 0 when `c_idx` is 0xFFFFFFFF or >= the
 * element count. valid until the next push/clear/fini. */
ae2f_extern ACLSPV_ABI_LINK ae2f_ccpure const aclspv_diagelm_t* aclspv_diag_getelm(
		const x_aclspv_diag* ae2f_restrict rd,
		aclspv_diagelm_idx_t c_idx
		);

/** borrowed path at `c_idx`. 0 when `c_idx` is 0xFFFFFFFF or >= the path
 * count. valid until the next push/clear/fini. */
ae2f_extern ACLSPV_ABI_LINK ae2f_ccpure const aclspv_diag_path_t* aclspv_diag_getpath(
		const x_aclspv_diag* ae2f_restrict rd,
		aclspv_diag_pathidx_t c_idx
		);

/** append one element. `rd_elm` supplies everything except the message;
 * `c_msg` is interned into the message arena (`c_msg.m_sz == 0` is the
 * empty message), and `rd_elm->m_msg` is ignored.
 *
 * returns the new element index, or 0xFFFFFFFF on failure.
 *
 * `rd_elm->m_file` must be 0xFFFFFFFF or < the path count.
 * `rd_elm->m_parent` must be 0xFFFFFFFF or < the element count before this
 * push. an ABORT element is appended last; the caller raises `m_err`
 * afterwards, and every later push is rejected. */
ae2f_extern ACLSPV_ABI_LINK aclspv_diagelm_idx_t aclspv_diag_pushelm(
		h_aclspv_diag_t		h,
		const aclspv_diagelm_seed_t* ae2f_restrict	rd_elm,
		aclspv_diag_strview_t				c_msg
		);

/** append one fix for `c_diag` and its edits.
 *
 * fixes and edits live in append-only tables. the fix names its owner with
 * `m_diag`; the diagnostic element is not modified. `rd_edits` is borrowed
 * for the duration of the call and its text is copied into the fix string
 * arena.
 *
 * returns the new fix index, or 0xFFFFFFFF on failure.
 *
 * `c_diag` must name an existing element. `rd_fix->m_kind` must not be
 * `ACLSPV_DIAG_FIX_NONE`. `c_edit_num` must be non-zero and `rd_edits` must
 * not be 0. the call is rejected once an ABORT freezes the diagnostic
 * context. */
ae2f_extern ACLSPV_ABI_LINK aclspv_diag_fixidx_t aclspv_diag_pushfix(
		h_aclspv_diag_t		h,
		aclspv_diagelm_idx_t	c_diag,
		const aclspv_diag_fix_seed_t* ae2f_restrict	rd_fix,
		const aclspv_diag_edit_seed_t* ae2f_restrict	rd_edits,
		aclspv_wrd_t		c_edit_num
		);

/** append `rd_path` if it is absent, else return the existing index.
 * returns 0xFFFFFFFF on failure, or when `rd_path` is 0 / `c_num_path` is
 * 0. the index stays valid until `aclspv_diag_clear_path`. */
ae2f_extern ACLSPV_ABI_LINK aclspv_diag_pathidx_t aclspv_diag_pushpath(
		h_aclspv_diag_t		h,
		aclspv_diag_strview_t	c
		);

/** number of fixes. valid fix indexes are [0, count). */
ae2f_extern ACLSPV_ABI_LINK ae2f_ccpure aclspv_wrd_t aclspv_diag_getnum_fix(const x_aclspv_diag* ae2f_restrict rd);

/** borrowed fix at `c_idx`. 0 when `c_idx` is 0xFFFFFFFF or >= the fix
 * count. valid until the next push/clear/fini. */
ae2f_extern ACLSPV_ABI_LINK ae2f_ccpure const aclspv_diag_fix_t* aclspv_diag_getfix(
		const x_aclspv_diag* ae2f_restrict rd,
		aclspv_diag_fixidx_t c_idx
		);

/** number of edits owned by `c_fix`. 0 when the fix index is invalid. */
ae2f_extern ACLSPV_ABI_LINK ae2f_ccpure aclspv_wrd_t aclspv_diag_getnum_edit(
		const x_aclspv_diag* ae2f_restrict rd,
		aclspv_diag_fixidx_t c_fix
		);

/** borrowed edit at `c_edit` of `c_fix`. 0 when either index is invalid.
 * valid until the next push/clear/fini. */
ae2f_extern ACLSPV_ABI_LINK ae2f_ccpure const aclspv_diag_edit_t* aclspv_diag_getedit(
		const x_aclspv_diag* ae2f_restrict rd,
		aclspv_diag_fixidx_t c_fix,
		aclspv_wrd_t c_edit
		);

/** borrowed view of a fix replacement string. { 0, 0 } when the range is
 * outside the fix string arena. valid until the next push/clear/fini. */
ae2f_extern ACLSPV_ABI_LINK ae2f_ccpure aclspv_diag_strview_t aclspv_diag_getview_fixstr(
		const x_aclspv_diag* ae2f_restrict   rd,
		aclspv_diag_str_t   c_str
		);

/** borrowed view of a message string. { 0, 0 } when the range is outside
 * the message arena. valid until the next push/clear/fini. */
ae2f_extern ACLSPV_ABI_LINK ae2f_ccpure aclspv_diag_strview_t aclspv_diag_getview_msg(
		const x_aclspv_diag* ae2f_restrict   rd,
		aclspv_diag_str_t   c_str
		);

/** borrowed view of a path string. { 0, 0 } when the range is outside the
 * path arena. valid until the next push/clear/fini. */
ae2f_extern ACLSPV_ABI_LINK ae2f_ccpure aclspv_diag_strview_t aclspv_diag_getview_path(
		const x_aclspv_diag* ae2f_restrict   rd,
		aclspv_diag_str_t   c_str
		);

#endif
