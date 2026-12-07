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

#if	defined(__OPENCL_VERSION__) && __OPENCL_VERSION__
#define __kernel	_Kernel		__kernel
#define __global	_StorageBuffer	__global
#define	__constant	_Uniform	__constant
#define __local		_Workgroup	__local
#else
#define __kernel	_Kernel
#define __global	_StorageBuffer
#define	__constant	_Uniform
#define __local		_Workgroup
#endif

#endif
