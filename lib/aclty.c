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


#include "./aclty.h"
#include <ae2f/pat/dbg.h>

ae2f_ccpure	aclty_t* aclty_find(const aclspv_id_t c, const h_aclspv_ctx_t h_ctx) {
	ae2fpat_assertassume_strict(h_ctx);

	ae2f_ifneznrm(c) {
		size_t	C = (size_t)h_ctx->m_num_type_uniques;
		aclty_t* ae2f_restrict P =  (aclty_t* ae2f_restrict)h_ctx->m_type_uniques.m_p;
		while( C --> 0 && (P++)->m_id != c) {}
		return ae2f_expected_strict(
				(C) < (size_t)(h_ctx->m_num_type_uniques)
				) ? P - 1 : 0;
	}

	return 0;
}

ae2f_ccpure	aclty_t* aclty_find_by_type_id(const aclty_id_t c, const h_aclspv_ctx_t h_ctx) {
	ae2fpat_assertassume_strict(h_ctx);

	ae2f_ifneznrm(c) {
		size_t	C = (size_t)h_ctx->m_num_type_uniques;
		aclty_t* ae2f_restrict P =  (aclty_t* ae2f_restrict)h_ctx->m_type_uniques.m_p;
		while( C --> 0 && (P++)->m_type_id != c) {}
		return ae2f_expected_strict(
				(C) < (size_t)(h_ctx->m_num_type_uniques)
				) ? P - 1 : 0;
	}

	return 0;
}

ae2f_ccpure	aclty_id_t aclty_type_id(const aclspv_id_t c, const h_aclspv_ctx_t h_ctx) {
	ae2f_ifneznrm_strict(c >= ACLSPV_ID_END) {
		const aclty_t* ae2f_restrict p = aclty_find(c, h_ctx);
		return p ? p->m_type_id : 0;
	}

	return c;
}

aclconst_specsz	aclty_getsize(const aclspv_id_t c, const h_aclspv_ctx_t h_ctx) {
	aclconst_specsz	r = {0, };
	ae2f_ifneznrm_strict(c >= ACLSPV_ID_END) {
		aclty_t* ae2f_restrict cxtp = aclty_find(c, h_ctx);
		ae2f_ifezerr(cxtp) {
			aclconst_specsz_set_wrd(&r, 0);
			return r;
		}

		/** abstract shit */
		return cxtp->m_sizeof;
	}

	{
		aclconst_specsz_set_wrd(&r, (aclty_get_sclr_width(c) + 7) >> 3);
		return r;
	}
}

ae2f_ccpure	aclspv_wrd_t	aclty_getalign(const aclspv_id_t c, const h_aclspv_ctx_t h_ctx) {
	ae2f_ifneznrm_strict(c >= ACLSPV_ID_END) {
		aclty_t* ae2f_restrict cxtp	= aclty_find(c, h_ctx);
		ae2f_ifezerr(cxtp)			return 0;
		return cxtp->m_alignof;
	}

	return (aclty_get_sclr_width(c) + 7) >> 3;
}

ae2f_ccpure	aclspv_bool_t	aclty_is_nopod(
		const aclty_id_t	c,
		const h_aclspv_ctx_t	h_ctx
		) {
	aclty_t* ae2f_restrict p;

	/** a builtin id has no type node and is never opaque. */
	if(!c || c < ACLSPV_ID_END)
		return 0;

	p = aclty_find(c, h_ctx);

	return p
		? (aclspv_bool_t)((p->m_field0 & ACLTY_FIELD0_NOPOD) != 0)
		: 0;
}
