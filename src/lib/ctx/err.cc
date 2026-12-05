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

#ifndef _aclspv_src_lib_ctx_err_cc
#define _aclspv_src_lib_ctx_err_cc

#include <aclspv.h>
#include <assert.h>
#include <ae2f/pat/macrofunc.h>

#include <util/log.h>
#include <ae2f/cc/unless.h>
#include <ae2f/cc/branches/naive.h>

/** prints an error when h->m_err has error */
ae2f_MAC() aclctx_err_log(
		const h_aclspv_ctx_t h
		) {
	ae2f_ifnezerr((h)->m_err) {
		if(sizeof(__FILE__) > sizeof(__ACLSPV_ROOT_PATH)) {
			err_call(fprintf, (stderr, "[errlog] %lx\t:: %s:%d\t\n"
						, (unsigned long)(h)->m_err
						, ((const char*)__FILE__ + sizeof(__ACLSPV_ROOT_PATH))
						, (int)__LINE__
					  ));
		}
	}
}

#if	!_ae2f_MACRO_GENERATED
#define	_aclctx_err_log	aclctx_err_log
#endif

ae2f_MAC((L, )) aclctx_err_i(
		const h_aclspv_ctx_t h
		, const aclspv_compile_t c
		) {
	/** `c` may be an emitting expression (`EMIT_aclcur_*`), so it must be
	 * evaluated at most once, and not at all once the context is already
	 * aborted: that is the short-circuit the old setter had. */
	if(!aclspv_compile_is_abort((h)->m_err)) {
		const aclspv_compile_t L$$C = (c);

		/** push before m_err is raised: the abort record must be appended
		 * while the diag context is still open. the hook may itself fail to
		 * allocate and raise ALLOC_FAILED. */
		/** an abort is the only status that records itself: it stops the
		 * compile, so no site-level detail follows. reject/config sites push
		 * their own record first, then raise the status. */
		if(aclspv_compile_is_abort(L$$C) && (h)->m_diag_push)
			(h)->m_diag_push((h), L$$C);

		if(!aclspv_compile_is_abort((h)->m_err)) {
			if(aclspv_compile_is_abort(L$$C))
				(h)->m_err = L$$C;
			else if(aclspv_compile_is_config(L$$C)
					&& ((h)->m_err == ACLSPV_COMPILE_OK
						|| (h)->m_err == ACLSPV_COMPILE_REJECT))
				(h)->m_err = L$$C;
			else if(aclspv_compile_is_reject(L$$C)
					&& (h)->m_err == ACLSPV_COMPILE_OK)
				(h)->m_err = L$$C;
		}
	}

	_aclctx_err_log(h);
	/** it had assert(0); before, now it does not have one. */
}

#endif
