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

#ifndef	aclspv_ver_ocl_h
#define aclspv_ver_ocl_h

#include "./common.h"

#define aclspv_ver_ocl(c_mjr, c_mnr, c_patch)	(	\
		aclspv_and_pad(c_patch, 0xfff, 0)	\
		| aclspv_and_pad(c_mnr, 0x3ff, 12)	\
		| aclspv_and_pad(c_mjr, 0x3ff, 22)	\
		)

#define aclspv_ver_ocl2(c_mjr, c_mnr)	\
	aclspv_ver_ocl(c_mjr, c_mnr, 0)

typedef aclspv_wrd_t	aclspv_ver_ocl_t;

#endif
