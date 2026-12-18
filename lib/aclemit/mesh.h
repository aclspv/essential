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

#ifndef	aclemit_mesh_h
#define aclemit_mesh_h

#include <aclspv.h>

/**
 * @file
 * @brief	the mesh-pipeline builtins, lowered in place.
 *
 *	void aclspv_emit_mesh_tasks(u32 x, u32 y, u32 z);	OpEmitMeshTasksEXT
 *	void aclspv_emit_mesh_tasks(u32 x, u32 y, u32 z, void* payload);
 *								OpEmitMeshTasksEXT
 *
 * `OpEmitMeshTasksEXT` is the task stage's instruction: it launches the mesh
 * workgroups the counts name and carries the task payload to them. unlike a
 * barrier it is a TERMINATOR — the invocation ends there — so it is lowered
 * as a terminator statement by the body emitter, exactly as `return` leaves a
 * new, unreachable block. a statement written after it is dropped by the
 * termination analysis (`aclcur/ra/term.c`), not by this lowering.
 *
 * the three counts are u32 values (`OpEmitMeshTasksEXT` refuses a signed or
 * non-32-bit operand), so each argument is evaluated at u32. the optional
 * payload names a `TaskPayloadWorkgroupEXT` variable: it is that OpVariable
 * itself the instruction takes, not a copy of it.
 *
 * no symbol is created, no body is looked for, and no import is declared even
 * when the source declared a prototype.
 * */

/** true when the call cursor spells the emit builtin.
 *
 * the spelling is the whole test, as it is for the barriers. */
aclspv_bool_t aclemit_mesh_is_emit(CXCursor c_cur);

/** lower one emit call statement into the current block.
 *
 * emits `OpEmitMeshTasksEXT` with the three counts (and the payload, when one
 * is given). the CALLER owns the terminator state: the block is not ended by
 * this function, `aclemit_body` sets the no-fall-through flag and opens the
 * next label, the way a `return` does.
 *
 * @return 0 on success; nonzero when the call is malformed (h_ctx->m_err set).
 * */
aclspv_bool_t aclemit_mesh_emit(CXCursor c_cur, h_aclspv_ctx_t h_ctx);

#endif
