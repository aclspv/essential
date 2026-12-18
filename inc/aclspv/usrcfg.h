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

#ifndef	aclspv_usrcfg_h
#define aclspv_usrcfg_h

#include "./wrd.h"
#include "./ver.h"
#include "./bool.h"
#include "./enum/layout.h"

#include <ae2f/cc/qualifier.h>

#undef	_enum
#undef	_x

#define	_enum()			\
	_x(SYMBOL),			\
	_x(DUMP_DIAGNOSTICS),		\
	_x(KILL_ON_DIAGNOSTICS),	\
	_x(EXPLICIT_CAPABILITY),	\
	_x(EXPLICIT_EXTENSION),	\
	_x(EXPLICIT_EXTINST_IMPORT),	\
	_x(ERROR_UNASSIGNED_VAL_USED),	\
	_x(ERROR_CODE_AFTER_TERM),	\
	_x(EXPORT_BY_DEFAULT),		\
	_x(INLINE_BY_DEFAULT),		\
	_x(ALLOW_RECURSION),		\
	_x(MAT_COOP_ALLOW_SPECID_DIFFERENT),	\
	_x(MAT_COOP_NO_TRANSPOSE_IMPLICIT),	\
	_x(VENDOR_INTEL),			\
	_x(VENDOR_AMD),			\
	_x(VENDOR_NV),			\
	_x(VENDOR_QCOM),			\
	_x(RA_LOOPVEC),				\
	_x(RA_FORCEFMA),			\
	_x(DOM)

#define	_x(A)	ACLSPV_CTX_FLAGPAD0_##A

enum ACLSPV_CTX_FLAGPAD0_ {
	_enum()
};

#undef	_x
#define	_x(A)	ACLSPV_CTX_FLAG0_##A = 1u << ae2f_static_cast(aclspv_wrd_t, ACLSPV_CTX_FLAGPAD0_##A)

enum ACLSPV_CTX_FLAG0_ {
	_enum()
};

#undef	_x
#undef	_enum

#include <ae2f/cc/fnpretty.h>
#include <stddef.h>

/** user can define this */
typedef struct usrcfg_alloc_usr usrcfg_alloc_usr_t;

/** opaque host pointer carried through the Vulkan extension callbacks. the
 * compiler never owns or destroys it. */
typedef void* aclspv_usrcfg_vkext_client_t;

typedef struct {
	void*	m_usrdata;

	/** 
	 * r_mem could be used. 
	 * */
	void*	(*m_malloc)	(
			aclspv_wrd_t c_sz,
			aclspv_wrd_t* ae2f_restrict r_sz_real,
			void* ae2f_restrict *	r_mem,
			void*	h_usr
			);
	void	(*m_free)	(void* fini_mem, aclspv_wrd_t c_sz, void* h_usr);

	aclspv_wrd_t		m_max_push_size_limit;

	/** @brief see `ACLSPV_CTX_FLAG0_`
	 *
	 * the VENDOR bits `ACLSPV_CTX_FLAG0_VENDOR_*` gate a vendor lane at RUN time:
	 * a lane is usable only when the build compiled it in (`ACLSPV_SUPPORT_*`)
	 * AND this word carries its bit. Either gate missing is a hard rejection at
	 * the use. */
	aclspv_wrd_t		m_flag0;

	/**
	 * @brief
	 * A output bitcode(spir-v)'s version.
	 * Use `aclspv_ver_spv` to specify it
	 * */
	aclspv_ver_spv_t	m_ver_spv;
	aclspv_ver_vk_t		m_ver_vk;

	/** the OpenCL environment version.  It selects the OpenCL rules that
	 * are version-dependent (barrier scopes, subgroup built-ins, atomics);
	 * the default is OpenCL 1.2.  Use `aclspv_ver_ocl2` to spell it. */
	aclspv_ver_ocl_t	m_ver_ocl;

	/** default memory layout */
	aclspv_layout_t		m_layout_default;

	/** byte size of sizeof() operation */
	aclspv_wrd_t		m_byte_size_type;

	/** see SpvAddressingModel */
	aclspv_wrd_t		m_mdl_addr;

	/** see SpvMemoryModel */
	aclspv_wrd_t		m_mdl_mem;

	/** host data for the Vulkan extension callbacks. the host keeps ownership;
	 * the compiler only passes it back to the callbacks. */
	aclspv_usrcfg_vkext_client_t	m_vk_ext_req_client;

	/** check a COMPILER REQUIREMENT: 0 = satisfied, 1 = failed.
	 *
	 * `c_require_enabled` is 0 when support is enough, and nonzero when the
	 * extension/feature must actually be enabled. this is a pure query; it
	 * must not change host state. */
	aclspv_bool_t	(*m_vk_ext_req_check)(
			const char* ae2f_restrict rd_name,
			aclspv_bool_t c_require_enabled,
			aclspv_usrcfg_vkext_client_t c_client);

	/** try to ADD the extension to the compiler requirement set:
	 * 0 = success (including already present), 1 = failure.
	 *
	 * this may change host state. it is called after m_vk_ext_req_check, never
	 * instead of it. */
	aclspv_bool_t	(*m_vk_ext_req_tryadd)(
			const char* ae2f_restrict rd_name,
			aclspv_bool_t c_require_enabled,
			aclspv_usrcfg_vkext_client_t c_client);

	/** nonzero for the compiler's private scratch context. a scratch context
	 * is not a module: it carries no user declarations, so vendor checks that
	 * look for a declared extension or capability are skipped there and run
	 * again on the module context at use. */
	aclspv_wrd_t		m_is_slave;
} aclspv_usrcfg_t;	/** user can configurate this */

#endif
