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

#ifndef	aclcfg_vk_h
#define	aclcfg_vk_h

#include <aclspv.h>
#include <aclctx/err.h>
#include <util/log.h>
#include <acldiag/loc.h>

#include <stdio.h>

/** query the host's COMPILER REQUIREMENT set.
 *
 * 0 = already satisfied, 1 = missing/failed.
 * c_require_enabled: nonzero when the requirement needs the extension enabled,
 * zero when support is enough. */
ae2f_unused static aclspv_bool_t s_aclcfg_vk_check(
		h_aclspv_ctx_t			h_ctx,
		const char* ae2f_restrict	c_name,
		const aclspv_bool_t		c_require_enabled
		) {
	unless(h_ctx->m_usrcfg.m_vk_ext_req_check)
		return 1;

	return h_ctx->m_usrcfg.m_vk_ext_req_check(
			c_name
			, c_require_enabled
			, h_ctx->m_usrcfg.m_vk_ext_req_client);
}

/** try to add one requirement to the host's compiler set.
 *
 * 0 = success (including "already present"), 1 = failure. */
ae2f_unused static aclspv_bool_t s_aclcfg_vk_tryadd(
		h_aclspv_ctx_t			h_ctx,
		const char* ae2f_restrict	c_name,
		const aclspv_bool_t		c_require_enabled
		) {
	unless(h_ctx->m_usrcfg.m_vk_ext_req_tryadd)
		return 1;

	return h_ctx->m_usrcfg.m_vk_ext_req_tryadd(
			c_name
			, c_require_enabled
			, h_ctx->m_usrcfg.m_vk_ext_req_client);
}

/** report a failed tryadd, which is always a hard rejection. */
ae2f_unused static aclspv_bool_t s_aclcfg_vk_tryadd_fail(
		h_aclspv_ctx_t			h_ctx,
		const char* ae2f_restrict c_name,
		CXCursor			c_cur
		) {
	err_prefix();
	err_call((void), fprintf(stderr
				, "[vk] cannot satisfy the requirement %s\n", c_name));
	acldiag_configcat_cursor(h_ctx, c_cur
			, ACLSPV_DIAG_CODE_NO_VK_EXT
			, "[vk] cannot satisfy the requirement ", c_name);
	return 1;
}

/** a REQUIRED extension: check first, then try to add if the check failed.
 * a failed tryadd is a hard rejection. */
ae2f_unused static aclspv_bool_t s_aclcfg_vk_need(
		h_aclspv_ctx_t			h_ctx,
		const char* ae2f_restrict	c_name,
		const aclspv_bool_t		c_require_enabled,
		CXCursor			c_cur
		) {
	ae2f_ifnezerr_strict(
			s_aclcfg_vk_check(h_ctx, c_name, c_require_enabled)
			&& s_aclcfg_vk_tryadd(h_ctx, c_name, c_require_enabled)) {
		return s_aclcfg_vk_tryadd_fail(h_ctx, c_name, c_cur);
	}

	return 0;
}

/** require `VK_KHR_shader_untyped_pointers` support. it is a supported-only
 * requirement, so c_require_enabled is 0. */
ae2f_unused static aclspv_bool_t aclcfg_vk_untyped_pointers(
		h_aclspv_ctx_t h_ctx,
		CXCursor c_cur
		) {
	if(h_ctx->m_vk_untyped_ready)
		return 0;

	if(s_aclcfg_vk_need(h_ctx
				, "VK_KHR_shader_untyped_pointers"
				, 0, c_cur))
		return 1;

	h_ctx->m_vk_untyped_ready = 1;
	return 0;
}

/** the VK_EXT_descriptor_heap dependency set, per the Vulkan spec:
 *
 *   (VK_KHR_extended_flags or VK_KHR_maintenance5)
 *   and (VK_KHR_buffer_device_address or Vulkan 1.2)
 *   or Vulkan 1.4
 *
 * VK_KHR_shader_untyped_pointers must be supported on every version.
 * VK_KHR_maintenance5 is the fallback when neither flags extension is there.
 *
 * @return 0 on success, nonzero on failure (h_ctx->m_err set).
 */
ae2f_unused static aclspv_bool_t aclcfg_vk_descriptor_heap(h_aclspv_ctx_t h_ctx, CXCursor c_cur) {
	const aclspv_ver_vk_t VK = h_ctx->m_usrcfg.m_ver_vk;

	if(h_ctx->m_vk_desc_heap_ready)
		return 0;

	/** supported is enough here; the extension does not have to be enabled. */
	if(aclcfg_vk_untyped_pointers(h_ctx, c_cur))
		return 1;

	if(VK >= aclspv_ver_vk2(1, 4)) {
		h_ctx->m_vk_desc_heap_ready = 1;
		return 0;
	}

	/** the flags dependency is an OR: only QUERY it. if neither is there,
	 * add the preferred fallback. */
	if(s_aclcfg_vk_check(h_ctx, "VK_KHR_maintenance5", 1)
			&& s_aclcfg_vk_check(h_ctx
				, "VK_KHR_extended_flags", 1)
			&& s_aclcfg_vk_tryadd(h_ctx
				, "VK_KHR_maintenance5", 1))
		return s_aclcfg_vk_tryadd_fail(
				h_ctx, "VK_KHR_maintenance5", c_cur);

	if(VK < aclspv_ver_vk2(1, 2)
			&& s_aclcfg_vk_need(h_ctx
				, "VK_KHR_buffer_device_address"
				, 1, c_cur))
		return 1;

	h_ctx->m_vk_desc_heap_ready = 1;
	return 0;
}

#endif
