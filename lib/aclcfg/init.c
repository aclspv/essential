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

#include "./init.h"

#if	__ACLSPV_NO_MALLOC
#include <ae2f/Sys/pgalloc.h>
#else
#include <stdlib.h>
#endif

static void* s_malloc(aclspv_wrd_t c_sz,
		aclspv_wrd_t* ae2f_restrict r_sz_real,
		void* ae2f_restrict *	r_mem,
		ae2f_unused void*	h_usr) {
#if	__ACLSPV_NO_MALLOC
#	ifdef	_ae2fsys_pgalloc_algnup

	void*	R;
	ae2fsys_pgsz_t	szreal;

	_ae2fsys_pgalloc_algnup(
			L, void*, R, 0, szreal
			, (ae2fsys_pgsz_t)c_sz
			, AE2FSYS_PGALLOC_PROT_WRITE | AE2FSYS_PGALLOC_PROT_READ
			, AE2FSYS_PGALLOC_FLAG_EASY
			);

	if(szreal & (~(ae2fsys_pgsz_t)0xFFFFFFFF)) {
		ae2f_unused enum AE2FSYS_PGALLOC_ e;
		_ae2fsys_pgfree(L, void*, e, R, szreal);
		R = AE2FSYS_PGALLOC_FAILED;
	}

	if(R == AE2FSYS_PGALLOC_FAILED) {
		*r_mem		= 0;
		*r_sz_real	= 0;
		return 0;
	}

	*r_sz_real = (aclspv_wrd_t)szreal;
	return (*r_mem = R);
#	else
#error	noimpl
#	endif
#else
	return *(r_mem) = malloc(*r_sz_real = c_sz);
#endif
}

static void s_free(void* fini_mem, ae2f_unused aclspv_wrd_t c_sz, ae2f_unused void* h_usr) {
#if	__ACLSPV_NO_MALLOC
#	ifdef	_ae2fsys_pgfree
	ae2f_unused enum AE2FSYS_PGALLOC_ e;

	/** dbg_puts("[aclspv::free]"); */
	if(fini_mem) _ae2fsys_pgfree(L, void*, e, fini_mem, c_sz);
#	else
#error	noimpl
#	endif
#else
	free(fini_mem);
#endif
}

ae2f_unused static aclspv_bool_t s_vk_ext_check_none(
		ae2f_unused const char* ae2f_restrict c_name,
		ae2f_unused aclspv_bool_t c_require_enabled,
		ae2f_unused aclspv_usrcfg_vkext_client_t c_client
		) {
	return 1;
}

ae2f_unused static aclspv_bool_t s_vk_ext_tryadd_none(
		ae2f_unused const char* ae2f_restrict c_name,
		ae2f_unused aclspv_bool_t c_require_enabled,
		ae2f_unused aclspv_usrcfg_vkext_client_t c_client
		) {
	return 1;
}

ae2f_ccconst aclspv_usrcfg_t aclcfg_setup_usrcfg(aclspv_usrcfg_t c_usrcfg) {
	unless(c_usrcfg.m_max_push_size_limit)
		c_usrcfg.m_max_push_size_limit = 0x1000;

	unless(c_usrcfg.m_byte_size_type)
		c_usrcfg.m_byte_size_type = 4;

	unless(c_usrcfg.m_ver_spv)
		c_usrcfg.m_ver_spv = aclspv_ver_spv(1, 0);

	unless(c_usrcfg.m_ver_vk)
		c_usrcfg.m_ver_vk = aclspv_ver_vk2(1, 0);

	unless(c_usrcfg.m_ver_ocl)
		c_usrcfg.m_ver_ocl = aclspv_ver_ocl2(1, 2);

	unless(c_usrcfg.m_vk_ext_req_check)
		c_usrcfg.m_vk_ext_req_check = s_vk_ext_check_none;

	unless(c_usrcfg.m_vk_ext_req_tryadd)
		c_usrcfg.m_vk_ext_req_tryadd = s_vk_ext_tryadd_none;

	unless(c_usrcfg.m_malloc && c_usrcfg.m_free) {
		c_usrcfg.m_malloc	= s_malloc;
		c_usrcfg.m_free		= s_free;
	}

	switch(c_usrcfg.m_mdl_mem) {
		case SpvMemoryModelSimple:
		case SpvMemoryModelGLSL450:
		case SpvMemoryModelOpenCL:
		case SpvMemoryModelVulkan:
			break;

		case SpvMemoryModelMax:
		default:
			c_usrcfg.m_mdl_mem = SpvMemoryModelSimple;
			break;
	}

	if(!c_usrcfg.m_mdl_addr
			|| c_usrcfg.m_mdl_addr == (aclspv_wrd_t)SpvAddressingModelMax)
		c_usrcfg.m_mdl_addr = SpvAddressingModelLogical;

	return c_usrcfg;
}
aclspv_compile_t aclcfg_validate_usrcfg(const aclspv_usrcfg_t* ae2f_restrict rd_cfg) {
	switch(rd_cfg->m_mdl_addr) {
		case SpvAddressingModelLogical:
			if(rd_cfg->m_mdl_mem == (aclspv_wrd_t)SpvMemoryModelOpenCL)
				return ACLSPV_COMPILE_INVALID_MDL_COMBO;
			break;

		case SpvAddressingModelPhysical32:
		case SpvAddressingModelPhysical64:
			if(rd_cfg->m_mdl_mem != (aclspv_wrd_t)SpvMemoryModelOpenCL)
				return ACLSPV_COMPILE_INVALID_MDL_COMBO;
			break;

		case SpvAddressingModelPhysicalStorageBuffer64:
			if(rd_cfg->m_mdl_mem != (aclspv_wrd_t)SpvMemoryModelVulkan)
				return ACLSPV_COMPILE_INVALID_MDL_COMBO;
			break;

		default:
			return ACLSPV_COMPILE_INVALID_ADDR_MODEL;
	}

	return ACLSPV_COMPILE_OK;
}
