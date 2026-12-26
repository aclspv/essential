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

/**
 * `aclspv-dev/mesh.h`: the mesh pipeline's builtin surface.
 *
 * the header only DECLARES the builtin; the compiler recognises the call by
 * spelling and writes the instruction into the block. the emit is a
 * TERMINATOR: the task entry point ends there.
 * */

#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/mesh.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/worksize.h>

_TaskEXT
__worksize("#32", "#1", "#1")
void t_task(
	_TaskPayloadWorkgroupEXT i32* payload,
	_StorageBuffer u32* buf
) {
	u32 n = buf[0];

	*payload = (i32)n;
	aclspv_emit_mesh_tasks(n, 1, 1, payload);
}
