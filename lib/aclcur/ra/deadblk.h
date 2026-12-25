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

/** @file aclcur/ra/deadblk.h
 * the dead-block sweep.
 *
 * a block unreachable from the function root — the OpUnreachable merge
 * block of a selection whose arms all returned, the code after a terminator,
 * a loop nobody enters — is ELIMINATED from the graph: its nodes become
 * RESERVED (the tombstone every walk and the emitter skip), and the edges
 * its nodes carried are gone with it, so the recount kills whatever only it
 * reached (the selection merge, in the always_inline shape).
 *
 * a selection whose merge is killed gets a fresh dead block (a label and an
 * OpUnreachable) as its merge target: SPIR-V requires the selection header to
 * name one, and a merge block belongs to one header only.
 * */

#ifndef	aclcur_ra_deadblk_h
#define	aclcur_ra_deadblk_h

#include <aclspv.h>

/** run the sweep over the current cursor buffer.
 *
 * always runs (no flag): the emitter already skips dead labels, so this only
 * removes them from the graph earlier, where the rest of the pipeline can
 * see they are gone. one function's worth of work; a no-op when nothing is
 * dead.
 *
 * @return ACLSPV_COMPILE_OK or the context's allocation failure. */
aclspv_compile_t	aclcur_ra_deadblk_run(h_aclspv_ctx_t h_ctx);

#endif
