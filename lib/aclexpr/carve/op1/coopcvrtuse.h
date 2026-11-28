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

#ifndef	aclexpr_carve_op1_coopcvrtuse_h
#define	aclexpr_carve_op1_coopcvrtuse_h

#include <aclutil/scale.h>
#include <util/log.h>

#include <aclexpr.h>
#include <aclexpr/carve/api.h>
#include <aclexpr/op.h>

#include <aclmem.h>

/** the cooperative-matrix use conversion carve:
 * `OpCooperativeMatrixConvertUseEXT`.
 *
 * `SPV_EXT_cooperative_matrix_maintenance1` allows the two types to differ in
 * their USE and nowhere else — the SAME component (or an integer differing
 * only in signedness), the same SCOPE, and a shape that is either equal or,
 * with the `CooperativeMatrixTransposeEXT` decoration, mirrored. the use
 * direction is fixed too: an accumulator becomes A or B, and A or B becomes an
 * accumulator.
 *
 * the decoration is emitted on the RESULT id, because the extension decorates
 * the instruction rather than a type.
 * */
aclspv_bool_t aclexpr_carve1_coopcvrtuse(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 1),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		);

#endif
