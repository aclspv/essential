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

#include "./common.h"

/**
 * the ray tracing stages' diagnostics.
 *
 * `RayGenerationKHR` is lowered (its positive side lives in
 * `test/compile/ray-stage.1.0.c`); the five other ray tracing stages are not
 * lowered yet, so each is a REJECT with `NOIMPL_RAY_STAGE`. the capability and
 * the extension are added first, so it is the stage rule that refuses them.
 * */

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
	const char* const	ARG[] = {"main.c"};
	aclspv_compile_t	RET;

	file.Filename = "main.c";
	file.Contents = c_src;
	file.Length = (unsigned long)strlen(c_src);

	RET = aclspv_ctx_build3(ctx, &file, 1, ARG, 1, 0);

	/* leave the context usable for the next case */
	ctx->m_err = ACLSPV_COMPILE_OK;

	return RET;
}

int main(void) {
	x_aclspv_ctx*		ctx;
	aclspv_usrcfg_t		cfg;
	x_aclspv_diag*		d;
	aclspv_compile_t	RET;
	static const char* const STAGE[3] = {
		"aclspv_execmodel(5316)",	/* ClosestHitKHR */
		"aclspv_execmodel(5317)",	/* MissKHR */
		"aclspv_execmodel(5318)"	/* CallableKHR */
	};
	aclspv_wrd_t i;

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_mdl_mem = SpvMemoryModelGLSL450;
	cfg.m_mdl_addr = SpvAddressingModelLogical;

	ctx = aclspv_ctx_make(&cfg);
	CHECK(ctx);

	d = aclspv_diag_make(ctx);
	CHECK(d);
	CHECK(aclspv_ctx_change_diag(d, ctx) == 0);

#define	S_AC(a)	"__attribute__((annotate(\"" a "\")))\n"

	/** each of the three stages that is not lowered yet: a REJECT. */
	for(i = 0; i < (aclspv_wrd_t)3; ++i) {
		char	src[256];
		const char*	srcp = src;

		(void)strcpy(src, "__attribute__((annotate(\"");
		(void)strcat(src, STAGE[i]);
		(void)strcat(src, "\")))\nvoid k(void) { }\n");

		RET = s_build(ctx, srcp);

		CHECK(aclspv_compile_is_abort(RET));
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_CODE_NOIMPL_RAY_STAGE) == (aclspv_wrd_t)1);

		aclspv_diag_clear(d);
	}

	/** the positive: RayGenerationKHR and AnyHitKHR record nothing and
	 * compile. */
	{
		const char* src =
			S_AC("aclspv_execmodel(5313)")
			"void k(void) { }\n";

		RET = s_build(ctx, src);

		CHECK(RET == ACLSPV_COMPILE_OK);
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_CODE_NOIMPL_RAY_STAGE) == (aclspv_wrd_t)0);

		aclspv_diag_clear(d);
	}

	{
		const char* src =
			S_AC("aclspv_execmodel(5314)")
			"void k(void) { }\n";

		RET = s_build(ctx, src);

		CHECK(RET == ACLSPV_COMPILE_OK);
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_CODE_NOIMPL_RAY_STAGE) == (aclspv_wrd_t)0);

		aclspv_diag_clear(d);
	}

	{
		const char* src =
			S_AC("aclspv_execmodel(5315)")
			"void k(void) { }\n";

		RET = s_build(ctx, src);

		CHECK(RET == ACLSPV_COMPILE_OK);
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_CODE_NOIMPL_RAY_STAGE) == (aclspv_wrd_t)0);

		aclspv_diag_clear(d);
	}

	/** `aclspv_report_intersection` outside IntersectionKHR is refused. */
	{
		const char* src =
			"_Bool aclspv_report_intersection(float, unsigned);\n"
			S_AC("aclspv_execmodel(5315)")
			"void k(void) { if (aclspv_report_intersection(1.0f, 0)) { } }\n";

		RET = s_build(ctx, src);

		CHECK(aclspv_compile_is_abort(RET));
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_CODE_RAY_REPORT_STAGE_INVAL) == (aclspv_wrd_t)1);

		aclspv_diag_clear(d);
	}

	/** the same call inside IntersectionKHR records nothing. */
	{
		const char* src =
			"_Bool aclspv_report_intersection(float, unsigned);\n"
			S_AC("aclspv_execmodel(5314)")
			"void k(void) { if (aclspv_report_intersection(1.0f, 0)) { } }\n";

		RET = s_build(ctx, src);

		CHECK(RET == ACLSPV_COMPILE_OK);
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_CODE_RAY_REPORT_STAGE_INVAL) == (aclspv_wrd_t)0);

		aclspv_diag_clear(d);
	}

	/** `aclspv_trace_ray` outside RayGenerationKHR / ClosestHitKHR /
	 * MissKHR is refused (the stage check runs before the operand checks). */
	{
		const char* src =
			"void aclspv_trace_ray(void);\n"
			S_AC("aclspv_execmodel(5315)")
			"void k(void) { aclspv_trace_ray(); }\n";

		RET = s_build(ctx, src);

		CHECK(aclspv_compile_is_abort(RET));
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_CODE_RAY_TRACE_STAGE_INVAL) == (aclspv_wrd_t)1);

		aclspv_diag_clear(d);
	}

	/** `aclspv_execute_callable` outside RayGenerationKHR / ClosestHitKHR /
	 * MissKHR / CallableKHR is refused. */
	{
		const char* src =
			"void aclspv_execute_callable(void);\n"
			S_AC("aclspv_execmodel(5315)")
			"void k(void) { aclspv_execute_callable(); }\n";

		RET = s_build(ctx, src);

		CHECK(aclspv_compile_is_abort(RET));
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_CODE_RAY_CALLABLE_STAGE_INVAL) == (aclspv_wrd_t)1);

		aclspv_diag_clear(d);
	}

	/** a ray terminator builtin outside AnyHitKHR is refused: both
	 * builtins, with the message naming the stage. */
	{
		static const char* const CALL[2] = {
			"aclspv_terminate_ray",
			"aclspv_ignore_intersection"
		};
		aclspv_wrd_t j;

		for(j = 0; j < (aclspv_wrd_t)2; ++j) {
			char src[256];
			aclspv_diagelm_idx_t kk;
			aclspv_wrd_t nmatch = 0;

			(void)strcpy(src, "void ");
			(void)strcat(src, CALL[j]);
			(void)strcat(src, "(void);\n");
			(void)strcat(src, S_AC("aclspv_execmodel(5313)"));
			(void)strcat(src, "void k(void) { ");
			(void)strcat(src, CALL[j]);
			(void)strcat(src, "(); }\n");

			RET = s_build(ctx, src);

			CHECK(aclspv_compile_is_abort(RET));
			CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
						, ACLSPV_DIAG_CODE_RAY_TERMINATE_STAGE_INVAL) == (aclspv_wrd_t)1);

			for(kk = 0; kk < aclspv_diag_getnum_elm(d); ++kk) {
				const aclspv_diagelm_t* e = aclspv_diag_getelm(d, kk);

				if(e && e->m_class == ACLSPV_DIAG_CLASS_REJECT
						&& e->m_code == ACLSPV_DIAG_CODE_RAY_TERMINATE_STAGE_INVAL) {
					CHECK(s_view_eq(
								aclspv_diag_getview_msg(d, e->m_msg)
								, "the ray terminator is for the AnyHitKHR stage only"
								, (aclspv_wrd_t)(sizeof(
									"the ray terminator is for the AnyHitKHR stage only") - 1u)));
					++nmatch;
				}
			}
			CHECK(nmatch == (aclspv_wrd_t)1);

			aclspv_diag_clear(d);
		}
	}

	/** the same builtin inside AnyHitKHR records nothing. */
	{
		const char* src =
			"void aclspv_terminate_ray(void);\n"
			S_AC("aclspv_execmodel(5315)")
			"void k(void) { aclspv_terminate_ray(); }\n";

		RET = s_build(ctx, src);

		CHECK(RET == ACLSPV_COMPILE_OK);
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_CODE_RAY_TERMINATE_STAGE_INVAL) == (aclspv_wrd_t)0);

		aclspv_diag_clear(d);
	}

#undef	S_AC

	CHECK(aclspv_ctx_change_diag(0, ctx) == d);
	aclspv_diag_free(d);
	aclspv_ctx_free(ctx);

	return 0;
}
