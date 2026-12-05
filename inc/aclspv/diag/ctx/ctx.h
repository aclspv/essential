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

#ifndef	aclspv_diag_ctx_ctx_h
#define aclspv_diag_ctx_ctx_h

#include "../elm.h"

#include <aclspv/usrcfg.h>
#include <aclspv/vec.h>

struct a_aclspv_diag {
	x_aclspv_vec	m_elm;
	x_aclspv_vec	m_msgstr;
	x_aclspv_vec	m_pathstr;
	x_aclspv_vec	m_path;
	x_aclspv_vec	m_fix;
	x_aclspv_vec	m_edit;
	x_aclspv_vec	m_fixstr;

	h_aclspv_ctx_t	m_ctx;
	aclspv_usrcfg_t	m_usrcfg;

	void*		m_ctx_base;
	aclspv_wrd_t	m_ctx_size;

	aclspv_wrd_t	m_num_elm;
	aclspv_wrd_t	m_num_msgstr;
	aclspv_wrd_t	m_num_path;
	aclspv_wrd_t	m_num_pathstr;
	aclspv_wrd_t	m_num_fix;
	aclspv_wrd_t	m_num_edit;
	aclspv_wrd_t	m_num_fixstr;
};

#endif
