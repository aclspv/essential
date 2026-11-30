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

#ifndef	aclemit_fndecl_entp_args_ocl_h
#define	aclemit_fndecl_entp_args_ocl_h

#include <aclspv.h>
#include <aclsym/entp.h>

struct	aclemit_fndecl_entp_arg_data_ocl {
	/** semantic function type the parameters belong to. */
	aclspv_id_t		m_fn_ty;

	/** context */
	h_aclspv_ctx_t		m_ctx;

	aclsym_entp_t		m_entp;

	/** source-order parameter index. */
	aclspv_wrd_t		m_idx;
};

enum CXChildVisitResult aclemit_fndecl_entp_arg_ocl(
		CXCursor h_cur,
		CXCursor h_parent,
		CXClientData ae2f_restrict h_data
		);

#endif
