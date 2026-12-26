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
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/vec.h>
#include <aclspv-dev/worksize.h>

/** a task stage that writes its workgroup's payload.
 *
 * `_TaskEXT` is the mesh-pipeline producer: it runs once per workgroup and
 * hands its `_TaskPayloadWorkgroupEXT` to the `_MeshEXT` that follows. the
 * module carries `MeshShadingEXT` / `SPV_EXT_mesh_shader`, and the stage
 * states its workgroup size like GLCompute does.
 * */

typedef __vec(u32, 3) u32x3;

_TaskEXT
__worksize("#32", "#1", "#1")
void t_task(
	_TaskPayloadWorkgroupEXT i32* payload,
	_Input _WorkgroupId u32x3* gid,
	_Input _LocalInvocationIndex u32* lid
) {
	u32x3 g = *gid;

	*payload = (i32)(g[0] + *lid);
}
