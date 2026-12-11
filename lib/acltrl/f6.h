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

#ifndef	acltrl_f6_h
#define acltrl_f6_h

#include <aclspv.h>

typedef aclspv_wrd_t	acltrl_f6_t;

/** 2^c_exp as a float; c_exp must be inside the f32 normal exponent range. */
ae2f_unused ae2f_ccconst ae2f_inline_f static float acltrl_f6_pow2i(const int c_exp) {
	union {
		aclspv_wrd_t	m_u32;
		float		m_f32;
	} CV;

	CV.m_u32 = (aclspv_wrd_t)((aclspv_wrd_t)(127 + c_exp) << 23);
	return CV.m_f32;
}

/** decode an OCP MX FP6 bit pattern into an f32 value.
 *
 * the two encodings differ only in their field widths and exponent bias:
 * E2M3 has a 2-bit exponent and a 3-bit mantissa, E3M2 has a 3-bit exponent
 * and a 2-bit mantissa. every bit pattern is finite; there is no infinity and
 * no NaN.
 * */
ae2f_unused ae2f_ccconst ae2f_inline_f static float acltrl_f6_to_f32(
		const acltrl_f6_t	c_bits,
		const unsigned		c_exp_bits,
		const unsigned		c_man_bits,
		const int		c_bias
		) {
	const aclspv_wrd_t	SIGN = (c_bits >> (c_exp_bits + c_man_bits)) & 1u;
	const aclspv_wrd_t	EXP = (c_bits >> c_man_bits)
		& (((aclspv_wrd_t)1u << c_exp_bits) - 1u);
	const aclspv_wrd_t	MAN = c_bits
		& (((aclspv_wrd_t)1u << c_man_bits) - 1u);
	aclspv_wrd_t		SIG;
	int			E;
	float			MAG;

	if(EXP == 0u) {
		SIG = MAN;
		E = 1 - c_bias - (int)c_man_bits;
	} else {
		SIG = ((aclspv_wrd_t)1u << c_man_bits) | MAN;
		E = (int)EXP - c_bias - (int)c_man_bits;
	}

	MAG = (float)SIG * acltrl_f6_pow2i(E);
	return SIGN ? -MAG : MAG;
}

/** encode an f32 value as an OCP MX FP6 bit pattern.
 *
 * the value is truncated toward zero. a magnitude below the smallest
 * subnormal becomes a signed zero, and a magnitude at or above the largest
 * finite value (including an infinity or a NaN) saturates to the largest
 * finite magnitude.
 * */
ae2f_unused ae2f_ccconst ae2f_inline_f static acltrl_f6_t acltrl_f32_to_f6(
		const float	c_val,
		const unsigned	c_exp_bits,
		const unsigned	c_man_bits,
		const int	c_bias
		) {
	const aclspv_wrd_t	MAN_MASK = ((aclspv_wrd_t)1u << c_man_bits) - 1u;
	const aclspv_wrd_t	EXP_MAX = ((aclspv_wrd_t)1u << c_exp_bits) - 1u;
	const unsigned		SIGN_SHIFT = c_exp_bits + c_man_bits;
	const aclspv_wrd_t	MAX_BITS = (EXP_MAX << c_man_bits) | MAN_MASK;
	union {
		float		m_flt;
		aclspv_wrd_t	m_u32;
	} CV;
	aclspv_wrd_t		SIGN;
	aclspv_wrd_t		ABS;
	aclspv_wrd_t		E32;
	aclspv_wrd_t		FRAC;
	aclspv_wrd_t		SIG;
	aclspv_wrd_t		EFIELD;
	aclspv_wrd_t		MFIELD;
	int			E;
	int			MAXE;
	unsigned		SHIFT;

	CV.m_flt = c_val;
	SIGN = (CV.m_u32 >> 31) & 1u;
	ABS = CV.m_u32 & 0x7FFFFFFFu;

	if(ABS >= 0x7F800000u)
		return (acltrl_f6_t)((SIGN << SIGN_SHIFT) | MAX_BITS);

	if(ABS == 0u)
		return (acltrl_f6_t)(SIGN << SIGN_SHIFT);

	E32 = (ABS >> 23) & 0xFFu;
	FRAC = ABS & 0x7FFFFFu;
	SIG = ((aclspv_wrd_t)1u << 23) | FRAC;
	E = (int)E32 - 127;
	MAXE = (int)EXP_MAX - c_bias;

	if(E > MAXE)
		return (acltrl_f6_t)((SIGN << SIGN_SHIFT) | MAX_BITS);

	if(E >= 1 - c_bias) {
		EFIELD = (aclspv_wrd_t)(E + c_bias);
		MFIELD = (SIG >> (23u - c_man_bits)) & MAN_MASK;
	} else {
		SHIFT = (unsigned)(24 - c_bias - (int)c_man_bits - E);

		EFIELD = 0u;
		MFIELD = (SHIFT >= 24u) ? 0u : ((SIG >> SHIFT) & MAN_MASK);
	}

	return (acltrl_f6_t)((SIGN << SIGN_SHIFT)
			| (EFIELD << c_man_bits)
			| MFIELD);
}

/** FP6 E2M3 bit pattern -> f32 value. */
ae2f_unused ae2f_ccconst ae2f_inline_f static float acltrl_f6_e2m3_to_f32(
		const acltrl_f6_t c_bits) {
	return acltrl_f6_to_f32(c_bits, 2u, 3u, 1);
}

/** f32 value -> FP6 E2M3 bit pattern. */
ae2f_unused ae2f_ccconst ae2f_inline_f static acltrl_f6_t acltrl_f32_to_f6_e2m3(
		const float c_val) {
	return acltrl_f32_to_f6(c_val, 2u, 3u, 1);
}

/** FP6 E3M2 bit pattern -> f32 value. */
ae2f_unused ae2f_ccconst ae2f_inline_f static float acltrl_f6_e3m2_to_f32(
		const acltrl_f6_t c_bits) {
	return acltrl_f6_to_f32(c_bits, 3u, 2u, 3);
}

/** f32 value -> FP6 E3M2 bit pattern. */
ae2f_unused ae2f_ccconst ae2f_inline_f static acltrl_f6_t acltrl_f32_to_f6_e3m2(
		const float c_val) {
	return acltrl_f32_to_f6(c_val, 3u, 2u, 3);
}

#endif
