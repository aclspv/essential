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

/** the ray generation stage.
 *
 * `_RayGenerationKHR` selects the execution model: the module carries the
 * `RayTracingKHR` capability and the `SPV_KHR_ray_tracing` extension, and the
 * stage reads its launch index and size through the `_LaunchIdKHR` /
 * `_LaunchSizeKHR` built-ins. no workgroup size and no execution mode is
 * required.
 * */

typedef __vec(u32, 3) u32x3;

_RayGenerationKHR
void t_raygen(
	_Input _LaunchIdKHR u32x3* launch_id,
	_Input _LaunchSizeKHR u32x3* launch_size,
	_StorageBuffer u32* out
) {
	u32x3 id = *launch_id;
	u32x3 sz = *launch_size;

	out[0] = id[0] + sz[0];
}
