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

#include "./body.h"
#include <aclexpr.h>
#include <aclcur/common.h>
#include <aclcur/ret.h>

#include <.aclspv/body/if.h>
#include <.aclspv/body/while.h>
#include <.aclspv/body/for.h>
#include <.aclspv/body/switch.h>
#include <.aclspv/body/vardecl.h>
#include <.aclspv/util/mkname.h>

#include <aclspv.h>
#include <aclval.h>
#include <aclmem.h>

#include <util/visitfromroot.h>

#include <ae2f/Keys.h>
#include <ae2f/cgoto.h>

#include <aclutil/scale.h>
#include <.aclspv/util/u32_to_hex8.h>
#include <acltrl.h>

#include <aclctx/err.h>
#include <acldiag/loc.h>

#include <aclemit/sync.h>
#include <aclemit/mesh.h>
#include <aclemit/ray.h>
#include <aclemit/dtor.h>
#include <aclemit/inline.h>

#include <ae2f/cc/tail.h>

/** find the label id bound to a cursor: a defined label (LBL) or a forward-goto marker (J). */
static aclspv_id_t s_body_lbl_find(CXCursor c_cur, h_aclspv_ctx_t h_ctx) {
	aclspv_wrdcount_t i;
	aclcur_t* p_nodes = h_ctx->m_cursors.m_p;
	for(i = 0; i < h_ctx->m_num_cursor; ++i) {
		aclcur_t* p = &p_nodes[i];
		if(!(p->m_class == ACLCUR_LBL || p->m_class == ACLCUR_J))
			continue;
		if(clang_Cursor_isNull(p->m_cur))
			continue;
		if(!clang_equalCursors(p->m_cur, c_cur))
			continue;
		return p->m_class == ACLCUR_LBL ? p->m_id : p->m_d.m_j.m_lbl;
	}
	return 0;
}

/** the single CompoundStmt a statement expression wraps. */
static enum CXChildVisitResult s_stmtexpr_compound(CXCursor c_cur, ae2f_unused CXCursor c_par, CXClientData rdwr_dst) {
	*((CXCursor* ae2f_restrict)rdwr_dst) = c_cur;
	return CXChildVisit_Break;
}

aclspv_id_t aclemit_body_stmtexpr(CXCursor c_stmtexpr, aclty_id_t* wr_ty, h_aclspv_ctx_t h_ctx) {
	CXCursor		COMPOUND;
	CXCursor		NULLCUR = clang_getNullCursor();
	aclspv_bool_t		c_fnret;
	aclemit_body_t		DAT;

	ae2f_ifezerr(h_ctx)		return 0;

	COMPOUND = NULLCUR;
	clang_visitChildren(c_stmtexpr, s_stmtexpr_compound, &COMPOUND);

	/** the block is the statement expression's value-carrying child. */
	ae2f_ifnezerr(clang_Cursor_isNull(COMPOUND)
			|| COMPOUND.kind != CXCursor_CompoundStmt) {
		err_puts("[aclemit::body::stmtexpr] statement expression has no block");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	/** park the enclosing expression evaluator's scratch: the statements of
	 * this block evaluate expressions of their own and must not clobber it.
	 * the fresh pair is disposed and the parked pair restored on the way
	 * out, in LIFO order, which is what makes nesting work. */
	ae2f_ifnezerr(
			aclmem_vecstck_push(&h_ctx->m_body.m_bootscale
				, &h_ctx->m_body.m_bootscale_stck
				, &h_ctx->m_body.m_num_bootscale_stck)
			|| aclmem_vecstck_push(&h_ctx->m_body.m_cmdcountstck
				, &h_ctx->m_body.m_cmdcountstck_stck
				, &h_ctx->m_body.m_num_cmdcountstck_stck)) {
		/** undo a half-done push; pop on the empty stack is a no-op. */
		aclmem_vecstck_pop(&h_ctx->m_body.m_bootscale
				, &h_ctx->m_body.m_bootscale_stck
				, &h_ctx->m_body.m_num_bootscale_stck);
		return 0;
	}

	/** a statement expression is a value-producing expression: it must not
	 * change whether the enclosing statement returns. */
	c_fnret = aclcur_get_fnret(h_ctx);

	DAT.m_ctx = h_ctx;
	DAT.m_vid = 0;
	DAT.m_ty  = 0;

	aclutil_visitfromroot(COMPOUND, aclemit_body, &DAT);

	aclcur_set_fnret(c_fnret, h_ctx);

	aclmem_vecstck_pop(&h_ctx->m_body.m_cmdcountstck
			, &h_ctx->m_body.m_cmdcountstck_stck
			, &h_ctx->m_body.m_num_cmdcountstck_stck);
	aclmem_vecstck_pop(&h_ctx->m_body.m_bootscale
			, &h_ctx->m_body.m_bootscale_stck
			, &h_ctx->m_body.m_num_bootscale_stck);

	aclctx_err_check(h_ctx) {
		return 0;
	}

	/** a well-formed statement expression ends in an expression; the body
	 * emitter leaves its value here. a non-expression tail (only producible
	 * by an invalid source) yields no value. */
	ae2f_ifezerr(DAT.m_vid) {
		err_puts("[aclemit::body::stmtexpr] statement expression has no value");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	/** the type is a property of the value the body actually carved, not of
	 * the expression cursor: an implicit cast or a promoted operand would
	 * make the two differ. */
	ae2f_ifezerr(DAT.m_ty) {
		err_puts("[aclemit::body::stmtexpr] statement expression has no type");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	if(wr_ty) *wr_ty = DAT.m_ty;

	return DAT.m_vid;
}

enum CXChildVisitResult aclemit_body(CXCursor h_cur, ae2f_unused CXCursor h_parent, CXClientData rdwr_data) {
	register aclemit_body_t* ae2f_restrict const DAT = rdwr_data;
	register const h_aclspv_ctx_t	CTX = DAT->m_ctx;
#define	jmpfail(c_why)		{ _aclctx_err(CTX, (c_why)); goto LBL_BREAK; }
#define	jmpfail_reject(c_code, c_msg)	{ \
	acldiag_reject_cursor(CTX, h_cur, (c_code), (c_msg), (aclspv_wrd_t)(sizeof(c_msg) - 1u)); \
	goto LBL_BREAK; \
}
#define	jmpfail_msg(rd_why)	{ err_puts(rd_why); goto LBL_FAIL; }
#define	ctxcheck(h)	aclctx_err_check(h) { err_puts("ctx check failed.\n"); goto LBL_FAIL; }

	const enum CXCursorKind KIND	= (h_cur).kind;
	const CXString KINDSPELL	= clang_getCursorKindSpelling(KIND);
	const CXString SPELL		= clang_getCursorSpelling(h_cur);

	/** the block opened by this statement, when it needs its own. */
	aclspv_id_t BRANCH		= 0;
	DAT->m_vid	= 0;
	DAT->m_ty	= 0;


	ae2f_expected_but_else(KIND)
		jmpfail_reject(ACLSPV_DIAG_CODE_MET_INVAL_BODY_NOKIND
			, "the body statement has no kind");

	aclctx_err_check(CTX) {
		goto LBL_BREAK;
	}

	unless(KIND == CXCursor_ReturnStmt)
		aclcur_set_fnret(0, CTX);

	switch((uintmax_t)KIND) {
		case CXCursor_VarDecl:
			_aclemit_body_vardecl(
					VDCL
					, h_cur
					, *DAT
					);
			ctxcheck(CTX) else goto LBL_DONE;

		case CXCursor_ReturnStmt:
			/** an inlined body returns to its local end label, not out of
			 * the caller's SPIR-V function. */
			if(CTX->m_inline.m_active) {
				if(CTX->m_inline.m_ty_ret != ACLSPV_ID_VOID) {
					aclspv_id_t	RETVAL;
					struct aclattr_getkinder KINDER;
					CXCursor	CURSORCHILD;

					KINDER.m_num_wanted = 1;
					KINDER.m_num_grepped = 0;
					KINDER.m_cursor = &CURSORCHILD;
					KINDER.m_res = CXChildVisit_Continue;

					clang_visitChildren(h_cur, s_aclattr_getkinder_visit, &KINDER);

					ae2f_ifnezerr(clang_Cursor_isNull(CURSORCHILD))
						jmpfail(ACLSPV_COMPILE_UNHANDLED);

					switch(aclexpr_eval(&RETVAL
								, CTX->m_inline.m_ty_ret
								, CURSORCHILD
								, 0
								, CTX)) {
						default:
						case ACLEXPR_RET_NOT_THE_CASE:
						case ACLEXPR_RET_FAILURE:
							jmpfail(ACLSPV_COMPILE_UNHANDLED);

						case ACLEXPR_RET_SUCCESS:
						case ACLEXPR_RET_SUCCESS_CONSTANT:
						case ACLEXPR_RET_SUCCESS_LITERAL:
							break;
					}

					ae2f_ifezerr(aclcur_store_reg(
								CTX->m_inline.m_reg_ret, RETVAL, CTX))
						jmpfail(ACLSPV_COMPILE_UNHANDLED);
				}

				/** the branch below ends this block, so nothing of the
				 * inlined body's frames may outlive it: a top-level return
				 * leaves every frame. */
				if(!aclemit_dtor_flush_to(CTX, CTX->m_inline.m_dtor_base))
					jmpfail(ACLSPV_COMPILE_UNHANDLED);

				aclcur_set_fnret(1, CTX);

				if(CTX->m_inline.m_lbl_end) {
					ae2f_ifezerr(aclcur_cfg_jmp(CTX->m_inline.m_lbl_end, CTX))
						jmpfail(ACLSPV_COMPILE_UNHANDLED);
				}

				CTX->m_inline.m_branched = 1;
				goto LBL_DONE;
			}

			aclcur_set_fnret(1, CTX);

			if(aclcur_get_retty(CTX) != ACLSPV_ID_VOID) {
				aclspv_id_t	RETVAL;
				struct aclattr_getkinder KINDER;
				CXCursor		CURSORCHILD;
				KINDER.m_num_wanted = 1;
				KINDER.m_num_grepped = 0;
				KINDER.m_cursor = &CURSORCHILD;
				KINDER.m_res = CXChildVisit_Continue;

				clang_visitChildren(h_cur, s_aclattr_getkinder_visit, &KINDER);

				ae2f_ifnezerr(clang_Cursor_isNull(CURSORCHILD))
					jmpfail(ACLSPV_COMPILE_UNHANDLED);

				switch(aclexpr_eval(&RETVAL
							, aclcur_get_retty(CTX)
							, CURSORCHILD
							, 0
							, CTX)) {
					case ACLEXPR_RET_NOT_THE_CASE:
					case ACLEXPR_RET_FAILURE:
					default:
						jmpfail(ACLSPV_COMPILE_UNHANDLED);

					case ACLEXPR_RET_SUCCESS:
					case ACLEXPR_RET_SUCCESS_CONSTANT:
					case ACLEXPR_RET_SUCCESS_LITERAL:
						break;
				}

				ae2f_ifezerr_strict(aclcur_cfg_ret(RETVAL, CTX)) {
					jmpfail(ACLSPV_COMPILE_UNHANDLED);
				}

			} else ae2f_expected_but_else(aclcur_cfg_ret(0, CTX)) {
				jmpfail_msg("aclcur_cfg_ret\n");
			}

			if(!aclemit_dtor_flush_all(CTX)) {
				jmpfail(ACLSPV_COMPILE_UNHANDLED);
			}

			BRANCH = CTX->m_id_rsvd++;
			ae2f_ifezerr_strict(aclcur_cfg_lbl(BRANCH, CTX)) {
				jmpfail(ACLSPV_COMPILE_UNHANDLED);
			}
			/** the fresh label after the return carries the return's
			 * cursor: the dead code written after it gets its diagnostic
			 * pointed here (see aclcur/ra/term.c). */
			(void)aclcur_set_cxcursor(BRANCH, h_cur, CTX);
			goto LBL_DONE;

		case CXCursor_LabelStmt:
			{
				aclspv_id_t LBL_ID = s_body_lbl_find(h_cur, CTX);

				if(!LBL_ID)
					LBL_ID = CTX->m_id_rsvd++;

				ae2f_ifezerr_strict(aclcur_cfg_jmp(LBL_ID, CTX))
					jmpfail_msg("aclcur_cfg_jmp\n");
				ae2f_ifezerr_strict(aclcur_cfg_lbl(LBL_ID, CTX))
					jmpfail_msg("aclcur_cfg_lbl\n");

				ae2f_ifnezerr(clang_Cursor_isNull(aclcur_set_cxcursor(LBL_ID, h_cur, CTX)))
					jmpfail_msg("cursor was null (h_cur)\n");

			} 

			ctxcheck(CTX) else goto LBL_RECURSE;
		case CXCursor_GotoStmt:
			{
				CXCursor LBL_STMT = clang_getCursorReferenced(h_cur);
				aclspv_id_t LBL_ID;
				aclspv_id_t JID;
				aclcur_t* JNODE;
				ae2f_expected_but_else(LBL_STMT.kind == CXCursor_LabelStmt) {
					CXString CURSORSPL = clang_getCursorDisplayName(h_cur);

					err_prefix(a);
					err_call((void), fprintf(stderr
								, "goto ref not label. Kind: %u | %s\n"
								, (unsigned)LBL_STMT.kind
								, clang_getCString(CURSORSPL)
								));

					clang_disposeString(CURSORSPL);

					jmpfail_reject(ACLSPV_DIAG_CODE_MET_INVAL_GOTO_NOT_LABEL
						, "a goto target is not a label");
				}

				LBL_ID = s_body_lbl_find(LBL_STMT, CTX);
				if(!LBL_ID) {
					LBL_ID = aclctx_newid(CTX);

					JID = aclcur_cfg_jmp(LBL_ID, CTX);
					ae2f_ifezerr(JID)
						jmpfail_msg("JID\n");

					/** this is a forward-goto: mark the jump for the label. */
					JNODE = aclcur_get_node(JID, CTX);
					ae2f_ifezerr(JNODE)
						jmpfail_msg("JNODE\n");
					JNODE->m_cur = LBL_STMT;
				} else {
					ae2f_ifezerr_strict(aclcur_cfg_jmp(LBL_ID, CTX))
						jmpfail_msg("aclcur_cfg_jmp\n");
				}

				/** just for branch */
				BRANCH = aclctx_newid(CTX);
				ae2f_expected_but_else(aclcur_cfg_lbl(BRANCH, CTX))
					jmpfail_msg("aclcur_cfg_lbl\n");
				ae2f_ifnezerr(clang_Cursor_isNull(aclcur_set_cxcursor(BRANCH, h_cur, CTX)))
					jmpfail_msg("cxcursor\n");
			}
			goto LBL_DONE;

			/** 
			 * if this is surely just {},
			 * 	then it is just another block ready to be merged. 
			 * */
		case CXCursor_CompoundStmt:
			/** a block is a destructor scope. libclang gives the exit
			 * point only through the child walk, so walk it here and
			 * close the scope afterwards. */
			if(!aclemit_dtor_push(CTX)) {
				jmpfail(ACLSPV_COMPILE_UNHANDLED);
			}

			clang_visitChildren(h_cur, aclemit_body, DAT);

			if(!aclemit_dtor_pop(CTX)) {
				jmpfail(ACLSPV_COMPILE_UNHANDLED);
			}

			ctxcheck(CTX) else goto LBL_DONE;
			goto LBL_DONE;

		case CXCursor_BinaryOperator:
		case CXCursor_CompoundAssignOperator:
		case CXCursor_UnaryOperator:
		case CXCursor_UnaryExpr:
		case CXCursor_CallExpr:
			/** a barrier is a void statement with no result, so the
			 * expression machinery has nothing to hand back for it: it is
			 * lowered into the block here and now. every other call
			 * statement falls through and is carved through the
			 * default-recurse walk below, which reaches the call as a
			 * child. */
			if(aclemit_sync_is_barrier(h_cur)) {
				if(aclemit_sync_barrier(h_cur, CTX))
					jmpfail(ACLSPV_COMPILE_UNHANDLED);

				ctxcheck(CTX) else goto LBL_DONE;
			}

			/** the task stage's emit is a void statement too, and a
			 * TERMINATOR: it ends the invocation, so the block is ended
			 * here and the statements after it start a new, unreachable
			 * block — exactly what `return` leaves behind. */
			if(aclemit_mesh_is_emit(h_cur)) {
				if(aclemit_mesh_emit(h_cur, CTX))
					jmpfail(ACLSPV_COMPILE_UNHANDLED);

				aclcur_set_fnret(1, CTX);

				BRANCH = CTX->m_id_rsvd++;
				ae2f_ifezerr(aclcur_cfg_lbl(BRANCH, CTX))
					jmpfail_msg("aclcur_cfg_lbl\n");
				ae2f_ifnezerr(clang_Cursor_isNull(
							aclcur_set_cxcursor(BRANCH, h_cur, CTX)))
					jmpfail_msg("aclcur_set_cxcursor\n");

				ctxcheck(CTX) else goto LBL_DONE;
				goto LBL_DONE;
			}

			/** the trace ray / execute callable builtins are void
			 * statements that do NOT end the block. */
			if(aclemit_ray_is_trace(h_cur)) {
				if(aclemit_ray_trace(h_cur, CTX))
					jmpfail(ACLSPV_COMPILE_UNHANDLED);

				ctxcheck(CTX) else goto LBL_DONE;
			}

			/** the any-hit stage's terminators are void statements too,
			 * and terminators: the block ends there, the way the mesh
			 * emit ends it. */
			if(aclemit_ray_is_term(h_cur)) {
				if(aclemit_ray_term(h_cur, CTX))
					jmpfail(ACLSPV_COMPILE_UNHANDLED);

				aclcur_set_fnret(1, CTX);

				BRANCH = CTX->m_id_rsvd++;
				ae2f_ifezerr(aclcur_cfg_lbl(BRANCH, CTX))
					jmpfail_msg("aclcur_cfg_lbl\n");
				ae2f_ifnezerr(clang_Cursor_isNull(
							aclcur_set_cxcursor(BRANCH, h_cur, CTX)))
					jmpfail_msg("aclcur_set_cxcursor\n");

				ctxcheck(CTX) else goto LBL_DONE;
				goto LBL_DONE;
			}

			ae2f_fallthrough;
		case CXCursor_ArraySubscriptExpr:
		case CXCursor_CStyleCastExpr:
		case CXCursor_ConditionalOperator:
		case CXCursor_DeclRefExpr:
		case CXCursor_IntegerLiteral:
		case CXCursor_FloatingLiteral:
		case CXCursor_StmtExpr:
#if 1
			{
				ae2f_ifezerr(aclspv_get_expr2(
							&DAT->m_vid
							, &DAT->m_ty
							, h_cur
							, 0
							, CTX))
					jmpfail_msg("aclexpr_eval\n");
			}


			ctxcheck(CTX) else goto LBL_DONE;
#endif
		case CXCursor_IfStmt: 
			_aclemit_body_if(IF, h_cur, *DAT);
			ctxcheck(CTX) else goto LBL_DONE;

		case CXCursor_WhileStmt:
			_aclemit_body_while(WHILE, h_cur, *DAT);
			ctxcheck(CTX) else goto LBL_DONE;

		case CXCursor_ForStmt:
			_aclemit_body_for(FOR, h_cur, *DAT);
			ctxcheck(CTX) else goto LBL_DONE;

		case CXCursor_SwitchStmt:
			_aclemit_body_switch(SW, h_cur, *DAT);
			ctxcheck(CTX) else goto LBL_DONE;

		case CXCursor_BreakStmt:
			ae2f_ifezerr(aclcur_get_break_loop(CTX)) {
				jmpfail_reject(ACLSPV_DIAG_CODE_MET_INVAL_BRK
					, "break is not inside a loop or switch");
			}

			ae2f_expected_but_else(aclcur_cfg_jmp(aclcur_get_break_loop(CTX), CTX))
				jmpfail_msg("aclcur_cfg_jmp\n");

			/** just for branch */
			BRANCH = CTX->m_id_rsvd++;
			ae2f_expected_but_else(aclcur_cfg_lbl(BRANCH, CTX))
				jmpfail_msg("aclcur_cfg_lbl\n");
			ae2f_ifnezerr(clang_Cursor_isNull(aclcur_set_cxcursor(BRANCH, h_cur, CTX)))
				jmpfail_msg("aclcur_set_cxcursor\n");

			ctxcheck(CTX) else goto LBL_DONE;

		case CXCursor_ContinueStmt:
			ae2f_ifezerr(aclcur_get_continue_loop(CTX))
				jmpfail_reject(ACLSPV_DIAG_CODE_MET_INVAL_CONTINUE
					, "continue is not inside a loop");

			ae2f_ifezerr(aclcur_cfg_jmp(aclcur_get_continue_loop(CTX), CTX))
				jmpfail_msg("aclcur_cfg_jmp\n");

			/** just for branch */
			BRANCH = CTX->m_id_rsvd++;
			ae2f_ifezerr(aclcur_cfg_lbl(BRANCH, CTX))
				jmpfail_msg("aclcur_cfg_lbl\n");
			ae2f_ifnezerr(clang_Cursor_isNull(aclcur_set_cxcursor(BRANCH, h_cur, CTX)))
				jmpfail_msg("aclcur_set_cxcursor\n");

			ctxcheck(CTX) else goto LBL_DONE;

		/** transparent statement wrappers: they carry no effect of their own,
		 * the child cursor holds the actual statement or declaration, so the
		 * walk keeps descending. a block-local `int x;` arrives as a DeclStmt
		 * over its VarDecl, and `;` as an empty NullStmt. */
		case CXCursor_DeclStmt:
		case CXCursor_NullStmt:
			goto LBL_RECURSE;

		/** statement kinds this emitter has no lane for (`do`/`while`,
		 * `asm`, a stray `case`/`default` label, or any statement kind
		 * libclang grows by a newer version). logging and recursing past a
		 * statement like that let the construct vanish from the module
		 * while the compile reported success; it is a source rejection
		 * now. non-statement children (expressions, declarations,
		 * attributes reached through recursion) stay transparent. */
		case CXCursor_DoStmt:
		case CXCursor_CaseStmt:
		case CXCursor_DefaultStmt:
		case CXCursor_AsmStmt: case CXCursor_MSAsmStmt:

		default:
			if(clang_isStatement(KIND)) {
				err_prefix(i);
				err_call(fprintf, (stderr
							, "Met unprocessed spell(%s) in kind(%s) [NOIMPL, BODY]\n"
							, (const char*)SPELL.data
							, (const char*)KINDSPELL.data));
				jmpfail_reject(ACLSPV_DIAG_CODE_NOIMPL_BODY_STMT
					, "this body statement kind is not implemented by this compiler");
			}
			goto LBL_RECURSE;
	}

LBL_RECURSE:
	clang_disposeString(SPELL);
	clang_disposeString(KINDSPELL);
	return CXChildVisit_Recurse;

	ae2f_unreachable();

LBL_FAIL:
	err_puts("LBL_FAIL\n");
	/** a reject/config already recorded its detail; this is the same failed
	 * body, not a new internal error. promoting it here would end the pass
	 * and hide every later entry point. */
	unless(aclspv_compile_is_reject(CTX->m_err)
			|| aclspv_compile_is_config(CTX->m_err))
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);

LBL_BREAK:
	clang_disposeString(SPELL);
	clang_disposeString(KINDSPELL);
	return CXChildVisit_Break;

	ae2f_unreachable();
LBL_DONE:
	clang_disposeString(SPELL);
	clang_disposeString(KINDSPELL);
	return CXChildVisit_Continue;

#undef	CTX
#undef	jmpfail
}
