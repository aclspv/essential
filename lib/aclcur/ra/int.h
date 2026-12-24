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

/** @file aclcur_ra_int_h
 * the interference relation over the liveness membership sets.
 * */

#ifndef	aclcur_ra_int_h
#define aclcur_ra_int_h

#include <aclspv.h>
#include "./ra_i.h"

/** do values c_v1 and c_v2 interfere — both live in some common block?
 *
 * a value is "live in" block B when it is in B's membership set
 * (live_in | live_out | use | def). two values interfere exactly when their
 * live ranges share a block. false when either is unknown to the bundle (a
 * constant, or a value no def node produced): an unknown value is never a
 * packing candidate, so it never interferes. */
ae2f_ccpure aclspv_bool_t	aclcur_ra_int_interferes(
		const struct aclcur_ra* ae2f_restrict rd_ra,
		aclspv_vid_t		c_v1,
		aclspv_vid_t		c_v2);

/** is value c_v live-in to block c_lbl? false when either is unknown. */
ae2f_ccpure aclspv_bool_t	aclcur_ra_int_live_in(
		const struct aclcur_ra* ae2f_restrict rd_ra,
		aclspv_vid_t		c_v,
		aclcur_lblid_t		c_lbl);

#endif
