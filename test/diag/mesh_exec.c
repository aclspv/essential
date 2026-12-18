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
 * the mesh stages' diagnostics.
 *
 * both are the negative side of the mesh entry point:
 *  - a task entry point at SPIR-V 1.0 is a CONFIG refusal: `SPV_EXT_mesh_shader`
 *    is a SPIR-V 1.4 extension, so nothing is emitted (`NOIMPL_V_MESH_EXEC`)
 *  - a task entry point at SPIR-V 1.4 with no workgroup size is a REJECT, and
 *    the message names the stage (`WORKGROUP_SIZE_MISSING`)
 * the positive side — the capability, the extension and the modes themselves
 * — lives in `test/compile/task-ext.1.0.c`.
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

/** compile `c_src` at `c_ver` and return the status; `d` records the
 * diagnostics. */
static aclspv_compile_t s_build(
		x_aclspv_ctx*		ctx,
		const char*		c_src,
		aclspv_ver_spv_t	c_ver
		) {
	struct CXUnsavedFile	file;
	const char* const	ARG[] = {"main.c"};
	aclspv_compile_t	RET;

	ctx->m_usrcfg.m_ver_spv = c_ver;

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
	const aclspv_diagelm_t*	e;
	aclspv_diagelm_idx_t	k;
	aclspv_compile_t	RET;
	aclspv_wrd_t		nmsg;

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_mdl_mem = SpvMemoryModelGLSL450;
	cfg.m_mdl_addr = SpvAddressingModelLogical;

	ctx = aclspv_ctx_make(&cfg);
	CHECK(ctx);

	d = aclspv_diag_make(ctx);
	CHECK(d);
	CHECK(aclspv_ctx_change_diag(d, ctx) == 0);

#define	S_AC(a)	"__attribute__((annotate(\"" a "\")))\n"

	/** a task entry point at SPIR-V 1.0: the extension needs 1.4. */
	{
		const char* src =
			S_AC("aclspv_execmodel(5364)")
			"void k(void) { }\n";

		RET = s_build(ctx, src, aclspv_ver_spv(1, 0));

		/** build is the completion point: a CONFIG is carried as an abort. */
		CHECK(RET == ACLSPV_COMPILE_UNHANDLED);
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_CONFIG
					, ACLSPV_DIAG_CODE_NOIMPL_V_MESH_EXEC) == (aclspv_wrd_t)1);

		aclspv_diag_clear(d);
	}

	/** a task entry point at SPIR-V 1.4 with no workgroup size: a reject
	 * that names the stage. */
	{
		const char* src =
			S_AC("aclspv_execmodel(5364)")
			"void k(void) { }\n";

		RET = s_build(ctx, src, aclspv_ver_spv(1, 4));

		CHECK(aclspv_compile_is_abort(RET));
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_CODE_WORKGROUP_SIZE_MISSING) == (aclspv_wrd_t)1);

		/** and the message spells the stage, not GLCompute. */
		nmsg = 0;
		for(k = 0; k < aclspv_diag_getnum_elm(d); ++k) {
			e = aclspv_diag_getelm(d, k);
			if(e && e->m_code == ACLSPV_DIAG_CODE_WORKGROUP_SIZE_MISSING) {
				CHECK(s_view_eq(
							aclspv_diag_getview_msg(d, e->m_msg)
							, "a TaskEXT entry point must declare a workgroup size"
							, (aclspv_wrd_t)(sizeof(
								"a TaskEXT entry point must declare a workgroup size") - 1u)));
				++nmsg;
			}
		}
		CHECK(nmsg == (aclspv_wrd_t)1);

		aclspv_diag_clear(d);
	}

	/** the task payload storage class outside the mesh stages: GLCompute at
	 * SPIR-V 1.4 with a `TaskPayloadWorkgroupEXT` argument is a reject. */
	{
		const char* src =
			S_AC("aclspv_execmodel(5)")
			S_AC("aclspv_wrkgroup_size(1,1,1)")
			"void k(__attribute__((annotate(\"aclspv_storage_class( 5402 )\"))) int* p) { *p = 1; }\n";

		RET = s_build(ctx, src, aclspv_ver_spv(1, 4));

		CHECK(aclspv_compile_is_abort(RET));
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_CODE_MESH_PAYLOAD_STAGE_INVAL) == (aclspv_wrd_t)1);

		aclspv_diag_clear(d);
	}

	/** `aclspv_emit_mesh_tasks` in an entry point that is not TaskEXT: the
	 * instruction is declared for the task stage only. */
	{
		const char* src =
			"void aclspv_emit_mesh_tasks(unsigned, unsigned, unsigned);\n"
			S_AC("aclspv_execmodel(5)")
			S_AC("aclspv_wrkgroup_size(1,1,1)")
			"void k(void) { aclspv_emit_mesh_tasks(1, 1, 1); }\n";

		RET = s_build(ctx, src, aclspv_ver_spv(1, 4));

		CHECK(aclspv_compile_is_abort(RET));
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_CODE_MESH_EMIT_STAGE_INVAL) == (aclspv_wrd_t)1);

		aclspv_diag_clear(d);
	}

	/** the mesh stage is not lowered yet: MeshEXT at SPIR-V 1.4 with a
	 * workgroup size is a reject, not a module the validator would refuse. */
	{
		const char* src =
			S_AC("aclspv_execmodel(5365)")
			S_AC("aclspv_wrkgroup_size(1,1,1)")
			"void k(void) { }\n";

		RET = s_build(ctx, src, aclspv_ver_spv(1, 4));

		CHECK(aclspv_compile_is_abort(RET));
		CHECK(s_count_code(d, ACLSPV_DIAG_CLASS_REJECT
					, ACLSPV_DIAG_CODE_NOIMPL_MESH_EXT) == (aclspv_wrd_t)1);

		aclspv_diag_clear(d);
	}

	/** the positive: a task entry point at SPIR-V 1.4 with a workgroup size
	 * records nothing. */
	{
		const char* src =
			S_AC("aclspv_execmodel(5364)")
			S_AC("aclspv_wrkgroup_size(1,1,1)")
			"void k(void) { }\n";

		RET = s_build(ctx, src, aclspv_ver_spv(1, 4));

		CHECK(RET == ACLSPV_COMPILE_OK);
		CHECK(aclspv_diag_getnum_elm(d) == (aclspv_wrd_t)0);

		aclspv_diag_clear(d);
	}

#undef	S_AC

	CHECK(aclspv_ctx_change_diag(0, ctx) == d);
	aclspv_diag_free(d);
	aclspv_ctx_free(ctx);

	return 0;
}
