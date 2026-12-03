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

#include "./class.h"

aclspv_diag_class_t acldiag_class_of_compile(aclspv_compile_t c) {
	if(aclspv_compile_is_reject(c))
		return ACLSPV_DIAG_CLASS_REJECT;

	if(aclspv_compile_is_config(c))
		return ACLSPV_DIAG_CLASS_CONFIG;

	if(aclspv_compile_is_abort(c))
		return ACLSPV_DIAG_CLASS_ABORT;

	return ACLSPV_DIAG_CLASS_NONE;
}
