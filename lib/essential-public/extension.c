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
#include <ae2f/bll.h>
#include <ae2f/cgoto.h>
#include <ae2f/cc/switchctl.h>
#include <string.h>
#include <aclutil/emitx.h>
#include <.aclspv/util/vcopr.h>
#include <util/log.h>

ACLSPV_ABI_LINK ae2f_ccpure ae2f_noexcept aclspv_bool_t aclspv_chck_extension_from_ctx(
		const x_aclspv_ctx* const ae2f_restrict	h_ctx,
		const char* ae2f_restrict const		rd
		) { ae2f_ifezerr_strict(h_ctx && h_ctx->m_section.m_ext.m_p && rd) return 0; {

#define	BUF	aclutil_get_wrd_of_vec(&h_ctx->m_section.m_ext)
	aclspv_wrd_t		I	= 0;
	const aclspv_wrd_t	C	= h_ctx->m_count.m_ext;
	/** null terminator included, same as `aclspv_add_extension_from_ctx` */
	const size_t		ELEN	= strlen(rd) + 1;
	const aclspv_wrd_t	WELEN	= ae2f_bll_sel_bool1(aclspv_wrd_t
			, (aclspv_wrd_t)(ELEN > (size_t)0xFFFFFFFF)
			, 0 
			, (aclspv_wrd_t)ELEN
			);
	const aclspv_wrd_t	WCEXT	= ((WELEN + 3) >> 2) + 1;

	/** the private scratch context is not the module and carries no user
	 * declarations; every vendor check there passes and runs again on the
	 * module context at its real use. */
	if(h_ctx->m_usrcfg.m_is_slave)
		return 1;

	ae2f_ifnezerr(h_ctx->m_err)	return 0;

	while(I < C) {
		const aclspv_wrd_t	SKIP	= (BUF[I] >> 16) & 0xffff;

		if(SKIP == WCEXT
				&&	!strcmp(rd, (const char* ae2f_restrict)&BUF[I + 1]))
			return 1;

		if(SKIP > WCEXT)	break;
		ae2f_ifezerr(SKIP)	break;

		I += SKIP;
	}

	return 0;
#undef	BUF
}}

ACLSPV_ABI_LINK ae2f_ccpure ae2f_noexcept aclspv_bool_t aclspv_add_extension_from_ctx(
		const h_aclspv_ctx_t	h_ctx,
		const char* ae2f_restrict const		rd
		) { 
	aclspv_wrd_t		I	= 0;
	const aclspv_wrd_t	C	= h_ctx ? h_ctx->m_count.m_ext : 0;
	const size_t		ELEN	= rd ? 1 + strlen(rd) : 0;
	const aclspv_wrd_t	WELEN	= ae2f_bll_sel_bool1(
			aclspv_wrd_t
			, (aclspv_wrd_t)(ELEN > (size_t)0xFFFFFFFF)
			, 0 
			, (aclspv_wrd_t)ELEN
			);
	const aclspv_wrd_t	WCEXT	= ((WELEN + 3) >> 2) + 1;

	ae2f_ifezerr_strict(h_ctx && rd) return 0;
	ae2f_ifnezerr(h_ctx->m_err)		return 0;
	unless(h_ctx->m_section.m_ext.m_p) goto LBL_NOT_FOUND;

	{
#define	BUF	aclutil_get_wrd_of_vec(&h_ctx->m_section.m_ext)

		/** entries are kept sorted by word count (ascending). */
		while(I < C) {
			const aclspv_wrd_t	SKIP	= (BUF[I] >> 16) & 0xffff;

			if(SKIP == WCEXT
					&&	!strcmp(rd, (const char* ae2f_restrict)&BUF[I + 1]))
				return 1;

			if(SKIP > WCEXT)	break;
			ae2f_ifezerr(SKIP)	break;

			I += SKIP;
		}
#undef	BUF
	}

LBL_NOT_FOUND:
	dbg_puts(rd);
	dbg_puts("extension::edge");
	unless(I < C) {
		ae2f_ifezerr(h_ctx->m_count.m_ext = aclutil_emit_wrd(
					&h_ctx->m_section.m_ext
					, h_ctx->m_count.m_ext
					, SpvOpExtension | (WCEXT << 16))) {
			return 0;
		}

		ae2f_ifezerr(h_ctx->m_count.m_ext = aclutil_emit_str(
					&h_ctx->m_section.m_ext
					, h_ctx->m_count.m_ext
					, rd)) {
			return 0;
		}
		return 1;
	}

	dbg_puts(rd);
	dbg_puts("extension::mid");

	ae2f_ifezerr(h_ctx->m_count.m_ext = aclutil_emit_wrd(
				&h_ctx->m_section.m_ext
				, h_ctx->m_count.m_ext + WCEXT - 1
				, 0)) {
		return 0;
	}

	_v_aclutil_vcopr(L, =, --
			, aclutil_get_wrd_of_vec(&h_ctx->m_section.m_ext) + I + WCEXT - 1	+ (C - I)
			, aclutil_get_wrd_of_vec(&h_ctx->m_section.m_ext) + I - 1 		+ (C - I)
			, C - I);

	aclutil_get_wrd_of_vec(&h_ctx->m_section.m_ext)[I] = SpvOpExtension | (WCEXT << 16);
	strcpy((char* ae2f_restrict)&aclutil_get_wrd_of_vec(&h_ctx->m_section.m_ext)[I + 1], rd);

	return 1;
}
