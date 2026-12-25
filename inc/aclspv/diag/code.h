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

#ifndef	aclspv_diag_code_h
#define aclspv_diag_code_h

#include <aclspv/wrd.h>

enum ACLSPV_DIAG_CODE_ {
	ACLSPV_DIAG_CODE_NONE = 0,

	/** every ABORT diagnostic carries this code; the abort reason lives in
	 * `m_err` (`ACLSPV_COMPILE_ABORT_REASON_*`) instead. */
	ACLSPV_DIAG_CODE_ABORTED,

	/** a WorkgroupSize id form needs SPIR-V 1.2 or later. */
	ACLSPV_DIAG_CODE_NOIMPL_V_WRKGROUP_SIZE,

	/** the caller asked for explicit extinst imports, and this one is absent. */
	ACLSPV_DIAG_CODE_NOIMPL_EXTINST,

	/** clang emitted an error diagnostic and the context kills on diagnostics. */
	ACLSPV_DIAG_CODE_DIAG_ERR,

	/** clang emitted a fatal diagnostic and the context kills on diagnostics. */
	ACLSPV_DIAG_CODE_DIAG_FTAL,

	/** the caller could not satisfy a Vulkan extension the image path needs. */
	ACLSPV_DIAG_CODE_NO_VK_EXT,

	/** a required capability is not enabled in this context. */
	ACLSPV_DIAG_CODE_NOIMPL_CAPABILITY,

	/** a required extension is not enabled in this context. */
	ACLSPV_DIAG_CODE_NOIMPL_EXTENSION,

	/** a function-local value is read before any store reaches the read. */
	ACLSPV_DIAG_CODE_UNASSIGNED_VALUE,

	/** a call graph cycle the target cannot express. */
	ACLSPV_DIAG_CODE_RECURSIVE_CALL,

	/** a compiler-reserved/builtin function carries a user body. */
	ACLSPV_DIAG_CODE_BUILTIN_BODY,

	/** cooperative-matrix operands are unknown specialization constants. */
	ACLSPV_DIAG_CODE_COOP_SPECID_UNKNOWN,

	/** a while/for statement is missing a component the emitter needs. */
	ACLSPV_DIAG_CODE_WHILE_LACK_COMPONENTS,
	ACLSPV_DIAG_CODE_FOR_LACK_COMPONENTS,

	/** a switch statement is missing a selector/body or has an invalid case. */
	ACLSPV_DIAG_CODE_SWITCH_LACK_COMPONENTS,
	ACLSPV_DIAG_CODE_SWITCH_SELECTOR_INVAL,
	ACLSPV_DIAG_CODE_SWITCH_CASE_INVAL,

	/** a WorkgroupSize specialization constant is not an integer scalar. */
	ACLSPV_DIAG_CODE_WORKGROUP_SIZE_NO_INT,

	/** an argument annotation gives no usable storage class. */
	ACLSPV_DIAG_CODE_STORAGE_CLASS_UNDEFINED,

	/** an if condition produced no value. */
	ACLSPV_DIAG_CODE_IF_COND_INVAL,

	/** a later pass defines a function this module already imported. */
	ACLSPV_DIAG_CODE_IMPORT_DEFINED,

	/** a subobject destructor is not inlinable. */
	ACLSPV_DIAG_CODE_SUBOBJECT_DTOR_NOT_INLINE,

	/** a deferred body remains, and no compiled source can complete it. */
	ACLSPV_DIAG_CODE_HOST_PENDING,

	/** the context's addressing model is not a known SPIR-V model. */
	ACLSPV_DIAG_CODE_INVALID_ADDR_MODEL,

	/** the addressing and memory models cannot be paired. */
	ACLSPV_DIAG_CODE_INVALID_MDL_COMBO,

	/** an annotation matched its tag but not the expected argument form. */
	ACLSPV_DIAG_CODE_MALFORMED_ANNOTATION,

	/** a GLCompute/WorkgroupSize entry point states no workgroup size. */
	ACLSPV_DIAG_CODE_WORKGROUP_SIZE_MISSING,

	/** a geometry entry point states no input topology, no output topology,
	 * or no output vertex count. */
	ACLSPV_DIAG_CODE_GEOMETRY_MODE_MISSING,

	/** a tessellation evaluation entry point states no primitive or no
	 * spacing. */
	ACLSPV_DIAG_CODE_TESS_MODE_MISSING,

	/** an `OutputVertices`-carrying stage (`_OutVertices(n)`) declares no
	 * output vertex count. */
	ACLSPV_DIAG_CODE_GEOMETRY_OUT_VTX_INVAL,

	/** a tessellation control entry point declares no `_OutVertices(n)`
	 * patch size. */
	ACLSPV_DIAG_CODE_TESS_PATCH_SIZE_INVAL,

	/** a physical pointer step the addressing model/storage class cannot spell. */
	ACLSPV_DIAG_CODE_PHYSICAL_PTR_ARITH_UNSUPPORTED,

	/** a malformed compile input the old MET_INVAL status named. */
	ACLSPV_DIAG_CODE_MET_INVAL,

	/** a break/continue outside the construct that owns it. */
	ACLSPV_DIAG_CODE_MET_INVAL_BRK,
	ACLSPV_DIAG_CODE_MET_INVAL_CONTINUE,

	/** an entry point whose argument list clang cannot describe. */
	ACLSPV_DIAG_CODE_MET_INVAL_ENTP_ARGS,

	/** a body statement that has no usable kind. */
	ACLSPV_DIAG_CODE_MET_INVAL_BODY_NOKIND,

	/** a goto target that is not a label. */
	ACLSPV_DIAG_CODE_MET_INVAL_GOTO_NOT_LABEL,

	/** a variable declaration whose type is unknown. */
	ACLSPV_DIAG_CODE_MET_INVAL_TYPE_NOT_KNOWN,

	/** a variable initializer the expression evaluator could not take. */
	ACLSPV_DIAG_CODE_MET_INVAL_BODY_VARDECL_GET_EXPR,

	/** one name declared twice with different function types. */
	ACLSPV_DIAG_CODE_MET_INVAL_FN_REDECL,

	/** a pointer operand was required and the register/value is not one. */
	ACLSPV_DIAG_CODE_NOT_A_POINTER,

	/** a pointer arithmetic/compare form the addressing model cannot spell. */
	ACLSPV_DIAG_CODE_POINTER_ARITHMETIC,

	/** an atomic's memory-semantics word asks for an order the instruction
	 * cannot carry: `Acquire` / `AcquireRelease` on a store-only shape
	 * (`aclspv_atom_store` is the whole set), or a non-Relaxed order that
	 * names no storage-class bit while the context is the Vulkan lane. */
	ACLSPV_DIAG_CODE_ATOM_SEMANTICS,

	/** the mesh stages (`TaskEXT` / `MeshEXT`) need SPIR-V 1.4 or later: their
	 * capability is defined by `SPV_EXT_mesh_shader`, which the validator
	 * only accepts from 1.4 on. */
	ACLSPV_DIAG_CODE_NOIMPL_V_MESH_EXEC,

	/** a `TaskPayloadWorkgroupEXT` storage class names a stage that is not
	 * one of the mesh stages; its capability would never be declared. */
	ACLSPV_DIAG_CODE_MESH_PAYLOAD_STAGE_INVAL,

	/** the `MeshEXT` stage is not lowered yet: its output topology, count
	 * and primitive count are not emitted, so the module would be invalid. */
	ACLSPV_DIAG_CODE_NOIMPL_MESH_EXT,

	/** a statement follows a terminator statement (`return`, `break`, `goto`,
	 * `aclspv_emit_mesh_tasks`) with no path reaching it, under
	 * `ACLSPV_CTX_FLAG0_ERROR_CODE_AFTER_TERM`. */
	ACLSPV_DIAG_CODE_CODE_AFTER_TERM,

	/** `aclspv_emit_mesh_tasks` in an entry point that is not `TaskEXT`.
	 * the instruction is declared for the task stage only. */
	ACLSPV_DIAG_CODE_MESH_EMIT_STAGE_INVAL,

	/** the ray terminator builtins (`aclspv_ignore_intersection`,
	 * `aclspv_terminate_ray`) in an entry point that is not `AnyHitKHR`.*/
	ACLSPV_DIAG_CODE_RAY_TERMINATE_STAGE_INVAL,

	/** `aclspv_report_intersection` in an entry point that is not
	 * `IntersectionKHR`. */
	ACLSPV_DIAG_CODE_RAY_REPORT_STAGE_INVAL,

	/** `aclspv_trace_ray` in an entry point that is not RayGenerationKHR,
	 * ClosestHitKHR or MissKHR. */
	ACLSPV_DIAG_CODE_RAY_TRACE_STAGE_INVAL,

	/** `aclspv_execute_callable` in an entry point that is not
	 * RayGenerationKHR, ClosestHitKHR, MissKHR or CallableKHR. */
	ACLSPV_DIAG_CODE_RAY_CALLABLE_STAGE_INVAL,

	/** the address of a POINTER VALUE was taken, but under this addressing
	 * model a Function variable cannot hold a pointer (SPIR-V Logical
	 * addressing without the variable-pointers capability; Physical and
	 * PhysicalStorageBuffer64 do allow it). */
	ACLSPV_DIAG_CODE_PTR_VAR_UNSUPPORTED,

	/** a body statement kind this compiler does not implement (`do`/`while`,
	 * `asm`, a stray `case`/`default` label, or any statement kind outside
	 * the ones the emitter lowers). the body emitter used to log it and
	 * recurse past it; it is refused now instead of silently dropping the
	 * statement's effect. */
	ACLSPV_DIAG_CODE_NOIMPL_BODY_STMT
};


typedef aclspv_wrd_t	aclspv_diag_code_t;

#endif
