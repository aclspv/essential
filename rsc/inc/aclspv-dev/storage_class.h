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

#ifndef	aclspv_storage_class_h
#define aclspv_storage_class_h

/** @file storage_class.h
 *
 * `aclspv_storage_class(N)`, with `N` a value of `SpvStorageClass_`.
 *
 * the value is pasted into the annotation text, so it is carried as text:
 * `__storage_class("12")`. the reserved names below paste the same numbers,
 * so a shader reads as the storage class it means.
 * */

/** the storage class by its SPIR-V number, as text.
 *
 * `__storage_class("12")` is a storage buffer; `_StorageBuffer` spells that.
 * */
#define __storage_class(c)	__attribute__((annotate("aclspv_storage_class( " c " )")))

/** @name reserved storage classes
 *
 * one name per `SpvStorageClass_` a shader may place on an entry-point
 * argument or a global, spelled as that enumerant's postfix: the
 * `SpvStorageClass` prefix dropped and nothing else changed, so the
 * `_UniformConstant` of `SpvStorageClass_UniformConstant` stays
 * `_UniformConstant`.
 *
 * the value is baked here, so a shader does not have to include spirv-header
 * and does not have to know the numbering.
 *
 * the core classes come first, then the mesh, ray and pointer classes the
 * extension headers add; their enumerants carry a vendor suffix, and the name
 * keeps it (`SpvStorageClass_TileImageEXT` is `_TileImageEXT`).
 * @{
 * */
#define	_UniformConstant	__storage_class("0")
#define	_Input			__storage_class("1")
#define	_Uniform		__storage_class("2")
#define	_Output			__storage_class("3")
#define	_Workgroup		__storage_class("4")
#define	_CrossWorkgroup		__storage_class("5")
#define	_Private		__storage_class("6")
#define	_Function		__storage_class("7")
#define	_Generic		__storage_class("8")
#define	_PushConstant		__storage_class("9")
#define	_AtomicCounter		__storage_class("10")
#define	_Image			__storage_class("11")
#define	_StorageBuffer		__storage_class("12")

#define	_TileImageEXT			__storage_class("4172")
#define	_TileAttachmentQCOM		__storage_class("4491")
#define	_NodePayloadAMDX		__storage_class("5068")
#define	_CallableDataKHR		__storage_class("5328")
#define	_IncomingCallableDataKHR	__storage_class("5329")
#define	_RayPayloadKHR			__storage_class("5338")
#define	_HitAttributeKHR		__storage_class("5339")
#define	_IncomingRayPayloadKHR		__storage_class("5342")
#define	_ShaderRecordBufferKHR		__storage_class("5343")
#define	_PhysicalStorageBuffer		__storage_class("5349")
#define	_TaskPayloadWorkgroupEXT	__storage_class("5402")

/** @} */

#endif
