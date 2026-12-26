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

#ifndef	aclspv_decor_h
#define aclspv_decor_h

/** @file decor.h
 *
 * the interface decorations an entry-point argument may carry: where the
 * shader reads and writes it, and how two shader stages hand it over.
 *
 * every macro here is a declaration marker. it says nothing about the storage
 * class — that is `aclspv-dev/storage_class.h` — and nothing about the type.
 * */

/** @name location
 *
 * `Location`, the index the API binds an interface variable at.
 *
 * a shader gives an `Input` / `Output` argument a location or a built-in,
 * never both. an argument with neither reads at location 0.
 *
 * the value is pasted into the annotation text, so it is carried as text:
 * `_Location("0")`. a `Location(n)` enumerant exists for `n`; the reserved
 * names stop at `_Location2`, because a shader with more hand-numbered
 * locations than that is better off with a constant of its own.
 * */
#define	_Location(location)	__attribute__((annotate("aclspv_location(" location ")")))

#define	_Location0	_Location("0")
#define	_Location1	_Location("1")
#define	_Location2	_Location("2")

/** @name built-ins
 *
 * `BuiltIn`, the value the implementation provides or consumes rather than
 * the API.
 *
 * a shader gives an `Input` / `Output` argument a built-in or a location,
 * never both. one name per `SpvBuiltIn_` this compiler accepts; the value is
 * baked here, so a shader does not have to include spirv-header.
 *
 * Requirement: the Vulkan lane accepts `Input` and `Output` built-ins.
 * Requirement: the OpenCL Kernel lane accepts `Input` only.
 * */
#define	_BuiltIn(num)		__attribute__((annotate("aclspv_bltin(" num ")")))

/** the vertex and mesh stages. */
#define	_Position		_BuiltIn("0")
#define	_PointSize		_BuiltIn("1")
#define	_ClipDistance		_BuiltIn("3")
#define	_CullDistance		_BuiltIn("4")
#define	_Layer			_BuiltIn("9")
#define	_ViewportIndex		_BuiltIn("10")
#define	_VertexIndex		_BuiltIn("42")
#define	_InstanceIndex		_BuiltIn("43")

/** the geometry stage. */
#define	_PrimitiveId		_BuiltIn("7")
#define	_InvocationId		_BuiltIn("8")

/** tessellation. */
#define	_TessLevelOuter		_BuiltIn("11")
#define	_TessLevelInner		_BuiltIn("12")
#define	_TessCoord		_BuiltIn("13")
#define	_PatchVertices		_BuiltIn("14")

/** the fragment stage. */
#define	_FragCoord		_BuiltIn("15")
#define	_PointCoord		_BuiltIn("16")
#define	_FrontFacing		_BuiltIn("17")
#define	_SampleId		_BuiltIn("18")
#define	_SamplePosition		_BuiltIn("19")
#define	_SampleMask		_BuiltIn("20")
#define	_FragDepth		_BuiltIn("22")
#define	_HelperInvocation	_BuiltIn("23")

/** the invocation's place in the dispatch, as OpenCL names it. */
#define	_NumWorkgroups		_BuiltIn("24")
#define	_WorkgroupSize		_BuiltIn("25")
#define	_WorkgroupId		_BuiltIn("26")
#define	_LocalInvocationId	_BuiltIn("27")
#define	_GlobalInvocationId	_BuiltIn("28")
#define	_LocalInvocationIndex	_BuiltIn("29")
#define	_WorkDim		_BuiltIn("30")
#define	_GlobalSize		_BuiltIn("31")
#define	_EnqueuedWorkgroupSize	_BuiltIn("32")
#define	_GlobalOffset		_BuiltIn("33")
#define	_GlobalLinearId		_BuiltIn("34")

/** the subgroup. */
#define	_SubgroupSize		_BuiltIn("36")
#define	_SubgroupMaxSize	_BuiltIn("37")
#define	_NumSubgroups		_BuiltIn("38")
#define	_NumEnqueuedSubgroups	_BuiltIn("39")
#define	_SubgroupId		_BuiltIn("40")
#define	_SubgroupLocalInvocationId	_BuiltIn("41")

/** the ray generation stage: the launch index and the launch size, as uvec3. */
#define	_LaunchIdKHR		_BuiltIn("5319")
#define	_LaunchSizeKHR		_BuiltIn("5320")

/** the ray tracing stages: the ray, the object, and the hit.
 *
 * `_ObjectToWorldKHR` and `_WorldToObjectKHR` are 4x3 matrices (4 columns of
 * 3-component float vectors) -- a `__col_major struct { f3 c[4]; }` (a column
 * is `f3`). the validator checks the matrix shape. */
#define	_WorldRayOriginKHR	_BuiltIn("5321")
#define	_WorldRayDirectionKHR	_BuiltIn("5322")
#define	_ObjectRayOriginKHR	_BuiltIn("5323")
#define	_ObjectRayDirectionKHR	_BuiltIn("5324")
#define	_RayTminKHR		_BuiltIn("5325")
#define	_RayTmaxKHR		_BuiltIn("5326")
#define	_InstanceCustomIndexKHR	_BuiltIn("5327")
#define	_ObjectToWorldKHR	_BuiltIn("5330")
#define	_WorldToObjectKHR	_BuiltIn("5331")
#define	_HitKindKHR		_BuiltIn("5333")
#define	_IncomingRayFlagsKHR	_BuiltIn("5351")
#define	_RayGeometryIndexKHR	_BuiltIn("5352")

/** @name interpolation
 *
 * how a value is interpolated between the vertices whose fragments it reaches.
 *
 * `flat` takes the value of one provoking vertex and interpolates nothing;
 * `noperspective` interpolates linearly in screen space rather than
 * perspective-correctly.
 * */
#define	_Flat			__attribute__((annotate("aclspv_flat")))
#define	_NoPerspective		__attribute__((annotate("aclspv_noperspective")))

/** @name descriptor set and binding
 *
 * `DescriptorSet` / `Binding`, the two halves of a descriptor's address.
 *
 * they apply to a `Uniform` / `StorageBuffer` / `UniformConstant` argument.
 * the set has the same form as a location: text, plus a `_Set0` … `_Set2`
 * for the common ones.
 * */
#define	_Set(set)		__attribute__((annotate("aclspv_set(" set ")")))
#define	_Binding(idx)		__attribute__((annotate("aclspv_bind_idx(" idx ")")))

#define	_Set0			_Set("0")
#define	_Set1			_Set("1")
#define	_Set2			_Set("2")

/** @name layout and stride
 *
 * the block layout of a pointer's pointee — `SpvDecoration_*` offsets — and
 * the step between two of its elements in bytes.
 * */
#define	_Layout(layout)		__attribute__((annotate("aclspv_layout(" layout ")")))
#define	_ArrayStride(bytes)	__attribute__((annotate("aclspv_arr_stride(" bytes ")")))

#endif
