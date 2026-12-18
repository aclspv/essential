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

/** @file aclcur_ra_live_h
 * the def/use collection and the backward liveness dataflow.
 * */

#ifndef	aclcur_ra_live_h
#define aclcur_ra_live_h

#include <aclspv.h>
#include "./ra_i.h"

/** fill wr_ra's tables from the final cursor graph:
 *
 *  1. enumerate the blocks (every ACLCUR_LBL node, in cursor order);
 *  2. intern every def node's value and every operand-referenced value;
 *  3. set each block's use / def bitsets;
 *  4. enumerate each block's successors (branch targets, plus a conservative
 *     fall-through edge when the block's tail is not a terminator);
 *  5. run the backward liveness fixpoint
 *         live_out(B) = union of live_in(succ(B))
 *         live_in(B)  = use(B) union (live_out(B) minus def(B))
 *     and fold the membership set live = live_in | live_out | use | def.
 *
 * the bundle must be empty (m_nval == m_nblk == 0) on entry. */
aclspv_compile_t	aclcur_ra_live_build(
		struct aclcur_ra* ae2f_restrict wr_ra,
		h_aclspv_ctx_t h_ctx);

#endif
