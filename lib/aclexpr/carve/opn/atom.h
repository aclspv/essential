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

#ifndef	aclexpr_carve_opn_atom_h
#define	aclexpr_carve_opn_atom_h

#include <aclexpr/carve/api.h>

/** `aclspv_atom_*` — the SPIR-V 3.3.18 atomic instructions.
 *
 * the scale carries the value operands (the pointer and the value(s)); the
 * scope / memory-semantics words ride in its meta extras. the concrete SpvOp
 * is chosen from the pointee type:
 *
 *  - `min` / `max` become the signed or unsigned form by pointee signedness;
 *  - `add` / `min` / `max` become the F*EXT form for a floating pointee, and
 *    the matching extension + capability are added on first use;
 *  - every other form has one opcode and is rejected on a pointee it cannot
 *    take (e.g. a bitwise atomic on a float).
 *
 * 32- and 64-bit scalars are accepted; 64-bit integer atomics add
 * `Int64Atomics`, and 32/64-bit floating-point atomics add the extension's
 * `AtomicFloat32*EXT` / `AtomicFloat64*EXT` capability.
 * */
aclspv_bool_t aclexpr_carve_opn_atom(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + ACLEXPR_ATOM_MAX_VAL),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, ACLEXPR_ATOM_MAX_VAL + ACLEXPR_ATOM_MAX_CONST),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		);

/** the OpenCL lane: the same core atomic opcodes, with the OpenCL pointee and
 * storage-class restrictions. */
aclspv_bool_t aclexpr_carve_opn_atom_cl(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + ACLEXPR_ATOM_MAX_VAL),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, ACLEXPR_ATOM_MAX_VAL + ACLEXPR_ATOM_MAX_CONST),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		);

#endif
