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

/** @file aclcur_ra_i_h
 * the internal shape of the analysis bundle. not public: consumers reach the
 * bundle through the queries in ./ra.h, or (within lib/aclcur/ra) through the
 * struct directly.
 * */

#ifndef	aclcur_ra_i_h
#define aclcur_ra_i_h

#include <acldef.h>
#include <aclspv/vec.h>
#include <ae2f/cc/inline.h>
#include <aclcur/lbl/id.h>

/** the sentinel the linear-scan finders return for "absent". */
#define	ACLCUR_RA_NIL		0xFFFFFFFFu

/** one tracked value: a value id produced by a def node (an op result, a load
 * result, a phi-head result). def_idx is the cursor index of the producing
 * node and def_lbl the block it was carved into; both are ACLCUR_RA_NIL / 0
 * when the value was first seen as a use with no node of its own (a constant
 * spelled as a value id, or a raw operand). */
typedef struct aclcur_ra_val {
	aclspv_vid_t	m_vid;		/** the value id (the def node's m_val) */
	aclspv_wrd_t	m_def_idx;	/** cursor index of the def node */
	aclcur_lblid_t	m_def_lbl;	/** the block (label id) of the def node */
} aclcur_ra_val_t;

/** the per-function register-allocation analysis bundle. one instance lives in
 * h_ctx->m_ra's buffer, built by aclcur_ra_live_build and read by the queries.
 *
 * every per-block table is a flat bitset over VALUE INDICES (rows of m_val),
 * laid out [blk * m_words + word]. m_words is the stride in 32-bit words and
 * is sized from m_num_cursor (an upper bound on the value count), so a value
 * index always fits; the trailing words beyond m_nval stay zero. */
struct aclcur_ra {
	/** value table: m_nval entries of aclcur_ra_val_t. */
	x_aclspv_vec	m_val;
	aclspv_wrd_t	m_nval;

	/** block table: m_nblk entries of aclspv_id_t, block_idx -> label id, in
	 * cursor order. */
	x_aclspv_vec	m_blk;
	aclspv_wrd_t	m_nblk;

	/** bitset stride in words: ceil(upper_bound_value_count / 32). */
	aclspv_wrd_t	m_words;

	/** a transformation pass changed the graph since the tables were built.
	 * the queries re-analyze on first touch (lazy invalidation), so N
	 * mutating passes cost one analysis unless a query interleaves. */
	aclspv_bool_t	m_stale;

	/** per-block bitsets, each m_nblk * m_words words, zeroed. */
	x_aclspv_vec	m_use;		/** values used by the block's instructions */
	x_aclspv_vec	m_def;		/** values defined by the block's instructions */
	x_aclspv_vec	m_live_in;	/** values live on entry to the block */
	x_aclspv_vec	m_live_out;	/** values live on exit from the block */
	x_aclspv_vec	m_live;		/** live_in | live_out | use | def (the
					 * interference membership set) */

	/** the loop-vectorisation stage's state (an aclcur_vec_ra_t), allocated on
	 * the first pass that needs it. empty when the stage never ran. see
	 * ./loopvec_i.h. */
	x_aclspv_vec	m_vec;
};

/** words needed to hold c_n bits. */
#define	aclcur_ra_wds(c_n)	(((c_n) + 31u) >> 5)

/** the word index and the mask of bit c_i. */
#define	aclcur_ra_wsel(c_i)	((c_i) >> 5)
#define	aclcur_ra_wmask(c_i)	((aclspv_wrd_t)1u << ((c_i) & 31u))

ae2f_inline_f static void s_ra_bit_set(
		aclspv_wrd_t* ae2f_restrict wr_bs,
		aclspv_wrd_t c_i) {
	wr_bs[aclcur_ra_wsel(c_i)] |= aclcur_ra_wmask(c_i);
}

ae2f_inline_f static aclspv_bool_t s_ra_bit_get(
		const aclspv_wrd_t* ae2f_restrict rd_bs,
		aclspv_wrd_t c_i) {
	return ((rd_bs[aclcur_ra_wsel(c_i)] >> (c_i & 31u)) & 1u) != 0;
}

/** value index of c_vid, or ACLCUR_RA_NIL. linear scan (functions are small;
 * a hash is a later optimisation). defined in ra.c. */
ae2f_ccpure aclspv_wrd_t	aclcur_ra_val_find(
		const struct aclcur_ra* ae2f_restrict rd_ra,
		aclspv_vid_t c_vid);

/** block index of label id c_lbl, or ACLCUR_RA_NIL. linear scan. defined in
 * ra.c. */
ae2f_ccpure aclspv_wrd_t	aclcur_ra_blk_find(
		const struct aclcur_ra* ae2f_restrict rd_ra,
		aclcur_lblid_t c_lbl);

/** the bitset base pointer of block c_blk within vec v, given the stride in
 * words. */
#define	aclcur_ra_bs(v, blk, words)	\
	((aclspv_wrd_t* ae2f_restrict)((v).m_p) + (aclspv_wrd_t)(blk) * (words))

#endif
