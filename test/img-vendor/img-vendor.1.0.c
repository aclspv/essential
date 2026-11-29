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

#include <aclspv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <acltest/onefile.h>
#include <acltest/spirv.h>

/** the vendor image families: QCOM processing, NV footprint and the INTEL
 * bindless handle conversions. their extensions and capabilities are the
 * CALLER's to declare, exactly like the Intel/AMD group and atomic vendors.
 * */
static const char* const s_lines[] = {
"typedef unsigned int u32;\n",
"typedef int i32;\n",
"typedef unsigned long u64;\n",
"typedef float f32;\n",
"typedef f32 __attribute__((ext_vector_type(2))) f32x2;\n",
"typedef f32 __attribute__((ext_vector_type(4))) f32x4;\n",
"typedef __attribute__((annotate(\"aclspv_img(1, 0, 0, 0, 1, 0, -1)\")))\n",
"struct { f32 m_sampled[1][1]; } aclspv_img2d;\n",
"typedef __attribute__((annotate(\"aclspv_img(1, 0, 0, 0, 2, 0, -1)\")))\n",
"struct { f32 m_sampled[1][1]; } aclspv_img2d_storage;\n",
"typedef __attribute__((annotate(\"aclspv_sampler\")))\n",
"void* aclspv_sampler;\n",
"typedef __attribute__((annotate(\"aclspv_sampled_img\")))\n",
"struct { aclspv_img2d m_img; } aclspv_sampled_img2d;\n",
"typedef __attribute__((annotate(\"aclspv_vme_img\")))\n",
"struct { aclspv_img2d m_img; } aclspv_vme_img2d;\n",
"f32x4 aclspv_img_sample_weighted_qcom(aclspv_sampled_img2d, f32x2, f32x4);\n",
"f32x4 aclspv_img_box_filter_qcom(aclspv_sampled_img2d, f32x2, f32x2);\n",
"f32 aclspv_img_block_match_ssd_qcom(\n",
"    aclspv_sampled_img2d, f32x2, aclspv_sampled_img2d, f32x2, f32x2);\n",
"f32 aclspv_img_block_match_sad_qcom(\n",
"    aclspv_sampled_img2d, f32x2, aclspv_sampled_img2d, f32x2, f32x2);\n",
"f32x4 aclspv_img_block_match_window_ssd_qcom(\n",
"    aclspv_sampled_img2d, f32x2, aclspv_sampled_img2d, f32x2, f32x2);\n",
"f32x4 aclspv_img_block_match_window_sad_qcom(\n",
"    aclspv_sampled_img2d, f32x2, aclspv_sampled_img2d, f32x2, f32x2);\n",
"f32x4 aclspv_img_block_match_gather_ssd_qcom(\n",
"    aclspv_sampled_img2d, f32x2, aclspv_sampled_img2d, f32x2, f32x2);\n",
"f32x4 aclspv_img_block_match_gather_sad_qcom(\n",
"    aclspv_sampled_img2d, f32x2, aclspv_sampled_img2d, f32x2, f32x2);\n",
"f32x4 aclspv_img_vector_read_qcom(aclspv_sampled_img2d, f32x2, i32, u32);\n",
"void aclspv_img_vector_write_qcom(\n",
"    aclspv_img2d_storage, f32x2, u32, u32, f32x4, f32x4);\n",
"f32x4 aclspv_img_gather_qcom(\n",
"    aclspv_sampled_img2d, f32x2, i32, i32, u32);\n",
"f32x4 aclspv_img_sample_footprint_nv(\n",
"    aclspv_sampled_img2d, f32x2, f32x2, u32, u32);\n",
"aclspv_img2d aclspv_img_from_handle(u64);\n",
"aclspv_sampler aclspv_img_sampler_from_handle(u64);\n",
"aclspv_sampled_img2d aclspv_img_sampled_from_handle(u64);\n",
"void aclspv_img_sampler_addressing_mode_nv(u32);\n",
"aclspv_img2d aclspv_img_from_u_nv(u64);\n",
"u64 aclspv_img_to_u_nv(aclspv_img2d);\n",
"aclspv_sampled_img2d aclspv_img_sampled_from_u_nv(u64);\n",
"u64 aclspv_img_sampled_to_u_nv(aclspv_sampled_img2d);\n",
"u32 aclspv_img_subgrp_blk_read_intel(aclspv_img2d_storage, u32);\n",
"void aclspv_img_subgrp_blk_write_intel(aclspv_img2d_storage, u32, u32);\n",
"u32 aclspv_img_subgrp_media_blk_read_intel(aclspv_img2d_storage, u32, u32, u32);\n",
"void aclspv_img_subgrp_media_blk_write_intel(aclspv_img2d_storage, u32, u32, u32, u32);\n",
"aclspv_vme_img2d aclspv_vme_img(aclspv_sampler);\n",
"void t_take(aclspv_img2d a, aclspv_sampler b, aclspv_sampled_img2d c) {}\n",
"void t_take_u32(u32 a) {}\n",
"void t_take_u64(u64 a, u64 b) {}\n",
"void t_take_vme(aclspv_vme_img2d v) {}\n",
"void t_vendor(aclspv_sampled_img2d si, aclspv_img2d_storage simg, u64 h) {\n",
"    f32x2 c = { 0.0f, 0.0f };\n",
"    f32x4 v = { 0.0f, 0.0f, 0.0f, 0.0f };\n",
"    aclspv_img_sample_weighted_qcom(si, c, v);\n",
"    aclspv_img_box_filter_qcom(si, c, c);\n",
"    aclspv_img_block_match_ssd_qcom(si, c, si, c, c);\n",
"    aclspv_img_block_match_sad_qcom(si, c, si, c, c);\n",
"    aclspv_img_block_match_window_ssd_qcom(si, c, si, c, c);\n",
"    aclspv_img_block_match_window_sad_qcom(si, c, si, c, c);\n",
"    aclspv_img_block_match_gather_ssd_qcom(si, c, si, c, c);\n",
"    aclspv_img_block_match_gather_sad_qcom(si, c, si, c, c);\n",
"    aclspv_img_vector_read_qcom(si, c, 0, 0);\n",
"    aclspv_img_vector_write_qcom(simg, c, 0, 1, v, v);\n",
"    aclspv_img_gather_qcom(si, c, 0, 0, 0);\n",
"    aclspv_img_sample_footprint_nv(si, c, c, 0, 0);\n","    aclspv_img_sampler_addressing_mode_nv(64);\n",

"    t_take(aclspv_img_from_handle(h)\n",
"        , aclspv_img_sampler_from_handle(h)\n",
"        , aclspv_img_sampled_from_handle(h));\n",
"    t_take_u32(aclspv_img_subgrp_blk_read_intel(simg, 0));\n",
"    aclspv_img_subgrp_blk_write_intel(simg, 0, 0);\n",
"    t_take_u32(aclspv_img_subgrp_media_blk_read_intel(simg, 0, 1, 1));\n",
"    aclspv_img_subgrp_media_blk_write_intel(simg, 0, 1, 1, 0);\n",
"    t_take_vme(aclspv_vme_img(aclspv_img_sampler_from_handle(h)));\n",
"    t_take_u64(aclspv_img_to_u_nv(aclspv_img_from_u_nv(h))\n",
"        , aclspv_img_sampled_to_u_nv(aclspv_img_sampled_from_u_nv(h)));\n",
"}\n",
};
static char s_src[8192];

#define	SPV_QCOM_VECTOR_CAP	((enum SpvCapability_)4509)

static int s_has_capability(
		const aclspv_wrd_t*	rd,
		aclspv_wrdcount_t	c,
		unsigned		c_cap
		) {
	aclspv_wrdcount_t i = 5;

	while(i < c) {
		const unsigned wc = (unsigned)(rd[i] >> 16);

		if(!wc || i + wc > c)
			return 0;

		if((unsigned)(rd[i] & 0xffff) == (unsigned)SpvOpCapability
				&& wc == 2 && rd[i + 1] == (aclspv_wrd_t)c_cap)
			return 1;

		i += wc;
	}

	return 0;
}

int main(void) {
	struct CXUnsavedFile	files[2];
	const char*		ARG[] = {"main.c"};
	x_aclspv_ctx		CTX;
	aclspv_usrcfg_t		usrcfg;
	aclspv_wrd_t*		spirv = 0;
	aclspv_wrdcount_t	count = 0;
	acltest_spirv_stats	stats;
	aclspv_compile_t	RET;

	acltestcfg();
	acltest_concat(s_src, s_lines, (unsigned)(sizeof(s_lines) / sizeof(s_lines[0])));

	files[0].Contents	= s_src;
	files[0].Filename	= "main.c";
	files[0].Length		= (unsigned long)strlen(s_src);

	files[1].Contents	= s_oclbase;
	files[1].Filename	= "opencl-c-base.h";
	files[1].Length		= sizeof(s_oclbase) - 1;

	memset(&usrcfg, 0, sizeof(usrcfg));
	usrcfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL;
	usrcfg.m_mdl_mem = SpvMemoryModelGLSL450;

	if(aclspv_init_ctx(&CTX, &usrcfg)) {
		fputs("[img-vendor] init failed\n", stderr);
		return EXIT_FAILURE;
	}

	if(!aclspv_add_extension_from_ctx(&CTX, "SPV_QCOM_image_processing")
			|| !aclspv_add_extension_from_ctx(&CTX, "SPV_QCOM_image_processing2")
			|| !aclspv_add_extension_from_ctx(&CTX, "SPV_QCOM_image_processing3")
			|| !aclspv_add_extension_from_ctx(&CTX, "SPV_QCOM_image_vector_read_write")
			|| !aclspv_add_extension_from_ctx(&CTX, "SPV_NV_shader_image_footprint")
			|| !aclspv_add_extension_from_ctx(&CTX, "SPV_NV_bindless_texture")
			|| !aclspv_add_extension_from_ctx(&CTX, "SPV_INTEL_bindless_images")
			|| !aclspv_add_extension_from_ctx(&CTX, "SPV_INTEL_subgroups")
			|| !aclspv_add_extension_from_ctx(&CTX, "SPV_INTEL_media_block_io")
			|| !aclspv_add_extension_from_ctx(&CTX
				, "SPV_INTEL_device_side_avc_motion_estimation")
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityTextureSampleWeightedQCOM)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityTextureBoxFilterQCOM)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityTextureBlockMatchQCOM)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityTextureBlockMatch2QCOM)
			|| !aclspv_add_capability_from_ctx(&CTX, SPV_QCOM_VECTOR_CAP)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityImageGatherLinearQCOM)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityImageFootprintNV)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityBindlessTextureNV)
			|| !aclspv_add_capability_from_ctx(&CTX, SpvCapabilityBindlessImagesINTEL)
			|| !aclspv_add_capability_from_ctx(&CTX
				, SpvCapabilitySubgroupImageBlockIOINTEL)
			|| !aclspv_add_capability_from_ctx(&CTX
				, SpvCapabilitySubgroupImageMediaBlockIOINTEL)
			|| !aclspv_add_capability_from_ctx(&CTX
				, SpvCapabilitySubgroupAvcMotionEstimationINTEL)) {
		fputs("[img-vendor] vendor declaration failed\n", stderr);
		aclspv_fini_ctx(&CTX);
		return EXIT_FAILURE;
	}

	CTX.m_err = aclspv_ctx_build3(&CTX, files, 2, ARG, 1, 0);

	if(!CTX.m_err)
		CTX.m_err = aclspv_dump_ctx_output(&CTX, &count, &spirv);

	RET = CTX.m_err;
	aclspv_fini_ctx(&CTX);

	printf("aclspv_compile: %d\n", (int)RET);
	printf("output spirv: %p, %u\n", (void*)spirv, count);

	if(RET != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "[img-vendor] compile failed: %d\n", (int)RET);
		free(spirv);
		return EXIT_FAILURE;
	}

	if(!spirv || acltest_spirv_scan(spirv, count, &stats) != 0) {
		fputs("[img-vendor] invalid spir-v output\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		const unsigned c_weighted = acltest_spirv_count_op(
				spirv, count, 4480);
		const unsigned c_box = acltest_spirv_count_op(
				spirv, count, 4481);
		const unsigned c_ssd = acltest_spirv_count_op(
				spirv, count, 4482);
		const unsigned c_sad = acltest_spirv_count_op(
				spirv, count, 4483);
		const unsigned c_wssd = acltest_spirv_count_op(
				spirv, count, 4500);
		const unsigned c_wsad = acltest_spirv_count_op(
				spirv, count, 4501);
		const unsigned c_gssd = acltest_spirv_count_op(
				spirv, count, 4502);
		const unsigned c_gsad = acltest_spirv_count_op(
				spirv, count, 4503);
		const unsigned c_vread = acltest_spirv_count_op(
				spirv, count, 4537);
		const unsigned c_vwrite = acltest_spirv_count_op(
				spirv, count, 4538);
		const unsigned c_gather = acltest_spirv_count_op(
				spirv, count, 4545);
		const unsigned c_foot = acltest_spirv_count_op(
				spirv, count, 5283);
		const unsigned c_himg = acltest_spirv_count_op(
				spirv, count, 6529);
		const unsigned c_hsmp = acltest_spirv_count_op(
				spirv, count, 6530);
		const unsigned c_hsi = acltest_spirv_count_op(
				spirv, count, 6531);
		const unsigned c_addr = acltest_spirv_count_op(
				spirv, count, 5397);
		const unsigned c_nvimg = acltest_spirv_count_op(
				spirv, count, 5391);
		const unsigned c_nvu = acltest_spirv_count_op(
				spirv, count, 5393);
		const unsigned c_nvsi = acltest_spirv_count_op(
				spirv, count, 5395);
		const unsigned c_nvsiu = acltest_spirv_count_op(
				spirv, count, 5396);
		const unsigned c_iblk = acltest_spirv_count_op(
				spirv, count, 5577);
		const unsigned c_iblkw = acltest_spirv_count_op(
				spirv, count, 5578);
		const unsigned c_imedia = acltest_spirv_count_op(
				spirv, count, 5580);
		const unsigned c_imediaw = acltest_spirv_count_op(
				spirv, count, 5581);
		const unsigned c_vme = acltest_spirv_count_op(
				spirv, count, 5699);
		const unsigned c_vmety = acltest_spirv_count_op(
				spirv, count, 5700);

		printf("img-vendor: w=%u box=%u ssd=%u sad=%u wssd=%u wsad=%u "
				"gssd=%u gsad=%u vread=%u vwrite=%u gather=%u foot=%u "
				"himg=%u hsmp=%u hsi=%u addr=%u nvimg=%u nvu=%u "
				"nvsi=%u nvsiu=%u iblk=%u iblkw=%u imedia=%u imediaw=%u "
				"vme=%u vmety=%u\n",
				c_weighted, c_box, c_ssd, c_sad, c_wssd, c_wsad
				, c_gssd, c_gsad, c_vread, c_vwrite, c_gather, c_foot
				, c_himg, c_hsmp, c_hsi, c_addr, c_nvimg, c_nvu
				, c_nvsi, c_nvsiu, c_iblk, c_iblkw, c_imedia, c_imediaw
				, c_vme, c_vmety);

		if(c_weighted != 1 || c_box != 1 || c_ssd != 1 || c_sad != 1
				|| c_wssd != 1 || c_wsad != 1 || c_gssd != 1 || c_gsad != 1
				|| c_vread != 1 || c_vwrite != 1 || c_gather != 1
				|| c_foot != 1 || c_himg != 1 || c_hsmp != 2 || c_hsi != 1
				|| c_addr != 1 || c_nvimg != 1 || c_nvu != 1
				|| c_nvsi != 1 || c_nvsiu != 1 || c_iblk != 1
				|| c_iblkw != 1 || c_imedia != 1 || c_imediaw != 1
				|| c_vme != 1 || c_vmety != 1) {
			fputs("[img-vendor] a vendor image instruction is missing\n", stderr);
			free(spirv);
			return EXIT_FAILURE;
		}
	}

	if(!s_has_capability(spirv, count, (unsigned)SpvCapabilityTextureSampleWeightedQCOM)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityTextureBoxFilterQCOM)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityTextureBlockMatchQCOM)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityTextureBlockMatch2QCOM)
			|| !s_has_capability(spirv, count, 4509)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityImageGatherLinearQCOM)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityImageFootprintNV)
			|| !s_has_capability(spirv, count, (unsigned)SpvCapabilityBindlessImagesINTEL)) {
		fputs("[img-vendor] a vendor capability is missing\n", stderr);
		free(spirv);
		return EXIT_FAILURE;
	}

	{
		FILE* const fp = fopen(ACLTEST_OUT, "wb");

		if(!fp) {
			fprintf(stderr, "[img-vendor] cannot write %s\n", ACLTEST_OUT);
			free(spirv);
			return EXIT_FAILURE;
		}

		fwrite(spirv, sizeof(aclspv_wrd_t), (size_t)count, fp);
		fclose(fp);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
