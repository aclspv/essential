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

#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/mesh.h>
#include <aclspv-dev/ray.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/worksize.h>

/**
 * statements written AFTER a terminator: `return`, `aclspv_emit_mesh_tasks`
 * and `aclspv_terminate_ray`.
 *
 * the dead code is unreachable and the termination analysis drops it; the
 * module must stay valid — in particular no fall-off `OpReturn` may follow the
 * terminator outside a block. the compile is done WITHOUT
 * `ACLSPV_CTX_FLAG0_ERROR_CODE_AFTER_TERM` so the dead code is ignored rather
 * than reported.
 * */

_GLCompute
__worksize("#1", "#1", "#1")
void t_dead_after_ret(_StorageBuffer u32* buf) {
	buf[0] = 1;
	return;
	buf[0] = 2;
}

_TaskEXT
__worksize("#32", "#1", "#1")
void t_dead_after_emit(_StorageBuffer u32* buf) {
	aclspv_emit_mesh_tasks(buf[0], 1, 1);
	buf[0] = 3;
}

_AnyHitKHR
void t_dead_after_term(_StorageBuffer u32* buf) {
	aclspv_terminate_ray();
	buf[0] = 4;
}
