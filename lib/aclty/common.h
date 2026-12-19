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

#ifndef	aclutil_cxtp_common_h
#define	aclutil_cxtp_common_h

#include <acldef.h>
#include <aclconst/specsize.h>


enum ACLTY_ {
	/** 
	 * SHOULD BE ZERO. 
	 * */
	ACLTY_RESERVED = 0,
	ACLTY_FN,
	ACLTY_FN_ARG,

	/** vector */
	ACLTY_VEC,

	/** matrix */
	ACLTY_MAT,

	ACLTY_ARR,
	ACLTY_PTR,
	/** an OPAQUE untyped pointer (`OpTypeUntypedPointerKHR`). its only type
	 * operand is the storage class; an image type is NOT part of the type. */
	ACLTY_UNTYPED_PTR,
	ACLTY_STRUCT,
	ACLTY_STRUCT_MBR,
	ACLTY_DCR,

	/** an OPAQUE named-barrier object (`OpTypeNamedBarrier`). it is an
	 * abstract value: zero size, and it lives only in SSA — never in memory. */
	ACLTY_NBAR,

	/** an OPAQUE event object (`OpTypeEvent`). it is an abstract value: zero
	 * size, and it lives only in SSA — never in memory. */
	ACLTY_EVENT,

	/** an OPAQUE image type (`OpTypeImage`). its sampled type and literals
	 * are part of the type identity; the type has no memory layout. */
	ACLTY_IMG,

	/** an OPAQUE OpenCL image type (`OpTypeImage`).  OpenCL fixes the
	 * sampled type to void, Sampled to 0, MS to 0, Format to Unknown and
	 * requires an access qualifier, so its identity is kept apart from the
	 * Vulkan image type. */
	ACLTY_IMG_CL,

	/** an OPAQUE sampler (`OpTypeSampler`). it has no operands and no
	 * memory layout. */
	ACLTY_SAMPLER,

	/** an OPAQUE sampled image (`OpTypeSampledImage`), which wraps one image
	 * type. it has no memory layout. */
	ACLTY_SAMPLED_IMG,

	/** an OPAQUE acceleration structure (`OpTypeAccelerationStructureKHR`).
	 * it has no operands and no memory layout. */
	ACLTY_ACCEL
};

enum {
	MAX_ACLCXTP_DCR_OPRND	= 5
};

enum ACLTY_FIELD0_ {
	/** 
	 * it is not plain old data.
	 * its size could not be known on compile*/
	ACLTY_FIELD0_NOPOD	= 1,

	/** this array was emitted as `OpTypeRuntimeArray` (an incomplete array),
	 * not `OpTypeArray`; it is unsized. an ordinary-element runtime array is
	 * not opaque; an opaque-element runtime descriptor array is also NOPOD. */
	ACLTY_FIELD0_RUNTIME_ARRAY	= 2
};

enum ACLTY_FIELD0_OFF_ {
	ACLTY_FIELD0_OFF_NOPOD
};

/** see ACLTY_FIELD0_ */
typedef aclspv_wrd_t	aclty_field0_t;

/** data type id */
typedef aclspv_id_t aclty_id_t;
typedef aclspv_subid_t	aclty_subid_t;

/** `aclty_t` is forward-declared in the public context header; C90 does not
 * allow redefining it here. */
struct aclty {
	union {
		struct {
			aclconst_specsz	m_num;
			aclty_id_t	m_type;
			aclspv_wrd_t	m_dcr, m_num_dcr;
		} m_arr;

		struct {
			aclty_id_t	m_type;
			aclspv_wrd_t	m_num;
		} m_vec;

		struct {
			aclty_id_t	m_type;
			aclspv_wrd_t	m_num_rows;
			aclspv_wrd_t	m_num_cols;
			/** a cooperative matrix is a different SPIR-V type, and its
			 * scope and use are operands OF that type, so all three belong
			 * to the type identity. the memory major order is not: it
			 * belongs to the declaration that stores the matrix. */
			aclspv_wrd_t	m_coop;
			aclspv_wrd_t	m_coop_scope;
			aclspv_wrd_t	m_coop_use;

			/** `&id` in the marker: the operand is a specialization
			 * constant id, not a literal. */
			aclspv_bool_t	m_coop_scope_spec;
			aclspv_bool_t	m_coop_use_spec;
		} m_mat;

		struct {
			aclty_id_t		m_type;
			enum SpvStorageClass_	m_storage;
		} m_ptr;

		struct {
			enum SpvStorageClass_	m_storage;
		} m_untyped_ptr;

		/** `OpTypeImage`: the sampled type is a type id, the rest are the
		 * literal operands of the type. `m_access` is `0xFFFFFFFF` when the
		 * optional access qualifier is omitted. */
		struct {
			aclty_id_t	m_sampled_type;
			aclspv_wrd_t	m_dim;
			aclspv_wrd_t	m_depth;
			aclspv_wrd_t	m_arrayed;
			aclspv_wrd_t	m_ms;
			aclspv_wrd_t	m_sampled;
			aclspv_wrd_t	m_format;
			aclspv_wrd_t	m_access;
		} m_img;

		/** `OpTypeImage` in the OpenCL lane.  The sampled type is void and
		 * the operands are fixed by the OpenCL environment; only the
		 * dimension, depth, arrayed, MS and access qualifier vary. */
		struct {
			aclty_id_t	m_sampled_type;
			aclspv_wrd_t	m_dim;
			aclspv_wrd_t	m_depth;
			aclspv_wrd_t	m_arrayed;
			aclspv_wrd_t	m_ms;
			aclspv_wrd_t	m_access;
		} m_img_cl;

		/** `OpTypeSampledImage` / `OpTypeVmeImageINTEL`: the image type it
		 * wraps. `m_vme` distinguishes the Intel VME image type from the
		 * ordinary sampled image; both have the same opaque layout. */
		struct {
			aclty_id_t	m_img;
			aclspv_bool_t	m_vme;
		} m_sampled_img;

		struct {
			aclty_id_t	m_ret_id;
			aclspv_wrd_t	m_num_dcr, m_dcr;
			aclspv_wrd_t	m_num_arg, m_arg;
		} m_fn;

		struct {
			aclty_id_t	m_prm_id;
			aclspv_wrd_t	m_nxt;
			aclspv_wrd_t	m_idx;
		} m_fn_arg;

		struct {
			aclspv_wrd_t	m_dcr, m_mbr, m_num_mbr;
			aclspv_wrd_t	m_num_dcr;
			aclspv_wrd_t	m_mem_idx;
			aclspv_wrd_t	m_mem_num;
		} m_struct;

		struct {
			aclconst_specsz	m_pad;
			aclty_id_t	m_id_mbr;
			aclspv_wrd_t	m_idx;
			aclspv_wrd_t	m_nxt;
			aclspv_wrd_t	m_dcr, m_num_dcr;
		} m_struct_mbr;

		struct {
			/** doublely linked list since i am lazy */
			aclspv_wrd_t	m_nxt, m_prv, m_op, m_num_oprnd;
			aclspv_wrd_t	m_oprnd[MAX_ACLCXTP_DCR_OPRND];
		} m_dcr;
	} m_info;	/** must be plain old buffer (pob) */

	/** constant value id */
	aclconst_specsz		m_sizeof;

	/** semantic identity of the type: signedness, C type identity and the
	 * key `aclty_find` looks up. it is NOT necessarily the id written to the
	 * module. */
	aclspv_id_t		m_id;

	/** the id actually emitted for this type. `aclty_id_t` is the emitted
	 * type id; the two differ once an OpenCL module canonicalises the
	 * integer types. */
	aclty_id_t		m_type_id;
	/** constant value */
	aclspv_wrd_t		m_alignof;

	aclty_field0_t		m_field0;

	enum ACLTY_ 		m_class;
};

#endif
