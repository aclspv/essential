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

#ifndef	aclcfg_ptr_h
#define aclcfg_ptr_h

#include <acldef.h>
#include <aclspv.h>

ae2f_inline_f static aclspv_wrd_t s_aclcfg_get_ptrsz(h_aclspv_ctx_t h) {
	switch(h->m_usrcfg.m_mdl_addr) {
		default:
			return 0;
		case SpvAddressingModelPhysical32:
			return 4;
		case SpvAddressingModelPhysical64:	
		case SpvAddressingModelPhysicalStorageBuffer64:
			return 8;
	}

	ae2f_unreachable();
}

/** can a FUNCTION-storage variable hold a pointer whose pointee is in
 * `c_pointee_sc`, under the context's addressing model?
 *
 * PHYSICAL addressing (Physical32 / Physical64 / PhysicalStorageBuffer64)
 * allows a pointer value in a variable for every pointee class.
 *
 * LOGICAL addressing allows it only when the `VariablePointersStorageBuffer`
 * capability is declared, and even then only for a StorageBuffer or
 * Workgroup pointee — every other class is refused by spirv-val.
 *
 * this is a MODEL predicate: a caller that wants the pointer as a value
 * anyway (a parameter, a temporary) keeps it in SSA and never asks here;
 * the question only decides whether the pointer can be copied into a
 * variable. */
ae2f_inline_f static aclspv_bool_t aclcfg_ptr_in_var_ok(
		enum SpvStorageClass_	c_pointee_sc,
		const h_aclspv_ctx_t	h_ctx
		) {
	switch(h_ctx->m_usrcfg.m_mdl_addr) {
		case SpvAddressingModelPhysical32:
		case SpvAddressingModelPhysical64:
		case SpvAddressingModelPhysicalStorageBuffer64:
			return 1;

		case SpvAddressingModelLogical:
			break;

		default:
			return 0;
	}

	if(c_pointee_sc != SpvStorageClassStorageBuffer
			&& c_pointee_sc != SpvStorageClassWorkgroup)
		return 0;

	return (aclspv_bool_t)(
			aclspv_chck_capability_from_ctx(h_ctx
				, SpvCapabilityVariablePointersStorageBuffer)
			|| aclspv_chck_capability_from_ctx(h_ctx
				, SpvCapabilityVariablePointers));
}

#endif
