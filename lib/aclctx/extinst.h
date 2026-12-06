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

#ifndef	aclctx_extinst_h
#define	aclctx_extinst_h

#include <aclspv.h>
#include <aclspv/diag.h>
#include <acldiag/loc.h>
#include <aclctx/err.h>
#include <aclmem.h>
#include <string.h>

/** id of the `c_name` OpExtInstImport, adding it on first use; 0 when
 * failed.
 *
 * same policy as aclctx_add_extension_by_flag: imports are added
 * automatically unless the caller asked for explicit ones, in which case a
 * missing import is an error instead of a silent addition.
 *
 * note the underlying API's parameter order:
 * aclspv_chck_extinst(name, ctx) vs aclspv_add_extinst_from_ctx(ctx, name).
 * */
ae2f_inline_f static aclspv_extinst_t aclctx_add_extinst_by_flag_cursor(
		x_aclspv_ctx* const ae2f_restrict	h_ctx,
		const char* ae2f_restrict const		c_name,
		CXCursor				c_cur
		) {
	aclspv_extinst_t ID = aclspv_chck_extinst(c_name, h_ctx);

	if(ID) return ID;

	ae2f_ifnezerr(h_ctx->m_usrcfg.m_flag0
			& ACLSPV_CTX_FLAG0_EXPLICIT_EXTINST_IMPORT) {
		if(h_ctx->m_diag && c_name) {
			const char		PREFIX[] = "missing extinst import: ";
			aclspv_diagelm_t	seed;
			aclspv_diag_strview_t	msg;
			aclspv_wrd_t		n_prefix;
			aclspv_wrd_t		n_name;
			aclspv_wrd_t		n_total;

			n_prefix = (aclspv_wrd_t)(sizeof(PREFIX) - 1u);
			n_name = (aclspv_wrd_t)strlen(c_name);

			if(n_name <= (aclspv_wrd_t)0xFFFFFFFFu - n_prefix) {
				n_total = n_prefix + n_name;

				if(!aclmem_cgrow(&h_ctx->m_tmp.m_v0, n_total)) {
					aclmemzero(&seed, sizeof(seed));
					seed.m_file = (aclspv_diag_pathidx_t)0xFFFFFFFFu;
					seed.m_severity = ACLSPV_DIAG_SEVERITY_ERR;
					seed.m_class = ACLSPV_DIAG_CLASS_CONFIG;
					seed.m_code = ACLSPV_DIAG_CODE_NOIMPL_EXTINST;
					seed.m_parent = (aclspv_diagelm_idx_t)0xFFFFFFFFu;

					aclmemcpy(h_ctx->m_tmp.m_v0.m_p, PREFIX, n_prefix);
					aclmemcpy((char*)h_ctx->m_tmp.m_v0.m_p + n_prefix
							, c_name, n_name);

					msg.m_p = (const char*)h_ctx->m_tmp.m_v0.m_p;
					msg.m_sz = n_total;

					if(clang_Cursor_isNull(c_cur))
						(void)aclspv_diag_pushelm(h_ctx->m_diag, &seed, msg);
					else
						(void)acldiag_push_cursor(h_ctx->m_diag, c_cur
								, ACLSPV_DIAG_CLASS_CONFIG
								, ACLSPV_DIAG_SEVERITY_ERR
								, ACLSPV_DIAG_CODE_NOIMPL_EXTINST
								, (aclspv_diagelm_idx_t)0xFFFFFFFFu
								, msg.m_p, msg.m_sz);
				}
			}
		}

		_aclctx_err(h_ctx, ACLSPV_COMPILE_CONFIG);
		return 0;
	}

	return aclspv_add_extinst_from_ctx(h_ctx, c_name);
}


/** cursorless compatibility wrapper. */
ae2f_inline_f static aclspv_extinst_t aclctx_add_extinst_by_flag(
		x_aclspv_ctx* const ae2f_restrict	h_ctx,
		const char* ae2f_restrict const		c_name
		) {
	return aclctx_add_extinst_by_flag_cursor(h_ctx, c_name
			, clang_getNullCursor());
}

#endif
