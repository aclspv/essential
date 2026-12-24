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

/** it is written as load, but is actually value. */

#ifndef	aclcur_load_h
#define aclcur_load_h

#include <aclspv.h>

#include "./flag0.h"
#include "./phi/id.h"
#include "./reg/id.h"
#include <acltrl.h>

typedef struct aclcur_load {
	aclcur_regid_t	m_reg;

	/** memory operand, materialized at carve time (aclcur_reg_addr). */
	aclspv_vid_t	m_addr;

	/** how many (value, label) entries this load's phi chain carries, and the
	 * head of that chain; 0 / 0 when it has none.
	 *
	 * a chain is attached by aclcur_cfg_load_phi from the STOREs of the block
	 * that precede this load, so it stays empty for any register whose value
	 * lives in SSA (a Function-storage local, whose stores never become STORE
	 * nodes) — and an empty chain is what makes the emitter read memory. */
	aclspv_wrd_t	m_num_phi;
	aclcur_phiid_t	m_phi;
} aclcur_load_t;


enum ACLCUR_FLAG0_LOAD_ {
	/** should be explicitly loaded from memory. */
	ACLCUR_FLAG0_LOAD_EXPLICIT = ACLCUR_FLAG0_MAX,
	ACLCUR_FLAG0_LOAD_MAX
};

aclcur_flag0_tent(ACLCUR_FLAG0_LOAD_, aclcur_flag0_load);

/** 
 * return value is always valid when non-zero.
 *
 * even when id is non-zero, a value could be 
 * use aclcur_reg_literalmask to get if r_lit_opt is valid.
 * */
aclspv_vid_t	aclcur_load_reg(
		aclcur_regid_t c_reg,
		h_aclspv_ctx_t h_ctx,
		acltrl_t* ae2f_restrict r_lit_opt
		);

/**
 * explicit load: always reads memory (Volatile emission), never served
 * from the tracked-value cache. the LOAD node carries
 * ACLCUR_FLAG0_LOAD_EXPLICIT and dispatches to m_emit_load_explicit.
 * */
aclspv_vid_t	aclcur_load_reg_explicit(
		aclcur_regid_t c_reg,
		h_aclspv_ctx_t h_ctx,
		acltrl_t* ae2f_restrict r_lit_opt
		);

#endif
