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

#ifndef	aclemit_fndecl_entp_arg_vk_h
#define aclemit_fndecl_entp_arg_vk_h

#include <aclspv.h>
#include <aclsym/entp.h>

struct	aclemit_fndecl_entp_arg_data_vk {

	aclspv_wrd_t		m_idx_entp_buf_count;

	/** @brief context */
	h_aclspv_ctx_t		m_ctx;

	aclsym_entp_t		m_entp;

	/** the DESCRIPTOR the variable of THIS argument is bound to, filled by
	 * s_arg_var and read by s_arg_reg when it records the address on the box.
	 * a vectorisation alias re-binds the same coordinate with a wider pointee,
	 * so the pass needs it and the syntax it came from is gone by then. */
	aclspv_wrd_t		m_bind_set;
	aclspv_wrd_t		m_bind_idx;

	/** the word index of the OpEntryPoint operand count, so a variable minted
	 * later (a vectorisation alias) can list itself in the interface. */
	aclspv_wrd_t		m_idx_entp_cnt;
};


enum CXChildVisitResult aclemit_fndecl_entp_arg_vk(CXCursor h_cur, CXCursor h_parent, CXClientData ae2f_restrict h_data);

#endif
