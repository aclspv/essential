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

#ifndef	acltrl_f4_h
#define acltrl_f4_h

#include <aclspv.h>

typedef aclspv_wrd_t	acltrl_f4_t;

/** FP4 E2M1 bit pattern -> f32 value.
 *
 * E2M1 is the OCP MX 4-bit format: one sign bit, a 2-bit exponent (bias 1),
 * and a 1-bit mantissa. every bit pattern is finite; there is no infinity and
 * no NaN. the represented magnitudes are 0, 0.5, 1, 1.5, 2, 3, 4 and 6.
 * */
ae2f_unused ae2f_ccconst ae2f_inline_f static float acltrl_f4_e2m1_to_f32(
		const acltrl_f4_t c_bits) {
	static const float TABLE[16] = {
		0.0f,	0.5f,	1.0f,	1.5f,
		2.0f,	3.0f,	4.0f,	6.0f,
		-0.0f,	-0.5f,	-1.0f,	-1.5f,
		-2.0f,	-3.0f,	-4.0f,	-6.0f
	};

	return TABLE[(unsigned)(c_bits & 0xFu)];
}

/** f32 value -> FP4 E2M1 bit pattern.
 *
 * the value is truncated toward zero: magnitudes below 0.5 become a signed
 * zero, and a magnitude of 6 or more (including an infinity or a NaN)
 * saturates to the largest finite magnitude, 6.
 * */
ae2f_unused ae2f_ccconst ae2f_inline_f static acltrl_f4_t acltrl_f32_to_f4_e2m1(
		const float c_val) {
	union {
		float		m_flt;
		aclspv_wrd_t	m_u32;
	} CV;
	aclspv_wrd_t	SIGN;
	aclspv_wrd_t	ABS;
	aclspv_wrd_t	MAG;

	CV.m_flt = c_val;
	SIGN = (CV.m_u32 >> 31) & 1u;
	ABS = CV.m_u32 & 0x7FFFFFFFu;

	/** the thresholds are the exact binary32 images of the positive E2M1
	 * magnitudes. comparing the bit image keeps the order of the finite
	 * values, and maps infinity and NaN to the saturating branch. */
	if(ABS < 0x3F000000u)		MAG = 0u;	/** < 0.5 */
	else if(ABS < 0x3F800000u)	MAG = 1u;	/** < 1.0 */
	else if(ABS < 0x3FC00000u)	MAG = 2u;	/** < 1.5 */
	else if(ABS < 0x40000000u)	MAG = 3u;	/** < 2.0 */
	else if(ABS < 0x40400000u)	MAG = 4u;	/** < 3.0 */
	else if(ABS < 0x40800000u)	MAG = 5u;	/** < 4.0 */
	else if(ABS < 0x40C00000u)	MAG = 6u;	/** < 6.0 */
	else				MAG = 7u;	/** >= 6.0, infinity, NaN */

	return (acltrl_f4_t)((SIGN << 3) | MAG);
}

#endif
