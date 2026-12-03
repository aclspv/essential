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

#ifndef	aclutil_mkname_c
#define aclutil_mkname_c

#include <.aclspv/util/u32_to_hex8.h>
#include <aclctx/err.h>

#include <ae2f/cgoto.h>
#include <ae2f/pat/dbg.h>

#include <acldef.h>
#include <aclutil/emitx.h>
#include <string.h>

#include <ae2f/pat/macrofunc.h>
#include <aclmem.h>

/** @brief it produces error on h_ctx */
ae2f_MAC((L, )) aclutil_mkname_dbg(const aclspv_id_t c_id, const char* const c_name, x_aclspv_ctx& cr_ctx, x_aclspv_vec& h_vec) {
	if((cr_ctx).m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_SYMBOL) {
		const size_t L$$STRLEN_ORIG = strlen(c_name);	/** string len */
		const aclspv_wrdcount_t L$$STRLEN = (L$$STRLEN_ORIG & 0xFFFFFFFFu);
		const aclspv_wrd_t L$$POS = (cr_ctx).m_count.m_name;

		ae2f_ifezerr((size_t)L$$STRLEN == L$$STRLEN_ORIG) {
			_aclctx_err(&(cr_ctx), ACLSPV_COMPILE_IDX_OVERFLOW);
			goto L$$LBL_DONE;
		}

		ae2f_ifnezerr_strict(s_aclmem_calloc2(
					&h_vec
					, 1
					, (aclspv_wrd_t)strlen(c_name) + 10
					, ACLSPV_COMPILE_ALLOC_FAILED))
			goto L$$LBL_FAIL;

		ae2f_reinterpret_cast(char* ae2f_restrict, (h_vec).m_p)[8] = ':';
		ae2f_reinterpret_cast(char* ae2f_restrict, (h_vec).m_p)[9] = '\0';

		_util_u32_to_hex8((c_id), (ae2f_reinterpret_cast(char* ae2f_restrict, (h_vec).m_p)));
		strcat(ae2f_reinterpret_cast(char* ae2f_restrict, (h_vec).m_p), (c_name));

		{
			int L$$CND =
				ae2f_expected_not_strict(!
						(((cr_ctx).m_count.m_name = aclutil_emitx_2(
											 &(cr_ctx).m_section.m_name
											 , (cr_ctx).m_count.m_name
											 , SpvOpName
											 , (c_id)
											))
						))
				|| ae2f_expected_not_strict(!
						((cr_ctx).m_count.m_name = aclutil_emit_str(
							&(cr_ctx).m_section.m_name	
							, (cr_ctx).m_count.m_name
							, ae2f_reinterpret_cast(const char* ae2f_restrict const, (h_vec).m_p)
							))
						);

			ae2f_ifnezerr(L$$CND) goto L$$LBL_FAIL;
		}

		ae2fpat_assertassume(aclutil_get_wrd_of_vec(&(cr_ctx).m_section.m_name));

		set_oprnd_count_for_opcode(
				aclutil_get_wrd_of_vec(
					&(cr_ctx).m_section.m_name)[L$$POS]
				, ((cr_ctx).m_count.m_name - L$$POS - 1));
		goto L$$LBL_DONE;

		ae2f_unreachable();
		L$$LBL_FAIL:
			_aclctx_err(&(cr_ctx), ACLSPV_COMPILE_ALLOC_FAILED);

	}

	L$$LBL_DONE: (void)0;
}

#if	!_ae2f_MACRO_GENERATED
#define	_aclutil_mkname_dbg(L, c_id, c_name, cr_ctx, h_vec)	aclutil_mkname_dbg(c_id, c_name, cr_ctx, h_vec)
#endif

ae2f_inline ae2f_unused static void aclutil_mkname_dbg_fn(
		const aclspv_id_t c_id,
		const char* const c_name,
		x_aclspv_ctx* ae2f_restrict cr_ctx,
		x_aclspv_vec* ae2f_restrict h_vec
		) {
	ae2fpat_assertassume(c_id);
	ae2fpat_assertassume(c_name);
	ae2fpat_assertassume(cr_ctx);
	ae2fpat_assertassume(h_vec);
	_aclutil_mkname_dbg(L, c_id, c_name, *cr_ctx, *h_vec);
}

#endif
