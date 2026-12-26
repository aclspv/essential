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
#include <aclspv-dev/flt.h>
#include <aclspv-dev/int.h>
#include <aclspv-dev/ray.h>
#include <aclspv-dev/storage_class.h>
#include <aclspv-dev/vec.h>

typedef __accel_structure void* accel_t;
typedef __vec(f32, 3) f32x3;

/** a ray generation entry point passing a `_CallableDataKHR` variable as the
 * trace ray payload. the payload must be a `_RayPayloadKHR` (or
 * `_IncomingRayPayloadKHR`) variable, so the module is refused. */

_RayGenerationKHR
void t_bad_payload(
	_UniformConstant accel_t accel,
	_CallableDataKHR i32* callable
) {
	f32x3 o = {0.0f, 0.0f, 0.0f};

	aclspv_trace_ray(accel, 0, 0xff, 0, 0, 0, o, 0.0f, o, 1.0f, callable);
}
