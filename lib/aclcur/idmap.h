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

#ifndef	aclcur_idmap_h
#define aclcur_idmap_h

#include <acldef.h>
#include <aclspv/ctx/ctx.h>
#include "../aclcur.h"

/** one slot of the open-addressing id -> cursor-index map. */
typedef struct aclcur_idmap_slot {
	aclspv_id_t	m_key;	/** 0 = empty */
	aclspv_wrd_t	m_val;	/** cursor-buffer index */
} aclcur_idmap_slot_t;

/** map c_key -> c_val. keeps the first mapping when the key already exists
 * (ids are unique per function, so the distinction is defensive). returns 0
 * on success; non-zero on allocation failure. */
aclspv_bool_t	aclcur_idmap_put(h_aclspv_ctx_t h_ctx, aclspv_id_t c_key, aclspv_wrd_t c_val);

/** index mapped to c_key, or ACLCUR_IDX_INVAL when absent (or key 0). */
ae2f_ccpure aclspv_wrd_t aclcur_idmap_get(const x_aclspv_ctx* ae2f_restrict h_ctx, aclspv_id_t c_key);

/** empty the map, keeping its capacity for the next function. */
void		aclcur_idmap_clear(h_aclspv_ctx_t h_ctx);

#endif
