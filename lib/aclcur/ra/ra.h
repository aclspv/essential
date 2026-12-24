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

/** @file aclcur_ra_h
 * the register-allocation analysis stage.
 *
 * a post-carve, pre-emit pass over one function's cursor graph. it answers the
 * two questions the memory-elision value flow never did:
 *
 *  - which blocks is each value LIVE in (precise backward dataflow over the
 *    final CFG, loop-correct), and
 *  - which values INTERFERE (are live together in some block).
 *
 * the analysis is read-only: it mutates no node, emits no instruction, and
 * changes no reference count. its consumers (copy coalescing, storage packing)
 * are separate stages built on the bundle this leaves at h_ctx->m_ra. it
 * always runs: the bundle is built for every function.
 *
 * see LIST.md (the ralloc working plan) for the design and the roadmap.
 * */

#ifndef	aclcur_ra_h
#define aclcur_ra_h

#include <aclspv.h>
#include "../../acldef.h"
#include "../lbl/id.h"

/** the analysis bundle type. opaque here; defined in ./ra_i.h. forward-declared
 * so ctx.h can carry the storage vec without this header. */
struct aclcur_ra;

/** run the analyses and the pass pipeline for the function whose cursor graph
 * is final. the bundle is always built at h_ctx->m_ra; the transformation
 * passes keep their own gates. */
aclspv_compile_t	aclcur_ra_run(h_aclspv_ctx_t h_ctx);

/** free the analysis bundle and every vec inside it. idempotent: safe on an
 * empty (zeroed) m_ra. */
void			aclcur_ra_free(h_aclspv_ctx_t h_ctx);

/** do the two values c_v1 and c_v2 interfere — i.e. are both live in some
 * common block? false when either is unknown to the bundle. */
aclspv_bool_t		aclcur_ra_interferes(
		aclspv_vid_t		c_v1,
		aclspv_vid_t		c_v2,
		h_aclspv_ctx_t	h_ctx);

/** is value c_v live-in to block c_lbl (used in the block, or flowing into it
 * from a predecessor)? */
aclspv_bool_t		aclcur_ra_live_in(
		aclspv_vid_t		c_v,
		aclcur_lblid_t		c_lbl,
		h_aclspv_ctx_t	h_ctx);

/** mark the bundle stale after a pass mutated the graph. the next query
 * re-analyzes. the pipeline calls this for every pass with m_mutates set. */
void			aclcur_ra_invalidate(h_aclspv_ctx_t h_ctx);

/** swap the live cursor buffer with the pass write buffer and drop every
 * derived index (idmap, the ssa caches, the opdedup scratch). called by the
 * pipeline after a pass with m_rewrites set. */
aclspv_compile_t	aclcur_ra_swap_cursors(h_aclspv_ctx_t h_ctx);

/** dump the bundle to stderr (value table, per-block live sets, the
 * interference pairs). for inspection only. */
void			aclcur_ra_dump(h_aclspv_ctx_t h_ctx);

#endif
