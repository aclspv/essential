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
#include <aclspv/mat.h>
#include <aclspv/ray.h>
#include <aclspv/storage_class.h>
#include <aclspv/vec.h>

/** the closest hit stage.
 *
 * `_ClosestHitKHR` selects the execution model: the module carries the
 * `RayTracingKHR` capability and the `SPV_KHR_ray_tracing` extension. the
 * stage reads its incoming payload, its hit attribute and the shader record,
 * and writes the payload back. no workgroup size and no execution mode is
 * required.
 * */

typedef __vec(f32, 3) f32x3;
typedef __vec(f32, 4) f32x4;

/** `_ObjectToWorldKHR` / `_WorldToObjectKHR` are 4x3 matrices: 4 columns of
 * 3-component vectors. the validator checks the shape. */
typedef __col_major struct { f32x3 c[4]; } f32m43;

_ClosestHitKHR
void t_closesthit(
    _Input _HitKindKHR u32* hit_kind,
    _Input _InstanceCustomIndexKHR u32* inst,
    _Input _ObjectRayOriginKHR f32x3* oo,
    _Input _RayTmaxKHR f32* tmax,
    _Input _ObjectToWorldKHR f32m43* o2w,
    _Input _WorldToObjectKHR f32m43* w2o,
    _IncomingRayPayloadKHR f32x4* payload,
    _HitAttributeKHR f32x3* attrib,
    _ShaderRecordBufferKHR i32* sbt
) {
    f32x3 a = *attrib;

    *payload = o2w->c[0] + w2o->c[1]
             + a + (f32)(*hit_kind + *inst + (u32)(*oo)[0] + (u32)*tmax)
             + (f32)sbt[0];
}
