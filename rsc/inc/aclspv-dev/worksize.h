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

#ifndef	aclspv_worksize_h
#define aclspv_worksize_h

/** @file worksize.h
 *
 * `aclspv_wrkgroup_size_id(x, y, z)` — the entry point's workgroup size, with
 * an operand that may be a specialization constant.
 *
 * it works in BOTH lanes: the Vulkan/shader lane (`GLCompute`) and the OpenCL
 * Kernel lane (`Kernel`) read the same annotation. on any other execution model
 * it is ignored.
 *
 * @name operands
 *
 * each operand is TEXT carrying its sigil, because the sigil is part of the
 * annotation:
 *
 *	`#n`	a literal, lowering to a plain `OpConstant`
 *	`&n`	a specialization-constant id, lowering to `OpSpecConstant`
 *
 * the three are decided INDEPENDENTLY. one call may carry both kinds, and then
 * the execution mode is the id form — the operands of `LocalSizeId` are ids:
 *
 *	__worksize("&1", "#2", "#4")
 *
 *	    OpExecutionModeId %t LocalSizeId %18 %int_2 %int_4
 *	             %18 = OpSpecConstant %int 1
 *
 * an ALL-LITERAL call stays the plain form:
 *
 *	__worksize("#1", "#2", "#4")
 *
 *	    OpExecutionMode %t LocalSize
 *
 * @name requirements
 *
 * Requirement: in the Vulkan lane a `GLCompute` entry point must state one; see
 * the `aclspv_wrkgroup_size` rule in aclang.
 *
 * Requirement: a `&` operand is a specialization-constant id, and
 * `LocalSizeId` is declared from SPIR-V 1.2 on. a call with ANY `&` is therefore
 * refused below 1.2.
 *
 * an all-literal call carries no such bound, whatever the module version.
 * */

/** @param x	the workgroup's width, as `#n` or `&n`
 * @param y	its height
 * @param z	its depth
 * */
#define	__worksize(x, y, z)	\
	__attribute__((annotate("aclspv_wrkgroup_size_id(" x ", " y ", " z ")")))

#endif
