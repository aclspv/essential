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

#include "./cfg.h"
#include "./args.h"

#include <aclctx/err.h>

#include <aclattr/wrkgroup.h>
#include <aclattr/execmodel.h>

#include <aclspv.h>
#include <aclspv/diag.h>
#include <acldiag/loc.h>
#include <aclmem.h>
#include <aclval/spec.h>

#include <aclty/sclr.h>

#include <ae2f/cc/branches/naive.h>
#include <ae2f/cc.h>

#include <aclutil/emitx.h>

#include <string.h>


typedef struct {
	h_aclspv_ctx_t	m_ctx;
	aclspv_id_t	m_entp;

	/** a LocalSize mode was already declared: the workgroup-size default
	 * below must not emit a second one. */
	aclspv_bool_t	m_flag_localsize;
} s_execmode_t;

static enum CXChildVisitResult s_execmode(CXCursor c, ae2f_unused CXCursor u0, CXClientData h) {
	s_execmode_t* ae2f_restrict p = h;
	CXString attr;
	const char* ndl;

	aclspv_wrd_t	execmode;
	aclspv_wrd_t	num_operands;
	aclspv_wrd_t	buf[3 + 3] = {0, };
	aclspv_bool_t	is_spec[3] = {0, };
	aclspv_bool_t	needs_id = 0;

	if(c.kind != CXCursor_AnnotateAttr)
		return CXChildVisit_Continue;

	attr = clang_getCursorSpelling(c);

	if((ndl = strstr(attr.data, "aclspv_execmode0"))) {
		unsigned long opcode;
		sscanf(ndl
				, "aclspv_execmode0 ( %lu ) "
				, &opcode
				);

		num_operands = 0;
		execmode = (aclspv_wrd_t)opcode;
	}

	else if((ndl = strstr(attr.data, "aclspv_execmode1"))) {
		unsigned long opcode;
		unsigned long o0;
		char b0;

		sscanf(ndl
				, "aclspv_execmode1 ( %lu , %c%lu ) "
				, &opcode
				, &b0
				, &o0
				);

		num_operands = 1;
		execmode = (aclspv_wrd_t)opcode;

		buf[3 + 0] = (aclspv_wrd_t)o0;
		is_spec[0] = b0 == '&';
	}

	else if((ndl = strstr(attr.data, "aclspv_execmode2"))) {
		unsigned long opcode;
		unsigned long o0;
		unsigned long o1;
		char b0;
		char b1;

		sscanf(ndl
				, "aclspv_execmode2 ( %lu , %c%lu , %c%lu ) "
				, &opcode
				, &b0
				, &o0
				, &b1
				, &o1
				);

		num_operands = 2;
		execmode = (aclspv_wrd_t)opcode;

		buf[3 + 0] = (aclspv_wrd_t)o0;
		buf[3 + 1] = (aclspv_wrd_t)o1;

		is_spec[0] = b0 == '&';
		is_spec[1] = b1 == '&';
	}

	else if((ndl = strstr(attr.data, "aclspv_execmode3"))) {
		unsigned long opcode;
		unsigned long o0;
		unsigned long o1;
		unsigned long o2;
		char b0;
		char b1;
		char b2;

		if(sscanf(ndl
				, "aclspv_execmode3 ( %lu , %c%lu , %c%lu , %c%lu ) "
				, &opcode
				, &b0, &o0
				, &b1, &o1
				, &b2, &o2
				) != 7)
			goto END;

		num_operands = 3;
		execmode = (aclspv_wrd_t)opcode;

		buf[3 + 0] = (aclspv_wrd_t)o0;
		buf[3 + 1] = (aclspv_wrd_t)o1;
		buf[3 + 2] = (aclspv_wrd_t)o2;

		is_spec[0] = b0 == '&';
		is_spec[1] = b1 == '&';
		is_spec[2] = b2 == '&';
	} else goto END;

	dbg_puts("s_execmode\n");

	if(execmode == (aclspv_wrd_t)SpvExecutionModeLocalSize)
		p->m_flag_localsize = 1;

	{
		aclspv_wrd_t i;
		for(i = num_operands; i --> 0; )
			needs_id |= is_spec[i];
	}

	/** LocalSize with id operands is LocalSizeId. */
	if(needs_id && execmode == (aclspv_wrd_t)SpvExecutionModeLocalSize)
		execmode = (aclspv_wrd_t)SpvExecutionModeLocalSizeId;

	buf[0] = needs_id ? SpvOpExecutionModeId : SpvOpExecutionMode;
	buf[0] = aclspv_opcode_to_wrd(buf[0], 2 + num_operands);
	buf[1] = p->m_entp;
	buf[2] = execmode;

	ae2f_ifnezerr(needs_id && p->m_ctx->m_usrcfg.m_ver_spv < aclspv_ver_spv(1, 2)) {
		/** a configuration diagnostic: the detail goes to the record and
		 * only the status stops this entry point. */
		if(p->m_ctx->m_diag)
			(void)acldiag_push_cursor(
					p->m_ctx->m_diag
					, c
					, ACLSPV_DIAG_CLASS_CONFIG
					, ACLSPV_DIAG_SEVERITY_ERR
					, ACLSPV_DIAG_CODE_NOIMPL_V_WRKGROUP_SIZE
					, (aclspv_diagelm_idx_t)0xFFFFFFFFu
					, "execution mode id is for spirv 1.2"
					, (aclspv_wrd_t)(sizeof("execution mode id is for spirv 1.2") - 1u));
		_aclctx_err(p->m_ctx, ACLSPV_COMPILE_CONFIG);
		goto ERR;
	}

	if(needs_id) {
		aclspv_wrd_t i;

		for(i = num_operands; i --> 0; ) {
			if(is_spec[i]) {
				aclval_spec_t nd = aclval_get_spec(p->m_ctx, buf[3 + i]);
				ae2f_ifezerr(nd.m_val) goto ERR;
				if(nd.m_val) {								
					ae2f_ifezerr_strict(aclty_is_sclr_int((aclty_default_t) nd.m_ty)) {
						acldiag_reject(p->m_ctx, ACLSPV_DIAG_CODE_WORKGROUP_SIZE_NO_INT, "a WorkgroupSize specialization constant must be an integer scalar", (aclspv_wrd_t)(sizeof("a WorkgroupSize specialization constant must be an integer scalar") - 1u));
						goto ERR;
					}
					buf[3 + i]	= nd.m_val;		
				} else {
					ae2f_ifezerr(buf[3 + i] = aclval_cfg_spec_i32(
								buf[3 + i], 1, p->m_ctx)) {
						goto ERR;
					}								
				}
			} ae2f_ifezerr(buf[3 + i] = aclutil_mk_constant_val_id(		
						buf[3 + i]
						, p->m_ctx)) {
				goto ERR;
			}
		}
	}

	{
		aclspv_wrd_t off_execmode;
		aclspv_wrd_t* ae2f_restrict p_ex;

		dbg_puts("execmode buf \n");

		ae2f_ifezerr(p->m_ctx->m_count.m_execmode = aclutil_emit_wrd(
				&p->m_ctx->m_section.m_execmode
				, (off_execmode = p->m_ctx->m_count.m_execmode) + 2 + num_operands
				, 0
				)) goto ERR;

		p_ex = p->m_ctx->m_section.m_execmode.m_p;
		aclmemcpy(&p_ex[off_execmode], &buf[0]
				, (3 + num_operands) * (aclspv_wrd_t)sizeof(aclspv_wrd_t));
	}

END:
	clang_disposeString(attr);
	return CXChildVisit_Continue;

ERR:
	if(!p->m_ctx->m_err)
		_aclctx_err(p->m_ctx, ACLSPV_COMPILE_UNHANDLED);
	clang_disposeString(attr);
	return CXChildVisit_Break;
}

typedef struct {
	h_aclspv_ctx_t	m_ctx;
	aclspv_id_t	m_ids[ACLSPV_OCL_BUILTIN_MAX];
	aclspv_wrd_t	m_num;
} s_ocl_iface_t;

/** collect the module-scope Input variables this Kernel's built-in parameters
 * need, so they can be written into OpEntryPoint's interface. */
static enum CXChildVisitResult s_prepare_builtin(
		CXCursor c,
		ae2f_unused CXCursor p,
		CXClientData ae2f_restrict h
		) {
	s_ocl_iface_t* ae2f_restrict I = h;
	aclspv_wrd_t c_builtin;
	aclspv_id_t c_var;
	aclspv_wrd_t i;

	if(c.kind != CXCursor_ParmDecl)
		return CXChildVisit_Continue;

	if(!aclemit_fndecl_entp_builtin_ocl(c, &c_builtin, I->m_ctx))
		return I->m_ctx->m_err ? CXChildVisit_Break : CXChildVisit_Continue;

	c_var = aclemit_fndecl_entp_builtin_var_ocl(c, c_builtin, I->m_ctx);

	if(!c_var)
		return CXChildVisit_Break;

	/** WorkgroupSize is a constant, not a global variable: it must not enter
	 * the OpEntryPoint interface. */
	if(c_builtin == (aclspv_wrd_t)SpvBuiltInWorkgroupSize)
		return CXChildVisit_Continue;

	for(i = 0; i < I->m_num; ++i) {
		if(I->m_ids[i] == c_var)
			return CXChildVisit_Continue;
	}

	if(I->m_num >= (aclspv_wrd_t)ACLSPV_OCL_BUILTIN_MAX) {
		err_puts("too many distinct OpenCL built-ins");
		_aclctx_err(I->m_ctx, ACLSPV_COMPILE_UNHANDLED);
		return CXChildVisit_Break;
	}

	I->m_ids[I->m_num++] = c_var;
	return CXChildVisit_Continue;
}

aclsym_entp_t aclemit_fndecl_entp_cfg_ocl(CXCursor h_parent, h_aclspv_ctx_t CTX) {
	CXString		NAME;
	struct	aclattr_wrkgroup_prm	XYZ;
	enum SpvExecutionModel_	EXEC_MODEL = SpvExecutionModelMax;
	aclsym_entp_t		THIS_ENTRY_POINT;
	s_ocl_iface_t		IFACE;
	aclspv_wrdcount_t	POS = CTX->m_count.m_entp;
	aclspv_bool_t		c_localsize = 0;

	aclmemzero(&THIS_ENTRY_POINT, sizeof(THIS_ENTRY_POINT));

	/** the entry point name is the symbol name, like every other function:
	 * C and `extern "C"` stay unmangled, C++ carries its Itanium name. */
	(void)aclsym_cursor_name(h_parent, &NAME);

	{
		CXString SPELL = clang_getCursorSpelling(h_parent);
		const char* c_spell = clang_getCString(SPELL);
		const char* c_name = clang_getCString(NAME);

		if(c_spell && c_name && strcmp(c_spell, c_name)) {
			warn_prefix(i);
			warn_call((void), fprintf(stderr
						, "entry point `%s` is emitted as `%s`; use extern \"C\" for a stable name\n"
						, c_spell, c_name));
		}

		clang_disposeString(SPELL);
	}

	aclctx_err_check(CTX) return THIS_ENTRY_POINT;

	clang_visitChildren(h_parent, s_attr_execmodel, &EXEC_MODEL);

	if(EXEC_MODEL != SpvExecutionModelKernel) {
		err_puts("an OpenCL entry point must use the Kernel execution model");
		_aclctx_err(CTX, ACLSPV_COMPILE_UNHANDLED);
		goto LBL_ABRT;
	}

	{
		XYZ.m_0  = 0;
		XYZ.m_1  = 0;
		XYZ.m_2  = 0;
		XYZ.m_flag_specid  = 0;
		clang_visitChildren(h_parent, aclattr_wrkgroup, &XYZ);

#define	S_GETSPECID(K_idx)										\
		if(XYZ.m_flag_specid & (1 << K_idx)) {						\
			aclval_spec_t nd = aclval_get_spec(CTX, XYZ.m_##K_idx);	\
			if(nd.m_val) {								\
				ae2f_ifezerr_strict(aclty_is_sclr_int(nd.m_ty)) {	\
					acldiag_reject(CTX, ACLSPV_DIAG_CODE_WORKGROUP_SIZE_NO_INT, "a WorkgroupSize specialization constant must be an integer scalar", (aclspv_wrd_t)(sizeof("a WorkgroupSize specialization constant must be an integer scalar") - 1u));	\
					goto LBL_ABRT;						\
				}								\
				XYZ.m_##K_idx	= nd.m_val;					\
			} else {								\
				/** WorkgroupSize is a vec3<size_t>; create the default 1	\
				 * at the size_t width, not as an i32. */				\
				ae2f_ifezerr(XYZ.m_##K_idx = aclval_cfg_spec_by_enum(	\
							XYZ.m_##K_idx, 1, CTX			\
							, (enum ACLSPV_ID_)			\
							  (CTX->m_usrcfg.m_mdl_addr		\
							   == (aclspv_wrd_t)SpvAddressingModelPhysical32	\
							   ? ACLSPV_ID_U32 : ACLSPV_ID_U64)	\
							).m_val) {				\
					goto LBL_ABRT;						\
				}								\
			}									\
		} else ae2f_ifezerr(XYZ.m_##K_idx = aclutil_mk_constant_val_id(					\
					(aclspv_wrd2_t)XYZ.m_##K_idx					\
					, CTX)) {						\
			goto LBL_ABRT;								\
		}

		if(XYZ.m_flag_specid) {
			ae2f_ifnezerr(CTX->m_usrcfg.m_ver_spv < aclspv_ver_spv(1, 2)) {
				if(CTX->m_diag)
					(void)acldiag_push_cursor(
							CTX->m_diag
							, h_parent
							, ACLSPV_DIAG_CLASS_CONFIG
							, ACLSPV_DIAG_SEVERITY_ERR
							, ACLSPV_DIAG_CODE_NOIMPL_V_WRKGROUP_SIZE
							, (aclspv_diagelm_idx_t)0xFFFFFFFFu
							, "workgroup size id is for spirv 1.2"
							, (aclspv_wrd_t)(sizeof("workgroup size id is for spirv 1.2") - 1u));
				_aclctx_err(CTX, ACLSPV_COMPILE_CONFIG);
				goto LBL_ABRT;
			}

			S_GETSPECID(0);
			S_GETSPECID(1);
			S_GETSPECID(2);
		}
#undef	S_GETSPECID
	}

	THIS_ENTRY_POINT.m_id	= aclctx_newid(CTX);

	IFACE.m_ctx = CTX;
	IFACE.m_num = 0;
	clang_visitChildren(h_parent, s_prepare_builtin, &IFACE);
	aclctx_err_check(CTX)
		goto LBL_ABRT;

	{
		s_execmode_t ex;
		ex.m_ctx = CTX;
		ex.m_entp = THIS_ENTRY_POINT.m_id;
		ex.m_flag_localsize = 0;
		clang_visitChildren(h_parent, s_execmode, &ex);
		c_localsize = ex.m_flag_localsize;
		aclctx_err_check(CTX)
			goto LBL_ABRT;
	}

#if	1
	/** OpEntryPoint */

	unless((CTX->m_count.m_entp = emit_opcode(
					&CTX->m_section.m_entp
					, CTX->m_count.m_entp
					, SpvOpEntryPoint, 0)))
		goto LBL_ABRT;
	unless((CTX->m_count.m_entp = aclutil_emit_wrd(
					&CTX->m_section.m_entp
					, CTX->m_count.m_entp
					, (uint_least32_t) (EXEC_MODEL))))
		goto LBL_ABRT;
	unless((CTX->m_count.m_entp = aclutil_emit_wrd(
					&CTX->m_section.m_entp
					, CTX->m_count.m_entp
					, THIS_ENTRY_POINT.m_id)))
		goto LBL_ABRT;
	unless((CTX->m_count.m_entp = aclutil_emit_str(
					&CTX->m_section.m_entp
					, CTX->m_count.m_entp
					, NAME.data)))
		goto LBL_ABRT;

	{
		aclspv_wrd_t i;

		for(i = 0; i < IFACE.m_num; ++i) {
			unless((CTX->m_count.m_entp = aclutil_emit_wrd(
							&CTX->m_section.m_entp
							, CTX->m_count.m_entp
							, IFACE.m_ids[i])))
				goto LBL_ABRT;
		}
	}

	set_oprnd_count_for_opcode(
			aclutil_get_wrd_of_vec(&CTX->m_section.m_entp)[POS]
			, CTX->m_count.m_entp - POS - 1
			);

#if	1
	ae2f_ifezerr(aclspv_cfg_symbol(NAME.data, (aclspv_wrd_t)strlen(NAME.data), THIS_ENTRY_POINT.m_id, CTX))
		goto LBL_ABRT;
#endif

#endif

	/** OpExecMode: Kernel may omit its workgroup size. an explicit
	 * `aclspv_wrkgroup_size` / `_id` emits LocalSize; an execmode LocalSize
	 * already emitted above wins and is not duplicated. */
	if(!c_localsize) {
		const aclspv_bool_t c_has_wrkgroup = (aclspv_bool_t)(
				XYZ.m_flag_specid
				|| XYZ.m_0 || XYZ.m_1 || XYZ.m_2);

		if(c_has_wrkgroup) {
			ae2f_expected_but_else(CTX->m_count.m_execmode = aclutil_emitx_6(
						&CTX->m_section.m_execmode
						, CTX->m_count.m_execmode
						, XYZ.m_flag_specid ? SpvOpExecutionModeId : SpvOpExecutionMode
						, THIS_ENTRY_POINT.m_id
						, XYZ.m_flag_specid
							? SpvExecutionModeLocalSizeId
							: SpvExecutionModeLocalSize
						, XYZ.m_0, XYZ.m_1, XYZ.m_2
						)) goto LBL_ABRT;
		}
	}

LBL_ABRT:
	clang_disposeString(NAME);
	return THIS_ENTRY_POINT;
}
