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

#ifndef	aclutil_cxtp_mat_h
#define aclutil_cxtp_mat_h

#include "./common.h"
#include <ae2f/cc/fnpretty.h>

struct aclutil_cxtp_matcfg_t {
	aclspv_id_t	m_ty_elm;
	aclspv_wrd_t	m_num_rows;
	aclspv_wrd_t	m_num_cols;
	aclspv_wrd_t	m_coop;
	aclspv_wrd_t	m_coop_scope;
	aclspv_wrd_t	m_coop_use;
	aclspv_bool_t	m_coop_scope_spec;
	aclspv_bool_t	m_coop_use_spec;
};

ae2f_ccpure struct aclutil_cxtp_matcfg_t  aclty_get_matcfg(
		const aclspv_id_t	c_ty_mat,
		const h_aclspv_ctx_t	h_ctx
		);

aclspv_id_t aclty_mk_mat(
		const aclspv_id_t	c_type_elm,
		const aclspv_wrd_t	c_num_rows,
		const aclspv_wrd_t	c_num_cols,
		const aclspv_wrd_t	c_coop,
		const aclspv_wrd_t	c_coop_scope,
		const aclspv_wrd_t	c_coop_use,
		const aclspv_bool_t	c_coop_scope_spec,
		const aclspv_bool_t	c_coop_use_spec,
		const h_aclspv_ctx_t	h_ctx
		);

#endif
