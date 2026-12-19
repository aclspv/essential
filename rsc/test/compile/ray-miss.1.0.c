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

/** the miss stage.
 *
 * `_MissKHR` selects the execution model: the module carries the
 * `RayTracingKHR` capability and the `SPV_KHR_ray_tracing` extension. the
 * stage reads the ray direction built-in, its incoming payload and the shader
 * record, and may trace another ray or call a callable.
 * */

typedef __accel_structure void* accel_t;
typedef __vec(f32, 3) f32x3;

_MissKHR
void t_miss(
    _UniformConstant accel_t accel,
    _Input _WorldRayDirectionKHR f32x3* dir,
    _IncomingRayPayloadKHR i32* payload,
    _CallableDataKHR i32* callable,
    _ShaderRecordBufferKHR i32* sbt
) {
    f32x3 d = *dir;
    f32x3 o = { 0.0f, 0.0f, 0.0f };

    *payload = sbt[0] + (i32)d[0];
    *callable = *payload;
    aclspv_execute_callable(0, callable);
    aclspv_trace_ray(accel, 0, 0xff, 0, 0, 0, o, 0.0f, d, 100.0f, payload);
}
