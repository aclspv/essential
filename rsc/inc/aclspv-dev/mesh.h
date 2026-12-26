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

#ifndef	aclspv_mesh_h
#define	aclspv_mesh_h

#include "./int.h"

/** @file mesh.h
 *
 * the mesh pipeline's builtins, one per instruction.
 *
 * they have no definition on purpose: the compiler recognises the call by
 * spelling and emits the instruction in place, so no symbol is ever created
 * and no body is ever looked for.
 *
 * `aclspv_emit_mesh_tasks` is the task stage's emit — `OpEmitMeshTasksEXT`.
 * it launches the mesh workgroups the three counts name and hands them the
 * payload. unlike the other builtins it is a TERMINATOR: the invocation ends
 * there, and a statement written after it is unreachable (dropped, or a
 * `CODE_AFTER_TERM` reject under `ACLSPV_CTX_FLAG0_ERROR_CODE_AFTER_TERM`).
 *
 * Requirement: the enclosing entry point is the task stage (`_TaskEXT`). a call
 * in another entry point is refused (`MESH_EMIT_STAGE_INVAL`).
 *
 * Requirement: the `MeshShadingEXT` capability and the `SPV_EXT_mesh_shader`
 * extension are added on first use unless the caller owns capabilities and
 * extensions itself.
 * @{
 * */

/** OpEmitMeshTasksEXT without a payload: launch the mesh workgroups.
 *
 * @param group_x	the mesh workgroup count along X, a 32-bit unsigned int
 * @param group_y	along Y
 * @param group_z	along Z
 * */
void aclspv_emit_mesh_tasks(
		u32 group_x,
		u32 group_y,
		u32 group_z
		) __attribute__((overloadable));

/** OpEmitMeshTasksEXT with a payload: launch the mesh workgroups and hand
 * them the task payload.
 *
 * @param group_x	the mesh workgroup count along X, a 32-bit unsigned int
 * @param group_y	along Y
 * @param group_z	along Z
 * @param payload	a `_TaskPayloadWorkgroupEXT` variable — the variable
 *			itself, passed as the entry point's own argument
 * */
void aclspv_emit_mesh_tasks(
		u32 group_x,
		u32 group_y,
		u32 group_z,
		void* payload
		) __attribute__((overloadable));

/** @} */

#endif
