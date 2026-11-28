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

#ifndef	aclexpr_carve_op1_mattranspose_h
#define	aclexpr_carve_op1_mattranspose_h

#include <aclutil/scale.h>
#include <util/log.h>

#include <aclexpr.h>
#include <aclexpr/carve/api.h>
#include <aclexpr/op.h>

#include <aclmem.h>

/** the matrix transpose carve: `OpTranspose`.
 *
 * the result is the MIRROR-shaped matrix — an (r x c) operand gives a
 * (c x r) result — so the two types are checked against each other rather
 * than being one type. the component type is shared: a transpose moves
 * entries, it never converts them.
 *
 * a cooperative matrix is not transposed here: `OpTranspose` takes an
 * `OpTypeMatrix`, and a cooperative matrix is a different spir-v type.
 * */
aclspv_bool_t aclexpr_carve1_mattranspose(
		struct aclexpr_visit_data	ae2fcc_arg_sarr_restrict(rdwr_data, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_prv_idval, 1),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_prv_extra, 1),
		aclspv_wrd_t			ae2fcc_arg_sarr_restrict(rdwr_lst_scale_buf, ACLEXPR_OPBINCFG_END + 2),
		aclexpr_opbincfg_extra		ae2fcc_arg_sarr_restrict(rdwr_lst_extra, 1),
		ae2f_unused acltrl_t		ae2fcc_arg_sarr_restrict(r_ltrl, 1)
		);

#endif
