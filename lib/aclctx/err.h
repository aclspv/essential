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

#ifndef	aclctx_err_h
#define aclctx_err_h

#include <aclspv.h>
#include <util/log.h>

#include <.aclspv/ctx/err.h>

/** `_aclctx_err` is generated with a label parameter so its local can be
 * `L$$C`. callers do not pass one: the line number supplies it. */
#define	aclspv_ctx_err_label(n)		aclspv_ctx_err_label_i(n)
#define	aclspv_ctx_err_label_i(n)	aclspv_err_##n
#define	_aclctx_err_ii(L, h, c)		_aclctx_err_i(L, h, c)
#define	_aclctx_err(h, c)		_aclctx_err_ii(aclspv_ctx_err_label(__LINE__), (h), (c))

/** error state check. a reject does not stop the pass, so only an abort
 * short-circuits. */
#define	aclctx_err_check(h)	_aclctx_err_log(h); ae2f_ifnezerr(aclspv_compile_is_abort((h)->m_err))
#define	aclctx_err_check2(h, c)	_aclctx_err(h, c); ae2f_ifnezerr(aclspv_compile_is_abort((h)->m_err))

/** raise `c` and attach `msg` to the automatic ABORT record. */
#define	_aclctx_err_msg(h, c, msg, c_msg_num) do { \
	(h)->m_diag_msg = (msg); \
	(h)->m_diag_msg_num = (aclspv_wrd_t)(c_msg_num); \
	_aclctx_err((h), (c)); \
	(h)->m_diag_msg = 0; \
	(h)->m_diag_msg_num = 0; \
} while(0)

/** `msg` must be a string literal/array; the terminating NUL is excluded. */
#define	_aclctx_err_msgltrl(h, c, msg) \
	_aclctx_err_msg((h), (c), (msg), sizeof(msg) - 1u)

#endif
