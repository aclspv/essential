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

#ifndef	aclspv_diag_severity_h
#define aclspv_diag_severity_h

#include <aclspv/wrd.h>

/** severity as the reader sees it. NONE = 0 so a zeroed record carries no
 * severity; real severities start at 1. */
typedef aclspv_wrd_t	aclspv_diag_severity_t;

enum ACLSPV_DIAG_SEVERITY_ {
	ACLSPV_DIAG_SEVERITY_NONE = 0,
	ACLSPV_DIAG_SEVERITY_INFO,
	ACLSPV_DIAG_SEVERITY_WARN,
	ACLSPV_DIAG_SEVERITY_ERR
};

#endif
