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

#include "./idmap.h"
#include <aclmem.h>

/** initial slot count (power of two). */
#define	ACLCUR_IDMAP_CAP0	16u

/** grow while the table is at most half full to keep probe chains short. */
#define	ACLCUR_IDMAP_MAX_LOAD	2u

static aclspv_wrd_t	s_hash(aclspv_id_t c_key) {
	aclspv_wrd_t	x = (aclspv_wrd_t)c_key;

	x = ((x >> 16) ^ x) * 0x45d9f3bu;
	x = ((x >> 16) ^ x) * 0x45d9f3bu;
	x = (x >> 16) ^ x;
	return x;
}

static aclcur_idmap_slot_t* s_slot(const x_aclspv_ctx* ae2f_restrict h_ctx) {
	return (aclcur_idmap_slot_t* ae2f_restrict)h_ctx->m_cur_idmap.m_slot.m_p;
}

/** rebuild into a new power-of-two capacity, rehashing every live slot. */
static aclspv_bool_t	s_rebuild(h_aclspv_ctx_t h_ctx, aclspv_wrd_t c_cap) {
	x_aclspv_vec		tmp;
	const aclspv_wrd_t	old_cap	= h_ctx->m_cur_idmap.m_cap;
	aclcur_idmap_slot_t* ae2f_restrict old	= s_slot(h_ctx);
	aclcur_idmap_slot_t* ae2f_restrict neo;
	aclspv_wrd_t		i;

	aclmem_init(&tmp, h_ctx);
	ae2f_ifnezerr(s_aclmem_cgrow2(
				&tmp
				, c_cap
				, sizeof(aclcur_idmap_slot_t)
				, ACLSPV_COMPILE_ALLOC_FAILED
				)) {
		aclmem_fini(&tmp);
		return 1;
	}

	neo = (aclcur_idmap_slot_t* ae2f_restrict)tmp.m_p;
	aclmemzero(neo, (aclspv_wrd_t)(c_cap * sizeof(aclcur_idmap_slot_t)));

	for(i = 0; i < old_cap; ++i) {
		const aclspv_id_t	k = old[i].m_key;

		if(k) {
			aclspv_wrd_t idx = s_hash(k) & (c_cap - 1u);

			while(neo[idx].m_key)
				idx = (idx + 1u) & (c_cap - 1u);

			neo[idx] = old[i];
		}
	}

	aclmem_fini(&h_ctx->m_cur_idmap.m_slot);
	h_ctx->m_cur_idmap.m_slot	= tmp;
	h_ctx->m_cur_idmap.m_cap	= c_cap;
	return 0;
}

aclspv_bool_t aclcur_idmap_put(h_aclspv_ctx_t h_ctx, aclspv_id_t c_key, aclspv_wrd_t c_val) {
	aclcur_idmap_slot_t* ae2f_restrict neo;
	aclspv_wrd_t		idx;
	aclspv_wrd_t		cap;
	aclspv_wrd_t		probe = 0;

	ae2f_ifezerr(c_key)
		return 1;

	cap = h_ctx->m_cur_idmap.m_cap;
	ae2f_ifezerr(cap) {
		ae2f_ifnezerr(s_rebuild(h_ctx, ACLCUR_IDMAP_CAP0))
			return 1;
		cap = h_ctx->m_cur_idmap.m_cap;
	}

	neo	= s_slot(h_ctx);
	idx	= s_hash(c_key) & (cap - 1u);

	for(;;) {
		const aclspv_id_t	k = neo[idx].m_key;

		ae2f_ifezerr(k)
			break;
		ae2f_ifneznrm(k == c_key)
			return 0;

		idx = (idx + 1u) & (cap - 1u);
		ae2f_ifnezerr_strict(++probe >= cap)
			return 1;
	}

	neo[idx].m_key	= c_key;
	neo[idx].m_val	= c_val;
	(void)++h_ctx->m_cur_idmap.m_num;

	if((h_ctx->m_cur_idmap.m_num * ACLCUR_IDMAP_MAX_LOAD) >= cap)
		return s_rebuild(h_ctx, cap * 2u);

	return 0;
}

ae2f_ccpure aclspv_wrd_t aclcur_idmap_get(const x_aclspv_ctx* ae2f_restrict h_ctx, aclspv_id_t c_key) {
	aclcur_idmap_slot_t* ae2f_restrict neo;
	aclspv_wrd_t		idx;
	aclspv_wrd_t		cap;
	aclspv_wrd_t		probe = 0;

	ae2f_ifezerr(c_key)
		return ACLCUR_IDX_INVAL;

	cap = h_ctx->m_cur_idmap.m_cap;
	ae2f_ifezerr(cap)
		return ACLCUR_IDX_INVAL;

	neo	= s_slot(h_ctx);
	idx	= s_hash(c_key) & (cap - 1u);

	for(;;) {
		const aclspv_id_t	k = neo[idx].m_key;

		ae2f_ifezerr(k)
			return ACLCUR_IDX_INVAL;
		ae2f_ifneznrm(k == c_key)
			return neo[idx].m_val;

		idx = (idx + 1u) & (cap - 1u);
		ae2f_ifnezerr_strict(++probe >= cap)
			return ACLCUR_IDX_INVAL;
	}
}

void aclcur_idmap_clear(h_aclspv_ctx_t h_ctx) {
	const aclspv_wrd_t cap = h_ctx->m_cur_idmap.m_cap;

	if(cap) {
		aclmemzero(h_ctx->m_cur_idmap.m_slot.m_p, (aclspv_wrd_t)(cap * sizeof(aclcur_idmap_slot_t)));
		h_ctx->m_cur_idmap.m_num = 0;
	}
}
