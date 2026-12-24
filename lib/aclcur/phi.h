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

#ifndef	aclcur_phi_h
#define aclcur_phi_h

#include <acldef.h>
#include "./lbl/id.h"
#include "./reg/id.h"
#include "./phi/id.h"

typedef struct aclcur_phi {
	aclcur_lblid_t	m_lbl;
	aclspv_vid_t	m_val;
	aclcur_phinid_t	m_nxt;

	/** register the SELF/AUTH chain carries (0: not a value-flow chain;
	 * LOAD-attached chains use the load's own register). necessary
	 * because a chain's first operand is not unique: two registers
	 * initialized to the same value in the same block share it, and a
	 * nested loop resolves one header's chain through the other. */
	aclcur_regid_t	m_reg;

	/** head of the m_nxt chain (the node no other node of the same block
	 * references). cached so aclcur_phi_head() is O(1). */
	aclcur_phinid_t	m_head;
} aclcur_phi_t;

#include "./flag0.h"

enum ACLCUR_FLAG0_PHI_ {
	/** phi chains created by the value flow (load.c) emit standalone through
	 * the block hoist of emit.c; LOAD-attached chains (aclcur_cfg_load_phi)
	 * keep emitting through their owning load hook. this bit, clear of the
	 * class-local EXPLICIT bits (bit 4), is the discriminator.
	 *
	 * standalone phi nodes follow the universal value-node convention:
	 * m_flag0 carries ACLCUR_FLAG0_VALUE and m_val is the node's own result
	 * id; the operand of each incoming edge lives in m_d.m_phi.m_val. */
	ACLCUR_FLAG0_PHI_SELF = ACLCUR_FLAG0_MAX,

	/** authoritative loop-header phi chain (see load.c): the one-entry
	 * chain created by the header's own read, completed post-carve by the
	 * carry fill. distinguishes loop chains from ordinary join chains. */
	ACLCUR_FLAG0_PHI_AUTH,
	ACLCUR_FLAG0_PHI_MAX
};

aclcur_flag0_tent(ACLCUR_FLAG0_PHI_, aclcur_flag0_phi);

/** first node of the phi chain containing c_phi (the node no other phi
 * node of the same block references through its m_nxt), 0 when c_phi is
 * not a phi node or the chain is broken. */
aclcur_phinid_t aclcur_phi_head(aclcur_phiid_t c_phi, h_aclspv_ctx_t h_ctx);

/** emit the whole chain headed by c_head as one OpPhi instruction. */
aclspv_compile_t aclcur_phi_emit(aclcur_phinid_t c_head, h_aclspv_ctx_t h_ctx);

/** attach one (value, label) entry to c_load's phi chain: the value c_lbl's
 * STORE of the load's register leaves in memory.
 *
 * REQUIRES A STORE. the entry is looked up with aclcur_get_node_store, so a
 * register whose value lives in SSA has no entry to attach — and that is the
 * normal case for a Function-storage local, whose stores never become STORE
 * nodes at all (see aclcur_reg_needs_memory). this is therefore only reached
 * for a register that must reach memory: one whose value is observable
 * outside the SSA scope, or whose address escaped.
 *
 * idempotent by label: the same block attaches at most one entry.
 *
 * @return 1 on failure (allocation), 0 otherwise — including the ordinary
 * "there is nothing to attach" case, which is not an error.
 * */
aclspv_bool_t aclcur_cfg_load_phi(
		aclcur_id_t c_load,
		aclcur_lblid_t c_lbl,
		h_aclspv_ctx_t h_ctx
		);

#endif
