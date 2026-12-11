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

#ifndef	aclexpr_carve_op2_bitcast_extract_h
#define	aclexpr_carve_op2_bitcast_extract_h

#include <aclutil/scale.h>
#include <util/log.h>

#include <aclexpr.h>
#include <aclexpr/carve/api.h>
#include <aclexpr/op.h>

#include <aclmem.h>

/** the bit-field extract carve: `OpBitcastExtractEXT`.
 *
 * from `SPV_EXT_ocp_microscaling_types`: the bits of `Base` numbered in
 * `[Offset, Offset + width(result) - 1]` become the result, per component.
 * that is how a value narrower than a byte — an fp4, an fp6 — is read out of
 * the word that packs it.
 *
 * the instruction's own rules are the three checked here: the result is the
 * base's component COUNT, the base's components are WIDER than the result's,
 * and the offset is a scalar integer consumed as unsigned.
 *
 * the capability `BitcastExtractEXT` and the extension are declared on first
 * use, exactly as the microscaling TYPES declare theirs.
 * */
aclspv_bool_t aclexpr_carve2_bitcast_extract(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 2),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		);

#endif
