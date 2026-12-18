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

#ifndef	aclexpr_carve_cooprule_h
#define	aclexpr_carve_cooprule_h

#include <aclspv.h>
#include <aclctx/err.h>
#include <acldiag/loc.h>
#include <util/log.h>

/** the rules of `SPV_EXT_cooperative_matrix_maintenance1` compare the VALUES
 * of a cooperative matrix's `Scope` and `Use`. those operands may be
 * specialization constants — ids, with no value until specialization — so a
 * pair of them has to be handled by what is knowable:
 *
 *  - both literal: the value rule applies, as written.
 *  - both the SAME spec constant: the values are equal by construction, which
 *    settles a "must be equal" rule and refutes a "must differ" one.
 *  - anything else (different spec constants, or a spec constant against a
 *    literal): the rule cannot be checked. it is refused with
 *    `ACLSPV_DIAG_CODE_COOP_SPECID_UNKNOWN`, unless
 *    `ACLSPV_CTX_FLAG0_MAT_COOP_ALLOW_SPECID_DIFFERENT` says the caller takes
 *    the responsibility — a bad specialization then produces a module a
 *    validator rejects, which is the caller's to own.
 * */

/** 1 when both operands are literals, so the caller applies the value rule. */
ae2f_inline_f ae2f_ccconst static aclspv_bool_t aclcarve_coop_both_known(
		const aclspv_bool_t	c_spec_a,
		const aclspv_bool_t	c_spec_b
		) {
	return (aclspv_bool_t)(!c_spec_a && !c_spec_b);
}

/** 1 when the caller may skip the value rule for this pair.
 *
 * the gate for a "must be EQUAL" rule: the same spec constant is equal by
 * construction. */
ae2f_inline_f static aclspv_bool_t aclcarve_coop_unknown_ok(
		const aclspv_bool_t	c_spec_a,
		const aclspv_wrd_t	c_id_a,
		const aclspv_bool_t	c_spec_b,
		const aclspv_wrd_t	c_id_b,
		ae2f_unused const char*	c_what,
		CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx
		) {
	if(!c_spec_a && !c_spec_b)
		return 0;

	if(c_spec_a && c_spec_b && c_id_a == c_id_b)
		return 1;

	if(h_ctx->m_usrcfg.m_flag0
			& (aclspv_wrd_t)ACLSPV_CTX_FLAG0_MAT_COOP_ALLOW_SPECID_DIFFERENT)
		return 1;

	err_call((void), fprintf(stderr
				, "[carve::cooprule] the two %s are specialization constants "
				  "that are not the same id: their values are unknown until "
				  "specialization, so the rule cannot be checked. "
				  "ACLSPV_CTX_FLAG0_MAT_COOP_ALLOW_SPECID_DIFFERENT leaves it "
				  "to the caller\n"
				, c_what));
	acldiag_reject_cursor(h_ctx, c_cur, ACLSPV_DIAG_CODE_COOP_SPECID_UNKNOWN
			, "the cooperative matrix operands are unknown specialization "
			  "constants, so the rule cannot be checked"
			, (aclspv_wrd_t)(sizeof(
					"the cooperative matrix operands are unknown specialization "
					"constants, so the rule cannot be checked") - 1u));
	return 0;
}

/** 1 when the pair may pass a "must be EQUAL" rule. */
ae2f_inline_f static aclspv_bool_t aclcarve_coop_eq(
		const aclspv_bool_t	c_spec_a,
		const aclspv_wrd_t	c_id_a,
		const aclspv_bool_t	c_spec_b,
		const aclspv_wrd_t	c_id_b,
		const char*		c_what,
		CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx
		) {
	if(aclcarve_coop_both_known(c_spec_a, c_spec_b))
		return (aclspv_bool_t)(c_id_a == c_id_b);

	return aclcarve_coop_unknown_ok(
			c_spec_a, c_id_a, c_spec_b, c_id_b, c_what, c_cur, h_ctx);
}

/** 1 when the pair may pass a "must DIFFER" rule.
 *
 * two spellings of ONE spec constant cannot differ, whatever it specializes
 * to, so that pair is refused rather than assumed. */
ae2f_inline_f static aclspv_bool_t aclcarve_coop_ne(
		const aclspv_bool_t	c_spec_a,
		const aclspv_wrd_t	c_id_a,
		const aclspv_bool_t	c_spec_b,
		const aclspv_wrd_t	c_id_b,
		const char*		c_what,
		CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx
		) {
	if(aclcarve_coop_both_known(c_spec_a, c_spec_b))
		return (aclspv_bool_t)(c_id_a != c_id_b);

	if(c_spec_a && c_spec_b && c_id_a == c_id_b) {
		err_call((void), fprintf(stderr
					, "[carve::cooprule] the two %s are ONE specialization "
					  "constant, so they cannot differ whatever it specializes "
					  "to\n"
					, c_what));
		acldiag_reject_cursor(h_ctx, c_cur, ACLSPV_DIAG_CODE_COOP_SPECID_UNKNOWN
				, "the cooperative matrix operands are one specialization "
				  "constant, so they cannot differ"
				, (aclspv_wrd_t)(sizeof(
						"the cooperative matrix operands are one specialization "
						"constant, so they cannot differ") - 1u));
		return 0;
	}

	return aclcarve_coop_unknown_ok(
			c_spec_a, c_id_a, c_spec_b, c_id_b, c_what, c_cur, h_ctx);
}

#endif
