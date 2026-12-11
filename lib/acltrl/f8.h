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

#ifndef	acltrl_f8_h
#define acltrl_f8_h

#include <aclspv.h>

/** `ae2f::num`'s generic float-to-float cast (used for the E5M2 encoding,
 * which is a plain IEEE-754 layout with a 5-bit exponent / 2-bit mantissa). */
#include <.ae2f/num/flt/cast.h>

typedef aclspv_wrd_t	acltrl_f8_t;

/** 2^c_exp as a float; c_exp must be inside the f32 normal exponent range. */
ae2f_unused ae2f_ccconst ae2f_inline_f static float acltrl_pow2i(const int c_exp) {
	union {
		aclspv_wrd_t	m_u32;
		float		m_f32;
	} CV;

	CV.m_u32 = (aclspv_wrd_t)((aclspv_wrd_t)(127 + c_exp) << 23);
	return CV.m_f32;
}

/** f32 value -> FP8 E5M2 bit pattern.
 *
 * E5M2 is IEEE-754 with 5 exponent bits (bias 15) and 2 mantissa bits: it has
 * an implicit leading bit and infinity. the mantissa is truncated.
 * */
ae2f_unused ae2f_ccconst ae2f_inline_f static acltrl_f8_t acltrl_f32_to_f8_e5m2(
		const float c_val) {
	aclspv_wrd_t	src[1];
	aclspv_wrd_t	dst[1];
	aclspv_wrd_t	idx;
	aclspv_wrd_t	exp;
	union {
		float		m_flt;
		aclspv_wrd_t	m_u32;
	} CV;

	CV.m_flt = c_val;
	src[0] = CV.m_u32;
	dst[0] = 0;

	_ae2fnum_flt_cast(
			acltrl_f8
			, aclspv_wrd_t
			, _ae2fnum_flt_cast_dec_ieee
			, _ae2fnum_flt_cast_enc_nan_ieee
			, _ae2fnum_flt_cast_enc_inf_ieee
			, _ae2fnum_flt_cast_enc_fin_ieee
			, aclspv_wrd_t,  2, 5, 0x0f, 0x1f, 1, 0
			, aclspv_wrd_t, 23, 8, 0x7f, 0xff, 1, 0
			, dst, src, idx, exp);

	return (acltrl_f8_t)(dst[0] & 0xFFu);
}

/** FP8 E5M2 bit pattern -> f32 value. */
ae2f_unused ae2f_ccconst ae2f_inline_f static float acltrl_f8_e5m2_to_f32(
		const acltrl_f8_t c_bits) {
	aclspv_wrd_t	src[1];
	aclspv_wrd_t	dst[1];
	aclspv_wrd_t	idx;
	aclspv_wrd_t	exp;
	union {
		float		m_flt;
		aclspv_wrd_t	m_u32;
	} CV;

	src[0] = (aclspv_wrd_t)(c_bits & 0xFFu);
	dst[0] = 0;

	_ae2fnum_flt_cast(
			acltrl_f8
			, aclspv_wrd_t
			, _ae2fnum_flt_cast_dec_ieee
			, _ae2fnum_flt_cast_enc_nan_ieee
			, _ae2fnum_flt_cast_enc_inf_ieee
			, _ae2fnum_flt_cast_enc_fin_ieee
			, aclspv_wrd_t, 23, 8, 0x7f, 0xff, 1, 0
			, aclspv_wrd_t,  2, 5, 0x0f, 0x1f, 1, 0
			, dst, src, idx, exp);

	CV.m_u32 = dst[0];
	return CV.m_flt;
}

/** f32 value -> FP8 E4M3 bit pattern.
 *
 * E4M3 has no infinity: exponent 15 with an all-ones mantissa is NaN, every
 * other exponent-15 value is finite, and the largest finite is 448 (0x7E).
 * out-of-range values saturate to that largest finite magnitude. the mantissa
 * is truncated.
 * */
ae2f_unused ae2f_ccconst ae2f_inline_f static acltrl_f8_t acltrl_f32_to_f8_e4m3(
		const float c_val) {
	aclspv_wrd_t	src[1];
	aclspv_wrd_t	dst[1];
	aclspv_wrd_t	idx;
	aclspv_wrd_t	exp;
	union {
		float		m_flt;
		aclspv_wrd_t	m_u32;
	} CV;

	CV.m_flt = c_val;
	src[0] = CV.m_u32;
	dst[0] = 0;

	_ae2fnum_flt_cast(
			acltrl_f8
			, aclspv_wrd_t
			, _ae2fnum_flt_cast_dec_ieee
			, _ae2fnum_flt_cast_enc_nan_e4m3
			, _ae2fnum_flt_cast_enc_inf_e4m3
			, _ae2fnum_flt_cast_enc_fin_e4m3
			, aclspv_wrd_t, 3, 4, 0x07, 0x0f, 1, 0
			, aclspv_wrd_t, 23, 8, 0x7f, 0xff, 1, 0
			, dst, src, idx, exp);

	return (acltrl_f8_t)(dst[0] & 0xFFu);
}

/** FP8 E4M3 bit pattern -> f32 value. */
ae2f_unused ae2f_ccconst ae2f_inline_f static float acltrl_f8_e4m3_to_f32(
		const acltrl_f8_t c_bits) {
	aclspv_wrd_t	src[1];
	aclspv_wrd_t	dst[1];
	aclspv_wrd_t	idx;
	aclspv_wrd_t	exp;
	union {
		float		m_flt;
		aclspv_wrd_t	m_u32;
	} CV;

	src[0] = (aclspv_wrd_t)(c_bits & 0xFFu);
	dst[0] = 0;

	_ae2fnum_flt_cast(
			acltrl_f8
			, aclspv_wrd_t
			, _ae2fnum_flt_cast_dec_e4m3
			, _ae2fnum_flt_cast_enc_nan_ieee
			, _ae2fnum_flt_cast_enc_inf_ieee
			, _ae2fnum_flt_cast_enc_fin_ieee
			, aclspv_wrd_t, 23, 8, 0x7f, 0xff, 1, 0
			, aclspv_wrd_t, 3, 4, 0x07, 0x0f, 1, 0
			, dst, src, idx, exp);

	CV.m_u32 = dst[0];
	return CV.m_flt;
}

/** f32 value -> FP8 E8M0 bit pattern.
 *
 * E8M0 is the unsigned scale format from the OCP MX specification: 8 exponent
 * bits, no sign, no mantissa, no zero. the represented value is 2^(bits - 127)
 * for bits 0..254, and bits 255 is NaN. a normal f32 has the same exponent
 * bias, so its biased exponent is the E8M0 bit pattern; the mantissa is
 * dropped (truncation), zero and subnormals flush to the smallest scale
 * (2^-127, bits 0), and NaN/infinity become the all-ones NaN. */
ae2f_unused ae2f_ccconst ae2f_inline_f static acltrl_f8_t acltrl_f32_to_f8_e8m0(
		const float c_val) {
	aclspv_wrd_t	src[1];
	aclspv_wrd_t	dst[1];
	aclspv_wrd_t	idx;
	aclspv_wrd_t	exp;
	union {
		float		m_flt;
		aclspv_wrd_t	m_u32;
	} CV;

	CV.m_flt = c_val;
	src[0] = CV.m_u32;
	dst[0] = 0;

	_ae2fnum_flt_cast(
			acltrl_f8
			, aclspv_wrd_t
			, _ae2fnum_flt_cast_dec_ieee
			, _ae2fnum_flt_cast_enc_nan_e8m0
			, _ae2fnum_flt_cast_enc_inf_e8m0
			, _ae2fnum_flt_cast_enc_fin_e8m0
			, aclspv_wrd_t, 0, 8, 0x7F, 0xFF, 0, 0
			, aclspv_wrd_t, 23, 8, 0x7F, 0xFF, 1, 0
			, dst, src, idx, exp);

	return (acltrl_f8_t)(dst[0] & 0xFFu);
}

/** FP8 E8M0 bit pattern -> f32 value. */
ae2f_unused ae2f_ccconst ae2f_inline_f static float acltrl_f8_e8m0_to_f32(
		const acltrl_f8_t c_bits) {
	aclspv_wrd_t	src[1];
	aclspv_wrd_t	dst[1];
	aclspv_wrd_t	idx;
	aclspv_wrd_t	exp;
	union {
		float		m_flt;
		aclspv_wrd_t	m_u32;
	} CV;

	src[0] = (aclspv_wrd_t)(c_bits & 0xFFu);
	dst[0] = 0;

	_ae2fnum_flt_cast(
			acltrl_f8
			, aclspv_wrd_t
			, _ae2fnum_flt_cast_dec_e8m0
			, _ae2fnum_flt_cast_enc_nan_ieee
			, _ae2fnum_flt_cast_enc_inf_ieee
			, _ae2fnum_flt_cast_enc_fin_ieee
			, aclspv_wrd_t, 23, 8, 0x7F, 0xFF, 1, 0
			, aclspv_wrd_t, 0, 8, 0x7F, 0xFF, 0, 0
			, dst, src, idx, exp);

	CV.m_u32 = dst[0];
	return CV.m_flt;
}

#endif
