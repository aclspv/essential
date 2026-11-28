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

#ifndef	aclexpr_carve_op2_matadd_h
#define	aclexpr_carve_op2_matadd_h

#include <aclutil/scale.h>
#include <util/log.h>

#include <aclexpr.h>
#include <aclexpr/carve/api.h>
#include <aclexpr/op.h>

#include <aclmem.h>

/** the element-wise matrix sum and difference carves.
 *
 * `aclspv_matadd(a, b)` is `OpFAdd` over the whole matrix and `aclspv_matsub`
 * is `OpFSub`: spir-v lets a float matrix be an arithmetic operand as a whole,
 * so no per-column construct is needed. c has no operator for either, which is
 * why they are calls.
 *
 * both operands must be the SAME matrix type — the sum of a 4x4 and a 4x3 has
 * no shape, and one of an ordinary and a cooperative matrix has no type, since
 * the two are different spir-v types.
 * */
aclspv_bool_t aclexpr_carve2_matadd(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 2),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		);

#endif
