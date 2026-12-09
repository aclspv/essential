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

/**
 * @file raw-logo.c
 *
 * render `rsc/example/vk/logo.c` once, off screen, and write the pixels to a
 * raw file. there is no window and no swapchain: a single `VK_IMAGE_TYPE_2D`
 * colour target is drawn into through an offscreen render pass, then copied to
 * host-visible memory and dumped as tightly packed `R8G8B8A8_UNORM` bytes.
 *
 *   output: <out>.rgba   (width*height*4 bytes, row-major, top-left first)
 *
 * usage:
 *   raw-logo [out.rgba] [width] [height]
 *
 * the defaults are `logo-512x512.rgba` and 512x512. the shader is compiled at
 * run time from source, exactly as `example/vk-glfw/render-logo.c` does, so
 * both examples share ONE shader file. set `PATH_LOGO_SPV` to also dump the
 * generated SPIR-V.
 */

#include <aclspv.h>

#include <vulkan/vulkan.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ── Vulkan error checking ─────────────────────────────────────────────── */
#define VK_CHECK(call)                                                        \
	do {                                                                      \
		VkResult _r = (call);                                                 \
		if (_r != VK_SUCCESS) {                                               \
			fprintf(stderr, "%s failed: %d\n", #call, (int)_r);               \
			exit(EXIT_FAILURE);                                               \
		}                                                                     \
	} while (0)

/* ── repair the module's ID bound ──────────────────────────────────────── */

/**
 * `aclspv_dump_ctx_output` writes the WORD COUNT into the header's ID-bound
 * field (word 3), but a constant-heavy shader can allocate ids past that
 * count, and `spirv-val` then rejects the module ("Result <id> ... must be
 * less than the ID bound"). the bound is a host-side header value, so we scan
 * the instruction stream for the largest id any instruction names or defines
 * and store one past it. this does not touch any instruction, only the header
 * word the validator reads.
 */
static void s_fix_id_bound(aclspv_wrd_t *words, size_t n) {
	size_t i = 5;              /* first instruction after the 5-word header */
	aclspv_wrd_t c_maxid = 0;

	while (i < n) {
		const aclspv_wrd_t c_wc = (words[i] >> 16) & 0xffffu;
		const aclspv_wrd_t c_op = words[i] & 0xffffu;

		if (c_wc == 0) break;

		/* skip the words that are STRING literals or plain data, where a byte
		 * run can look like a large id. OpName(5)/OpMemberName(6)/
		 * OpString(7)/OpSource(3)/OpSourceExtension(4) carry names; only the
		 * leading id operand is an id. OpEntryPoint(15) and OpExecutionMode
		 * carry a name string after their ids. */
		if (c_op == 5u || c_op == 6u || c_op == 7u) {
			/* 5,6: result id then string; 7: result id then string */
			if (c_wc > 1 && words[i + 1] > c_maxid && words[i + 1] < 0x80000000u)
				c_maxid = words[i + 1];
		} else if (c_op == 3u || c_op == 4u) {
			/* OpSource / OpSourceExtension: no ids worth counting past max */
		} else {
			size_t j;
			for (j = 1; j < c_wc && i + j < n; ++j) {
				if (words[i + j] > c_maxid && words[i + j] < 0x400000u)
					c_maxid = words[i + j];
			}
		}
		i += c_wc;
	}

	words[3] = c_maxid + 1;
}

/* ── compile the shared shader source → SPIR-V words ───────────────────── */
static aclspv_wrd_t *s_compile(size_t *r_words) {
	x_aclspv_ctx ctx;
	aclspv_usrcfg_t cfg;
	const char *argv[] = {
		__ACLSPV_RSC_DIR "/example/vk/logo.c",
		"-I", __ACLSPV_RSC_DIR "/inc",
		"-I", __ACLSPV_BUILD_DIR "/3rdinc"
	};
	aclspv_compile_t ret;
	aclspv_wrd_t *words = NULL;

	memset(&cfg, 0, sizeof(cfg));
	cfg.m_flag0 = ACLSPV_CTX_FLAG0_SYMBOL | ACLSPV_CTX_FLAG0_DUMP_DIAGNOSTICS;
	cfg.m_mdl_addr = SpvAddressingModelLogical;
	cfg.m_mdl_mem = SpvMemoryModelGLSL450;
	cfg.m_ver_spv = aclspv_ver_spv(1, 3);
	cfg.m_layout_default = ACLSPV_LAYOUT_MAX;

	ret = aclspv_init_ctx(&ctx, &cfg);
	if (ret != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "init_ctx failed: %d\n", (int)ret);
		return NULL;
	}

	fputs("compile start\n", stderr);
	/* the source is on disk: `build3` takes no unsaved files. */
	ret = aclspv_ctx_build3(&ctx, NULL, 0, argv, 5, 0);
	if (ret != ACLSPV_COMPILE_OK) {
		fprintf(stderr, "compile failed: %d\n", (int)ret);
		aclspv_fini_ctx(&ctx);
		return NULL;
	} else {
		fputs("compile done with ease\n", stderr);
	}

	{
		aclspv_wrdcount_t count = 0;
		ret = aclspv_dump_ctx_output(&ctx, &count, &words);
		if (ret != ACLSPV_COMPILE_OK) {
			fprintf(stderr, "dump failed: %d\n", (int)ret);
			aclspv_fini_ctx(&ctx);
			return NULL;
		}
		*r_words = (size_t)count;

		/* repair the header's ID bound (see s_fix_id_bound). */
		s_fix_id_bound(words, (size_t)count);

		{
			const char *dump = getenv("PATH_LOGO_SPV");
			if (dump) {
				FILE *f = fopen(dump, "wb");
				if (f) {
					fwrite(words, sizeof(aclspv_wrd_t), count, f);
					fclose(f);
				}
			}
		}
	}

	aclspv_fini_ctx(&ctx);
	return words;
}

/* ── pick a physical device that can run a graphics queue ──────────────── */
static VkPhysicalDevice s_pick_phys(VkInstance instance, uint32_t *r_qf) {
	uint32_t n = 0;
	VkPhysicalDevice *devs;
	uint32_t i;
	VkPhysicalDevice chosen = VK_NULL_HANDLE;

	vkEnumeratePhysicalDevices(instance, &n, NULL);
	if (n == 0) {
		fputs("no physical device\n", stderr);
		return VK_NULL_HANDLE;
	}

	devs = (VkPhysicalDevice *)malloc(sizeof(VkPhysicalDevice) * n);
	VK_CHECK(vkEnumeratePhysicalDevices(instance, &n, devs));

	for (i = 0; i < n; ++i) {
		uint32_t qn = 0;
		VkQueueFamilyProperties *qfs;
		uint32_t j;

		vkGetPhysicalDeviceQueueFamilyProperties(devs[i], &qn, NULL);
		qfs = (VkQueueFamilyProperties *)malloc(sizeof(VkQueueFamilyProperties) * qn);
		vkGetPhysicalDeviceQueueFamilyProperties(devs[i], &qn, qfs);

		for (j = 0; j < qn; ++j) {
			if (qfs[j].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
				chosen = devs[i];
				*r_qf = j;
				break;
			}
		}
		free(qfs);
		if (chosen) break;
	}

	free(devs);
	return chosen;
}



int main(int argc, char **argv) {
	const char *out_path = argc > 1 ? argv[1] : "logo-512x512.rgba";
	uint32_t W = argc > 2 ? (uint32_t)atoi(argv[2]) : 512;
	uint32_t H = argc > 3 ? (uint32_t)atoi(argv[3]) : 512;

	size_t words = 0;
	aclspv_wrd_t *spirv = s_compile(&words);
	if (!spirv) return EXIT_FAILURE;
	if (!W || !H) { fputs("bad size\n", stderr); return EXIT_FAILURE; }
	fputs("compile is done\n", stderr);

	/* ── instance ─────────────────────────────────────────────────────── */
	{
		VkApplicationInfo app = {};
		VkInstanceCreateInfo ci = {};
		VkInstance instance;

		app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
		app.pApplicationName = "aclspv raw-logo";
		app.apiVersion = VK_API_VERSION_1_1;

		ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
		ci.pApplicationInfo = &app;
		VK_CHECK(vkCreateInstance(&ci, NULL, &instance));

		/* ── device ──────────────────────────────────────────────────── */
		{
			uint32_t qf = 0;
			VkPhysicalDevice phys = s_pick_phys(instance, &qf);
			VkDevice device;
			VkQueue queue;

			VkDeviceQueueCreateInfo qci = {};
			VkDeviceCreateInfo dci = {};
			float prio = 1.0f;

			if (!phys) return EXIT_FAILURE;

			qci.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
			qci.queueFamilyIndex = qf;
			qci.queueCount = 1;
			qci.pQueuePriorities = &prio;

			dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
			dci.queueCreateInfoCount = 1;
			dci.pQueueCreateInfos = &qci;

			VK_CHECK(vkCreateDevice(phys, &dci, NULL, &device));
			vkGetDeviceQueue(device, qf, 0, &queue);

			/* ── the colour image, and the render pass that draws on it ─ */
			{
				VkImage image;
				VkDeviceMemory image_mem;
				VkImageView view;
				VkRenderPass rp;
				VkFramebuffer fb;

				VkImageCreateInfo ici = {};
				VkMemoryAllocateInfo mai = {};
				VkMemoryRequirements req;
				uint32_t mem_type;
				VkImageViewCreateInfo vci = {};
				VkAttachmentDescription att = {};
				VkAttachmentReference att_ref = {};
				VkSubpassDescription sp = {};
				VkRenderPassCreateInfo rpci = {};
				VkFramebufferCreateInfo fbci = {};

				ici.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
				ici.imageType = VK_IMAGE_TYPE_2D;
				ici.format = VK_FORMAT_R8G8B8A8_UNORM;
				ici.extent.width = W;
				ici.extent.height = H;
				ici.extent.depth = 1;
				ici.mipLevels = 1;
				ici.arrayLayers = 1;
				ici.samples = VK_SAMPLE_COUNT_1_BIT;
				ici.tiling = VK_IMAGE_TILING_OPTIMAL;
				ici.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
				ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
				VK_CHECK(vkCreateImage(device, &ici, NULL, &image));

				vkGetImageMemoryRequirements(device, image, &req);
				mem_type = 0;
				{
					VkPhysicalDeviceMemoryProperties mp;
					uint32_t k;
					vkGetPhysicalDeviceMemoryProperties(phys, &mp);
					for (k = 0; k < mp.memoryTypeCount; ++k) {
						if (req.memoryTypeBits & (1u << k)) { mem_type = k; break; }
					}
				}
				mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
				mai.allocationSize = req.size;
				mai.memoryTypeIndex = mem_type;
				VK_CHECK(vkAllocateMemory(device, &mai, NULL, &image_mem));
				VK_CHECK(vkBindImageMemory(device, image, image_mem, 0));

				vci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
				vci.image = image;
				vci.viewType = VK_IMAGE_VIEW_TYPE_2D;
				vci.format = ici.format;
				vci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
				vci.subresourceRange.levelCount = 1;
				vci.subresourceRange.layerCount = 1;
				VK_CHECK(vkCreateImageView(device, &vci, NULL, &view));

				att.format = ici.format;
				att.samples = VK_SAMPLE_COUNT_1_BIT;
				att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
				att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
				att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
				att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
				att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
				att.finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;

				att_ref.attachment = 0;
				att_ref.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

				sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
				sp.colorAttachmentCount = 1;
				sp.pColorAttachments = &att_ref;

				rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
				rpci.attachmentCount = 1;
				rpci.pAttachments = &att;
				rpci.subpassCount = 1;
				rpci.pSubpasses = &sp;
				VK_CHECK(vkCreateRenderPass(device, &rpci, NULL, &rp));

				fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
				fbci.renderPass = rp;
				fbci.attachmentCount = 1;
				fbci.pAttachments = &view;
				fbci.width = W;
				fbci.height = H;
				fbci.layers = 1;
				VK_CHECK(vkCreateFramebuffer(device, &fbci, NULL, &fb));

				/* ── pipeline: the full-screen triangle, no vertex buffer ── */
				{
					VkShaderModule vs, fs;
					VkShaderModuleCreateInfo smci = {};
					VkPipelineLayoutCreateInfo plci = {};
					VkPipelineLayout layout;
					VkPipelineVertexInputStateCreateInfo vi = {};
					VkPipelineInputAssemblyStateCreateInfo ia = {};
					VkPipelineRasterizationStateCreateInfo rast = {};
					VkPipelineMultisampleStateCreateInfo ms = {};
					VkPipelineColorBlendAttachmentState cba = {};
					VkPipelineColorBlendStateCreateInfo cb = {};
					VkPipelineViewportStateCreateInfo vp = {};
					VkPipelineDynamicStateCreateInfo dyn = {};
					VkPipelineShaderStageCreateInfo stages[2] = {};
					VkGraphicsPipelineCreateInfo gpci = {};
					VkPipeline pipeline;
					const VkDynamicState ds[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };

					smci.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
					smci.codeSize = words * sizeof(aclspv_wrd_t);
					smci.pCode = spirv;
					VK_CHECK(vkCreateShaderModule(device, &smci, NULL, &vs));
					VK_CHECK(vkCreateShaderModule(device, &smci, NULL, &fs));

					plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
					VK_CHECK(vkCreatePipelineLayout(device, &plci, NULL, &layout));

					ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
					ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
					/* a 3-vertex triangle; the vertex stage reads VertexIndex */
					ia.primitiveRestartEnable = VK_FALSE;

					vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

					rast.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
					rast.polygonMode = VK_POLYGON_MODE_FILL;
					rast.cullMode = VK_CULL_MODE_NONE;
					rast.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
					rast.lineWidth = 1.0f;

					ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
					ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

					cba.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
						VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
					cba.blendEnable = VK_FALSE;

					cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
					cb.attachmentCount = 1;
					cb.pAttachments = &cba;

					vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
					vp.viewportCount = 1;
					vp.scissorCount = 1;

					dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
					dyn.dynamicStateCount = 2;
					dyn.pDynamicStates = ds;

					/* two entry points of ONE module: `vs_main`, `fs_main` */
					stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
					stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
					stages[0].module = vs;
					stages[0].pName = "vs_main";
					stages[1] = stages[0];
					stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
					stages[1].module = fs;
					stages[1].pName = "fs_main";

					gpci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
					gpci.stageCount = 2;
					gpci.pStages = stages;
					gpci.pVertexInputState = &vi;
					gpci.pInputAssemblyState = &ia;
					gpci.pRasterizationState = &rast;
					gpci.pMultisampleState = &ms;
					gpci.pColorBlendState = &cb;
					gpci.pViewportState = &vp;
					gpci.pDynamicState = &dyn;
					gpci.layout = layout;
					gpci.renderPass = rp;
					gpci.subpass = 0;
					VK_CHECK(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &gpci, NULL, &pipeline));

					/* ── record and submit one frame ─────────────────────── */
					{
						VkCommandPoolCreateInfo cpci = {};
						VkCommandPool pool;
						VkCommandBufferAllocateInfo cbai = {};
						VkCommandBuffer cmd;
						VkClearValue clear = {};
						VkRenderPassBeginInfo rpbi = {};
						VkViewport vpv = {};
						VkRect2D sc = {};
						VkCommandBufferBeginInfo cbbi = {};
						VkSubmitInfo sub = {};
						VkFenceCreateInfo fci = {};
						VkFence fence;

						cpci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
						cpci.queueFamilyIndex = qf;
						VK_CHECK(vkCreateCommandPool(device, &cpci, NULL, &pool));

						cbai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
						cbai.commandPool = pool;
						cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
						cbai.commandBufferCount = 1;
						VK_CHECK(vkAllocateCommandBuffers(device, &cbai, &cmd));

						cbbi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
						VK_CHECK(vkBeginCommandBuffer(cmd, &cbbi));

						clear.color.float32[0] = 0.f;
						clear.color.float32[1] = 0.f;
						clear.color.float32[2] = 0.f;
						clear.color.float32[3] = 1.f;

						rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
						rpbi.renderPass = rp;
						rpbi.framebuffer = fb;
						rpbi.renderArea.extent.width = W;
						rpbi.renderArea.extent.height = H;
						rpbi.clearValueCount = 1;
						rpbi.pClearValues = &clear;
						vkCmdBeginRenderPass(cmd, &rpbi, VK_SUBPASS_CONTENTS_INLINE);

						vpv.width = (float)W;
						vpv.height = (float)H;
						vpv.maxDepth = 1.0f;
						vkCmdSetViewport(cmd, 0, 1, &vpv);
						sc.extent.width = W;
						sc.extent.height = H;
						vkCmdSetScissor(cmd, 0, 1, &sc);

						vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
						vkCmdDraw(cmd, 3, 1, 0, 0);

						vkCmdEndRenderPass(cmd);
						VK_CHECK(vkEndCommandBuffer(cmd));

						sub.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
						sub.commandBufferCount = 1;
						sub.pCommandBuffers = &cmd;

						fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
						VK_CHECK(vkCreateFence(device, &fci, NULL, &fence));
						VK_CHECK(vkQueueSubmit(queue, 1, &sub, fence));
						VK_CHECK(vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX));

						/* ── copy the image back and dump it ─────────────── */
						{
							VkBufferCreateInfo bci = {};
							VkBuffer buffer;
							VkMemoryAllocateInfo bmai = {};
							VkMemoryRequirements breq;
							uint32_t bmt = 0;
							VkDeviceSize size = (VkDeviceSize)W * H * 4;
							void *mapped;

							bci.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
							bci.size = size;
							bci.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
							VK_CHECK(vkCreateBuffer(device, &bci, NULL, &buffer));
							vkGetBufferMemoryRequirements(device, buffer, &breq);
							{
								VkPhysicalDeviceMemoryProperties mp;
								uint32_t k;
								vkGetPhysicalDeviceMemoryProperties(phys, &mp);
								for (k = 0; k < mp.memoryTypeCount; ++k) {
									if ((breq.memoryTypeBits & (1u << k)) &&
											(mp.memoryTypes[k].propertyFlags &
											 (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) ==
											(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) {
										bmt = k;
										break;
									}
								}
							}
							bmai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
							bmai.allocationSize = breq.size;
							bmai.memoryTypeIndex = bmt;
							{
								VkDeviceMemory bmem;
								VkBufferImageCopy region = {};
								VkCommandPoolCreateInfo rp2 = {};
								VkCommandPool pool2;
								VkCommandBufferAllocateInfo cb2 = {};
								VkCommandBuffer cmd2;
								VkSubmitInfo s2 = {};
								FILE *fp;

								VK_CHECK(vkAllocateMemory(device, &bmai, NULL, &bmem));
								VK_CHECK(vkBindBufferMemory(device, buffer, bmem, 0));

								rp2.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
								rp2.queueFamilyIndex = qf;
								VK_CHECK(vkCreateCommandPool(device, &rp2, NULL, &pool2));
								cb2.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
								cb2.commandPool = pool2;
								cb2.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
								cb2.commandBufferCount = 1;
								VK_CHECK(vkAllocateCommandBuffers(device, &cb2, &cmd2));

								VK_CHECK(vkBeginCommandBuffer(cmd2, &cbbi));
								region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
								region.imageSubresource.layerCount = 1;
								region.imageExtent.width = W;
								region.imageExtent.height = H;
								region.imageExtent.depth = 1;
								vkCmdCopyImageToBuffer(cmd2, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer, 1, &region);
								VK_CHECK(vkEndCommandBuffer(cmd2));

								/* the render fence was waited on and is reset here again,
								 * then the copy is submitted against it. */
								vkResetFences(device, 1, &fence);
								s2.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
								s2.commandBufferCount = 1;
								s2.pCommandBuffers = &cmd2;
								VK_CHECK(vkQueueSubmit(queue, 1, &s2, fence));
								VK_CHECK(vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX));

								VK_CHECK(vkMapMemory(device, bmem, 0, size, 0, &mapped));

								fp = fopen(out_path, "wb");
								if (!fp) {
									fprintf(stderr, "cannot open %s\n", out_path);
									return EXIT_FAILURE;
								}
								fwrite(mapped, 1, (size_t)size, fp);
								fclose(fp);

								vkUnmapMemory(device, bmem);
								fprintf(stderr, "wrote %s (%ux%u, %llu bytes)\n", out_path, W, H,
										(unsigned long long)size);

								vkDestroyCommandPool(device, pool2, NULL);
								vkFreeMemory(device, bmem, NULL);
							}
							vkDestroyBuffer(device, buffer, NULL);
						}

						vkDestroyFence(device, fence, NULL);
						vkDestroyCommandPool(device, pool, NULL);
					}

					vkDestroyPipeline(device, pipeline, NULL);
					vkDestroyPipelineLayout(device, layout, NULL);
					vkDestroyShaderModule(device, vs, NULL);
					vkDestroyShaderModule(device, fs, NULL);
				}

				vkDestroyFramebuffer(device, fb, NULL);
				vkDestroyRenderPass(device, rp, NULL);
				vkDestroyImageView(device, view, NULL);
				vkFreeMemory(device, image_mem, NULL);
				vkDestroyImage(device, image, NULL);
			}

			vkDestroyDevice(device, NULL);
		}

		vkDestroyInstance(instance, NULL);
	}

	free(spirv);
	return EXIT_SUCCESS;
}
