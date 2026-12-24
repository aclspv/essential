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

#include "./j.h"
#include "./common.h"

aclcur_jid_t	aclcur_cfg_jmp(
		aclcur_lblid_t c_lbl,
		h_aclspv_ctx_t h_ctx
		) {
	aclspv_id_t	id_jmp = aclcur_cfg_node(0, h_ctx);
	h_aclcur_t	p_lbl = aclcur_get_node(c_lbl, h_ctx);
	h_aclcur_t	p_jmp = aclcur_get_node(id_jmp, h_ctx);

	ae2f_ifezerr(c_lbl)	return 0;
	ae2f_ifezerr(p_jmp)	return 0;

	p_jmp->m_class		= ACLCUR_J;
	p_jmp->m_d.m_j.m_lbl	= c_lbl;

	if(aclcur_cfg_branch_note(aclcur_idx_of(id_jmp, h_ctx), h_ctx))
		return 0;

	unless(p_lbl) return id_jmp;
	ae2f_ifezerr(p_lbl->m_class == ACLCUR_LBL)
		return 0;

	(void)++p_lbl->m_num_ref;
	return id_jmp;
}
