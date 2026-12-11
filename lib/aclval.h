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

#ifndef	aclval_h
#define aclval_h

#include <aclctx/id.h>
#include <acldef.h>
#include <aclty/common.h>

enum ACLVAL_NBYTE_ {
	ACLVAL_NBYTE_1,
	ACLVAL_NBYTE_2,
	ACLVAL_NBYTE_4,
	ACLVAL_NBYTE_8,
	ACLVAL_NBYTE_MAX
};
enum ACLVAL_TY_ {
	ACLVAL_TY_SIGNED,
	ACLVAL_TY_UNSIGNED,
	ACLVAL_TY_FLT,
	ACLVAL_TY_MAX
};

ae2f_ccconst static ae2f_inline_f enum ACLSPV_ID_ s_aclval_ty(
		enum ACLVAL_TY_ c_ty,
		enum ACLVAL_NBYTE_ c_nby
		) {
	const enum ACLSPV_ID_ MAP[ACLVAL_TY_MAX][ACLVAL_NBYTE_MAX] = {
		{ ACLSPV_ID_I8, ACLSPV_ID_I16, ACLSPV_ID_I32, ACLSPV_ID_I64 },
		{ ACLSPV_ID_U8, ACLSPV_ID_U16, ACLSPV_ID_U32, ACLSPV_ID_U64 },
		{ ACLSPV_ID_F8_OR_Z, ACLSPV_ID_F16_OR_Z, ACLSPV_ID_F32, ACLSPV_ID_F64 }
	};

	return MAP[c_ty][c_nby];
}

typedef struct {
	aclspv_vid_t	m_val;
	aclty_id_t	m_ty;
} aclval_spec_t;

/** `aclval_t` is forward-declared in the public context header; C90 does not
 * allow redefining it here. */
struct aclval {
	aclspv_wrd_t		m_key_0;
	aclspv_wrd_t		m_key_1;

	/** @brief @see UTIL_CV_TY_, UTIL_CV_NBYTE_ */
	aclspv_id_t		m_const_ids[ACLSPV_ID_END];

	/** nil value. type id is key. */
	aclspv_vid_t		m_nil;
	
	/**
	 * SpvStorageClass
	 * m_key_0(lsb): bind index
	 * m_key_1(hsb): descriptor set
	 *
	 * its init value should be SpvStorageClassMax
	 * */
	aclspv_wrd_t		m_set_bind_storage_class;

	/**
	 * m_key_0 (lsb): descriptor set
	 *
	 * its last bind index from descriptor set
	 * */
	aclspv_wrd_t		m_set_bind_last_idx;

	aclval_spec_t	m_spec_constant;

	aclspv_vid_t		m_repvec;
	aclspv_wrd_t		m_repvec_literal_mask;
};

typedef aclval_t* ae2f_restrict p_aclval_t;

aclval_spec_t ae2f_ccpure aclval_get_spec(
		h_aclspv_ctx_t		h_ctx,
		aclspv_wrd_t		c_idx_specconst
		);

aclspv_vid_t aclval_cfg_bool(
		const aclspv_bool_t c_val,
		h_aclspv_ctx_t h_ctx
		);

#if	1
#define	aclutil_mk_constant_val_id(c_val, h_ctx)	aclval_cfg(c_val, h_ctx, ACLVAL_NBYTE_4, ACLVAL_TY_SIGNED)
#define	aclutil_mk_constant_val64_id(c_val, h_ctx)	aclval_cfg(c_val, h_ctx, ACLVAL_NBYTE_8, ACLVAL_TY_SIGNED)
#endif

/** 
 * try assigning c_storage_class to c_descriptor_set | c_bind_idx.
 * if storage class is not reserved in that case value does not change.
 *
 * returns current value assigned in c_discriptor_set | c_bind_idx.
 * */
aclspv_wrd_t aclval_cfg_bindidx(
		aclspv_wrd_t c_descriptor_set,
		aclspv_wrd_t c_bind_idx,
		aclspv_wrd_t c_storage_class,
		h_aclspv_ctx_t h_ctx);

/** `c_bits` is an IEEE binary16 bit pattern, not a host float value. */
aclspv_vid_t aclval_cfg_f16_bits(
		const aclspv_wrd_t c_bits,
		h_aclspv_ctx_t h_ctx
		);

#if	__ACLSPV_SCLR_BF16
/** `c_bits` is a bfloat16 bit pattern, not a host float value. */
aclspv_vid_t aclval_cfg_bf16_bits(
		const aclspv_wrd_t c_bits,
		h_aclspv_ctx_t h_ctx
		);
#endif

#if	__ACLSPV_SCLR_F4_E2M1
/** `c_bits` is an FP4 E2M1 bit pattern, not a host float value. */
aclspv_vid_t aclval_cfg_f4_e2m1_bits(
		const aclspv_wrd_t c_bits,
		h_aclspv_ctx_t h_ctx
		);
#endif

#if	__ACLSPV_SCLR_F6_E2M3
/** `c_bits` is an FP6 E2M3 bit pattern, not a host float value. */
aclspv_vid_t aclval_cfg_f6_e2m3_bits(
		const aclspv_wrd_t c_bits,
		h_aclspv_ctx_t h_ctx
		);
#endif

#if	__ACLSPV_SCLR_F6_E3M2
/** `c_bits` is an FP6 E3M2 bit pattern, not a host float value. */
aclspv_vid_t aclval_cfg_f6_e3m2_bits(
		const aclspv_wrd_t c_bits,
		h_aclspv_ctx_t h_ctx
		);
#endif

#if	__ACLSPV_SCLR_F8_E4M3
/** `c_bits` is an FP8 E4M3 bit pattern, not a host float value. */
aclspv_vid_t aclval_cfg_f8_e4m3_bits(
		const aclspv_wrd_t c_bits,
		h_aclspv_ctx_t h_ctx
		);
#endif

#if	__ACLSPV_SCLR_F8_E5M2
/** `c_bits` is an FP8 E5M2 bit pattern, not a host float value. */
aclspv_vid_t aclval_cfg_f8_e5m2_bits(
		const aclspv_wrd_t c_bits,
		h_aclspv_ctx_t h_ctx
		);
#endif

#if	__ACLSPV_SCLR_F8_E8M0
/** `c_bits` is an FP8 E8M0 bit pattern, not a host float value. */
aclspv_vid_t aclval_cfg_f8_e8m0_bits(
		const aclspv_wrd_t c_bits,
		h_aclspv_ctx_t h_ctx
		);
#endif

aclspv_vid_t aclval_cfg_f32(
		const float c_val, 
		h_aclspv_ctx_t h_ctx
		);


aclspv_vid_t aclval_cfg_f64(
		const double c_val, h_aclspv_ctx_t h_ctx);

typedef struct {
	aclspv_vid_t	m_id;
	aclspv_wrd_t	m_literal_mask;
} aclval_cfg_vec_broadcast_t;

/** @brief repeating vector */
aclval_cfg_vec_broadcast_t 	aclval_cfg_vec_broadcast(
		const aclty_id_t c_id_ty,
		const aclspv_vid_t c_val,
		const aclspv_wrd_t c_literal_mask,
		h_aclspv_ctx_t h_ctx
		);

aclspv_vid_t	aclval_cfg_by_enum(const aclspv_wrd2_t c_val, h_aclspv_ctx_t h_ctx, enum ACLSPV_ID_ c_ty);
ae2f_inline_f static aclspv_vid_t aclval_cfg(
		const aclspv_wrd2_t	c_val,
		h_aclspv_ctx_t		h_ctx,
		enum ACLVAL_NBYTE_	c_idx_nbyte,
		enum ACLVAL_TY_	c_idx_ty
		) {
	return aclval_cfg_by_enum(c_val, h_ctx, s_aclval_ty(c_idx_ty, c_idx_nbyte));
}


aclval_spec_t	aclval_cfg_spec_by_enum(
		const aclspv_wrd_t c_key,
		const aclspv_wrd2_t c_val,
		h_aclspv_ctx_t h_ctx,
		enum ACLSPV_ID_ c_ty
		);
ae2f_inline_f static aclval_spec_t aclval_cfg_spec(
		const u64_least		c_val,
		h_aclspv_ctx_t		h_ctx,
		enum ACLVAL_NBYTE_	c_idx_nbyte,
		enum ACLVAL_TY_	c_idx_ty,
		aclspv_wrd_t		c_idx_specconst
		) {
	return aclval_cfg_spec_by_enum(c_idx_specconst, c_val, h_ctx, s_aclval_ty(c_idx_ty, c_idx_nbyte));
}

aclval_t*  aclval_cfg_node2(
		const aclspv_wrd_t	c_key_0,
		const aclspv_wrd_t	c_key_1,
		h_aclspv_ctx_t		h_ctx
		);

ae2f_inline_f static aclval_t* aclval_cfg_node(
		const aclspv_wrd2_t	c_key,
		h_aclspv_ctx_t		h_ctx
		) {
	return aclval_cfg_node2(
			(aclspv_wrd_t)(c_key & 0xFFFFFFFFu)
			, (aclspv_wrd_t)(c_key >> 32) & 0xFFFFFFFFFu
			, h_ctx
			);
}

#endif
