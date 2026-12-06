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

/**
 * @file	vendor.h
 * @author	dalmurii
 *
 * a VENDOR lane is gated twice. the BUILD decides whether the lane exists at
 * all (`ACLSPV_SUPPORT_*`, see cmake.adoc), and the CONTEXT decides whether this
 * module may use it (`ACLSPV_CTX_FLAG0_VENDOR_*` in `m_usrcfg.m_flag0`). One
 * gate without the other is a hard rejection at the use.
 * */

#ifndef	aclctx_vendor_h
#define	aclctx_vendor_h

#include <aclspv.h>
#include <aclctx/err.h>
#include <acldef.h>
#include <acldiag/loc.h>

/** the switches live on the shared `common-essential` target. a module built
 * without it sees no lane, which is the same answer as `0`. */
#ifndef	__ACLSPV_SUPPORT_INTEL
#define	__ACLSPV_SUPPORT_INTEL	0
#endif

#ifndef	__ACLSPV_SUPPORT_AMD
#define	__ACLSPV_SUPPORT_AMD	0
#endif

#ifndef	__ACLSPV_SUPPORT_NV
#define	__ACLSPV_SUPPORT_NV	0
#endif

#ifndef	__ACLSPV_SUPPORT_QCOM
#define	__ACLSPV_SUPPORT_QCOM	0
#endif

/** the vendor lanes this BUILD compiled in, as `ACLSPV_CTX_FLAG0_` bits. */
ae2f_inline_f static aclspv_wrd_t aclctx_vendor_compiled(void) {
	aclspv_wrd_t M = 0;

#if	__ACLSPV_SUPPORT_INTEL
	M |= (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_INTEL;
#endif

#if	__ACLSPV_SUPPORT_AMD
	M |= (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_AMD;
#endif

#if	__ACLSPV_SUPPORT_NV
	M |= (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_NV;
#endif

#if	__ACLSPV_SUPPORT_QCOM
	M |= (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_QCOM;
#endif

	return M;
}

/** 1 when the vendor lane `c_flag` is usable: compiled in AND opted into by
 * this context. */
ae2f_inline_f static aclspv_bool_t aclctx_vendor_is_on(
		h_aclspv_ctx_t		h_ctx,
		const aclspv_wrd_t		c_flag
		) {
	return (aclspv_bool_t)((aclctx_vendor_compiled() & c_flag)
			&& (h_ctx->m_usrcfg.m_flag0 & c_flag));
}

/** the vendor behind a lane bit, for the message. */
ae2f_inline_f static const char* aclctx_vendor_name(const aclspv_wrd_t c_flag) {
	if(c_flag == (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_INTEL)
		return "INTEL";

	if(c_flag == (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_AMD)
		return "AMD";

	if(c_flag == (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_NV)
		return "NV";

	if(c_flag == (aclspv_wrd_t)ACLSPV_CTX_FLAG0_VENDOR_QCOM)
		return "QCOM";

	return "vendor";
}

/** @return 0 when the vendor lane `c_flag` may be used, 1 when it may not: the
 * lane is either not built into this compiler, or not enabled in the context's
 * `m_flag0`. Either way the context error is set. */
ae2f_inline_f static aclspv_bool_t aclctx_vendor_require_cursor(
		h_aclspv_ctx_t		h_ctx,
		const aclspv_wrd_t	c_flag,
		CXCursor		c_cur
		) {
	const char*		NAME		= aclctx_vendor_name(c_flag);
	const aclspv_wrd_t	COMPILED	= aclctx_vendor_compiled();

	if(COMPILED & c_flag) {
		if(h_ctx->m_usrcfg.m_flag0 & c_flag)
			return 0;

		err_prefix();
		err_call((void), fprintf(stderr
					, "[vendor] the %s lane is built in but not enabled for "
					"this context: set ACLSPV_CTX_FLAG0_VENDOR_%s\n"
					, NAME, NAME));
		acldiag_configcat_cursor(h_ctx, c_cur
				, ACLSPV_DIAG_CODE_NOIMPL_EXTENSION
				, "the vendor lane is built in but not enabled: ", NAME);
		return 1;
	}

	err_prefix();
	err_call((void), fprintf(stderr
				, "[vendor] the %s lane is not built into this compiler: "
				"build with ACLSPV_SUPPORT_%s\n"
				, NAME, NAME));
	acldiag_configcat_cursor(h_ctx, c_cur
			, ACLSPV_DIAG_CODE_NOIMPL_EXTENSION
			, "the vendor lane is not built into this compiler: ", NAME);
	return 1;
}

ae2f_inline_f static aclspv_bool_t aclctx_vendor_require(
		h_aclspv_ctx_t		h_ctx,
		const aclspv_wrd_t	c_flag
		) {
	return aclctx_vendor_require_cursor(h_ctx, c_flag
			, clang_getNullCursor());
}

#endif
