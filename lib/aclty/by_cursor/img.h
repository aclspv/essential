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

#ifndef	aclty_by_cursor_img_h
#define	aclty_by_cursor_img_h

#include <aclty.h>
#include <aclattr/img.h>
#include <aclctx/err.h>

#include "./simd.h"
#include "../img.h"

#include <util/log.h>

struct s_aclty_img_carrier_t {
	aclspv_wrd_t	m_num;
	CXCursor	m_field;
};

static enum CXChildVisitResult s_aclty_img_field(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			r_carrier
		) {
	struct s_aclty_img_carrier_t* ae2f_restrict C = r_carrier;

	unless(c_cur.kind == CXCursor_FieldDecl)
		return CXChildVisit_Continue;

	if(!C->m_num)
		C->m_field = c_cur;

	++C->m_num;
	return CXChildVisit_Continue;
}

/** the coordinate arity of one `Dim`. the array layer is added by the caller
 * when `Arrayed` is set. */
static aclspv_wrd_t s_aclty_img_arity(aclspv_wrd_t c_dim) {
	switch((unsigned)c_dim) {
		case 0:		/** 1D */
		case 5:		/** Buffer */
			return 1;

		case 1:		/** 2D */
		case 4:		/** Rect */
		case 6:		/** SubpassData */
		case 4173:	/** TileImageDataEXT */
			return 2;

		case 2:		/** 3D */
		case 3:		/** Cube */
			return 3;

		default:
			return 0xFFFFFFFF;
	}
}

/** an `aclspv_img(...)` declaration is an OPAQUE image type, not the struct c
 * spells it as. the carrier is a struct of one multidimensional array of the
 * sampled type; the rank is the coordinate arity and the extents are ignored.
 *
 * @return the image type id, or 0 when the declaration is not one.
 * */
static aclspv_id_t s_img(
		const CXType		c_ty,
		const CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx
		) {
	const CXType CANON = clang_getCanonicalType(c_ty);
	struct aclattr_img_marker_t M;
	struct s_aclty_img_carrier_t C;
	CXType FT;
	aclspv_wrd_t RANK;
	aclspv_wrd_t EXPECTED;
	aclspv_wrd_t ARITY;
	aclspv_id_t SAMPLED;

	if(aclattr_is_sampled_img(c_cur, c_ty))
		return 0;

	/** every other shape is left to its own builder. */
	unless(CANON.kind == CXType_Record)
		return 0;

	M = aclattr_get_img_marker(c_cur, c_ty, h_ctx);

	unless(M.m_any)
		return 0;

	if(M.m_malformed) {
		err_puts("[cxtp::img] aclspv_img needs seven integer operands");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	{
		const CXCursor REC = clang_getTypeDeclaration(CANON);

		unless(clang_getCursorKind(REC) == CXCursor_StructDecl) {
			err_puts("[cxtp::img] an aclspv_img carrier must be a struct");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 0;
		}

		C.m_num = 0;
		C.m_field = clang_getNullCursor();

		(void)clang_visitChildren(REC, s_aclty_img_field, &C);
	}

	unless(C.m_num == 1) {
		err_puts("[cxtp::img] an aclspv_img carrier needs exactly one array member");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	FT = clang_getCanonicalType(clang_getCursorType(C.m_field));
	RANK = 0;

	while(FT.kind == CXType_ConstantArray) {
		FT = clang_getCanonicalType(clang_getArrayElementType(FT));
		++RANK;
	}

	unless(FT.kind != CXType_IncompleteArray
			&& FT.kind != CXType_VariableArray) {
		err_puts("[cxtp::img] an aclspv_img carrier must have a fixed rank");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	SAMPLED = s_sclr(FT, C.m_field);

	ae2f_ifezerr(SAMPLED) {
		err_puts("[cxtp::img] the sampled type must be a scalar");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	ARITY = s_aclty_img_arity(M.m_dim);

	ae2f_ifnezerr_strict(ARITY == 0xFFFFFFFF) {
		err_prefix();
		err_call((void), fprintf(stderr
					, "[cxtp::img] unsupported image dim %u\n"
					, (unsigned)M.m_dim));
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	EXPECTED = ARITY + (M.m_arrayed ? 1u : 0u);

	unless(RANK == EXPECTED) {
		err_prefix();
		err_call((void), fprintf(stderr
					, "[cxtp::img] rank %u does not match dim/arrayed (%u)\n"
					, (unsigned)RANK
					, (unsigned)EXPECTED));
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	/** the two environments never share an image type: OpenCL fixes the
	 * sampled type to void, Sampled to 0, MS to 0, Format to Unknown, and
	 * requires an access qualifier. */
	if(h_ctx->m_usrcfg.m_mdl_mem == (aclspv_wrd_t)SpvMemoryModelOpenCL)
		return aclty_mk_img_cl(&M, h_ctx);

	return aclty_mk_img(&M, SAMPLED, h_ctx);
}

/** an `aclspv_untyped_ptr(storage)` declaration is an `OpTypeUntypedPointerKHR`.
 * the carrier may be an `aclspv_img(...)` (image data type), a single-member
 * struct (member data type), or `void*` (no data type). the untyped pointer
 * TYPE itself carries only the storage class. */
ae2f_unused static aclspv_id_t s_untyped_ptr(
		const CXType		c_ty,
		const CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx
		) {
	struct aclattr_untyped_ptr_marker_t U;
	aclspv_id_t IMG;

	U = aclattr_get_untyped_ptr(c_cur, c_ty, h_ctx);

	unless(U.m_any)
		return 0;

	if(U.m_malformed) {
		err_puts("[cxtp::img] aclspv_untyped_ptr needs one storage class");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	if(U.m_storage >= (aclspv_wrd_t)SpvStorageClassMax) {
		err_puts("[cxtp::img] aclspv_untyped_ptr has an invalid storage class");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	/** the carrier may be an image, a generic single-member carrier, or a
	 * plain void* (no data type). the data type is not part of the SPIR-V
	 * untyped-pointer type; it is recorded at the value level. */
	IMG = aclty_mk_untyped_data_by_cursor(c_cur, c_ty, h_ctx);

	unless(IMG || !h_ctx->m_err) {
		err_puts("[cxtp::img] aclspv_untyped_ptr needs a usable carrier");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	return aclty_mk_untyped_ptr(
			(enum SpvStorageClass_)U.m_storage
			, c_cur, h_ctx);
}

/** an `aclspv_sampler` declaration is the void-pointer handle of the opaque
 * sampler type. */
static aclspv_id_t s_sampler(
		const CXType		c_ty,
		const CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx
		) {
	const CXType CANON = clang_getCanonicalType(c_ty);

	unless(CANON.kind == CXType_Pointer)
		return 0;

	unless(aclattr_is_sampler(c_cur, c_ty))
		return 0;

	unless(clang_getPointeeType(CANON).kind == CXType_Void) {
		err_puts("[cxtp::sampler] aclspv_sampler must spell a void pointer");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	return aclty_mk_sampler(h_ctx);
}

/** an `aclspv_sampled_img` declaration wraps exactly one image type. */
static aclspv_id_t s_sampled_img(
		const CXType		c_ty,
		const CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx
		) {
	const CXType CANON = clang_getCanonicalType(c_ty);
	struct s_aclty_img_carrier_t C;
	aclspv_id_t IMG;

	unless(CANON.kind == CXType_Record)
		return 0;

	unless(aclattr_is_sampled_img(c_cur, c_ty))
		return 0;

	{
		const CXCursor REC = clang_getTypeDeclaration(CANON);

		unless(clang_getCursorKind(REC) == CXCursor_StructDecl) {
			err_puts("[cxtp::img] an aclspv_sampled_img carrier must be a struct");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 0;
		}

		C.m_num = 0;
		C.m_field = clang_getNullCursor();

		(void)clang_visitChildren(REC, s_aclty_img_field, &C);
	}

	unless(C.m_num == 1) {
		err_puts("[cxtp::img] an aclspv_sampled_img carrier needs exactly one image member");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	IMG = s_img(
			clang_getCursorType(C.m_field)
			, C.m_field
			, h_ctx);

	unless(IMG) {
		err_puts("[cxtp::img] an aclspv_sampled_img member is not an image");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	/** OpTypeSampledImage requires an image whose Sampled operand is 0 or 1:
	 * a storage image (2) has no sampled form. */
	{
		aclty_t* ae2f_restrict p_img = aclty_find(IMG, h_ctx);

		unless(p_img
				&& (p_img->m_class == ACLTY_IMG
					|| p_img->m_class == ACLTY_IMG_CL)) {
			err_puts("[cxtp::img] an aclspv_sampled_img member is not an image");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 0;
		}

		if(p_img->m_class == ACLTY_IMG_CL) {
			if(p_img->m_info.m_img_cl.m_access == 1) {
				err_puts("[cxtp::img] a write-only image cannot be a sampled image");
				_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
				return 0;
			}
		} else if(p_img->m_info.m_img.m_sampled == 2) {
			err_puts("[cxtp::img] a storage image cannot be a sampled image");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 0;
		}
	}

	return aclty_mk_sampled_img(IMG, h_ctx);
}

#if	__ACLSPV_SUPPORT_INTEL
/** an `aclspv_vme_img` declaration wraps exactly one image type as the Intel
 * `OpTypeVmeImageINTEL` opaque type. this is a VENDOR lane: with
 * `ACLSPV_SUPPORT_INTEL` off the function does not exist, so the marker is
 * never turned into a vendor type. */
ae2f_unused static aclspv_id_t s_vme_img(
		const CXType		c_ty,
		const CXCursor		c_cur,
		const h_aclspv_ctx_t	h_ctx
		) {
	const CXType CANON = clang_getCanonicalType(c_ty);
	struct s_aclty_img_carrier_t C;
	aclspv_id_t IMG;

	unless(CANON.kind == CXType_Record)
		return 0;

	unless(aclattr_is_vme_img(c_cur, c_ty))
		return 0;

	{
		const CXCursor REC = clang_getTypeDeclaration(CANON);

		unless(clang_getCursorKind(REC) == CXCursor_StructDecl) {
			err_puts("[cxtp::img] an aclspv_vme_img carrier must be a struct");
			_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
			return 0;
		}

		C.m_num = 0;
		C.m_field = clang_getNullCursor();

		(void)clang_visitChildren(REC, s_aclty_img_field, &C);
	}

	unless(C.m_num == 1) {
		err_puts("[cxtp::img] an aclspv_vme_img carrier needs exactly one image member");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	IMG = s_img(
			clang_getCursorType(C.m_field)
			, C.m_field
			, h_ctx);

	unless(IMG) {
		err_puts("[cxtp::img] an aclspv_vme_img member is not an image");
		_aclctx_err(h_ctx, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	return aclty_mk_vme_img(IMG, c_cur, h_ctx);
}
#endif	/* __ACLSPV_SUPPORT_INTEL */

#endif
