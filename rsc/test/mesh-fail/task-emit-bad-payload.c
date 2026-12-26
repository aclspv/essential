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

#include <aclspv-dev/decor.h>
#include <aclspv-dev/entrypoint.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/mesh.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/worksize.h>

/** a task entry point naming an Input variable as the emit's payload. the
 * instruction takes a `_TaskPayloadWorkgroupEXT` variable only, so the module
 * is refused. */

_TaskEXT
__worksize("#32", "#1", "#1")
void t_bad_payload(
	_Input _LocalInvocationIndex u32* lid
) {
	aclspv_emit_mesh_tasks(1, 1, 1, lid);
}
