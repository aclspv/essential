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

#ifndef	aclexpr_carve_opn_coop_h
#define	aclexpr_carve_opn_coop_h

#include <aclexpr/carve/api.h>

/** the cooperative load / store carve.
 *
 * `OpCooperativeMatrixLoadKHR` and `OpCooperativeMatrixStoreKHR` take the
 * memory layout and the stride as IDS of 32-bit integer constants, not as
 * literals and not as decorations: a cooperative matrix is opaque, so the
 * buffer cannot describe it.
 *
 * the layout comes from the matrix type's declaration (`aclspv_rowmgr` |
 * `aclspv_colmgr`), and the stride is the spelled one when the call names it,
 * or the type's own step — the same value a `MatrixStride` would be.
 * */
aclspv_bool_t aclexpr_carve_opn_coop(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 2),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		);

#endif
