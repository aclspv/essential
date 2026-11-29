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
 * See the LICENSE file for the full license text, including LLVM Exceptions.
 */

#ifndef	aclexpr_carve_opn_group_h
#define	aclexpr_carve_opn_group_h

#include <aclexpr/carve/api.h>

/** `aclspv_grp_*` / `aclspv_subgrp_*` — SPIR-V 3.3.21 group and subgroup
 * instructions.
 *
 * the scale carries the value operands; the execution scope, the
 * `GroupOperation` word, the operand shape, the result rule and the operand
 * kinds ride its meta extras, all of them decided by the builtin's table
 * entry at visit time. the carve does the part that needs the module:
 *
 *  - fold the `GroupOperation` word into a literal operand, which is what the
 *    instruction takes there, and make the scope the u32 an `IdScope` wants;
 *  - check every operand against the kind the instruction declares;
 *  - add the capability and the extension the instruction needs. a KHR or EXT
 *    capability is added IMPLICITLY, together with the extension that defines
 *    it. a VENDOR name is never added: the AMD instructions are checked for
 *    their extension and capability and rejected without them, and the NV
 *    spelling of the partitioned extension is only RECOGNISED — and only when
 *    the build opted into it — so that a caller who declared it is not asked
 *    for the same thing twice.
 *  - emit the instruction with its value operands and the literal in the
 *    order SPIR-V defines.
 * */
aclspv_bool_t aclexpr_carve_opn_group(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + ACLEXPR_GROUP_MAX_VAL),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, ACLEXPR_GROUP_MAX_VAL + ACLEXPR_GROUP_MAX_CONST),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		);

#endif
