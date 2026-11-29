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
#include <acltest/onefile.h>
#include <acltest/compile.h>
#include <acltest/spirv.h>

static const char s_inline[] =
"struct A { int x; A(){x=1;} ~A(){x=0;} };\n"
"struct B { A a; A arr[2]; int y; B(){y=2;} ~B(){y=3;} };\n"
"__attribute__((annotate(\"aclspv_execmodel(0)\")))\n"
"void entry(void) { B b{}; }\n";

static const char s_always[] =
"struct A { int x; A(){x=1;} __attribute__((always_inline)) ~A(){x=0;} };\n"
"struct B { A a; int y; B(){y=2;} ~B(){y=3;} };\n"
"__attribute__((annotate(\"aclspv_execmodel(0)\")))\n"
"void entry(void) { B b{}; }\n";

static const char s_noinline[] =
"struct A { int x; A(); ~A(); };\n"
"A::A(){x=1;} A::~A(){x=0;}\n"
"struct B { A a; A arr[2]; B(){} ~B(){} };\n"
"__attribute__((annotate(\"aclspv_execmodel(0)\")))\n"
"void entry(void) { B b{}; }\n";


/** 1 when a NAME is a destructor's, in either mangling this project can meet:
 * the Itanium complete-object one carries `D1`, the MSVC one `??_D`.
 *
 * the spelling follows the TARGET the translation unit is parsed for, and a
 * host on Windows parses for `x86_64-pc-windows-msvc` by default — so a rule
 * that knew only `D1` would find no destructor at all there, and the "was it
 * inlined" question would answer itself wrongly. */
static int s_is_dtor_name(const char* const nm)
{
	return strstr(nm, "D1") != 0 || strstr(nm, "??_D") != 0;
}

static unsigned s_count_dtor_calls(const aclspv_wrd_t* rd, aclspv_wrdcount_t n)
{
	aclspv_wrd_t ids[32];
	unsigned nid = 0, calls = 0;
	aclspv_wrdcount_t i = 5;
	while(i < n) {
		unsigned wc = (unsigned)(rd[i] >> 16), op = (unsigned)(rd[i] & 0xffff);
		if(!wc || i + wc > n) break;
		if(op == 5 && wc >= 3) { /* OpName */
			const char* nm = (const char*)&rd[i + 2];
			if(s_is_dtor_name(nm) && nid < 32) ids[nid++] = rd[i + 1];
		}
		i += wc;
	}
	i = 5;
	while(i < n) {
		unsigned wc = (unsigned)(rd[i] >> 16), op = (unsigned)(rd[i] & 0xffff);
		if(!wc || i + wc > n) break;
		if(op == 57 && wc >= 4) { /* OpFunctionCall */
			unsigned j; for(j = 0; j < nid; ++j) if(rd[i + 3] == ids[j]) { ++calls; break; }
		}
		i += wc;
	}
	return calls;
}

static const char s_move[] =
"struct S { int x; S(){x=1;} S(S&& o){x=o.x;} ~S(){x=0;} int get() const { return x; } };\n"
"namespace std { S&& move(S& o) { return static_cast<S&&>(o); } }\n"
"__attribute__((annotate(\"aclspv_execmodel(0)\")))\n"
"void entry(void) { S a{}; S b=std::move(a); S c{}; int y=b.get()+c.get(); }\n";

static const char s_mixed[] =
"struct S { int x; S(){x=1;} S(const S& o){x=o.x+1;} ~S(){x=0;} int get() const { return x; } };\n"
"void byval(S s) { int z=s.get(); }\n"
"__attribute__((annotate(\"aclspv_execmodel(0)\")))\n"
"void entry(void) { S a{}; S b=a; byval(a); int y=b.get(); }\n";

/** destructors whose OpName carries the D1 (complete-object) mangling. */
static unsigned s_dtor_fn(const aclspv_wrd_t* rd, aclspv_wrdcount_t n, aclspv_wrd_t* wr, unsigned c_max)
{
	unsigned nid = 0;
	aclspv_wrdcount_t i = 5;
	while(i < n) {
		unsigned wc = (unsigned)(rd[i] >> 16), op = (unsigned)(rd[i] & 0xffff);
		if(!wc || i + wc > n) break;
		if(op == 5 && wc >= 3) { /* OpName */
			const char* nm = (const char*)&rd[i + 2];
			if(s_is_dtor_name(nm) && nid < c_max) wr[nid++] = rd[i + 1];
		}
		i += wc;
	}
	return nid;
}

/** how many of the given function ids are carved (no OpFunctionCall). */
static unsigned s_calls_of(const aclspv_wrd_t* rd, aclspv_wrdcount_t n, const aclspv_wrd_t* ids, unsigned nid)
{
	unsigned calls = 0;
	aclspv_wrdcount_t i = 5;
	while(i < n) {
		unsigned wc = (unsigned)(rd[i] >> 16), op = (unsigned)(rd[i] & 0xffff);
		if(!wc || i + wc > n) break;
		if(op == 57 && wc >= 4) {
			unsigned j; for(j = 0; j < nid; ++j) if(rd[i + 3] == ids[j]) { ++calls; break; }
		}
		i += wc;
	}
	return calls;
}

/** compile c_src, for c_target when one is named.
 *
 * a target is worth naming for one reason: the MANGLING follows it, and the
 * destructor's mangled name is what this test looks for. the host's default is
 * whatever the host is, so naming both spellings here is what keeps the check
 * the same on every one of them. */
static aclspv_compile_t s_compile_for(
		const char* src,
		const char* c_target,
		aclspv_wrd_t** out,
		aclspv_wrdcount_t* n,
		aclspv_wrd_t c_flag)
{
	struct CXUnsavedFile files[2];
	const char* ARG[3];
	unsigned narg = 1;
	acltestcfg();
	ARG[0] = "main.cc";
	if(c_target) {
		ARG[1] = "-target";
		ARG[2] = c_target;
		narg = 3;
	}
	files[0].Contents=src; files[0].Filename="main.cc"; files[0].Length=(unsigned long)strlen(src);
	files[1].Contents=s_oclbase; files[1].Filename="opencl-c-base.h"; files[1].Length=sizeof(s_oclbase)-1;
	return dbg_aclspv_compile(files,2,ARG,narg,n,out,0,ACLSPV_CTX_FLAG0_SYMBOL | c_flag);
}

static aclspv_compile_t s_compile(const char* src, aclspv_wrd_t** out, aclspv_wrdcount_t* n, aclspv_wrd_t c_flag)
{
	return s_compile_for(src, 0, out, n, c_flag);
}

int main(void)
{
	aclspv_wrd_t* spv = 0; aclspv_wrdcount_t n = 0; acltest_spirv_stats stats;
	aclspv_compile_t r = s_compile(s_inline, &spv, &n, 0);
	if(r != ACLSPV_COMPILE_OK || !spv) { fprintf(stderr,"inline subdtor failed %d\n",(int)r); free(spv); return EXIT_FAILURE; }
	fprintf(stderr,"inline dtor_calls=%u\n", s_count_dtor_calls(spv,n));
	if(s_count_dtor_calls(spv,n) > 1) { fprintf(stderr,"inlined subobject still calls dtor\n"); free(spv); return EXIT_FAILURE; }
	printf("inline subdtor ok, words=%u\n",(unsigned)n);
	{ FILE* fp = fopen(ACLTEST_OUT, "wb"); if(fp) { fwrite(spv, sizeof(*spv), (size_t)n, fp); fclose(fp); } }
	free(spv);
	/* always_inline on the subobject destructor is enough on its own.
	 *
	 * both manglings, because the name is how this test finds the destructor
	 * and the host decides which spelling the names carry. */
	{
		static const char* const TARGET[] = {
			"x86_64-unknown-linux-gnu",
			"x86_64-pc-windows-msvc",
		};
		unsigned t;

		for(t = 0; t < (unsigned)(sizeof(TARGET) / sizeof(TARGET[0])); ++t) {
			aclspv_wrd_t ids[32];
			unsigned nid;

			r = s_compile_for(s_always, TARGET[t], &spv, &n, 0);
			if(r != ACLSPV_COMPILE_OK || !spv) {
				fprintf(stderr,"always_inline subdtor failed %d\n",(int)r);
				free(spv);
				return EXIT_FAILURE;
			}

			nid = s_dtor_fn(spv, n, ids, 32);

			if(!nid || s_calls_of(spv, n, ids, nid) > 1) {
				fprintf(stderr,"always_inline subobject destructor still called"
						" (%s, dtor_fns=%u)\n", TARGET[t], nid);
				free(spv);
				return EXIT_FAILURE;
			}

			printf("always_inline subdtor ok, %s, dtor_fns=%u\n", TARGET[t], nid);
			free(spv);
		}
	}

	r = s_compile(s_noinline, &spv, &n, 0);
	if(r != ACLSPV_COMPILE_SUBOBJECT_DTOR_NOT_INLINE) { fprintf(stderr,"non-inline subdtor not rejected: %d\n",(int)r); free(spv); return EXIT_FAILURE; }
	printf("non-inline subdtor rejected: %d\n",(int)r);
	free(spv);

	r = s_compile(s_mixed, &spv, &n, 0);
	if(r != ACLSPV_COMPILE_OK || !spv) { fprintf(stderr,"mixed byvalue failed %d\n",(int)r); free(spv); return EXIT_FAILURE; }
	if(acltest_spirv_scan(spv,n,&stats)) { fputs("mixed bad spir-v\n", stderr); free(spv); return EXIT_FAILURE; }
	if(s_count_dtor_calls(spv,n) != 3) {
		fputs("mixed byvalue/dtor call count mismatch\n", stderr); free(spv); return EXIT_FAILURE;
	}
	printf("mixed byvalue dtor ok, dtor_calls=%u\n", s_count_dtor_calls(spv,n));
	free(spv);

	r = s_compile(s_move, &spv, &n, 0);
	if(r != ACLSPV_COMPILE_OK || !spv) { fprintf(stderr,"move dtor test failed %d\n",(int)r); free(spv); return EXIT_FAILURE; }
	if(s_count_dtor_calls(spv,n) != 2) { fputs("std::move dtor set mismatch\n", stderr); free(spv); return EXIT_FAILURE; }
	printf("std::move dtor suppression ok, dtor_calls=2\n");
	free(spv);

	return EXIT_SUCCESS;
}
