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

#include "./ra.h"
#include "./ra_i.h"
#include "./live.h"
#include "./int.h"
#include "./coal.h"
#include "./fma.h"
#include "./pipe.h"
#include "./loopvec_i.h"
#include "./term.h"
#include "../lbl/dom.h"

#ifndef	__ACLSPV_RA_DEADBLK
#define	__ACLSPV_RA_DEADBLK	1
#endif

#if	__ACLSPV_RA_DEADBLK
#include "./deadblk.h"
#endif

#include "../util.h"
#include "../common.h"

#include <aclctx/err.h>
#include <aclctx/id.h>
#include <aclmem.h>
#include <ae2f/cc/fnpretty.h>
#include <ae2f/cc/qualifier.h>
#include <util/log.h>

#include <stdio.h>

/** the bundle carried by h_ctx->m_ra, or 0 when none is built. */
static struct aclcur_ra* s_ra_of(const x_aclspv_ctx* ae2f_restrict h_ctx) {
	if(!h_ctx || !h_ctx->m_ra.m_p)
		return 0;
	return (struct aclcur_ra* ae2f_restrict)h_ctx->m_ra.m_p;
}

/* ================================================================== */
/* the linear-scan finders                                            */
/* ================================================================== */

ae2f_ccpure aclspv_wrd_t	aclcur_ra_val_find(
		const struct aclcur_ra* ae2f_restrict rd_ra,
		aclspv_vid_t c_vid) {
	const aclcur_ra_val_t* p;
	aclspv_wrd_t i;

	if(!rd_ra)
		return ACLCUR_RA_NIL;

	p = (const aclcur_ra_val_t* ae2f_restrict)rd_ra->m_val.m_p;

	/** ids are unique, so any hit is the hit; reversed. */
	for(i = rd_ra->m_nval; i --> 0; )
		if(p[i].m_vid == c_vid)
			return i;

	return ACLCUR_RA_NIL;
}

ae2f_ccpure aclspv_wrd_t	aclcur_ra_blk_find(
		const struct aclcur_ra* ae2f_restrict rd_ra,
		aclcur_lblid_t c_lbl) {
	const aclcur_lblid_t* p;
	aclspv_wrd_t i;

	if(!rd_ra)
		return ACLCUR_RA_NIL;

	p = (const aclcur_lblid_t* ae2f_restrict)rd_ra->m_blk.m_p;

	/** label ids are unique; reversed. */
	for(i = rd_ra->m_nblk; i --> 0; )
		if(p[i] == c_lbl)
			return i;

	return ACLCUR_RA_NIL;
}

/* ================================================================== */
/* run / free                                                          */
/* ================================================================== */

void	aclcur_ra_free(h_aclspv_ctx_t h_ctx) {
	struct aclcur_ra* ra;

	ae2f_ifezerr(h_ctx)
		return;

	ra = s_ra_of(h_ctx);

	if(ra) {
		aclmem_fini(&ra->m_use);
		aclmem_fini(&ra->m_def);
		aclmem_fini(&ra->m_live_in);
		aclmem_fini(&ra->m_live_out);
		aclmem_fini(&ra->m_live);
		aclmem_fini(&ra->m_val);
		aclmem_fini(&ra->m_blk);
		aclcur_vec_ra_fini(ra);
		aclmem_fini(&ra->m_vec);
	}

	/** the bundle struct itself lives in m_ra's buffer. */
	aclmem_fini(&h_ctx->m_ra);
	aclmem_fini(&h_ctx->m_ra_opnd);
}

/** release every table the bundle holds, keeping the struct itself. the
 * analysis pass documents "the bundle must be empty on entry", so this is the
 * primitive that makes that precondition true for a re-run. */
static void s_ra_reset(struct aclcur_ra* ae2f_restrict wr_ra) {
	if(!wr_ra)
		return;

	wr_ra->m_nval = 0;
	wr_ra->m_nblk = 0;
	wr_ra->m_words = 0;

	aclmem_fini(&wr_ra->m_use);
	aclmem_fini(&wr_ra->m_def);
	aclmem_fini(&wr_ra->m_live_in);
	aclmem_fini(&wr_ra->m_live_out);
	aclmem_fini(&wr_ra->m_live);
	aclmem_fini(&wr_ra->m_val);
	aclmem_fini(&wr_ra->m_blk);
	aclcur_vec_ra_fini(wr_ra);
	aclmem_fini(&wr_ra->m_vec);
}

/** run the analysis over the current graph, resetting first. */
static aclspv_compile_t s_ra_analyze(h_aclspv_ctx_t h_ctx) {
	struct aclcur_ra* ra = s_ra_of(h_ctx);
	aclspv_compile_t e;

	if(!ra)
		return ACLSPV_COMPILE_OK;

	s_ra_reset(ra);
	e = aclcur_ra_live_build(ra, h_ctx);

	if(!e)
		ra->m_stale = 0;

	return e;
}

/** mark the bundle stale after a graph mutation. re-analysis is lazy: the next
 * query rebuilds it. */
void	aclcur_ra_invalidate(h_aclspv_ctx_t h_ctx) {
	struct aclcur_ra* ra = s_ra_of(h_ctx);

	if(ra)
		ra->m_stale = 1;
}

/** re-analyze if stale, then hand back the bundle. every query goes through
 * this, which is what makes the invalidation lazy. */
static struct aclcur_ra* s_ra_ready(h_aclspv_ctx_t h_ctx) {
	struct aclcur_ra* ra = s_ra_of(h_ctx);

	if(!ra)
		return 0;

	if(ra->m_stale && s_ra_analyze(h_ctx))
		return 0;

	return s_ra_of(h_ctx);
}

aclspv_compile_t	aclcur_ra_run(h_aclspv_ctx_t h_ctx) {
	/** the ANALYSIS table. built before the transformations, so an analysis
	 * is available to anything that precedes the register-allocation stage.
	 * each row declares its own flag (or none, for one that must always run).
	 *
	 * m_mutates / m_rewrites are 0 for every row by definition — an analysis
	 * leaves the graph as it found it. */
	const aclcur_ra_pass_t analyses[] = {
		{ "dom", 0, 0, ACLSPV_CTX_FLAG0_DOM, aclcur_dom_pass },

		/** the termination / reachability analysis. ALWAYS runs (no flag):
		 * the function emitter's fall-off terminator is decided from it, so
		 * it cannot be opt-in the way the other analyses are. its ERROR
		 * policy is the only thing gated, by
		 * `ACLSPV_CTX_FLAG0_ERROR_CODE_AFTER_TERM`. */
		{ "term", 0, 0, 0, aclcur_term_pass },

		{ 0, 0, 0, 0, 0 }
	};

	/** the pass table. ONE ROW PER PASS, in execution order; the driver owns
	 * the invalidate/re-analyze cycle. see ./pipe.h.
	 *
	 * function-scoped, not file-scoped: a row is not compile-time constant
	 * state, and keeping it in this scope is what lets a row be ordered
	 * relative to this driver's own analysis instead of only after it. */
	const aclcur_ra_pass_t ra_passes[] = {
#if	__ACLSPV_RA_DEADBLK
		/** the dead-block sweep. always runs, FIRST: every pass after it
		 * sees the graph without its unreachable blocks. a rewriting pass
		 * — it stages a buffer with the dead blocks tombstoned and
		 * publishes nothing when nothing is dead. */
		{ "deadblk", 1, 1, 0, aclcur_ra_deadblk_run },
#endif

		/** copy coalescing. always runs: the analysis bundle is always
		 * built, and the pass refuses anything it cannot prove. */
		{ "coal", 1, 0, 0, aclcur_ra_coal_run },

		/** force-fma: merges `a * b + c` into one OpFMA. a REWRITING pass (it
		 * publishes an edited stage through m_cursors_out and kills the multiply
		 * node) gated on its own flag, so it runs only when asked. */
		{ "fma", 1, 1, ACLSPV_CTX_FLAG0_RA_FORCEFMA, aclcur_ra_fma_run },

		/** loop vectorisation: one row per STEP, in order. the analysis
		 * judges each loop and records the verdict; the transformations each
		 * read the verdict, act only on the candidates they own, and rewrite
		 * the buffer through m_cursors_out. see ./loopvec_i.h. */
		{ "vec-prep",   0, 0, ACLSPV_CTX_FLAG0_RA_LOOPVEC, aclcur_vec_prep_run },
		{ "vec-split",  1, 1, ACLSPV_CTX_FLAG0_RA_LOOPVEC, aclcur_vec_split_run },
		{ "vec-guard",  1, 1, ACLSPV_CTX_FLAG0_RA_LOOPVEC, aclcur_vec_guard_run },
		{ "vec-epilogue", 1, 1, ACLSPV_CTX_FLAG0_RA_LOOPVEC, aclcur_vec_epilogue_run },
		{ 0, 0, 0, 0, 0 }
	};
	struct aclcur_ra* ra;

	ae2f_ifezerr(h_ctx)
		return ACLSPV_COMPILE_OK;

	/** the analyses run FIRST, before the bundle exists: a consumer that
	 * precedes register allocation (the termination analysis the function
	 * emitter's tail reads) must be able to read them. */
	{
		aclspv_compile_t e;
		e = aclcur_pass_run_all(analyses, h_ctx);

		if(e)
			return e;
	}

	/** the previous function's bundle, if any. idempotent on an empty m_ra. */
	aclcur_ra_free(h_ctx);

	/** the register-allocation ANALYSIS is no longer opt-in: the bundle and
	 * the liveness tables are built for every function, so the RA queries
	 * (and the coalescing pass above) are always available. the individual
	 * transformation passes keep their own gates (RA_LOOPVEC, RA_FORCEFMA). */
	aclmem_init(&h_ctx->m_ra, h_ctx);

	ae2f_ifnezerr_strict(s_aclmem_calloc2(
				&h_ctx->m_ra
				, 1
				, sizeof(struct aclcur_ra)
				, ACLSPV_COMPILE_ALLOC_FAILED
			       ))
		return h_ctx->m_err;

	ra = (struct aclcur_ra* ae2f_restrict)h_ctx->m_ra.m_p;
	ra->m_stale = 0;

	{
		aclspv_compile_t e = s_ra_analyze(h_ctx);

		if(e)
			return e;
	}

	/** run every registered pass. a mutating pass invalidates the bundle, and
	 * the next consumer re-analyzes lazily — so a run of mutating passes with
	 * no query between them costs one analysis, not one per pass. */
	{
		aclspv_compile_t e = aclcur_pass_run_all(ra_passes, h_ctx);

		if(e)
			return e;
	}

	/** debugging: with DUMP_DIAGNOSTICS, dump the final bundle to stderr. */
	if(h_ctx->m_usrcfg.m_flag0 & ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS)
		aclcur_ra_dump(h_ctx);

	return ACLSPV_COMPILE_OK;
}

/* ================================================================== */
/* the public queries                                                  */
/* ================================================================== */

aclspv_bool_t	aclcur_ra_interferes(
		aclspv_vid_t		c_v1,
		aclspv_vid_t		c_v2,
		h_aclspv_ctx_t	h_ctx) {
	struct aclcur_ra* ra = s_ra_ready(h_ctx);

	if(!ra)
		return 0;

	return aclcur_ra_int_interferes(ra, c_v1, c_v2);
}

aclspv_bool_t	aclcur_ra_live_in(
		aclspv_vid_t		c_v,
		aclcur_lblid_t		c_lbl,
		h_aclspv_ctx_t	h_ctx) {
	struct aclcur_ra* ra = s_ra_ready(h_ctx);

	if(!ra)
		return 0;

	return aclcur_ra_int_live_in(ra, c_v, c_lbl);
}

/* ================================================================== */
/* the debug dump                                                      */
/* ================================================================== */

/** print the value ids whose bits are set in block c_blk's bitset v. */
static void s_ra_dump_row(
		const struct aclcur_ra* ae2f_restrict rd_ra,
		const x_aclspv_vec* ae2f_restrict rd_v,
		aclspv_wrd_t c_blk) {
	const aclcur_ra_val_t* pval = (const aclcur_ra_val_t* ae2f_restrict)rd_ra->m_val.m_p;
	const aclspv_wrd_t* row;
	const aclcur_ra_val_t* pv;
	aclspv_wrd_t w;
	aclspv_wrd_t i;

	row = aclcur_ra_bs(*rd_v, c_blk, rd_ra->m_words);

	for(w = 0; w < rd_ra->m_words; ++w) {
		aclspv_wrd_t word = row[w];

		for(i = 0; i < 32u && i < rd_ra->m_nval; ++i) {
			if(!(word & (1u << i)))
				continue;

			pv = &pval[w * 32u + i];

			fprintf(stderr, "\t\t%s%lu"
					, w == 0 && i == 0 ? "" : ", "
					, (unsigned long)pv->m_vid);
		}
	}

	fprintf(stderr, "\n");
}

void	aclcur_ra_dump(h_aclspv_ctx_t h_ctx) {
	struct aclcur_ra* ra = s_ra_of(h_ctx);
	aclspv_wrd_t b;
	aclspv_wrd_t i;

	if(!ra) {
		fprintf(stderr, "[ra] no bundle\n");
		return;
	}

	fprintf(stderr, "[ra] values=%lu blocks=%lu words=%lu\n"
			, (unsigned long)ra->m_nval
			, (unsigned long)ra->m_nblk
			, (unsigned long)ra->m_words);

	fprintf(stderr, "[ra] value table:\n");

	for(i = 0; i < ra->m_nval; ++i) {
		const aclcur_ra_val_t* pv
			= &((const aclcur_ra_val_t* ae2f_restrict)ra->m_val.m_p)[i];

		fprintf(stderr, "\t[%lu] vid=%lu def_idx=%lu def_lbl=%lu\n"
				, (unsigned long)i
				, (unsigned long)pv->m_vid
				, (unsigned long)pv->m_def_idx
				, (unsigned long)pv->m_def_lbl);
	}

	for(b = 0; b < ra->m_nblk; ++b) {
		fprintf(stderr, "[ra] block %lu (lbl=%lu)\n"
				, (unsigned long)b
				, ra->m_blk.m_p
					? (unsigned long)((const aclspv_id_t* ae2f_restrict)ra->m_blk.m_p)[b]
					: 0UL);

		fprintf(stderr, "\tuse :");	s_ra_dump_row(ra, &ra->m_use, b);
		fprintf(stderr, "\tdef :");	s_ra_dump_row(ra, &ra->m_def, b);
		fprintf(stderr, "\tin  :");	s_ra_dump_row(ra, &ra->m_live_in, b);
		fprintf(stderr, "\tout :");	s_ra_dump_row(ra, &ra->m_live_out, b);
	}
}

aclspv_compile_t	aclcur_pass_run_all(
		const aclcur_ra_pass_t*		passes,
		h_aclspv_ctx_t			h_ctx
		) {
	const aclcur_ra_pass_t* pass;

	ae2f_ifnezerr(!passes || !h_ctx)
		return ACLSPV_COMPILE_OK;

	for(pass = passes; pass->m_run; ++pass) {
		/** a row with a flag runs only when that bit is set. a row with no
		 * flag always runs. */
		if(pass->m_flag
				&& !(h_ctx->m_usrcfg.m_flag0 & pass->m_flag))
			continue;

		{
			const aclspv_compile_t e = pass->m_run(h_ctx);

			if(e)
				return e;
		}

		/** the bundle describes the graph the pass was handed: a rewriting
		 * row replaces the buffer, a mutating one changes what it means, and
		 * both leave the bundle stale.
		 *
		 * a rewriting row that staged NOTHING (m_cursors_out empty) for this
		 * function — because no loop of it qualified — leaves the live graph
		 * exactly as it was. swapping then would either replace the buffer
		 * with an empty one (refused, and the compile fails) or put back the
		 * stale staging buffer from an earlier function. only a pass that
		 * actually wrote a staged buffer is swapped. */
		if(pass->m_rewrites && h_ctx->m_cursors_out.m_sz)
			(void)aclcur_ra_swap_cursors(h_ctx);

		if(pass->m_mutates)
			aclcur_ra_invalidate(h_ctx);
	}

	return ACLSPV_COMPILE_OK;
}
