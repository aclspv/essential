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

#include "./carve.h"
#include "./carve/util.h"
#include "./carve/op1/arithmetic_cast.h"
#include "./carve/op1/deref.h"
#include "./carve/op1/incr.h"
#include "./carve/op1/memberread.h"
#include "./carve/op1/subscript.h"
#include "./carve/opn/glslmath.h"
#include "./carve/opn/clmath.h"
#include "./carve/op1/matdiag.h"
#include "./carve/op1/nbar_init.h"
#include "./carve/op1/bitcast.h"
#include "./carve/op1/mattranspose.h"
#include "./carve/op1/coopcvrtuse.h"
#include "./carve/op1/matcvrt.h"
#include "./carve/op1/not.h"
#include "./carve/op3/cond.h"
#if	__ACLSPV_MATH_NR
#include "./carve/op1/rsqrtf_nr.h"
#endif
#include "./carve/opn/initlist.h"
#include "./carve/opn/compose.h"
#include "./carve/opn/shuffle.h"
#include "./carve/opn/call.h"
#include "./carve/opn/coop.h"
#include "./carve/opn/atom.h"
#include "./carve/opn/img.h"
#include "./carve/opn/img_cl.h"
#include "./carve/opn/group.h"
#include "./carve/op2/arithmetic.h"
#include "./carve/op2/cmp.h"
#include "./carve/op2/shift.h"
#include "./carve/op2/assign.h"
#include "./carve/op2/derefwrite.h"
#include "./carve/op2/memberwrite.h"
#include "./carve/op2/bool0.h"
#include "./carve/op2/bool1.h"
#include "./carve/op2/matmul.h"
#include "./carve/op2/matadd.h"
#include "./carve/op2/coopcoord.h"
#include "./carve/op2/bitcast_extract.h"
#include "./carve/op2/report_intersection.h"
#include "./carve/opn/coopreduce.h"
#include "./carve/opn/coopperelm.h"
#include "./carve/op2/comma.h"

#include <aclexpr.h>
#include <aclctx/err.h>

#include <aclutil/wrdemit.h>
#include <aclutil/scale.h>

#include <ae2f/cgoto.h>
#include <ae2f/pat/dbg.h>

/** the opcode dispatch. never called directly: see aclexpr_carve. */
static aclspv_bool_t s_carve(
		struct aclexpr_visit_data* const ae2f_restrict	rdwr_data,
		aclspv_wrd_t* const ae2f_restrict rdwr_prv_idval,
		aclexpr_opbincfg_extra* const ae2f_restrict rdwr_prv_extra
		) {
	h_scale_t LST_SCALE				= get_last_scale_from_vec(&CMDSTCK_SCALE(CTX(rdwr_data)));
	aclspv_wrd_t* ae2f_restrict LST_SCALE_BUF	= get_buf_from_scale2(
			aclspv_wrd_t
			, &CMDSTCK_SCALE(CTX(rdwr_data))
			, *LST_SCALE
			);
	acltrl_t* ae2f_restrict RET_LITERAL
		= &RET_LITERAL_REF(rdwr_data);

	aclspv_wrd_t	NUM_OPRND;

	aclexpr_opbincfg_extra* ae2f_restrict LST_EXTRA;

	ae2fpat_assertassume(LST_SCALE_BUF);
	ae2fpat_assertassume(rdwr_prv_extra);
	ae2fpat_assertassume(rdwr_prv_idval);

	NUM_OPRND = LST_SCALE_BUF[ACLEXPR_OPBINCFG_NUMOPRND];

	/** the one expression that locates the record's extras — see the scale
	 * layout in aclsexpr/op.h. visit.c computes the same address, and the two
	 * halves of the walk meet here and there ONLY: the operand ids sit at
	 * END..END+n-1, and the n extras right after them. */
	LST_EXTRA = (void* ae2f_restrict)(LST_SCALE_BUF + NUM_OPRND + ACLEXPR_OPBINCFG_END);

	switch((enum ACLEXPR_OP_)LST_SCALE_BUF[ACLEXPR_OPBINCFG_OPCODE]) {
		case ACLEXPR_OPN_COMPOSE:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve_opn_compose(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OPN_INITLIST:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve_opn_initlist(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OPN_IMG:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve_opn_img(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OPN_ATOM:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve_opn_atom(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OPN_IMG_CL:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve_opn_img_cl(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OPN_ATOM_CL:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve_opn_atom_cl(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OPN_GROUP:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve_opn_group(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OPN_CALL:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve_opn_call(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OPN_SHUFFLE:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve_opn_shuffle(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP2_ADD:
		case ACLEXPR_OP2_ADDASS:
		case ACLEXPR_OP2_SUB:
		case ACLEXPR_OP2_SUBASS:
		case ACLEXPR_OP2_MUL:
		case ACLEXPR_OP2_MULASS:
		case ACLEXPR_OP2_REM:
		case ACLEXPR_OP2_REMASS:
		case ACLEXPR_OP2_DIV:
		case ACLEXPR_OP2_DIVASS:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve2_arithmetic(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP2_SLT:
		case ACLEXPR_OP2_SLE:
		case ACLEXPR_OP2_SGT:
		case ACLEXPR_OP2_SGE:
		case ACLEXPR_OP2_EQ:
		case ACLEXPR_OP2_NE:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve2_cmp(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP2_AND_L:
		case ACLEXPR_OP2_OR_L:
			/** the before-visitor skipped the branch exactly when the RHS
			 * had no side effect. the evaluated RHS carries NOPURE iff it
			 * did, so: clear == flattened, set == branch/phi was created.
			 * the left operand is always evaluated and is irrelevant. */
			if(!(LST_EXTRA[1].m_state0 & ACLEXPR_OPCFGX_STATE0_NOPURE)) {
				return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve2_bool0(
							rdwr_data
							, rdwr_prv_idval
							, rdwr_prv_extra
							, LST_SCALE
							, LST_SCALE_BUF
							, LST_EXTRA
							, RET_LITERAL
							));
			}

			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve2_bool1(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						));

		case ACLEXPR_OP2_AND_A:
		case ACLEXPR_OP2_OR_A:
		case ACLEXPR_OP2_XOR_A:
		case ACLEXPR_OP2_AND:
		case ACLEXPR_OP2_OR:
		case ACLEXPR_OP2_XOR:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve2_bool0(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP2_SHL:
		case ACLEXPR_OP2_SHLASS:
		case ACLEXPR_OP2_SHR:
		case ACLEXPR_OP2_SHRASS:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve2_shift(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						));

		case ACLEXPR_OP2_ASSIGN:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve2_assign(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP2_COMMA:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve2_comma(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP1_ADDRESS:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve1_address(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						));

		case ACLEXPR_OP1_DEREF:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve1_deref(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						));

		case ACLEXPR_OP1_NOT:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve1_not(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP1_BITNOT:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve1_bitnot(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP2_DEREFWRITE:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve2_derefwrite(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP2_SUBSCRIPT:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve2_subscript(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP2_SUBSCRIPTWRITE:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve2_subscriptwrite(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP1_MATDIAG:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve1_matdiag(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP1_BITCAST:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve1_bitcast(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP1_NBARINIT:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve1_nbar_init(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OPN_COOPLOAD:
		case ACLEXPR_OPN_COOPSTORE:
		case ACLEXPR_OPN_COOPFMA:
		case ACLEXPR_OPN_COOPLEN:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve_opn_coop(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP1_MATTRANSP:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve1_mattranspose(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP1_COOPCVRTUSE:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve1_coopcvrtuse(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP1_MATCVRT:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve1_matcvrt(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP2_MATMUL:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve2_matmul(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OPN_COOPPERELM:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve_opn_coopperelm(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OPN_COOPREDUCE:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve_opn_coopreduce(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP2_COOPCOORD:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve2_coopcoord(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP2_BITCASTEXTRACT:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve2_bitcast_extract(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP2_REPORTINTERSECTION:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve2_report_intersection(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP2_MATADD:
		case ACLEXPR_OP2_MATSUB:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve2_matadd(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP1_POSTDEC:
		case ACLEXPR_OP1_POSTINC:
		case ACLEXPR_OP1_PREDEC:
		case ACLEXPR_OP1_PREINC:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve1_incr(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP1_EXPLICIT_CAST:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve1_arithmetic_cast(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP1_MEMBERREAD:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve1_memberread(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						));

		case ACLEXPR_OP2_MEMBERWRITE:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve2_memberwrite(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OPN_GLSL_MATH:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve_opn_glsl_math(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OPN_CL_MATH:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve_opn_cl_math(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

		case ACLEXPR_OP3_COND:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve3_cond(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

#if	__ACLSPV_MATH_NR
		case ACLEXPR_OP1_RSQRTF_NR:
			return (aclspv_bool_t)ae2f_expected_not_strict(aclexpr_carve_op1_rsqrtf_nr(
						rdwr_data
						, rdwr_prv_idval
						, rdwr_prv_extra
						, LST_SCALE_BUF
						, LST_EXTRA
						, RET_LITERAL
						));

#endif

		default:
			ae2f_unreachable();
	}

	ae2f_unreachable();
}

aclspv_bool_t aclexpr_carve(
		struct aclexpr_visit_data* const ae2f_restrict	rdwr_data,
		aclspv_wrd_t* const ae2f_restrict rdwr_prv_idval,
		aclexpr_opbincfg_extra* const ae2f_restrict rdwr_prv_extra
		) {
	const aclspv_bool_t RET = s_carve(rdwr_data, rdwr_prv_idval, rdwr_prv_extra);

	/** every lane returns through here, so a carve that failed is made
	 * visible once, in one place.
	 *
	 * the lanes report their own reasons with err_puts, which compiles away
	 * with NDEBUG (lib/util/log.h). without an error on the context the
	 * caller's aclctx_err_check stayed silent, evaluation went on with
	 * whatever value the operands happened to carry, and the module came out
	 * missing the instruction — a wrong module instead of a diagnostic. the
	 * dispatcher is also the only caller of a lane, so a NO here always means
	 * "this expression cannot be emitted", never "try something else". */
	if(RET && !CTX(rdwr_data)->m_err)
		_aclctx_err(CTX(rdwr_data), ACLSPV_COMPILE_UNHANDLED);

	return RET;
}
