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

#ifndef	aclcfg_init_h
#define aclcfg_init_h

#include <acldef.h>


ae2f_ccconst aclspv_usrcfg_t aclcfg_setup_usrcfg(aclspv_usrcfg_t c_usrcfg);

/** validate the addressing/memory model pair. returns OK or an invalid-model
 * abort code. used by init and re-checked at compile/build entry. */
aclspv_compile_t aclcfg_validate_usrcfg(const aclspv_usrcfg_t* ae2f_restrict rd_cfg);

#endif
