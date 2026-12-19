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
#include <aclspv/ray.h>
#include <aclspv/storage_class.h>

/** the any-hit stage.
 *
 * `_AnyHitKHR` selects the execution model: the module carries the
 * `RayTracingKHR` capability and the `SPV_KHR_ray_tracing` extension. the
 * stage ends its invocation with `aclspv_ignore_intersection`
 * (`OpIgnoreIntersectionKHR`) or `aclspv_terminate_ray` (`OpTerminateRayKHR`),
 * both terminators.
 * */

_AnyHitKHR
void t_anyhit(
    _IncomingRayPayloadKHR i32* payload,
    _HitAttributeKHR i32* attrib
) {
    if (*attrib == 0)
        aclspv_ignore_intersection();

    *payload = *attrib;
    aclspv_terminate_ray();
}
