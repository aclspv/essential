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

#include <aclspv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <acltest/srcdir.h>
#include <acltest/spirv.h>

/**
 * the task stage's emit: `aclspv_emit_mesh_tasks` -> `OpEmitMeshTasksEXT`.
 *
 * the source declares the builtin through `<aclspv-dev/mesh.h>`, but it has no
 * body: the call is recognised by spelling and lowered in place. the checks:
 *
 *   - one `OpEmitMeshTasksEXT` per entry point, with the right operand count:
 *       the plain form [op|4][x][y][z]
 *       the payload form [op|5][x][y][z][payload]
 *   - the instruction is a TERMINATOR: no `OpReturn` follows it in the same
 *     block (a return after it is what the validator refuses)
 *   - the payload operand is the `TaskPayloadWorkgroupEXT` OpVariable itself
 *   - the counts are u32 values: the literal `2`/`3` lower to u32 constants
 *
 * note: the test targets are compiled with -DNDEBUG, so assert() is a
 * no-op here. every check must be an explicit branch returning failure.
 * */

/** how many instructions with opcode `c_op` the module carries. */
static unsigned s_count_op(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_op
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			break;

		if((unsigned)(rd[i] & 0xFFFFu) == c_op)
			++n;

		i += wc;
	}

	return n;
}

/** the word count of the `c_nth` instruction `c_op`, or 0 when there is no
 * such instruction. */
static unsigned s_wc_of(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_op,
		unsigned		c_nth
		) {
	aclspv_wrdcount_t i = 5;
	unsigned n = 0;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			break;

		if((unsigned)(rd[i] & 0xFFFFu) == c_op) {
			if(n == c_nth)
				return wc;

			++n;
		}

		i += wc;
	}

	return 0;
}

/** true when the module declares a variable of `c_sc` with result id
 * `c_id`. */
static int s_var_has_sc(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		aclspv_wrd_t		c_id,
		unsigned		c_sc
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		/** OpVariable [op|4][result type][result][storage class] */
		if((unsigned)(rd[i] & 0xFFFFu) == (unsigned)SpvOpVariable
				&& wc >= 4
				&& rd[i + 2] == c_id
				&& (unsigned)(rd[i + 3] & 0xFFFFu) == c_sc)
			return 1;

		i += wc;
	}

	return 0;
}

/** the value of `c_id` as an OpConstant of a 32-bit unsigned integer, or -1
 * when it is not exactly that. */
static int s_const_u32(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		aclspv_wrd_t		c_id,
		aclspv_wrd_t* ae2f_restrict	r_val
		) {
	aclspv_wrdcount_t	i = 5;
	aclspv_wrd_t		ty = 0;

	if(!c_id)
		return -1;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xFFFFu);

		if(!wc || i + wc > c)
			return -1;

		/** OpTypeInt [op|4][result][width][signedness] */
		if(op == (unsigned)SpvOpTypeInt && wc == 4
				&& rd[i + 2] == 32u && rd[i + 3] == 0u)
			ty = rd[i + 1];

		/** OpConstant [op|4][result type][result][value] */
		if(op == (unsigned)SpvOpConstant && wc == 4
				&& rd[i + 2] == c_id) {
			if(!ty || rd[i + 1] != ty)
				return -1;

			*r_val = rd[i + 3];
			return 0;
		}

		i += wc;
	}

	return -1;
}

int main(void);

int main(void) {
	const char*		ARG[] = {
		__ACLSPV_RSC_DIR "/test/compile/task-emit.1.0.c",
		ACLTEST_DEV_INC, ACLTEST_BUILD_INC
	};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_compile_t	RET;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	unsigned		n_emit;
	unsigned		n_ret;
	aclspv_wrd_t		vx = 0, vy = 0, vz = 0;
	aclspv_wrd_t		PAYLOAD = 0;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0		= ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem	= SpvMemoryModelGLSL450;
	usrcfg.m_mdl_addr	= SpvAddressingModelLogical;
	/** SPV_EXT_mesh_shader is a SPIR-V 1.4 extension. */
	usrcfg.m_ver_spv	= aclspv_ver_spv(1, 4);

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[task-emit.1.0] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, 0, 0, ARG, 5, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[task-emit.1.0] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[task-emit.1.0] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!acltest_spirv_has_capability(spirv, count, SpvCapabilityMeshShadingEXT)) {
		fputs("[task-emit.1.0] the MeshShadingEXT capability is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** one per entry point: the plain form [op|4], the payload form [op|5]. */
	n_emit = s_count_op(spirv, count, (unsigned)SpvOpEmitMeshTasksEXT);

	printf("emit=%u\n", n_emit);

	if(n_emit != 2) {
		fprintf(stderr, "[task-emit.1.0] OpEmitMeshTasksEXT count: %u, expected 2\n"
				, n_emit);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_wc_of(spirv, count, (unsigned)SpvOpEmitMeshTasksEXT, 0) != 4) {
		fputs("[task-emit.1.0] the plain emit must be [op|4][x][y][z]\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_wc_of(spirv, count, (unsigned)SpvOpEmitMeshTasksEXT, 1) != 5) {
		fputs("[task-emit.1.0] the payload emit must be [op|5][x][y][z][payload]\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the instruction is a TERMINATOR: no OpReturn anywhere. */
	n_ret = s_count_op(spirv, count, (unsigned)SpvOpReturn);

	printf("ret=%u\n", n_ret);

	if(n_ret) {
		fprintf(stderr, "[task-emit.1.0] OpReturn followed the emit: %u\n", n_ret);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the literal counts of the plain emit are u32 constants 2 and 3. */
	{
		aclspv_wrdcount_t i = 5;
		unsigned seen = 0;

		while(i < count) {
			const unsigned wc = (unsigned)(spirv[i] >> 16);

			if(!wc || i + wc > count)
				break;

			if((unsigned)(spirv[i] & 0xFFFFu)
					== (unsigned)SpvOpEmitMeshTasksEXT && wc == 4 && !seen) {
				seen = 1;

				/* the last two operands are the u32 literals 2 and 3; the
				 * first is the runtime load, a VALUE, checked only as set. */
				if(!spirv[i + 1]) {
					fputs("[task-emit.1.0] the first count has no value\n", stderr);
					free(spirv);
					return EXIT_FAILURE;
				}

				if(s_const_u32(spirv, count, spirv[i + 2], &vy) != 0 || vy != 2u) {
					fputs("[task-emit.1.0] the second count is not u32 2\n", stderr);
					free(spirv);
					return EXIT_FAILURE;
				}

				if(s_const_u32(spirv, count, spirv[i + 3], &vz) != 0 || vz != 3u) {
					fputs("[task-emit.1.0] the third count is not u32 3\n", stderr);
					free(spirv);
					return EXIT_FAILURE;
				}
			}

			if((unsigned)(spirv[i] & 0xFFFFu)
					== (unsigned)SpvOpEmitMeshTasksEXT && wc == 5) {
				PAYLOAD = spirv[i + 4];
				vx = spirv[i + 1];
			}

			i += wc;
		}
	}

	/** the payload operand is the TaskPayloadWorkgroupEXT OpVariable. */
	if(!PAYLOAD || !s_var_has_sc(spirv, count, PAYLOAD
				, (unsigned)SpvStorageClassTaskPayloadWorkgroupEXT)) {
		fputs("[task-emit.1.0] the payload is not a TaskPayloadWorkgroupEXT variable\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	(void)vx;

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[task-emit.1.0] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
