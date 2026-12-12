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
 * See the LICENSE file, including LLVM Exceptions.
 */

/** @file aclcur_ra_coal_h
 * copy coalescing: the first consumer of the interference relation.
 *
 * a whole-value copy `a = b` reaches the cursor graph as a STORE of b's value
 * into a's register. two shapes, told apart by whether a needs storage:
 *
 *  - SCOPED a. the value flow already unified the copy: every use of a is an
 *    operand naming b's value directly, so the STORE node is the only residue.
 *    the copy dies with no rewriting at all.
 *
 *  - memory a. the STORE emits an OpStore into a's OpVariable, and uses of a
 *    reload from it. a use that observes the storage (a LOAD of a, or a
 *    pointer to a) pins the copy: coalescing must not touch it.
 *
 * in both cases a copy is eliminated only when the merge is safe: the source
 * value must not interfere with anything the copy's value flows into. this is
 * the Briggs criterion, checked against the bundle.
 *
 * the pass mutates the graph (it kills STORE nodes, never storage), so it runs
 * after aclcur_ra_live_build and is followed by a rebuild of the bundle. it is
 * flag-gated on ACLSPV_CTX_FLAG0_RA exactly as the analysis is: with the bit
 * clear the pass does not run and the emitted module is byte-identical.
 * */

#ifndef	aclcur_ra_coal_h
#define aclcur_ra_coal_h

#include <aclspv.h>

/** coalesce whole-value copies for the function whose bundle is at
 * h_ctx->m_ra. returns ACLSPV_COMPILE_OK (and touches nothing) when
 * ACLSPV_CTX_FLAG0_RA is clear or no bundle exists.
 *
 * on success the bundle still describes the PRE-coalescing graph: the caller
 * (aclcur_ra_run) rebuilds it. wr_ra is the bundle to keep in sync with the
 * error state only — the pass does not read it. */
aclspv_compile_t	aclcur_ra_coal_run(h_aclspv_ctx_t h_ctx);

#endif
