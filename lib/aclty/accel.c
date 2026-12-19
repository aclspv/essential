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
 * See the License for the full text, including LLVM Exceptions.
 */

#include "./accel.h"
#include "./implutil.h"
#include "../aclty.h"

#include <aclctx/err.h>
#include <aclctx/capability.h>
#include <aclctx/extension.h>
#include <aclutil/emitx.h>
#include <aclmem.h>

#include <util/log.h>

aclspv_id_t aclty_mk_accel(h_aclspv_ctx_t h_ctx) {
	aclty_t		TAR;
	aclspv_wrd_t	i;

	aclctx_err_check(h_ctx)
		return 0;

	/** one acceleration structure type per module: a second declaration would be
	 * a duplicate type, which spir-v forbids. */
	for(i = h_ctx->m_num_type_uniques; i --> 0;) {
		const aclty_t* const ae2f_restrict P = &__get_type_uniques(h_ctx)[i];

		if(P->m_class == ACLTY_ACCEL)
			return P->m_id;
	}

	aclmemzero(&TAR, sizeof(TAR));

	TAR.m_class = ACLTY_ACCEL;

	/** abstract: an acceleration structure handle is a value, never storage. */
	TAR.m_alignof		= 0;
	TAR.m_sizeof.m_id	= 0;
	aclconst_specsz_set_wrd(&TAR.m_sizeof, 0);
	TAR.m_field0		|= ACLTY_FIELD0_NOPOD;

	{
		const struct __ret ID = s_ret_new(h_ctx, &TAR, 0, 1);

		ae2f_ifezerr(ID.m_id)
			return 0;

		unless(ID.m_isfirst)
			return ID.m_id;

		ae2f_ifezerr(aclctx_add_extension_by_flag(
					h_ctx, "SPV_KHR_ray_tracing"))
			return 0;

		ae2f_ifezerr(aclctx_add_capability_by_flag(
					h_ctx, SpvCapabilityRayTracingKHR))
			return 0;

		/** OpTypeAccelerationStructureKHR: [op|2][result id]. */
		ae2f_ifezerr(h_ctx->m_count.m_types = aclutil_emitx_2(
					&h_ctx->m_section.m_types
					, h_ctx->m_count.m_types
					, SpvOpTypeAccelerationStructureKHR
					, aclty_type_id(ID.m_id, h_ctx)))
			return 0;

		return ID.m_id;
	}
}
