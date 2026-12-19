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

#include "./simd.h"
#include <aclty.h>


aclspv_id_t aclty_simd_elmtype(aclty_simd_t c, h_aclspv_ctx_t h_ctx) {
	unless(c) return 0;
	ae2f_ifnezerr_strict(c == ACLSPV_ID_VOID) return 0;

	if(c < (aclspv_id_t)ACLSPV_ID_END) {
		return c;
	}

	{
		aclty_t* ae2f_restrict p = aclty_find(c, h_ctx);

		ae2f_ifezerr(p)
			return 0;

		switch(p->m_class) {
			default:
				ae2f_unreachable();

			case ACLTY_STRUCT:
			case ACLTY_ARR:
			case ACLTY_PTR:
			case ACLTY_UNTYPED_PTR:
			case ACLTY_FN:
			case ACLTY_FN_ARG:
			case ACLTY_STRUCT_MBR:
			case ACLTY_DCR:
			case ACLTY_RESERVED:
				return 0;

			case ACLTY_MAT:
				return 0;

			case ACLTY_NBAR:
			case ACLTY_EVENT:
			case ACLTY_ACCEL:
			case ACLTY_IMG:
			case ACLTY_IMG_CL:
			case ACLTY_SAMPLER:
			case ACLTY_SAMPLED_IMG:
				return 0;

			case ACLTY_VEC:
				return p->m_info.m_vec.m_type;
		}

		ae2f_unreachable();
	}
}

aclspv_id_t aclty_simd_chxg_sclr(aclty_simd_t c, aclty_sclr_t c_class, h_aclspv_ctx_t h) {
	ae2f_ifezerr(c)		return 0;
	ae2f_ifezerr(c_class)	return 0;
	ae2f_ifezerr(c_class)	return 0;
	ae2f_ifnezerr_strict(c_class >= (aclspv_id_t)ACLSPV_ID_END) return 0;
	ae2f_ifnezerr_strict(c == ACLSPV_ID_VOID) return 0;
	ae2f_ifnezerr_strict(c_class == ACLSPV_ID_VOID) return 0;

	if(c < (aclspv_id_t)ACLSPV_ID_END) {
		return c_class;	/** c_class */
	}

	{
		aclty_t* ae2f_restrict p = aclty_find(c, h);

		ae2f_ifezerr(p)
			return 0;

		switch(p->m_class) {
			default:
				ae2f_unreachable();

			case ACLTY_STRUCT:
			case ACLTY_ARR:
			case ACLTY_PTR:
			case ACLTY_UNTYPED_PTR:
			case ACLTY_FN:
			case ACLTY_FN_ARG:
			case ACLTY_STRUCT_MBR:
			case ACLTY_DCR:
			case ACLTY_RESERVED:
				return 0;

			case ACLTY_MAT:
				return 0;

			case ACLTY_NBAR:
			case ACLTY_EVENT:
			case ACLTY_ACCEL:
			case ACLTY_IMG:
			case ACLTY_IMG_CL:
			case ACLTY_SAMPLER:
			case ACLTY_SAMPLED_IMG:
				return 0;

			case ACLTY_VEC:
				return aclty_mk_vec(
						c_class
						, p->m_info.m_vec.m_num
						, h
						);
		}

		ae2f_unreachable();
	}
}

#include <aclctx/err.h>
#include <ae2f/pat/dbg.h>

aclspv_id_t aclty_simd_broadcast(aclspv_id_t c, aclty_simd_t c_ty, aclspv_wrd_t c_literal_mask, h_aclspv_ctx_t h) {
	ae2f_ifezerr(c)		return 0;
	ae2f_ifezerr(c_ty)	return 0;
	ae2f_ifezerr(h)		return 0;


	if(aclty_is_sclr(c)) return c;

	ae2fpat_assertassumeunless(c_ty >= (aclspv_id_t)ACLSPV_ID_END) {
		/** should be a HARD ERROR */
		_aclctx_err(h, ACLSPV_COMPILE_UNHANDLED);
		return 0;
	}

	{
		aclty_t* ae2f_restrict p = aclty_find(c_ty, h);

		ae2f_ifezerr(p)
			return 0;

		switch(p->m_class) {
			default:
				ae2f_unreachable();

			case ACLTY_STRUCT:
			case ACLTY_ARR:
			case ACLTY_PTR:
			case ACLTY_UNTYPED_PTR:
			case ACLTY_FN:
			case ACLTY_FN_ARG:
			case ACLTY_STRUCT_MBR:
			case ACLTY_DCR:
			case ACLTY_RESERVED:
				return 0;

			case ACLTY_MAT:
				return 0;

			case ACLTY_NBAR:
			case ACLTY_EVENT:
			case ACLTY_ACCEL:
			case ACLTY_IMG:
			case ACLTY_IMG_CL:
			case ACLTY_SAMPLER:
			case ACLTY_SAMPLED_IMG:
				return 0;

			case ACLTY_VEC:
				return aclval_cfg_vec_broadcast(
						c_ty
						, c
						, c_literal_mask
						, h
						).m_id;
		}

		ae2f_unreachable();
	}
}
