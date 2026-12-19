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
#include <aclspv/int.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>

/** the ray tracing interface storage classes on entry-point arguments.
 *
 * the ray generation stage may write a `_RayPayloadKHR` / `_CallableDataKHR`
 * and read a `_ShaderRecordBufferKHR` (read-only). each lowers the way a
 * `_Workgroup` argument does; the validator checks which stage may use which
 * class.
 * */

typedef __vec(u32, 3) u32x3;

_RayGenerationKHR
void t_raygen(
    _Input _LaunchIdKHR u32x3* launch_id,
    _RayPayloadKHR i32* payload,
    _CallableDataKHR i32* callable,
    _ShaderRecordBufferKHR i32* sbt,
    _StorageBuffer u32* out
) {
    u32x3 id = *launch_id;

    *payload = sbt[0];
    *callable = (i32)id[0];
    out[0] = (u32)sbt[0];
}
