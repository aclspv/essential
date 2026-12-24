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

#ifndef	aclcur_store_h
#define aclcur_store_h

#include <acldef.h>
#include <aclcur/reg/id.h>
#include <aclcur/lbl/id.h>
#include "./flag0.h"

enum ACLCUR_FLAG0_STORE_ {
	/** store-to-memory is guaranteed */
	ACLCUR_FLAG0_STORE_EXPLICIT = ACLCUR_FLAG0_MAX,
	ACLCUR_FLAG0_STORE_MAX
};


aclcur_flag0_tent(ACLCUR_FLAG0_STORE_, aclcur_flag0_store);

typedef struct aclcur_store {
	aclcur_regid_t	m_reg;

	/** memory operand, materialized at carve time (see aclcur_load_t). */
	aclspv_vid_t	m_addr;
} aclcur_store_t;

typedef aclcur_id_t aclcur_storeid_t;

/** returns a store id of `c_reg` from `c_lbl` */
ae2f_ccpure aclcur_storeid_t	aclcur_get_node_store(
		aclcur_regid_t c,
		aclcur_lblid_t c_lbl,
		h_aclspv_ctx_t h_ctx
		);

/**
 * normal store to memory
 * assumes branching is happening
 * 
 * phi is guaranteed
 * */
aclcur_storeid_t aclcur_store_reg(
		aclcur_regid_t c,
		aclspv_vid_t c_val,
		h_aclspv_ctx_t h_ctx
		);

/** 
 * explicit store to memory
 * phi/store-to-memory is guaranteed.
 * */
aclcur_storeid_t aclcur_store_reg_explicit(
		aclcur_regid_t c,
		aclspv_vid_t c_val,
		h_aclspv_ctx_t h_ctx
		);

#endif
