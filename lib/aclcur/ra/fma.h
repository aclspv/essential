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

/** @file aclcur/ra/fma.h
 * force-fma: merge `a * b + c` into ONE OpFMA.
 *
 * the shape this pass looks for is two floating-point ops in the SAME block:
 *
 *     m = a * b        (OpFMul, a value node of the block)
 *     r = m + c        (OpFAdd, a value node of the SAME block)
 *     r = c + m        (same, operand order free)
 *
 * it rewrites the ADD in place into an OpFMA over (a, b, c) and kills the
 * multiply. both edits happen in the STAGED buffer, so a pass that finds
 * nothing publishes nothing and the live graph is untouched (see ./stage.h).
 *
 * WHY THE MERGE IS A FUSION, NOT A FOLD. `a*b + c` rounds the product before
 * the add; OpFMA does not. the pass therefore runs only when the caller ASKED
 * for it (ACLSPV_CTX_FLAG0_RA_FORCEFMA): with the bit clear the pass does not
 * run and the emitted module is byte-identical to a build without it.
 *
 * THE SOUNDNESS RULES, all of which are re-checked here rather than assumed:
 *
 *  - the multiply and the add are in the same block (the add must dominate
 *    the multiply's use; same block + program order guarantees it);
 *  - neither node carries ACLCUR_FLAG0_EFFECT (an observable call result is
 *    not a plain arithmetic value);
 *  - the multiply has NO OTHER USER. every use of the product names the
 *    multiply's value id; if something else reads it, the multiply has to
 *    stay and the add keeps reading it;
 *  - the node's type is a floating-point result type (the operand kinds are
 *    checked by the merge itself: an FAdd with one FP product and one FP
 *    other is legal for OpFMA).
 *
 * the pass mutates the graph (it kills one OP node and rewrites another), so
 * it is declared m_mutates in the pipeline: the bundle is invalidated and
 * re-analyzes lazily. it is NOT a rewriting pass in the m_rewrites sense —
 * it edits node fields in place and never adds or removes a slot.
 * */

#ifndef	aclcur_ra_fma_h
#define	aclcur_ra_fma_h

#include <aclspv.h>

/** merge floating-point multiply-add pairs for the function whose cursor
 * buffer is live. returns ACLSPV_COMPILE_OK (and touches nothing) when
 * ACLSPV_CTX_FLAG0_RA_FORCEFMA is clear or no bundle exists.
 *
 * the graph edits are published through m_cursors_out and swapped in by the
 * pipeline (the row is declared m_rewrites); the bundle is invalidated
 * because the pass changes what the graph means. */
aclspv_compile_t	aclcur_ra_fma_run(h_aclspv_ctx_t h_ctx);

#endif
