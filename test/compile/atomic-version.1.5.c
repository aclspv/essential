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

#include <acltest/onefile.h>
#include <acltest/compile.h>
#include <acltest/spirv.h>


/** join the source fragments into one NUL-terminated buffer. */
static char* s_join(
		const char* const*	rd_part,
		size_t			c_part
		) {
	size_t	total = 0;
	size_t	off = 0;
	size_t	i;
	char*	buf;

	for(i = 0; i < c_part; ++i)
		total += strlen(rd_part[i]);

	buf = (char*)malloc(total + 1);
	if(!buf)
		return 0;

	for(i = 0; i < c_part; ++i) {
		const size_t n = strlen(rd_part[i]);

		memcpy(&buf[off], rd_part[i], n);
		off += n;
	}

	buf[off] = '\0';
	return buf;
}

/**
 * the atomic instructions at SPIR-V 1.5.
 *
 * every core atomic is a 1.0 instruction and the float forms are extensions
 * written against 1.0, so the lowering must not depend on the module version.
 * this case compiles the same shapes at 1.5 and checks that the version is
 * the one the caller asked for, that the extension/capability set is the same,
 * and that the module still validates.
 * */
static const char* const S_SRC_ATOM_VER[] = {
"typedef unsigned int u32;\n",
"typedef float f32;\n",
"u32 aclspv_atom_add(u32* p, u32 s, u32 m, u32 v) __attribute__((overloadable));\n",
"f32 aclspv_atom_add(f32* p, u32 s, u32 m, f32 v) __attribute__((overloadable));\n",
"f32 aclspv_atom_min(f32* p, u32 s, u32 m, f32 v) __attribute__((overloadable));\n",
"__attribute__((annotate(\"aclspv_wrkgroup_size(1, 1, 1)\")))\n",
"__attribute__((annotate(\"aclspv_execmodel(5)\")))\n",
"void t_atom_ver(\n",
"    __attribute__((annotate(\"aclspv_storage_class(4)\"))) u32* w,\n",
"    __attribute__((annotate(\"aclspv_storage_class(4)\"))) f32* f\n",
") {\n",
"    *w = aclspv_atom_add(w, 2, 0x108, *w);\n",
"    *f = aclspv_atom_add(f, 2, 0x108, *f);\n",
"    *f = aclspv_atom_min(f, 2, 0x108, *f);\n",
"}\n"
};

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
			return 0;

		if((unsigned)(rd[i] & 0xffff) == c_op)
			++n;

		i += wc;
	}

	return n;
}

static int s_has_capability(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_cap
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpCapability
				&& wc == 2 && rd[i + 1] == (aclspv_wrd_t)c_cap)
			return 1;

		i += wc;
	}

	return 0;
}

static int s_has_extension(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		const char*		c_ext
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);
		const unsigned op = (unsigned)(rd[i] & 0xffff);

		if(!wc || i + wc > c)
			return 0;

		if(op == (unsigned)SpvOpExtension) {
			const char* const STR = (const char*)&rd[i + 1];
			const aclspv_wrdcount_t MAX = (wc - 1u) * 4u;
			aclspv_wrdcount_t j = 0;

			while(j < MAX && c_ext[j] && STR[j] == c_ext[j])
				++j;

			if(j < MAX && !c_ext[j] && !STR[j])
				return 1;
		}

		i += wc;
	}

	return 0;
}

int main(void);

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	char*			src;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	aclspv_compile_t	RET;
	acltest_spirv_stats	stats;

	acltestcfg();

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_ver_spv = aclspv_ver_spv(1, 5);
	usrcfg.m_mdl_mem = SpvMemoryModelGLSL450;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[atom-ver] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	src = s_join(S_SRC_ATOM_VER, sizeof(S_SRC_ATOM_VER) / sizeof(S_SRC_ATOM_VER[0]));
	if(!src) {
		fputs("[atom-ver] cannot join the source\n", stderr);
		return EXIT_FAILURE;
	}

	files[0].Contents	= src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	free(src);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK || !spirv) {
		fprintf(stderr, "[atom-ver] compile failed: %d\n", (int)RET);
		return EXIT_FAILURE;
	}

	if(acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[atom-ver] malformed spir-v instruction stream\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	/** the module header's version word: major << 16 | minor << 8. */
	if(spirv[1] != (aclspv_wrd_t)0x00010500u) {
		fprintf(stderr, "[atom-ver] version word is 0x%08x, expected 0x00010500\n"
				, (unsigned)spirv[1]);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(s_count_op(spirv, count, (unsigned)SpvOpAtomicIAdd) != 1
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicFAddEXT) != 1
			|| s_count_op(spirv, count, (unsigned)SpvOpAtomicFMinEXT) != 1) {
		fputs("[atom-ver] an atomic instruction is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicFloat32AddEXT)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityAtomicFloat32MinMaxEXT)
			|| !s_has_extension(spirv, count, "SPV_EXT_shader_atomic_float_add")
			|| !s_has_extension(spirv, count, "SPV_EXT_shader_atomic_float_min_max")) {
		fputs("[atom-ver] a float-atomic capability/extension is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[atom-ver] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
