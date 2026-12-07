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

#ifndef	aclspv_entrypoint_h
#define aclspv_entrypoint_h

/** @file entrypoint.h
 *
 * `aclspv_execmodel(N)`, with `N` a value of `SpvExecutionModel_`.
 *
 * the value is pasted into the annotation text, so it is carried as text:
 * `__entrypoint("5")`. the reserved names below paste the same numbers, so a
 * shader reads as the stage it means.
 * */

/** make a function entry point, by the execution model's SPIR-V number.
 *
 * `__entrypoint("0")` is a vertex entry point; `_Vertex` spells that.
 * */
#define __entrypoint(execution_model)	\
	__attribute__((annotate("aclspv_execmodel(" execution_model ")")))

/** @name reserved execution models
 *
 * one name per `SpvExecutionModel_`, spelled as that enumerant's postfix: the
 * `SpvExecutionModel` prefix dropped and nothing else changed, so the
 * `_GLCompute` of `SpvExecutionModel_GLCompute` stays `_GLCompute`.
 *
 * the value is baked here, so a shader does not have to include spirv-header
 * and does not have to know the numbering.
 *
 * the Vulkan-lane stages come first, then the Kernel lane's only model. the
 * mesh and ray stages follow; their enumerants carry a vendor suffix, and the
 * name keeps it (`SpvExecutionModel_TaskEXT` is `_TaskEXT`).
 * @{
 * */
#define	_Vertex			__entrypoint("0")
#define	_TessellationControl	__entrypoint("1")
#define	_TessellationEvaluation	__entrypoint("2")
#define	_Geometry		__entrypoint("3")
#define	_Fragment		__entrypoint("4")
#define	_GLCompute		__entrypoint("5")
#define	_Kernel			__entrypoint("6")

#define	_TaskEXT		__entrypoint("5364")
#define	_MeshEXT		__entrypoint("5365")
#define	_RayGenerationKHR	__entrypoint("5313")
#define	_IntersectionKHR	__entrypoint("5314")
#define	_AnyHitKHR		__entrypoint("5315")
#define	_ClosestHitKHR		__entrypoint("5316")
#define	_MissKHR		__entrypoint("5317")
#define	_CallableKHR		__entrypoint("5318")

/** @} */

#endif
