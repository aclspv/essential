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

#include "./int.h"
#include "./ra_i.h"

#include <ae2f/cc/fnpretty.h>
#include <ae2f/cc/qualifier.h>

/** do the two values c_v1 and c_v2 interfere — both live in some common
 * block?
 *
 * the membership set is live = live_in | live_out | use | def, folded by the
 * build; one block carrying both bits is enough. a value absent from the
 * bundle (a constant, or a raw operand no def node produced) never interferes:
 * it is not a storage candidate, so there is nothing to protect it from. a
 * value asked about against itself does not interfere with its own range. */
ae2f_ccpure aclspv_bool_t	aclcur_ra_int_interferes(
		const struct aclcur_ra* ae2f_restrict rd_ra,
		aclspv_vid_t		c_v1,
		aclspv_vid_t		c_v2) {
	aclspv_wrd_t i1;
	aclspv_wrd_t i2;
	aclspv_wrd_t b;
	const aclspv_wrd_t* live;

	if(!rd_ra || !rd_ra->m_words)
		return 0;

	i1 = aclcur_ra_val_find(rd_ra, c_v1);
	i2 = aclcur_ra_val_find(rd_ra, c_v2);

	if(i1 == ACLCUR_RA_NIL || i2 == ACLCUR_RA_NIL)
		return 0;

	if(i1 == i2)
		return 0;

	live = (const aclspv_wrd_t* ae2f_restrict)rd_ra->m_live.m_p;

	/** any block carrying both bits is a conflict; order does not matter. */
	for(b = rd_ra->m_nblk; b --> 0; ) {
		const aclspv_wrd_t* row = live + b * rd_ra->m_words;

		if(s_ra_bit_get(row, i1) && s_ra_bit_get(row, i2))
			return 1;
	}

	return 0;
}

/** is value c_v live-in to block c_lbl? */
ae2f_ccpure aclspv_bool_t	aclcur_ra_int_live_in(
		const struct aclcur_ra* ae2f_restrict rd_ra,
		aclspv_vid_t		c_v,
		aclcur_lblid_t		c_lbl) {
	aclspv_wrd_t i;
	aclspv_wrd_t b;

	if(!rd_ra || !rd_ra->m_words)
		return 0;

	i = aclcur_ra_val_find(rd_ra, c_v);

	if(i == ACLCUR_RA_NIL)
		return 0;

	b = aclcur_ra_blk_find(rd_ra, c_lbl);

	if(b == ACLCUR_RA_NIL)
		return 0;

	return s_ra_bit_get(
			(const aclspv_wrd_t* ae2f_restrict)rd_ra->m_live_in.m_p
			+ b * rd_ra->m_words
			, i);
}
