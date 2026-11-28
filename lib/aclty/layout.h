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

#ifndef	aclty_layout_h
#define aclty_layout_h

#include <aclspv.h>

typedef aclspv_layout_t aclty_layout_t;

#include "./struct.h"

typedef struct {
	aclty_add_struct_mbr_t* m_add_struct_mbr;
	aclspv_wrd_t		m_array_stride;

	/** the storage class the type is being built FOR, or SpvStorageClassMax
	 * when the caller names none.
	 *
	 * it is not a property of the type — a matrix is a matrix wherever it is
	 * built — but some types are not allowed everywhere: an opaque one (a
	 * cooperative matrix) can only live in Function or Private storage, or be
	 * a function parameter. carrying it here lets every type check itself,
	 * instead of the pointer builder second-guessing what its pointee holds. */
	enum SpvStorageClass_	m_storage;
} aclty_layout_interface_t;

typedef int aclty_layout_match[sizeof(enum ACLSPV_LAYOUT_) == sizeof(aclty_layout_t)];

ae2f_unused ae2f_ccconst static aclty_layout_interface_t aclty_cfg_layout_interface(enum ACLSPV_LAYOUT_ c) {
	aclty_layout_interface_t r;

	switch(c) {
		case ACLSPV_LAYOUT_MAX:
		default:
			r.m_add_struct_mbr = 0;
			r.m_array_stride = 0;
			r.m_storage = SpvStorageClassMax;
			break;

		case ACLSPV_LAYOUT_STD140:
			r.m_add_struct_mbr	= aclty_add_struct_mbr_std140;
			r.m_array_stride	= 16;
			r.m_storage		= SpvStorageClassMax;
			break;

		case ACLSPV_LAYOUT_STD430:
			r.m_add_struct_mbr	= aclty_add_struct_mbr_std430;
			r.m_array_stride	= 4;
			r.m_storage		= SpvStorageClassMax;
			break;
	}

	return r;
}

#endif
