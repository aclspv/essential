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

#include <aclspv/decor.h>
#include <aclspv/entrypoint.h>
#include <aclspv/flt.h>
#include <aclspv/int.h>
#include <aclspv/ray.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>

/** the ray generation stage casting a ray and calling a callable.
 *
 * `aclspv_trace_ray` -> `OpTraceRayKHR` (with the acceleration structure
 * handle, the ray, and the payload variable); `aclspv_execute_callable` ->
 * `OpExecuteCallableKHR`. neither is a terminator: the block continues.
 * */

typedef __accel_structure void* accel_t;
typedef __vec(f32, 3) f32x3;
typedef __vec(u32, 3) u32x3;

_RayGenerationKHR
void t_raygen_trace(
    _UniformConstant accel_t accel,
    _Input _LaunchIdKHR u32x3* launch_id,
    _RayPayloadKHR i32* payload,
    _CallableDataKHR i32* callable
) {
    f32x3 o = {0.0f, 0.0f, 0.0f};
    f32x3 d = {0.0f, 0.0f, 1.0f};
    u32x3 id = *launch_id;

    aclspv_trace_ray(accel, 0, 0xff, 0, 0, 0, o, 0.0f, d, 100.0f, payload);
    *callable = (i32)id[0];
    aclspv_execute_callable(0, callable);
    *payload = 1;
}
