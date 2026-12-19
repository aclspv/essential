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

#ifndef	aclspv_ray_h
#define	aclspv_ray_h

#include "./flt.h"
#include "./int.h"
#include "./vec.h"

/** @file ray.h
 *
 * the ray tracing pipeline's builtins, one per instruction, and the
 * acceleration structure type marker.
 *
 * they have no definition on purpose: the compiler recognises the call by
 * spelling and emits the instruction in place, so no symbol is ever created
 * and no body is ever looked for.
 *
 * `aclspv_ignore_intersection` and `aclspv_terminate_ray` are the any-hit
 * stage's TERMINATORS: the first continues with the next candidate, the second
 * accepts the hit. a statement written after either is unreachable (dropped,
 * or a `CODE_AFTER_TERM` reject under
 * `ACLSPV_CTX_FLAG0_ERROR_CODE_AFTER_TERM`).
 *
 * `aclspv_report_intersection` is the intersection stage's candidate report:
 * `OpReportIntersectionKHR`, returning whether the candidate is accepted.
 *
 * Requirement: the enclosing entry point is the any-hit stage (`_AnyHitKHR`).
 * a call in another entry point is refused (`RAY_TERMINATE_STAGE_INVAL`).
 *
 * Requirement: the `RayTracingKHR` capability and the `SPV_KHR_ray_tracing`
 * extension are added on first use unless the caller owns capabilities and
 * extensions itself.
 * @{
 * */

/** @name acceleration structure
 *
 * `OpTypeAccelerationStructureKHR` has no c spelling, so the type is a `void*`
 * handle whose MARKER makes it — the sampler style. the handle lives in a
 * `_UniformConstant` argument.
 *
 *   typedef __accel_structure void* accel_t;
 * */
#define	__accel_structure	__attribute__((annotate("aclspv_accel_struct_khr")))

/** OpIgnoreIntersectionKHR: ignore this intersection and continue with the
 * next candidate. a terminator. */
void aclspv_ignore_intersection(void);

/** OpTerminateRayKHR: accept this hit. a terminator. */
void aclspv_terminate_ray(void);

/** OpReportIntersectionKHR: the intersection stage reports a candidate hit.
 *
 * @param hit		the hit distance, a 32-bit float scalar
 * @param hit_kind	the kind of hit (procedural hit types), a 32-bit
 *			unsigned int scalar
 * @return		`_Bool`: true when the candidate should reach the any-hit
 *			stage
 *
 * Requirement: the enclosing entry point is the intersection stage
 * (`_IntersectionKHR`). a call in another entry point is refused
 * (`RAY_REPORT_STAGE_INVAL`). */
_Bool aclspv_report_intersection(f32 hit, u32 hit_kind);

/** OpTraceRayKHR: cast a ray from a ray generation / closest hit / miss stage.
 *
 * @param accel		the acceleration structure, a `__accel_structure` handle
 * @param ray_flags	`SpvRayFlagsMask`
 * @param cull_mask	which geometry instances the ray may hit
 * @param sbt_offset	shader binding table offset
 * @param sbt_stride	shader binding table stride
 * @param miss_index	the miss shader index
 * @param ray_origin	the ray origin
 * @param ray_tmin	the ray's minimum distance
 * @param ray_direction	the ray direction
 * @param ray_tmax	the ray's maximum distance
 * @param payload	a `_RayPayloadKHR` (or `_IncomingRayPayloadKHR`) variable
 *
 * Requirement: the enclosing entry point is RayGenerationKHR, ClosestHitKHR
 * or MissKHR; a call in another entry point is refused
 * (`RAY_TRACE_STAGE_INVAL`). */
void aclspv_trace_ray(
		void*		accel,
		u32		ray_flags,
		u32		cull_mask,
		u32		sbt_offset,
		u32		sbt_stride,
		u32		miss_index,
		__vec(f32, 3)	ray_origin,
		f32		ray_tmin,
		__vec(f32, 3)	ray_direction,
		f32		ray_tmax,
		void*		payload);

/** OpExecuteCallableKHR: call a callable shader.
 *
 * @param sbt_index	the callable's shader binding table index
 * @param callable_data	a `_CallableDataKHR` (or `_IncomingCallableDataKHR`)
 *			variable
 *
 * Requirement: the enclosing entry point is RayGenerationKHR, ClosestHitKHR,
 * MissKHR or CallableKHR; a call in another entry point is refused
 * (`RAY_CALLABLE_STAGE_INVAL`). */
void aclspv_execute_callable(u32 sbt_index, void* callable_data);

/** @} */

#endif
