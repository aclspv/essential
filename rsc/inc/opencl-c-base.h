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

/**
 * @brief base opencl c header this compiler supports
 * */
#ifndef ACLSPV_OCLBASE_H
#define ACLSPV_OCLBASE_H

#include "./aclspv/int.h"
#include "./aclspv/flt.h"
#include "./aclspv/vec.h"
#include "./aclspv/storage_class.h"
#include "./aclspv/specid.h"
#include "./aclspv/entrypoint.h"
#include "./aclspv/atom.h"
#include "./aclspv/bitcast.h"
#include "./aclspv/barrier.h"

#define	aclattr(a)	__attribute__((annotate(a)))

#define	bratio(t, f)	aclattr("aclspv_bratio ("#t","#f")")
#define layout(layout)	aclattr("aclspv_layout(" #layout ")")

/*
 * the OpenCL C words, each carrying the marker the C side would spell.
 *
 * `opencl-c-base.h` is the OpenCL C DIALECT helper: a `.cl` translation unit
 * writes the OpenCL C words and gets this project's markers with them. the
 * model is ANNOTATION-first, not keyword-first — libclang's C parser knows no
 * OpenCL keyword, so the marker is what carries the meaning and the keyword is
 * only there for the OpenCL frontend to accept.
 *
 * the storage classes are the KERNEL lane's, not the Vulkan lane's: `__global`
 * is `CrossWorkgroup` (5), `__local` is `Workgroup` (4), and `__constant` is
 * `UniformConstant` (0). `StorageBuffer`(12) and `Uniform`(2) are Vulkan
 * classes and the Kernel lane has no address space for them, so a `.cl` source
 * must not name them.
 *
 * a C translation unit that includes this header still gets `_Kernel` and the
 * rest — the words are usable there too, it is just not what the header is
 * for.
 * */
#define	__kernel	_Kernel			__kernel
#define	__global	_CrossWorkgroup		__global
#define	__constant	_UniformConstant	__constant
#define	__local		_Workgroup		__local

#endif
