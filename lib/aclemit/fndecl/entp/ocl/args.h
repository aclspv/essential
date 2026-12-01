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

/** 1 when the parameter is an OpenCL built-in Input (storage class 1 plus an
 * aclspv_bltin annotation). an Output built-in or a built-in without Input is
 * reported as an error. */
aclspv_bool_t aclemit_fndecl_entp_builtin_ocl(
		CXCursor		c_param,
		aclspv_wrd_t* ae2f_restrict	c_builtin,
		h_aclspv_ctx_t		h_ctx
		);

/** emit the module-scope Input OpVariable for a built-in, or return the one
 * already emitted. */
aclspv_id_t aclemit_fndecl_entp_builtin_var_ocl(
		CXCursor		c_param,
		aclspv_wrd_t		c_builtin,
		h_aclspv_ctx_t		h_ctx
		);

/** the variable id already emitted for c_builtin, or 0. */
aclspv_id_t aclemit_fndecl_entp_builtin_find_ocl(
		aclspv_wrd_t		c_builtin,
		const h_aclspv_ctx_t	h_ctx
		);

#endif
