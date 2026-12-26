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

#ifndef	aclspv_geomode_h
#define aclspv_geomode_h

/** every name here is built on the raw `__execmode0` … `__execmode3`. */
#include <aclspv-dev/execmode.h>

/** @file geomode.h
 *
 * the execution modes the geometry and tessellation stages cannot be written
 * without, one name per `SpvExecutionMode_`.
 *
 * every name here pastes the mode's number into the raw
 * `aclspv_execmode0` … `aclspv_execmode3` of `aclspv-dev/execmode.h`, so the two
 * spellings are the same attribute and a shader may mix them.
 *
 * a geometry entry point names ONE input topology, ONE output topology and
 * `_OutVertices(n)`; a tessellation evaluation entry point names ONE
 * primitive and ONE spacing. the compiler checks those, see the
 * `aclspv_execmodel` rule in aclang.
 *
 * the mode is put on the ENTRY POINT annotation list, next to the
 * `aclspv_execmodel` that names the stage:
 *
 *   _Geometry
 *   _Triangles
 *   _OutputTriangleStrip
 *   _OutVertices("3")
 *   void gs_main(...) { ... }
 * */

/** @name geometry input topology
 *
 * how the geometry stage receives the primitives the stage before it wrote.
 * @{
 * */
#define	_InputPoints		__execmode0("19")
#define	_InputLines		__execmode0("20")
#define	_InputLinesAdjacency	__execmode0("21")
#define	_Triangles		__execmode0("22")
#define	_InputTrianglesAdjacency __execmode0("23")
/** @} */

/** @name geometry output topology
 *
 * how the geometry stage hands its primitives on.
 * @{
 * */
#define	_OutputPoints		__execmode0("27")
#define	_OutputLineStrip	__execmode0("28")
#define	_OutputTriangleStrip	__execmode0("29")
/** @} */

/** the invocation's own ID inside a tessellation control patch. */
#define	_Invocations(n)		__attribute__((annotate("aclspv_num_invtx(" n ")")))

/** @name tessellation evaluation primitive
 *
 * the domain the evaluation stage tessellates.
 * @{
 * */
#define	_Quads			__execmode0("24")
#define	_Isolines		__execmode0("25")
/** @} */

/** @name tessellation spacing
 *
 * how the tessellation factors are laid out along an edge.
 * @{
 * */
#define	_SpacingEqual		__execmode0("1")
#define	_SpacingFractionalEven	__execmode0("2")
#define	_SpacingFractionalOdd	__execmode0("3")
/** @} */

/** @name tessellation vertex order
 *
 * the winding the generated triangles are given.
 * @{
 * */
#define	_VertexOrderCw		__execmode0("4")
#define	_VertexOrderCcw		__execmode0("5")
/** @} */

/** `PointMode` emits points instead of triangles. */
#define	_PointMode		__execmode0("10")

/** @name integer modes
 *
 * `OutputVertices`, `Invocations` and `VecTypeHint` take one
 * `LiteralInteger` and spir-v defines no id form for any of them — unlike
 * `LocalSize`, which has a separate `LocalSizeId` mode. their operand is
 * therefore a bare number with NO SIGIL — unlike `__execmodeN`, whose operands
 * carry `#` for a literal and `&` for an id. the value is still written as
 * text, the way every other declaration marker takes it: `_OutVertices("3")`.
 * `aclspv_num_outvtx("&1")` and `aclspv_num_outvtx("#3")` are both malformed,
 * because there is nothing an id could mean here.
 *
 * `_OutVertices(n)` is the patch size, which a geometry stage states as well.
 * `_VecTypeHint(n)` names a vector type for a load/store-capable kernel.
 * @{
 * */
#define	_OutVertices(n)		__attribute__((annotate("aclspv_num_outvtx(" n ")")))
#define	_VecTypeHint(n)		__attribute__((annotate("aclspv_hint_vec_ty(" n ")")))
/** @} */

#endif
