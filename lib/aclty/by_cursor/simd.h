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

#ifndef	aclty_by_cursor_sclr_h
#define aclty_by_cursor_sclr_h

#include <aclty.h>

#include <aclattr/mat.h>
#include <aclattr/visit_all.h>

typedef CXClientData cxclientdata_aclty_id_t;

#if	__ACLSPV_SCLR_BF16 || __ACLSPV_SCLR_F16 || __ACLSPV_SCLR_F4_E2M1 || __ACLSPV_SCLR_F6_E2M3 || __ACLSPV_SCLR_F6_E3M2 || __ACLSPV_SCLR_F6_E3M2 || __ACLSPV_SCLR_F8_E4M3 || __ACLSPV_SCLR_F8_E5M2 || __ACLSPV_SCLR_F8_E8M0

/** match `aclspv_fltalias(<alias>)` exactly at the marker. */
static aclspv_bool_t s_fltalias_is(const char* c_txt, const char* c_alias) {
	const char* P;
	size_t N;

	if(!c_txt || !c_alias)
		return 0;

	P = strstr(c_txt, "aclspv_fltalias(");
	if(!P)
		return 0;

	P += sizeof("aclspv_fltalias(") - 1u;
	N = strlen(c_alias);
	return (aclspv_bool_t)(!strncmp(P, c_alias, N) && P[N] == ')');
}

#endif

static enum CXChildVisitResult s_sclr_flt_alias(CXCursor c, ae2f_unused CXCursor c_par, cxclientdata_aclty_id_t ae2f_restrict r) {
#if	__ACLSPV_TYPE_FLOAT_ALIAS
	aclty_id_t* ae2f_restrict R = r;
	if(*R) return CXChildVisit_Break;
	unless(c.kind == CXCursor_AnnotateAttr)
		return CXChildVisit_Continue;

	{
		CXString TXT = clang_getCursorSpelling(c);
#define	ret(c)	{ *R = (c); clang_disposeString(TXT); return CXChildVisit_Break; }

#if	__ACLSPV_SCLR_BF16
		if(s_fltalias_is(TXT.data, "__bf16")
				|| s_fltalias_is(TXT.data, "__nv_bfloat16"))
			ret(ACLSPV_ID_BF16);
#endif

#if	__ACLSPV_SCLR_F4_E2M1
		if(s_fltalias_is(TXT.data, "__f4_e2m1")
				|| s_fltalias_is(TXT.data, "__fp4_e2m1")
				|| s_fltalias_is(TXT.data, "__nv_fp4_e2m1"))
			ret(ACLSPV_ID_F4_E2M1);
#endif

#if	__ACLSPV_SCLR_F6_E2M3
		if(s_fltalias_is(TXT.data, "__f6_e2m3")
				|| s_fltalias_is(TXT.data, "__fp6_e2m3")
				|| s_fltalias_is(TXT.data, "__nv_fp6_e2m3"))
			ret(ACLSPV_ID_F6_E2M3);
#endif

#if	__ACLSPV_SCLR_F6_E3M2
		if(s_fltalias_is(TXT.data, "__f6_e3m2")
				|| s_fltalias_is(TXT.data, "__fp6_e3m2")
				|| s_fltalias_is(TXT.data, "__nv_fp6_e3m2"))
			ret(ACLSPV_ID_F6_E3M2);
#endif

#if	__ACLSPV_SCLR_F8_E4M3
		if(s_fltalias_is(TXT.data, "__f8_e4m3")
				|| s_fltalias_is(TXT.data, "__fp8_e4m3")
				|| s_fltalias_is(TXT.data, "__nv_fp8_e4m3"))
			ret(ACLSPV_ID_F8_E4M3);
#endif

#if	__ACLSPV_SCLR_F8_E5M2
		if(s_fltalias_is(TXT.data, "__f8_e5m2")
				|| s_fltalias_is(TXT.data, "__fp8_e5m2")
				|| s_fltalias_is(TXT.data, "__nv_fp8_e5m2"))
			ret(ACLSPV_ID_F8_E5M2);
#endif

#if	__ACLSPV_SCLR_F8_E8M0
		if(s_fltalias_is(TXT.data, "__f8_e8m0")
				|| s_fltalias_is(TXT.data, "__fp8_e8m0")
				|| s_fltalias_is(TXT.data, "__nv_fp8_e8m0"))
			ret(ACLSPV_ID_F8_E8M0);
#endif

		clang_disposeString(TXT);
	}

	return CXChildVisit_Continue;
#else
	return CXChildVisit_Break;
#endif
}



/** the fixed-width id for an integer type, from the TARGET's size.
 *
 * the device aliases are spelled with the compiler's width macros, so
 * whether `u64` is `unsigned long` (LP64) or `unsigned long long` (LLP64)
 * is a host decision. asking the target for the width keeps the emitted
 * integer the width the alias promises, instead of trusting one spelling
 * per kind. `c_unsigned` comes from the kind; only the width does not.
 * */
static aclty_id_t s_sclr_int(
		const CXType		c_ty,
		const aclspv_bool_t	c_unsigned
		) {
	const intmax_t	SIZE = (intmax_t)clang_Type_getSizeOf(c_ty);

	switch(SIZE) {
		case 1: return c_unsigned ? ACLSPV_ID_U8 : ACLSPV_ID_I8;
		case 2: return c_unsigned ? ACLSPV_ID_U16 : ACLSPV_ID_I16;
		case 4: return c_unsigned ? ACLSPV_ID_U32 : ACLSPV_ID_I32;
		case 8: return c_unsigned ? ACLSPV_ID_U64 : ACLSPV_ID_I64;
		default: return 0;
	}
}

static ae2f_ccconst aclty_id_t s_sclr(const CXType c_ty, ae2f_unused const CXCursor c_cur) {
	switch((aclspv_cxtykind_t)c_ty.kind) {
		case CXType_Bool:
			return ACLSPV_ID_BOOL;

		/** the signed spellings. `Char16`/`Char32` keep the historical
		 * signed mapping; the fixed-width aliases never spell them. */
		case CXType_SChar:
		case CXType_Char_S:
		case CXType_Char16:
		case CXType_Char32:
		case CXType_Short:
		case CXType_Int:
		case CXType_Long:
		case CXType_LongLong:
		case CXType_Int128:
			return s_sclr_int(c_ty, 0);

		case CXType_UChar:
		case CXType_Char_U:
		case CXType_UShort:
		case CXType_UInt:
		case CXType_ULong:
		case CXType_ULongLong:
		case CXType_UInt128:
			return s_sclr_int(c_ty, 1);

#if	__ACLSPV_SCLR_BF16
		case CXType_BFloat16:
			return ACLSPV_ID_BF16;
#endif

#if	__ACLSPV_SCLR_F16
		case CXType_Float16:
		case CXType_Half:
			return ACLSPV_ID_F16;
#endif

		case CXType_Float:
			return ACLSPV_ID_F32;

		case CXType_Double:
			return ACLSPV_ID_F64;

		case CXType_Float128:
		{
			aclty_id_t r = 0;

			aclattr_visit_all(c_cur, c_ty, s_sclr_flt_alias, &r);
			return r;
		}

		default:
			return 0;
	}
}

#if	__ACLSPV_MATRIX

/** a struct of a single array-of-vector, marked by a matrix annotation, is a
 * matrix. the struct wrapper is what lets a matrix be passed and returned by
 * value: a bare array would decay to a pointer. */
static aclty_id_t s_mat(
		const CXType		c_ty,
		const CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx,
		const aclty_layout_interface_t* ae2f_restrict rd_info
		) {
	CXType		FT;
	CXType		ELM;
	CXType		SCLR;
	struct aclattr_mat_marker_t	A;
	aclspv_id_t	ELMID;
	intmax_t	_rows;
	intmax_t	_cols;

	unless(c_ty.kind == CXType_Record)
		return 0;

	A = aclattr_get_mat_marker(c_cur, c_ty, h_ctx);

	/** a matrix marker is what makes the struct a matrix. */
	unless(A.m_any)
		return 0;

	/** exactly one member: the array of columns. */
	unless(A.m_num_field == 1)
		return 0;

	/** an opaque matrix may only live in Function or Private storage, or be a
	 * function parameter: SPIR-V allows no other place for it. `Max` means the
	 * caller named no storage at all. */
	if(A.m_coop
			&& rd_info
			&& rd_info->m_storage != SpvStorageClassMax
			&& rd_info->m_storage != SpvStorageClassFunction
			&& rd_info->m_storage != SpvStorageClassPrivate) {
		err_puts("[cxtp::mat] a cooperative matrix can only live in Function or Private storage");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	FT = clang_getCanonicalType(clang_getCursorType(A.m_field));
	unless(FT.kind == CXType_ConstantArray)
		return 0;

	/** the column type must be a vector. */
	ELM = clang_getArrayElementType(FT);
	unless(ELM.kind == CXType_ExtVector || ELM.kind == CXType_Vector)
		return 0;

	SCLR	= clang_getElementType(ELM);
	ELMID	= s_sclr(SCLR, c_cur);
	unless(ELMID)
		return 0;

	_rows = clang_getNumElements(ELM);
	_cols = clang_getNumElements(FT);
	unless(_rows >= 2 && _cols >= 2)
		return 0;

	return aclty_mk_mat(
			ELMID
			, (aclspv_wrd_t)_rows
			, (aclspv_wrd_t)_cols
			, A.m_coop
			, A.m_coop_scope
			, A.m_coop_use
			, A.m_coop_scope_spec
			, A.m_coop_use_spec
			, h_ctx
			);
}

#endif

#include <aclty/default.h>

ae2f_inline_f static aclty_id_t s_simd(
		const CXType		c_ty,
		const CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx
		) {
	{
		const aclspv_id_t D = s_sclr(c_ty, c_cur);
		if(D) {
			return aclty_mk_default(D, h_ctx);
		}
	}

	switch((aclspv_cxtykind_t)c_ty.kind) {
		case CXType_Vector: case CXType_ExtVector:
			{
				const CXType ELM		= clang_getElementType(c_ty);
				const intmax_t _ELMCOUNT	= clang_getNumElements(c_ty);
				const aclspv_wrd_t ELMCOUNT	= 
							(aclspv_wrdmax_t)(_ELMCOUNT) & ~(aclspv_wrdmax_t)0xFFFFFFFF
							? (aclspv_wrd_t)1 
							: (aclspv_wrd_t)_ELMCOUNT
							;

				const aclspv_id_t	ELMID = s_sclr(ELM, c_cur);

				return aclty_mk_vec(
						ELMID
						, ELMCOUNT
						, h_ctx);
			}

		default:
			return 0;
	}

	ae2f_unreachable();
}

#endif
