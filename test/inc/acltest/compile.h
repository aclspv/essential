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

/** @file alcpsv.c */

#ifndef	acltest_compile_h
#define	acltest_compile_h

#include <aclspv.h>
#include <stdio.h>
#include <string.h>
#include <ae2f/bll.h>
#include <ae2f/cc/branches/naive.h>

/**
 * @fn		aclspv_compile
 *
 * @brief	compile files and generate spir-v for vulkan.	\n
 * 		value of `rwr_output` must be manually freed by `free`.
 * */
ae2f_unused static aclspv_compile_t  dbg_aclspv_compile(
		struct CXUnsavedFile* ae2f_restrict const 	rdwr_unsaved,
		const unsigned					c_unsaved_count,
		const char* ae2f_restrict const * ae2f_restrict const	rd_argv_opt,
		const int						c_argc,
		aclspv_wrdcount_t* ae2f_restrict			rwr_output_count_opt,
		aclspv_wrd_t* ae2f_restrict* ae2f_restrict		rwr_output,
		enum CXErrorCode* ae2f_restrict				rwr_cxerr_opt,
		aclspv_wrd_t						c_ctx_flag0
		)
{
	x_aclspv_ctx	CTX;
	aclspv_usrcfg_t	usrcfg;

#define	STATE_VAL	CTX.m_err

	if(rwr_output_count_opt)	*rwr_output_count_opt	= 0;
	if(rwr_output)			*rwr_output		= 0;

	ae2f_ifezerr(rdwr_unsaved) {
		puts("`rdwr_unsaved` is null");
		STATE_VAL = ACLSPV_COMPILE_PRM_INVAL_NIL;
		goto LBL_ERRCLEANUP;
	}

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = c_ctx_flag0;

	ae2f_ifnezerr(aclspv_init_ctx(
				&CTX
				, &usrcfg
				)) return CTX.m_err;

	ae2f_ifeznrm(aclspv_ctx_build3(
				&CTX
				, rdwr_unsaved
				, c_unsaved_count
				, rd_argv_opt
				, c_argc
				, rwr_cxerr_opt
				))
		STATE_VAL = aclspv_dump_ctx_output(
				&CTX
				, rwr_output_count_opt
				, rwr_output);

	goto LBL_CLEANUP;

LBL_ERRCLEANUP:
	CTX.m_err =
		CTX.m_err
		? CTX.m_err
		: ae2f_static_cast(aclspv_compile_t, ACLSPV_COMPILE_UNHANDLED)
		;

LBL_CLEANUP:
	aclspv_fini_ctx(&CTX);
	return CTX.m_err;
}

/** compile a shader that lives on disk.
 *
 * the source is not an unsaved file: `c_path` names a real file and libclang
 * reads it. `build3` is called with a null unsaved table, which the library
 * now accepts.
 *
 * the include path carries TWO directories: `rsc/inc` for the device headers (included as `<aclspv-dev/...>`),
 * and `3rdinc` for what the build generated — the SPIR-V headers a shader may
 * include as `<spirv/unified1/spirv.h>`.
 * */
ae2f_unused static aclspv_compile_t  dbg_aclspv_compile_src(
		const char* ae2f_restrict const			c_path,
		aclspv_wrdcount_t* ae2f_restrict		rwr_output_count_opt,
		aclspv_wrd_t* ae2f_restrict* ae2f_restrict	rwr_output,
		enum CXErrorCode* ae2f_restrict			rwr_cxerr_opt,
		aclspv_wrd_t					c_ctx_flag0
		)
{
	/** the shader source, then the device headers and the build's generated
	 * includes (the SPIR-V enumerants). */
	const char*	ARG[] = {
		0
		, "-I", __ACLSPV_RSC_DIR "/inc"
		, "-I", __ACLSPV_BUILD_DIR "/3rdinc"
		};
	x_aclspv_ctx	CTX;
	aclspv_usrcfg_t	usrcfg;

#define	STATE_VAL	CTX.m_err

	if(rwr_output_count_opt)	*rwr_output_count_opt	= 0;
	if(rwr_output)			*rwr_output		= 0;

	if(!c_path) {
		CTX.m_err = ACLSPV_COMPILE_PRM_INVAL_NIL;
		return CTX.m_err;
	}

	ARG[0] = c_path;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = c_ctx_flag0;

	ae2f_ifnezerr(aclspv_init_ctx(
				&CTX
				, &usrcfg
				)) return CTX.m_err;

	ae2f_ifeznrm(aclspv_ctx_build3(
				&CTX
				, 0
				, 0
				, ARG
				, 5
				, rwr_cxerr_opt
				))
		STATE_VAL = aclspv_dump_ctx_output(
				&CTX
				, rwr_output_count_opt
				, rwr_output);

	goto LBL_CLEANUP;


LBL_CLEANUP:
	aclspv_fini_ctx(&CTX);
	return CTX.m_err;

#undef	STATE_VAL
}

#endif
