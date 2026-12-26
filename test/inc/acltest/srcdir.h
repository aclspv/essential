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

/** @file srcdir.h
 *
 * shaders live as real files under `rsc/`; a test names its source through
 * `__ACLSPV_RSC_DIR`, which the build bakes in (see cmake/predef.cmake), and
 * hands the path to libclang directly (no unsaved files, no assembled
 * literal). this header carries the bits every such test shares: the module
 * output path and nothing else that touches the source text.
 * */

#ifndef	acltest_srcdir_h
#define	acltest_srcdir_h

#include <string.h>

/** device-only library headers live under rsc/inc/aclspv-dev; `rsc/inc` goes on
 * the libclang include path so a shader may `#include <aclspv-dev/...>`. */
#define	ACLTEST_DEV_INC	"-I", __ACLSPV_RSC_DIR "/inc"

/** the build's generated includes, so a shader may `#include
 * <spirv/unified1/spirv.h>` for the enumerants a scope or a memory-semantics
 * word is spelled with. `__ACLSPV_BUILD_DIR` is the build root (see
 * cmake/predef.cmake), and `3rdinc` is where the SPIR-V headers are copied. */
#define	ACLTEST_BUILD_INC	"-I", __ACLSPV_BUILD_DIR "/3rdinc"

/** path the test writes its SPIR-V module to. the build passes
 * -DACLTEST_OUT="<path>" per test target (see cmake/test.cmake); the fallback
 * keeps a standalone invocation writing into its working directory. */
#ifndef ACLTEST_OUT
#define ACLTEST_OUT "result.spv"
#endif

#endif
