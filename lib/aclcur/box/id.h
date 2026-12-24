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
 * See the LICENSE file, including LLVM Exceptions.
 */

#ifndef	aclcur_box_id_h
#define aclcur_box_id_h

#include <aclcur.h>
#include <aclspv/id.h>

/** box node id (an ACLCUR_BOX cursor id). */
typedef aclcur_idn_t	aclcur_boxid_t;

/** address of a storage object: the emitted id of the OpVariable /
 * OpFunctionParameter / held pointer value the box names. */
typedef aclspv_vid_t	aclcur_boxaddrid_t;

#endif
