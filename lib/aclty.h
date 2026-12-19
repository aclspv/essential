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

#ifndef aclutil_cxtp_h
#define	aclutil_cxtp_h

#include <ae2f/Keys.h>

#include "./aclty/arr.h"
#include "./aclty/vec.h"
#include "./aclty/mat.h"
#include "./aclty/nbar.h"
#include "./aclty/event.h"
#include "./aclty/accel.h"
#include "./aclty/img.h"
#include "./aclty/ptr.h"
#include "./aclty/struct.h"
#include "./aclty/fn.h"
#include "./aclty/by_cursor.h"
#include "./aclty/simd.h"

ae2f_ccpure	aclty_t*	aclty_find(const aclspv_id_t c, const h_aclspv_ctx_t h_ctx);

/** find by the EMITTED type id. `aclty_find` looks up the semantic `m_id`; use
 * this only when the id came from an emitted type operand. */
ae2f_ccpure	aclty_t*	aclty_find_by_type_id(const aclty_id_t c, const h_aclspv_ctx_t h_ctx);

/** the id written to the module for the semantic type `c`.
 *
 * a builtin scalar currently answers itself; OpenCL canonicalisation will make
 * the signed and unsigned widths share one emitted id here. */
ae2f_ccpure	aclty_id_t	aclty_type_id(const aclspv_id_t c, const h_aclspv_ctx_t h_ctx);

/** the emitted result id of an earlier non-aggregate type whose declaration is
 * identical, or 0. */
aclspv_id_t aclty_emitted_dup(
		const aclty_t* ae2f_restrict rd_tar,
		aclspv_wrdcount_t c_skip,
		const h_aclspv_ctx_t h_ctx
		);
aclconst_specsz			aclty_getsize(const aclspv_id_t c, const h_aclspv_ctx_t h_ctx);
ae2f_ccpure	aclspv_wrd_t	aclty_getalign(const aclspv_id_t c, const h_aclspv_ctx_t h_ctx);

/** 1 when the type has no complete memory layout (opaque/unsized).
 *
 * this is a LAYOUT predicate, not a semantic one: it is true for
 * image/sampler/sampled-image, cooperative matrix, named barrier, function
 * type, logical pointer, and a struct containing an opaque member. a runtime
 * array of ordinary elements is NOT nopod: it is unsized, but it still has an
 * array shape. a runtime DESCRIPTOR array of opaque handles IS nopod.
 *
 * a builtin id (< ACLSPV_ID_END) has no type node and is never opaque, so it
 * answers 0.
 * */
ae2f_ccpure	aclspv_bool_t	aclty_is_nopod(
		const aclty_id_t	c,
		const h_aclspv_ctx_t	h_ctx);


#endif
