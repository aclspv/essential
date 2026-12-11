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

#include "./sclr.h"

#include <aclutil/emitx.h>
#include <aclctx/capability.h>
#include <aclctx/extension.h>
#include <ae2f/pat/dbg.h>

ae2f_ccconst aclspv_bool_t aclty_is_sclr_uint(const aclty_sclr_t c) {
	switch(c) {
		case ACLSPV_ID_U8:
		case ACLSPV_ID_U16:
		case ACLSPV_ID_U32:
		case ACLSPV_ID_U64:
			return 1;

		case ACLSPV_ID_I32:
		case ACLSPV_ID_I8:
		case ACLSPV_ID_I16:
		case ACLSPV_ID_I64:
#if	__ACLSPV_SCLR_F4_E2M1
		case ACLSPV_ID_F4_E2M1:
#endif
#if	__ACLSPV_SCLR_F6_E2M3
		case ACLSPV_ID_F6_E2M3:
#endif
#if	__ACLSPV_SCLR_F6_E3M2
		case ACLSPV_ID_F6_E3M2:
#endif
#if	__ACLSPV_SCLR_F8_E4M3
		case ACLSPV_ID_F8_E4M3:
#endif
#if	__ACLSPV_SCLR_F8_E5M2
		case ACLSPV_ID_F8_E5M2:
#endif
#if	__ACLSPV_SCLR_F16
		case ACLSPV_ID_F16:
#endif
#if	__ACLSPV_SCLR_BF16
		case ACLSPV_ID_BF16:
#endif
		case ACLSPV_ID_F32:
		case ACLSPV_ID_F64:
		case ACLSPV_ID_END:
		case ACLSPV_ID_VOID:
		default:
			return 0;
	}

	ae2f_unreachable();
}

ae2f_ccconst aclspv_bool_t aclty_is_sclr_sint(const aclty_sclr_t c) {
	switch(c) {
		case ACLSPV_ID_I32:
		case ACLSPV_ID_I8:
		case ACLSPV_ID_I16:
		case ACLSPV_ID_I64:
			return 1;

#if	__ACLSPV_SCLR_F4_E2M1
		case ACLSPV_ID_F4_E2M1:
#endif
#if	__ACLSPV_SCLR_F6_E2M3
		case ACLSPV_ID_F6_E2M3:
#endif
#if	__ACLSPV_SCLR_F6_E3M2
		case ACLSPV_ID_F6_E3M2:
#endif
#if	__ACLSPV_SCLR_F8_E4M3
		case ACLSPV_ID_F8_E4M3:
#endif
#if	__ACLSPV_SCLR_F8_E5M2
		case ACLSPV_ID_F8_E5M2:
#endif
#if	__ACLSPV_SCLR_F16
		case ACLSPV_ID_F16:
#endif
#if	__ACLSPV_SCLR_BF16
		case ACLSPV_ID_BF16:
#endif
		case ACLSPV_ID_F32:
		case ACLSPV_ID_F64:
		case ACLSPV_ID_U8:
		case ACLSPV_ID_U16:
		case ACLSPV_ID_U32:
		case ACLSPV_ID_U64:
		case ACLSPV_ID_END:
		case ACLSPV_ID_VOID:
		default:
			return 0;
	}

	ae2f_unreachable();
}


ae2f_ccconst aclspv_bool_t aclty_is_sclr_signed(const aclty_sclr_t c) {
	switch(c) {
		case ACLSPV_ID_I32:
		case ACLSPV_ID_I8:
		case ACLSPV_ID_I16:
		case ACLSPV_ID_I64:
#if	__ACLSPV_SCLR_F4_E2M1
		case ACLSPV_ID_F4_E2M1:
#endif
#if	__ACLSPV_SCLR_F6_E2M3
		case ACLSPV_ID_F6_E2M3:
#endif
#if	__ACLSPV_SCLR_F6_E3M2
		case ACLSPV_ID_F6_E3M2:
#endif
#if	__ACLSPV_SCLR_F8_E4M3
		case ACLSPV_ID_F8_E4M3:
#endif
#if	__ACLSPV_SCLR_F8_E5M2
		case ACLSPV_ID_F8_E5M2:
#endif
#if	__ACLSPV_SCLR_F16
		case ACLSPV_ID_F16:
#endif
#if	__ACLSPV_SCLR_BF16
		case ACLSPV_ID_BF16:
#endif
		case ACLSPV_ID_F32:
		case ACLSPV_ID_F64:
			return 1;
		case ACLSPV_ID_U8:
		case ACLSPV_ID_U16:
		case ACLSPV_ID_U32:
		case ACLSPV_ID_U64:
		case ACLSPV_ID_END:
		case ACLSPV_ID_VOID:
		default:
			return 0;
	}
}

ae2f_ccconst aclspv_bool_t aclty_is_sclr_int(const aclty_sclr_t c_id_default) {
	return aclty_is_sclr_uint(c_id_default) || aclty_is_sclr_sint(c_id_default);
}

ae2f_ccconst aclspv_bool_t aclty_is_sclr_flt(const aclty_sclr_t c_id_default) {
	switch(c_id_default) {
#if	__ACLSPV_SCLR_F4_E2M1
		case ACLSPV_ID_F4_E2M1:
#endif
#if	__ACLSPV_SCLR_F6_E2M3
		case ACLSPV_ID_F6_E2M3:
#endif
#if	__ACLSPV_SCLR_F6_E3M2
		case ACLSPV_ID_F6_E3M2:
#endif
#if	__ACLSPV_SCLR_F8_E4M3
		case ACLSPV_ID_F8_E4M3:
#endif
#if	__ACLSPV_SCLR_F8_E5M2
		case ACLSPV_ID_F8_E5M2:
#endif
#if	__ACLSPV_SCLR_F8_E8M0
		case ACLSPV_ID_F8_E8M0:
#endif
#if	__ACLSPV_SCLR_F16
		case ACLSPV_ID_F16:
#endif
#if	__ACLSPV_SCLR_BF16
		case ACLSPV_ID_BF16:
#endif
		case ACLSPV_ID_F32:
		case ACLSPV_ID_F64:
			return 1;

		case ACLSPV_ID_I8:
		case ACLSPV_ID_I16:
		case ACLSPV_ID_I32:
		case ACLSPV_ID_I64:
		case ACLSPV_ID_U8:
		case ACLSPV_ID_U16:
		case ACLSPV_ID_U32:
		case ACLSPV_ID_U64:
		case ACLSPV_ID_END:
		case ACLSPV_ID_VOID:
		default:
			return 0;
	}


	ae2f_unreachable();
}

ae2f_ccconst aclspv_bool_t aclty_is_default(const aclty_default_t c_id_default) {
	switch(c_id_default) {
#if	__ACLSPV_SCLR_F4_E2M1
		case ACLSPV_ID_F4_E2M1:
#endif
#if	__ACLSPV_SCLR_F6_E2M3
		case ACLSPV_ID_F6_E2M3:
#endif
#if	__ACLSPV_SCLR_F6_E3M2
		case ACLSPV_ID_F6_E3M2:
#endif
#if	__ACLSPV_SCLR_F8_E4M3
		case ACLSPV_ID_F8_E4M3:
#endif
#if	__ACLSPV_SCLR_F8_E5M2
		case ACLSPV_ID_F8_E5M2:
#endif
#if	__ACLSPV_SCLR_F8_E8M0
		case ACLSPV_ID_F8_E8M0:
#endif
#if	__ACLSPV_SCLR_F16
		case ACLSPV_ID_F16:
#endif
#if	__ACLSPV_SCLR_BF16
		case ACLSPV_ID_BF16:
#endif
		case ACLSPV_ID_F32:
		case ACLSPV_ID_F64:
		case ACLSPV_ID_I8:
		case ACLSPV_ID_I16:
		case ACLSPV_ID_I32:
		case ACLSPV_ID_I64:
		case ACLSPV_ID_END:
		case ACLSPV_ID_VOID:
		case ACLSPV_ID_U8:
		case ACLSPV_ID_U16:
		case ACLSPV_ID_U32:
		case ACLSPV_ID_U64:
			return 1;
		default:
			return 0;
	}

	ae2f_unreachable();
}

ae2f_ccconst aclspv_bool_t
aclty_is_sclr_num(const aclty_sclr_t c_id_default) {
	return aclty_is_sclr_int(c_id_default) || aclty_is_sclr_flt(c_id_default);
}

ae2f_ccconst aclty_default_t aclty_get_sclr_flt(aclty_sclr_width_t bit_width) {
	switch(bit_width) {
		case 4:
#if	__ACLSPV_SCLR_F4_E2M1
			return ACLSPV_ID_F4_E2M1;
#else
			return ACLSPV_ID_END;
#endif
		case 6:
#if	__ACLSPV_SCLR_F6_E2M3
			return ACLSPV_ID_F6_E2M3;
#elif	__ACLSPV_SCLR_F6_E3M2
			return ACLSPV_ID_F6_E3M2;
#else
			return ACLSPV_ID_END;
#endif
		case 8:
#if	__ACLSPV_SCLR_F8_E4M3
			return ACLSPV_ID_F8_E4M3;
#elif	__ACLSPV_SCLR_F8_E5M2
			return ACLSPV_ID_F8_E5M2;
#endif
		case 16:
#if	__ACLSPV_SCLR_F16
			return ACLSPV_ID_F16;
#elif	__ACLSPV_SCLR_BF16
			return ACLSPV_ID_BF16;
#endif
		case 32:
			return ACLSPV_ID_F32;
		case 64:
			return ACLSPV_ID_F64;
		default:
			return ACLSPV_ID_END;
	}

	ae2f_unreachable();
}

ae2f_ccconst aclty_default_t aclty_get_sclr_sint(aclty_sclr_width_t bit_width) {
	switch(bit_width) {
		case 8:
			return ACLSPV_ID_I8;
		case 16:
			return ACLSPV_ID_I16;
		case 32:
			return ACLSPV_ID_I32;
		case 64:
			return ACLSPV_ID_I64;
		default:
			return ACLSPV_ID_END;
	}

	ae2f_unreachable();
}

ae2f_ccconst aclty_default_t aclty_get_sclr_uint(aclty_sclr_width_t bit_width) {
	switch(bit_width) {
		case 8:
			return ACLSPV_ID_U8;
		case 16:
			return ACLSPV_ID_U16;
		case 32:
			return ACLSPV_ID_U32;
		case 64:
			return ACLSPV_ID_U64;
		default:
			return ACLSPV_ID_END;
	}

	ae2f_unreachable();
}

ae2f_ccconst aclspv_uiter_t aclty_get_sclr_width(const aclty_sclr_t c_id_default) {
	switch(c_id_default) {
		case ACLSPV_ID_BOOL:
			return 1;

#if	__ACLSPV_SCLR_F4_E2M1
		case ACLSPV_ID_F4_E2M1:
			return 4;
#endif

#if	__ACLSPV_SCLR_F6_E2M3
		case ACLSPV_ID_F6_E2M3:
#endif
#if	__ACLSPV_SCLR_F6_E3M2
		case ACLSPV_ID_F6_E3M2:
#endif
			return 6;

		case ACLSPV_ID_I8:
		case ACLSPV_ID_U8:
#if	__ACLSPV_SCLR_F8_E4M3
		case ACLSPV_ID_F8_E4M3:
#endif
#if	__ACLSPV_SCLR_F8_E5M2
		case ACLSPV_ID_F8_E5M2:
#endif
#if	__ACLSPV_SCLR_F8_E8M0
		case ACLSPV_ID_F8_E8M0:
#endif
			return 8;

		case ACLSPV_ID_I16:
		case ACLSPV_ID_U16:
#if	__ACLSPV_SCLR_F16
		case ACLSPV_ID_F16:
#endif
#if	__ACLSPV_SCLR_BF16
		case ACLSPV_ID_BF16:
#endif
			return 16;

		case ACLSPV_ID_I32:
		case ACLSPV_ID_U32:
		case ACLSPV_ID_F32:
			return 32;

		case ACLSPV_ID_F64:
		case ACLSPV_ID_I64:
		case ACLSPV_ID_U64:
			return 64;

		case ACLSPV_ID_END:
		case ACLSPV_ID_VOID:
		default:
			return 0;
	}

	ae2f_unreachable();
}

/** OpenCL has one OpTypeInt per width: the signed and unsigned names share
 * the unsigned declaration. the semantic signed id stays distinct so the
 * instruction selection keeps choosing OpSDiv / OpSLessThan. */
static aclspv_id_t s_mk_sclr_ocl(
		const aclspv_id_t	c_unsigned,
		const aclspv_id_t	c_signed,
		h_aclspv_ctx_t		h_ctx
		) {
	ae2f_ifezerr(aclty_mk_default(c_unsigned, h_ctx))
		return 0;

	h_ctx->m_id_defaults[c_signed] = c_signed;
	return c_signed;
}

aclspv_id_t aclty_mk_default(
		const aclty_default_t	c_id_default,
		h_aclspv_ctx_t	h_ctx
		)
{
	ae2fpat_assertassume(h_ctx);

	ae2f_ifezerr(c_id_default < (aclspv_wrd_t)(ACLSPV_ID_END))
		return 0;

	if(h_ctx->m_id_defaults[c_id_default])
		return c_id_default;

	if(h_ctx->m_usrcfg.m_mdl_mem == (aclspv_wrd_t)SpvMemoryModelOpenCL) {
		switch(c_id_default) {
			case ACLSPV_ID_I8:
				return s_mk_sclr_ocl(ACLSPV_ID_U8, ACLSPV_ID_I8, h_ctx);
			case ACLSPV_ID_I16:
				return s_mk_sclr_ocl(ACLSPV_ID_U16, ACLSPV_ID_I16, h_ctx);
			case ACLSPV_ID_I32:
				return s_mk_sclr_ocl(ACLSPV_ID_U32, ACLSPV_ID_I32, h_ctx);
			case ACLSPV_ID_I64:
				return s_mk_sclr_ocl(ACLSPV_ID_U64, ACLSPV_ID_I64, h_ctx);

			case ACLSPV_ID_U8:
			case ACLSPV_ID_U16:
			case ACLSPV_ID_U32:
			case ACLSPV_ID_U64:
			case ACLSPV_ID_BOOL:
			case ACLSPV_ID_VOID:
			default:
				break;
		}
	}

#define CTX		h_ctx
#define	ret_count	h_ctx->m_count.m_types
	switch(c_id_default) {
		case ACLSPV_ID_END:
		default:
			return 0;

		case ACLSPV_ID_BOOL:
			ae2f_ifezerr((ret_count = aclutil_emitx_2(
							&CTX->m_section.m_types
							, ret_count
							, SpvOpTypeBool
							, ACLSPV_ID_BOOL)))
				return 0;
			break;

		case ACLSPV_ID_VOID:
			/** OpTypeVoid */
			ae2f_ifezerr((ret_count = aclutil_emitx_2(
							&CTX->m_section.m_types
							, ret_count
							, SpvOpTypeVoid
							, ACLSPV_ID_VOID)))
				return 0;
			break;

		case ACLSPV_ID_I64:
			ae2f_ifezerr(aclctx_add_capability_by_flag(CTX, SpvCapabilityInt64))
				return 0;

			ae2f_expected_but_else(
					ret_count = aclutil_emitx_4(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeInt
						, ACLSPV_ID_I64
						, 64, 1))
				return 0;

			break;

		case ACLSPV_ID_U64:
			ae2f_expected_but_else(aclctx_add_capability_by_flag(CTX, SpvCapabilityInt64))
				return 0;

			ae2f_expected_but_else(
					ret_count = aclutil_emitx_4(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeInt
						, ACLSPV_ID_U64
						, 64, 0))
				return 0;

			break;
		case ACLSPV_ID_U32:
			ae2f_expected_but_else(
					ret_count = aclutil_emitx_4(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeInt
						, ACLSPV_ID_U32
						, 32, 0))
				return 0;
			break;

		case ACLSPV_ID_I32:
			ae2f_expected_but_else(
					ret_count = aclutil_emitx_4(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeInt
						, ACLSPV_ID_I32
						, 32, 1))
				return 0;
			break;

		case ACLSPV_ID_U16:

			ae2f_ifezerr(
					ret_count = aclutil_emitx_4(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeInt
						, ACLSPV_ID_U16
						, 16, 0))
				return 0;

			ae2f_ifezerr(aclctx_add_capability_by_flag(CTX, SpvCapabilityInt16))
				return 0;

			break;

		case ACLSPV_ID_I16:
			ae2f_ifezerr(aclctx_add_capability_by_flag(CTX, SpvCapabilityInt16))
				return 0;

			ae2f_ifezerr(
					ret_count = aclutil_emitx_4(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeInt
						, ACLSPV_ID_I16
						, 16, 1))
				return 0;

			break;

		case ACLSPV_ID_U8:
			ae2f_ifezerr(aclctx_add_capability_by_flag(CTX, SpvCapabilityInt8))
				return 0;

			ae2f_ifezerr(
					ret_count = aclutil_emitx_4(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeInt
						, ACLSPV_ID_U8
						, 8, 0))
				return 0;
			break;

		case ACLSPV_ID_I8:
			ae2f_ifezerr(aclctx_add_capability_by_flag(CTX, SpvCapabilityInt8))
				return 0;

			ae2f_ifezerr(
					ret_count = aclutil_emitx_4(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeInt
						, ACLSPV_ID_I8
						, 8, 1))
				return 0;

			break;
#if	__ACLSPV_SCLR_F4_E2M1
		case ACLSPV_ID_F4_E2M1:
			ae2f_ifezerr(aclctx_add_capability_by_flag(CTX, SpvCapabilityFloat4EXT))
				return 0;
			ae2f_ifezerr(aclctx_add_extension_by_flag(CTX, "SPV_EXT_ocp_microscaling_types"))
				return 0;

			/** 4-bit float with the Float4E2M1EXT encoding. */
			ae2f_ifezerr(ret_count = aclutil_emitx_4(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeFloat
						, ACLSPV_ID_F4_E2M1
						, 4
						, SpvFPEncodingFloat4E2M1EXT
						)) return 0;
			break;
#endif

#if	__ACLSPV_SCLR_F6_E2M3
		case ACLSPV_ID_F6_E2M3:
			ae2f_ifezerr(aclctx_add_capability_by_flag(CTX, SpvCapabilityFloat6EXT))
				return 0;
			ae2f_ifezerr(aclctx_add_extension_by_flag(CTX, "SPV_EXT_ocp_microscaling_types"))
				return 0;

			/** 6-bit float with the Float6E2M3EXT encoding. */
			ae2f_ifezerr(ret_count = aclutil_emitx_4(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeFloat
						, ACLSPV_ID_F6_E2M3
						, 6
						, SpvFPEncodingFloat6E2M3EXT
						)) return 0;
			break;
#endif

#if	__ACLSPV_SCLR_F6_E3M2
		case ACLSPV_ID_F6_E3M2:
			ae2f_ifezerr(aclctx_add_capability_by_flag(CTX, SpvCapabilityFloat6EXT))
				return 0;
			ae2f_ifezerr(aclctx_add_extension_by_flag(CTX, "SPV_EXT_ocp_microscaling_types"))
				return 0;

			/** 6-bit float with the Float6E3M2EXT encoding. */
			ae2f_ifezerr(ret_count = aclutil_emitx_4(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeFloat
						, ACLSPV_ID_F6_E3M2
						, 6
						, SpvFPEncodingFloat6E3M2EXT
						)) return 0;
			break;
#endif

#if	__ACLSPV_SCLR_F8_E4M3
		case ACLSPV_ID_F8_E4M3:
			ae2f_ifezerr(aclctx_add_capability_by_flag(CTX, SpvCapabilityFloat8EXT))
				return 0;
			ae2f_ifezerr(aclctx_add_extension_by_flag(CTX, "SPV_EXT_float8"))
				return 0;

			/** 8-bit float with the Float8E4M3EXT encoding. */
			ae2f_ifezerr(ret_count = aclutil_emitx_4(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeFloat
						, ACLSPV_ID_F8_E4M3
						, 8
						, SpvFPEncodingFloat8E4M3EXT
						)) return 0;
			break;
#endif

#if	__ACLSPV_SCLR_F8_E5M2
		case ACLSPV_ID_F8_E5M2:
			ae2f_ifezerr(aclctx_add_capability_by_flag(CTX, SpvCapabilityFloat8EXT))
				return 0;
			ae2f_ifezerr(aclctx_add_extension_by_flag(CTX, "SPV_EXT_float8"))
				return 0;

			/** 8-bit float with the Float8E5M2EXT encoding. */
			ae2f_ifezerr(ret_count = aclutil_emitx_4(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeFloat
						, ACLSPV_ID_F8_E5M2
						, 8
						, SpvFPEncodingFloat8E5M2EXT
						)) return 0;
			break;
#endif

#if	__ACLSPV_SCLR_F8_E8M0
		case ACLSPV_ID_F8_E8M0:
			ae2f_ifezerr(aclctx_add_capability_by_flag(CTX, SpvCapabilityFloat8UnsignedE8M0EXT))
				return 0;
			ae2f_ifezerr(aclctx_add_extension_by_flag(CTX, "SPV_EXT_ocp_microscaling_types"))
				return 0;

			/** 8-bit unsigned float with the Float8UnsignedE8M0EXT encoding. */
			ae2f_ifezerr(ret_count = aclutil_emitx_4(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeFloat
						, ACLSPV_ID_F8_E8M0
						, 8
						, SpvFPEncodingFloat8UnsignedE8M0EXT
						)) return 0;
			break;
#endif

#if	__ACLSPV_SCLR_F16
		case ACLSPV_ID_F16:
			ae2f_ifezerr(aclctx_add_capability_by_flag(CTX, SpvCapabilityFloat16))
				return 0;

			ae2f_ifezerr(ret_count = aclutil_emitx_3(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeFloat
						, ACLSPV_ID_F16
						, 16
						)) return 0;
			break;
#endif

#if	__ACLSPV_SCLR_BF16
		case ACLSPV_ID_BF16:
			ae2f_ifezerr(aclctx_add_capability_by_flag(CTX, SpvCapabilityBFloat16TypeKHR))
				return 0;
			ae2f_ifezerr(aclctx_add_extension_by_flag(CTX, "SPV_KHR_bfloat16"))
				return 0;

			/** 16-bit float with the BFloat16KHR encoding. */
			ae2f_ifezerr(ret_count = aclutil_emitx_4(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeFloat
						, ACLSPV_ID_BF16
						, 16
						, SpvFPEncodingBFloat16KHR
						)) return 0;
			break;
#endif

		case ACLSPV_ID_F32:
			ae2f_ifezerr(ret_count = aclutil_emitx_3(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeFloat
						, ACLSPV_ID_F32
						, 32
						)) return 0;
			break;

		case ACLSPV_ID_F64:
			ae2f_ifezerr(aclctx_add_capability_by_flag(CTX, SpvCapabilityFloat64))
				return 0;

			ae2f_ifezerr(ret_count = aclutil_emitx_3(
						&CTX->m_section.m_types
						, ret_count
						, SpvOpTypeFloat
						, ACLSPV_ID_F64
						, 64
						)) return 0;

			break;
	}

	return h_ctx->m_id_defaults[c_id_default] = c_id_default;
}


ae2f_ccconst aclty_default_t aclty_cvt_sclr_width(const aclty_sclr_t c_id, const aclty_sclr_width_t bitcount) {
	if(aclty_get_sclr_width(c_id) == bitcount)
		return c_id;

	if(aclty_is_sclr_uint(c_id))
		return aclty_get_sclr_uint(bitcount);

	if(aclty_is_sclr_sint(c_id))
		return aclty_get_sclr_sint(bitcount);

	if(aclty_is_sclr_flt(c_id)) {
		return aclty_get_sclr_flt(bitcount);
	}

	return (aclty_default_t)ae2f_expected_not(0);
}
