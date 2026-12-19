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

/** the intersection stage.
 *
 * `_IntersectionKHR` selects the execution model. the stage reports a
 * candidate hit with `aclspv_report_intersection` (`OpReportIntersectionKHR`),
 * whose result says whether the candidate should reach the any-hit stage.
 * */

typedef __vec(f32, 3) f32x3;

_IntersectionKHR
void t_intersection(
    _Input _WorldRayOriginKHR f32x3* origin,
    _Input _WorldRayDirectionKHR f32x3* dir,
    _Input _RayTminKHR f32* tmin,
    _HitAttributeKHR f32* attrib
) {
    f32x3 o = *origin;
    f32x3 d = *dir;
    f32 t = *tmin;

    if (aclspv_report_intersection(t + o[0] * d[0], 0))
        *attrib = o[1];
}
