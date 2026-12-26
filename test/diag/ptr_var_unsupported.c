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
 * See the LICENSE file, including LLVM Exceptions.
 */

#include "./common.h"

#include <acltest/srcdir.h>

/**
 * the ADDRESS of a pointer VALUE cannot be taken where the addressing model
 * lets no Function variable hold a pointer.
 *
 * under Logical addressing without the variable-pointers capability an
 * `_Uniform i32*` parameter stays a value-only register, so `&p` would name a
 * Function variable holding a `ptr<Uniform, i32>` — which spirv-val refuses.
 * the address-of is refused with its own code instead.
 *
 * the pointer itself remains usable as a VALUE: `*p` and `p[0]` stay legal,
 * because they never need a variable for the pointer.
 */

static aclspv_wrd_t s_count_code(
		x_aclspv_diag*		d,
		aclspv_diag_class_t	c_class,
		aclspv_diag_code_t	c_code
		) {
	const aclspv_diagelm_t*	e;
	aclspv_diagelm_idx_t	k;
	aclspv_wrd_t		n = 0;

	for(k = 0; k < aclspv_diag_getnum_elm(d); ++k) {
		e = aclspv_diag_getelm(d, k);
		if(e && e->m_class == c_class && e->m_code == c_code)
			++n;
	}

	return n;
}

static aclspv_compile_t s_build(
		x_aclspv_ctx*		ctx,
		const char*		c_src
		) {
	struct CXUnsavedFile	file;
	const char* const	ARG[] = {
		"main.c"
		, ACLTEST_DEV_INC
		, ACLTEST_BUILD_INC
		};
	aclspv_compile_t	RET;

	file.Filename = "main.c";
	file.Contents = c_src;
	file.Length = (unsigned long)strlen(c_src);

	RET = aclspv_ctx_build3(ctx, &file, 1, ARG, 5, 0);

	/* leave the context usable for the next case */
	ctx->m_err = ACLSPV_COMPILE_OK;

	return RET;
}

#define	S_HDR	"#include <aclspv-dev/int.h>\n" \
		"#include <aclspv-dev/storage_class.h>\n"

int main(void) {
	x_aclspv_ctx*		ctx;
	aclspv_usrcfg_t		cfg;
	x_aclspv_diag*		d;
	aclspv_compile_t	RET;

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_mdl_mem = SpvMemoryModelGLSL450;
	cfg.m_mdl_addr = SpvAddressingModelLogical;

	ctx = aclspv_ctx_make(&cfg);
	CHECK(ctx);

	d = aclspv_diag_make(ctx);
	CHECK(d);
	CHECK(aclspv_ctx_change_diag(d, ctx) == 0);

	/** `&p` on a value-only pointer parameter is refused with its own code. */
	{
		const char* src =
			S_HDR
			"void f(_Uniform i32* p) { _Uniform i32** q = &p; }\n";

		RET = s_build(ctx, src);

		CHECK(RET != ACLSPV_COMPILE_OK);
		CHECK(aclspv_compile_is_abort(RET) || aclspv_compile_is_reject(RET));
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_CODE_PTR_VAR_UNSUPPORTED)
				== (aclspv_wrd_t)1);

		aclspv_diag_clear(d);
	}

	/** the pointer VALUE itself stays usable: no address is taken, so the
	 * refusal does not fire. */
	{
		const char* src =
			S_HDR
			"void g(_Uniform i32* p, i32* out) { *out = p[0] + *p; }\n";

		RET = s_build(ctx, src);
		CHECK(RET == ACLSPV_COMPILE_OK);
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_CODE_PTR_VAR_UNSUPPORTED)
				== (aclspv_wrd_t)0);

		aclspv_diag_clear(d);
	}

	return 0;
}
