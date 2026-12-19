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

#include "./cfg.h"

#include <aclctx/err.h>
#include <aclscan/scan.h>

#include <aclattr/wrkgroup.h>
#include <aclattr/execmodel.h>
#include <aclattr/geomode.h>

#include <aclctx/capability.h>
#include <aclctx/extension.h>

#include <aclspv.h>
#include <aclspv/diag.h>
#include <acldiag/loc.h>
#include <aclmem.h>
#include <aclval/spec.h>

#include <aclty/sclr.h>

#include <ae2f/cc/branches/naive.h>
#include <ae2f/cc.h>

#include <aclutil/emitx.h>

#include <string.h>

/** the mesh and ray tracing stages are EXTENSION capabilities: `MeshShadingEXT`
 * is only legal in a module that also declares `SPV_EXT_mesh_shader`, and
 * `RayTracingKHR` in one that declares `SPV_KHR_ray_tracing`.
 *
 * the pair is added IMPLICITLY, together, the way the KHR|EXT group
 * capabilities are: the source named the stage, so the module already
 * depends on the extension. an `EXPLICIT_EXTENSION` / `EXPLICIT_CAPABILITY`
 * context still turns that into a rejection at this cursor.
 *
 * @return 1 on success. */
static aclspv_bool_t s_add_ext_cap(
		const char*		c_ext,
		enum SpvCapability_	c_cap,
		CXCursor		c_cur,
		h_aclspv_ctx_t		h_ctx
		) {
	ae2f_ifezerr(aclctx_add_extension_by_flag_cursor(h_ctx, c_ext, c_cur))
		return 0;

	ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(h_ctx, c_cap, c_cur))
		return 0;

	return 1;
}

/** the stage name a diagnostic spells, so one message serves the stages that
 * share a rule. */
static const char* s_exec_name(enum SpvExecutionModel_ c_model) {
	if(c_model == SpvExecutionModelGLCompute)	return "GLCompute";
	if(c_model == SpvExecutionModelTaskEXT)		return "TaskEXT";
	if(c_model == SpvExecutionModelMeshEXT)		return "MeshEXT";
	if(c_model == SpvExecutionModelRayGenerationKHR)	return "RayGenerationKHR";
	if(c_model == SpvExecutionModelIntersectionKHR)	return "IntersectionKHR";
	if(c_model == SpvExecutionModelAnyHitKHR)	return "AnyHitKHR";
	if(c_model == SpvExecutionModelClosestHitKHR)	return "ClosestHitKHR";
	if(c_model == SpvExecutionModelMissKHR)		return "MissKHR";
	if(c_model == SpvExecutionModelCallableKHR)	return "CallableKHR";

	return "this";
}

typedef struct {
	h_aclspv_ctx_t	m_ctx;
	aclspv_id_t	m_entp;

	/** the entry point's execution model, so a mode resolves the capability
	 * its own annotation implies. */
	aclspv_wrd_t	m_exec;

	/** a LocalSize mode was already declared: the workgroup-size default
	 * below must not emit a second one. */
	aclspv_bool_t	m_flag_localsize;
} s_execmode_t;

static enum CXChildVisitResult s_execmode(CXCursor c, ae2f_unused CXCursor u0, CXClientData h) {
	s_execmode_t* ae2f_restrict p = h;
	CXString attr;

	aclspv_wrd_t	execmode;
	aclspv_wrd_t	num_operands;
	aclspv_wrd_t	buf[3 + 3] = {0, };
	aclspv_bool_t	is_spec[3] = {0, };
	aclspv_bool_t	needs_id = 0;
	const char*	src;
	aclspv_wrd2_t	OP;
	aclspv_wrd2_t	V[3];
	char		F[3];
	aclspv_wrd_t	k;
	aclscan_result_t	R;

	if(c.kind != CXCursor_AnnotateAttr)
		return CXChildVisit_Continue;

	attr = clang_getCursorSpelling(c);

	src = clang_getCString(attr);

	if(!src) goto END;

	/**
	 * the three modes whose whole grammar is one bare integer, as their own
	 * annotations: `aclspv_num_outvtx`, `aclspv_num_invtx`,
	 * `aclspv_hint_vec_ty`. spir-v defines no id form for any of them, so
	 * the operand is a `LiteralInteger` and the instruction is a plain
	 * `OpExecutionMode` — never `OpExecutionModeId`.
	 *
	 * a malformed one already carried its diagnostic out of the scanner;
	 * it is simply not emitted, and the caller's error check stops the
	 * entry point.
	 * */
	{
		static const char TAG_OUTVTX[] = "aclspv_num_outvtx";
		static const char TAG_INVTX[] = "aclspv_num_invtx";
		static const char TAG_VECTY[] = "aclspv_hint_vec_ty";
		const char* const	R_TAG[3] = { TAG_OUTVTX, TAG_INVTX, TAG_VECTY };
		const aclspv_wrd_t	R_LEN[3] = {
			(aclspv_wrd_t)(sizeof(TAG_OUTVTX) - 1u),
			(aclspv_wrd_t)(sizeof(TAG_INVTX) - 1u),
			(aclspv_wrd_t)(sizeof(TAG_VECTY) - 1u)
		};
		const aclspv_wrd_t	R_MODE[3] = {
			(aclspv_wrd_t)SpvExecutionModeOutputVertices,
			(aclspv_wrd_t)SpvExecutionModeInvocations,
			(aclspv_wrd_t)SpvExecutionModeVecTypeHint
		};
		aclspv_wrd_t n;

		for(n = 0; n < (aclspv_wrd_t)3; ++n) {
			aclspv_wrd_t v = 0;

			if(aclscan_tag_u32_at(p->m_ctx, c, src
						, (aclspv_wrd_t)strlen(src)
						, R_TAG[n], R_LEN[n], &v) != ACLSCAN_OK)
				continue;

			/** OpExecutionMode %entp <mode> <literal> */
			ae2f_ifezerr(p->m_ctx->m_count.m_execmode = aclutil_emitx_4(
						&p->m_ctx->m_section.m_execmode
						, p->m_ctx->m_count.m_execmode
						, SpvOpExecutionMode
						, p->m_entp
						, R_MODE[n]
						, v))
				goto ERR;

			goto END;
		}
	}

	R = aclscan_tag_u64_marked_n_at(p->m_ctx, c, src, (aclspv_wrd_t)strlen(src)
				, "aclspv_execmode0"
				, (aclspv_wrd_t)(sizeof("aclspv_execmode0") - 1u)
				, &OP, V, F, (aclspv_wrd_t)0);
	if(R == ACLSCAN_OK) num_operands = 0;

	if(R == ACLSCAN_NOMATCH) {
		R = aclscan_tag_u64_marked_n_at(p->m_ctx, c, src, (aclspv_wrd_t)strlen(src)
				, "aclspv_execmode1"
				, (aclspv_wrd_t)(sizeof("aclspv_execmode1") - 1u)
				, &OP, V, F, (aclspv_wrd_t)1);
		if(R == ACLSCAN_OK) num_operands = 1;
	}

	if(R == ACLSCAN_NOMATCH) {
		R = aclscan_tag_u64_marked_n_at(p->m_ctx, c, src, (aclspv_wrd_t)strlen(src)
				, "aclspv_execmode2"
				, (aclspv_wrd_t)(sizeof("aclspv_execmode2") - 1u)
				, &OP, V, F, (aclspv_wrd_t)2);
		if(R == ACLSCAN_OK) num_operands = 2;
	}

	if(R == ACLSCAN_NOMATCH) {
		R = aclscan_tag_u64_marked_n_at(p->m_ctx, c, src, (aclspv_wrd_t)strlen(src)
				, "aclspv_execmode3"
				, (aclspv_wrd_t)(sizeof("aclspv_execmode3") - 1u)
				, &OP, V, F, (aclspv_wrd_t)3);
		if(R == ACLSCAN_OK) num_operands = 3;
	}

	if(R != ACLSCAN_OK)
		goto END;

	execmode = (aclspv_wrd_t)OP;

	for(k = 0; k < num_operands; ++k) {
		buf[3 + k] = (aclspv_wrd_t)V[k];
		is_spec[k] = F[k] == '&';
	}

	if(execmode == (aclspv_wrd_t)SpvExecutionModeLocalSize)
		p->m_flag_localsize = 1;

	{
		aclspv_wrd_t i;
		for(i = num_operands; i --> 0; )
			needs_id |= is_spec[i];
	}

	/** LocalSize with id operands is LocalSizeId. */
	if(needs_id && execmode == (aclspv_wrd_t)SpvExecutionModeLocalSize)
		execmode = (aclspv_wrd_t)SpvExecutionModeLocalSizeId;

	/**
	 * the topology modes state the capability they need, the same way the
	 * integer annotations do: `Triangles`(22) selects `Geometry` for a
	 * geometry stage and `Tessellation` for an evaluation stage, and the two
	 * adjacency inputs are geometry-only.
	 *
	 * the attribute is re-visited here rather than the stage block above so a
	 * mode states what it needs regardless of where it is written.
	 * */
	{
		const enum SpvCapability_ cap = aclattr_geomode_cap_for(
				execmode, p->m_exec);

		if(cap) {
			ae2f_ifezerr(aclctx_add_capability_by_flag_cursor(
						p->m_ctx, cap, c))
				goto ERR;
		}
	}

	buf[0] = needs_id ? SpvOpExecutionModeId : SpvOpExecutionMode;
	buf[0] = aclspv_opcode_to_wrd(buf[0], 2 + num_operands);
	buf[1] = p->m_entp;
	buf[2] = execmode;

	ae2f_ifnezerr(needs_id && p->m_ctx->m_usrcfg.m_ver_spv < aclspv_ver_spv(1, 2)) {
		/** a configuration diagnostic: the detail goes to the record and
		 * only the status stops this entry point. */
		if(p->m_ctx->m_diag)
			(void)acldiag_push_cursor(
					p->m_ctx->m_diag
					, c
					, ACLSPV_DIAG_CLASS_CONFIG
					, ACLSPV_DIAG_SEVERITY_ERR
					, ACLSPV_DIAG_CODE_NOIMPL_V_WRKGROUP_SIZE
					, (aclspv_diagelm_idx_t)0xFFFFFFFFu
					, "execution mode id is for spirv 1.2"
					, (aclspv_wrd_t)(sizeof("execution mode id is for spirv 1.2") - 1u));
		_aclctx_err(p->m_ctx, ACLSPV_COMPILE_CONFIG);
		goto ERR;
	}

	if(needs_id) {
		aclspv_wrd_t i;

		for(i = num_operands; i --> 0; ) {
			if(is_spec[i]) {
				aclval_spec_t nd = aclval_get_spec(p->m_ctx, buf[3 + i]);
				ae2f_ifezerr(nd.m_val) goto ERR;
				if(nd.m_val) {								
					ae2f_ifezerr_strict(aclty_is_sclr_int((aclty_default_t) nd.m_ty)) {
						acldiag_reject_cursor(p->m_ctx, c, ACLSPV_DIAG_CODE_WORKGROUP_SIZE_NO_INT, "a WorkgroupSize specialization constant must be an integer scalar", (aclspv_wrd_t)(sizeof("a WorkgroupSize specialization constant must be an integer scalar") - 1u));
						goto ERR;
					}
					buf[3 + i]	= nd.m_val;		
				} else {
					ae2f_ifezerr(buf[3 + i] = aclval_cfg_spec_i32(
								buf[3 + i], 1, p->m_ctx)) {
						goto ERR;
					}								
				}
			} ae2f_ifezerr(buf[3 + i] = aclutil_mk_constant_val_id(		
						buf[3 + i]
						, p->m_ctx)) {
				goto ERR;
			}
		}
	}

	{
		aclspv_wrd_t off_execmode;
		aclspv_wrd_t* ae2f_restrict p_ex;

		ae2f_ifezerr(p->m_ctx->m_count.m_execmode = aclutil_emit_wrd(
				&p->m_ctx->m_section.m_execmode
				, (off_execmode = p->m_ctx->m_count.m_execmode) + 2 + num_operands
				, 0
				)) goto ERR;

		p_ex = p->m_ctx->m_section.m_execmode.m_p;
		aclmemcpy(&p_ex[off_execmode], &buf[0]
				, (3 + num_operands) * (aclspv_wrd_t)sizeof(aclspv_wrd_t));
	}

END:
	clang_disposeString(attr);
	return CXChildVisit_Continue;

ERR:
	if(!p->m_ctx->m_err)
		_aclctx_err(p->m_ctx, ACLSPV_COMPILE_UNHANDLED);
	clang_disposeString(attr);
	return CXChildVisit_Break;
}

aclsym_entp_t aclemit_fndecl_entp_cfg_vk(CXCursor h_parent, h_aclspv_ctx_t CTX) {
	CXString		NAME;
	struct	aclattr_wrkgroup_prm	XYZ;
	enum SpvExecutionModel_	EXEC_MODEL;
	struct aclattr_execmodel_t EMODEL;
	aclsym_entp_t		THIS_ENTRY_POINT;
	aclspv_wrdcount_t	POS = CTX->m_count.m_entp;
	aclspv_bool_t		c_localsize = 0;

	aclmemzero(&THIS_ENTRY_POINT, sizeof(THIS_ENTRY_POINT));

	/** the entry point name is the symbol name, like every other function:
	 * C and `extern "C"` stay unmangled, C++ carries its Itanium name. */
	(void)aclsym_cursor_name(h_parent, &NAME);

	{
		CXString SPELL = clang_getCursorSpelling(h_parent);
		const char* c_spell = clang_getCString(SPELL);
		const char* c_name = clang_getCString(NAME);

		if(c_spell && c_name && strcmp(c_spell, c_name)) {
			warn_prefix(i);
			warn_call((void), fprintf(stderr
						, "entry point `%s` is emitted as `%s`; use extern \"C\" for a stable name\n"
						, c_spell, c_name));
		}

		clang_disposeString(SPELL);
	}

	aclctx_err_check(CTX) return THIS_ENTRY_POINT;

	EMODEL.m_ctx = CTX;
	EMODEL.m_model = SpvExecutionModelMax;
	clang_visitChildren(h_parent, s_attr_execmodel, &EMODEL);
	EXEC_MODEL = EMODEL.m_model;

	if(EXEC_MODEL == SpvExecutionModelMax)
		EXEC_MODEL = SpvExecutionModelGLCompute;	/** fallback */

	/**
	 * the geometry and tessellation stages.
	 *
	 * each one has its own capability, and each one must state the modes the
	 * stage cannot run without: spir-v rejects a module that leaves them out,
	 * so the module is refused here with a diagnostic that names the missing
	 * annotation instead of letting spirv-val report it later.
	 *
	 * the modes are read before the entry point's id exists, so the rule is
	 * checked and the failure carries a source cursor.
	 * */
	if(EXEC_MODEL == SpvExecutionModelGeometry
			|| EXEC_MODEL == SpvExecutionModelTessellationControl
			|| EXEC_MODEL == SpvExecutionModelTessellationEvaluation) {
		struct aclattr_geomode_t GM;

		/** the stage is handed in so an integer mode resolves its own
		 * capability from the annotation that states it. */
		aclattr_geomode2(h_parent, &GM, CTX, (aclspv_wrd_t)EXEC_MODEL);

		if(GM.m_flag_malformed || aclspv_compile_is_abort(CTX->m_err))
			goto LBL_ABRT;

		if(EXEC_MODEL == SpvExecutionModelGeometry) {
			if(!aclattr_geomode_has_input_topology(&GM)) {
				acldiag_reject_cursor_point(CTX, h_parent
						, ACLSPV_DIAG_CODE_GEOMETRY_MODE_MISSING
						, "a geometry entry point must name its input topology"
						, (aclspv_wrd_t)(sizeof(
								"a geometry entry point must name its input topology") - 1u));
				goto LBL_ABRT;
			}

			if(!aclattr_geomode_has_output_topology(&GM)) {
				acldiag_reject_cursor_point(CTX, h_parent
						, ACLSPV_DIAG_CODE_GEOMETRY_MODE_MISSING
						, "a geometry entry point must name its output topology"
						, (aclspv_wrd_t)(sizeof(
								"a geometry entry point must name its output topology") - 1u));
				goto LBL_ABRT;
			}

			if(!GM.m_flag_out_vertices) {
				acldiag_reject_cursor_point(CTX, h_parent
						, ACLSPV_DIAG_CODE_GEOMETRY_OUT_VTX_INVAL
						, "a geometry entry point must declare _OutVertices(n)"
						, (aclspv_wrd_t)(sizeof(
								"a geometry entry point must declare _OutVertices(n)") - 1u));
				goto LBL_ABRT;
			}
		}

		if(EXEC_MODEL == SpvExecutionModelTessellationEvaluation) {
			if(!aclattr_geomode_has_primitive(&GM)) {
				acldiag_reject_cursor_point(CTX, h_parent
						, ACLSPV_DIAG_CODE_TESS_MODE_MISSING
						, "a tessellation evaluation entry point must name its primitive"
						, (aclspv_wrd_t)(sizeof(
								"a tessellation evaluation entry point must name its primitive") - 1u));
				goto LBL_ABRT;
			}

			if(!aclattr_geomode_has_spacing(&GM)) {
				acldiag_reject_cursor_point(CTX, h_parent
						, ACLSPV_DIAG_CODE_TESS_MODE_MISSING
						, "a tessellation evaluation entry point must name its spacing"
						, (aclspv_wrd_t)(sizeof(
								"a tessellation evaluation entry point must name its spacing") - 1u));
				goto LBL_ABRT;
			}
		}

		/** a control stage states the patch size, and spir-v wants it to be
		 * the workgroup size as well: one invocation per patch vertex. */
		if(EXEC_MODEL == SpvExecutionModelTessellationControl
				&& !GM.m_flag_out_vertices) {
			acldiag_reject_cursor_point(CTX, h_parent
					, ACLSPV_DIAG_CODE_TESS_PATCH_SIZE_INVAL
					, "a tessellation control entry point must declare _OutVertices(n)"
					, (aclspv_wrd_t)(sizeof(
							"a tessellation control entry point must declare _OutVertices(n)") - 1u));
			goto LBL_ABRT;
		}

		if(aclspv_compile_is_abort(CTX->m_err))
			goto LBL_ABRT;

	}

	/**
	 * the mesh stages (`TaskEXT`, `MeshEXT`).
	 *
	 * both are gated by one EXTENSION capability, so the module carries both
	 * `SPV_EXT_mesh_shader` and `MeshShadingEXT`. like GLCompute, each one
	 * must state a workgroup size; that rule is checked below with the
	 * GLCompute one, since the shape is the same.
	 * */
	if(EXEC_MODEL == SpvExecutionModelTaskEXT
			|| EXEC_MODEL == SpvExecutionModelMeshEXT) {
		/** `SPV_EXT_mesh_shader` is a SPIR-V 1.4 extension: the validator
		 * refuses it under any lower version, so the module is refused
		 * here rather than emitted invalid. */
		ae2f_ifnezerr_strict(CTX->m_usrcfg.m_ver_spv < aclspv_ver_spv(1, 4)) {
			if(CTX->m_diag)
				(void)acldiag_push_cursor(
						CTX->m_diag
						, h_parent
						, ACLSPV_DIAG_CLASS_CONFIG
						, ACLSPV_DIAG_SEVERITY_ERR
						, ACLSPV_DIAG_CODE_NOIMPL_V_MESH_EXEC
						, (aclspv_diagelm_idx_t)0xFFFFFFFFu
						, "the mesh stages are for spirv 1.4 or later"
						, (aclspv_wrd_t)(sizeof("the mesh stages are for spirv 1.4 or later") - 1u));
			_aclctx_err(CTX, ACLSPV_COMPILE_CONFIG);
			goto LBL_ABRT;
		}

		if(!s_add_ext_cap("SPV_EXT_mesh_shader"
					, SpvCapabilityMeshShadingEXT, h_parent, CTX))
			goto LBL_ABRT;

		/** the mesh stage is not lowered yet: its output topology, the
		 * `OutputVertices(n)` count and `OutputPrimitivesEXT(n)` are not
		 * emitted, and a module without them is one the validator refuses.
		 * so the stage is refused here rather than emitted invalid. */
		if(EXEC_MODEL == SpvExecutionModelMeshEXT) {
			acldiag_reject_cursor_point(CTX, h_parent
					, ACLSPV_DIAG_CODE_NOIMPL_MESH_EXT
					, "the MeshEXT stage is not lowered yet"
					, (aclspv_wrd_t)(sizeof(
						"the MeshEXT stage is not lowered yet") - 1u));
			goto LBL_ABRT;
		}
	}

	/**
	 * the ray tracing stages (`RayGenerationKHR`, `IntersectionKHR`,
	 * `AnyHitKHR`, `ClosestHitKHR`, `MissKHR`, `CallableKHR`).
	 *
	 * all of them are gated by one EXTENSION capability: `RayTracingKHR` is
	 * only legal in a module that also declares `SPV_KHR_ray_tracing`. the
	 * extension is written against SPIR-V 1.0, so there is no version bound.
	 *
	 * the ray generation, intersection and any-hit stages are lowered; the
	 * others need their own interface (callable data, the payload writers)
	 * which is not emitted yet, so they are refused rather than emitted as a
	 * module the validator refuses. */
	if(EXEC_MODEL == SpvExecutionModelRayGenerationKHR
			|| EXEC_MODEL == SpvExecutionModelIntersectionKHR
			|| EXEC_MODEL == SpvExecutionModelAnyHitKHR
			|| EXEC_MODEL == SpvExecutionModelClosestHitKHR
			|| EXEC_MODEL == SpvExecutionModelMissKHR
			|| EXEC_MODEL == SpvExecutionModelCallableKHR) {
		if(!s_add_ext_cap("SPV_KHR_ray_tracing"
					, SpvCapabilityRayTracingKHR, h_parent, CTX))
			goto LBL_ABRT;

		if(EXEC_MODEL != SpvExecutionModelRayGenerationKHR
				&& EXEC_MODEL != SpvExecutionModelIntersectionKHR
				&& EXEC_MODEL != SpvExecutionModelAnyHitKHR) {
			acldiag_reject_cursor_point(CTX, h_parent
					, ACLSPV_DIAG_CODE_NOIMPL_RAY_STAGE
					, "this ray tracing stage is not lowered yet"
					, (aclspv_wrd_t)(sizeof(
						"this ray tracing stage is not lowered yet") - 1u));
			goto LBL_ABRT;
		}
	}

	if(EXEC_MODEL == SpvExecutionModelGLCompute || EXEC_MODEL == SpvExecutionModelKernel
			|| EXEC_MODEL == SpvExecutionModelTaskEXT
			|| EXEC_MODEL == SpvExecutionModelMeshEXT) {
		XYZ.m_0  = 0;
		XYZ.m_1  = 0;
		XYZ.m_2  = 0;
		XYZ.m_ctx = CTX;
		XYZ.m_flag_specid  = 0;
		clang_visitChildren(h_parent, aclattr_wrkgroup, &XYZ);

#define	S_GETSPECID(K_idx)										\
		if(XYZ.m_flag_specid & (1 << K_idx)) {						\
			aclval_spec_t nd = aclval_get_spec(CTX, XYZ.m_##K_idx);	\
			if(nd.m_val) {								\
				ae2f_ifezerr_strict(aclty_is_sclr_int(nd.m_ty)) {	\
					acldiag_reject_cursor_point(CTX, h_parent, ACLSPV_DIAG_CODE_WORKGROUP_SIZE_NO_INT, "a WorkgroupSize specialization constant must be an integer scalar", (aclspv_wrd_t)(sizeof("a WorkgroupSize specialization constant must be an integer scalar") - 1u));	\
					goto LBL_ABRT;						\
				}								\
				XYZ.m_##K_idx	= nd.m_val;					\
			} else {								\
				ae2f_ifezerr(XYZ.m_##K_idx = aclval_cfg_spec_i32(	\
							XYZ.m_##K_idx, 1, CTX)) {		\
					goto LBL_ABRT;						\
				}								\
			}									\
		} else ae2f_ifezerr(XYZ.m_##K_idx = aclutil_mk_constant_val_id(					\
					(aclspv_wrd2_t)XYZ.m_##K_idx					\
					, CTX)) {						\
			goto LBL_ABRT;								\
		}

		if(XYZ.m_flag_specid) {
			ae2f_ifnezerr(CTX->m_usrcfg.m_ver_spv < aclspv_ver_spv(1, 2)) {
				if(CTX->m_diag)
					(void)acldiag_push_cursor(
							CTX->m_diag
							, h_parent
							, ACLSPV_DIAG_CLASS_CONFIG
							, ACLSPV_DIAG_SEVERITY_ERR
							, ACLSPV_DIAG_CODE_NOIMPL_V_WRKGROUP_SIZE
							, (aclspv_diagelm_idx_t)0xFFFFFFFFu
							, "workgroup size id is for spirv 1.2"
							, (aclspv_wrd_t)(sizeof("workgroup size id is for spirv 1.2") - 1u));
				_aclctx_err(CTX, ACLSPV_COMPILE_CONFIG);
				goto LBL_ABRT;
			}

			S_GETSPECID(0);
			S_GETSPECID(1);
			S_GETSPECID(2);
		}
#undef	S_GETSPECID
	}

	THIS_ENTRY_POINT.m_id	= aclctx_newid(CTX);

	{
		s_execmode_t ex;
		ex.m_ctx = CTX;
		ex.m_entp = THIS_ENTRY_POINT.m_id;
		ex.m_exec = (aclspv_wrd_t)EXEC_MODEL;
		ex.m_flag_localsize = 0;
		clang_visitChildren(h_parent, s_execmode, &ex);
		c_localsize = ex.m_flag_localsize;
		aclctx_err_check(CTX)
			goto LBL_ABRT;
	}

#if	1
	/** OpEntryPoint */

	unless((CTX->m_count.m_entp = emit_opcode(
					&CTX->m_section.m_entp
					, CTX->m_count.m_entp
					, SpvOpEntryPoint, 0)))
		goto LBL_ABRT;
	unless((CTX->m_count.m_entp = aclutil_emit_wrd(
					&CTX->m_section.m_entp
					, CTX->m_count.m_entp
					, (uint_least32_t) (EXEC_MODEL))))
		goto LBL_ABRT;
	unless((CTX->m_count.m_entp = aclutil_emit_wrd(
					&CTX->m_section.m_entp
					, CTX->m_count.m_entp
					, THIS_ENTRY_POINT.m_id)))
		goto LBL_ABRT;
	unless((CTX->m_count.m_entp = aclutil_emit_str(
					&CTX->m_section.m_entp
					, CTX->m_count.m_entp
					, NAME.data)))
		goto LBL_ABRT;

	set_oprnd_count_for_opcode(
			aclutil_get_wrd_of_vec(&CTX->m_section.m_entp)[POS]
			, CTX->m_count.m_entp - POS - 1
			);

#if	1
	ae2f_ifezerr(aclspv_cfg_symbol(NAME.data, (aclspv_wrd_t)strlen(NAME.data), THIS_ENTRY_POINT.m_id, CTX))
		goto LBL_ABRT;
#endif

#endif

	/** OpExecMode: GLCompute and the mesh stages must name their workgroup
	 * size; Kernel may omit it, and then nothing is emitted. an execmode
	 * LocalSize already emitted above wins and is not duplicated. */
	if((EXEC_MODEL == SpvExecutionModelGLCompute
				|| EXEC_MODEL == SpvExecutionModelKernel
				|| EXEC_MODEL == SpvExecutionModelTaskEXT
				|| EXEC_MODEL == SpvExecutionModelMeshEXT)
			&& !c_localsize) {
		const aclspv_bool_t c_has_wrkgroup = (aclspv_bool_t)(
				XYZ.m_flag_specid
				|| XYZ.m_0 || XYZ.m_1 || XYZ.m_2);

		if(!c_has_wrkgroup) {
			if(EXEC_MODEL == SpvExecutionModelGLCompute
					|| EXEC_MODEL == SpvExecutionModelTaskEXT
					|| EXEC_MODEL == SpvExecutionModelMeshEXT) {
				char MSG[128];
				static const char FIXTEXT[] =
					"__attribute__((annotate(\"aclspv_wrkgroup_size(1,1,1)\")))\n";
				aclspv_diag_edit_seed_t EDIT;

				(void)strcpy(MSG, "a ");
				(void)strcat(MSG, s_exec_name(EXEC_MODEL));
				(void)strcat(MSG, " entry point must declare a workgroup size");

				if(acldiag_edit_insert_cursor(h_parent, FIXTEXT
							, (aclspv_wrd_t)(sizeof(FIXTEXT) - 1u), &EDIT)) {
					acldiag_reject_cursor_point(CTX, h_parent
							, ACLSPV_DIAG_CODE_WORKGROUP_SIZE_MISSING
							, MSG, (aclspv_wrd_t)strlen(MSG));
				} else {
					(void)acldiag_reject_cursor_fix(CTX, h_parent
							, ACLSPV_DIAG_CODE_WORKGROUP_SIZE_MISSING
							, MSG, (aclspv_wrd_t)strlen(MSG)
							, ACLSPV_DIAG_FIX_INSERT_ANNOTATION
							, &EDIT, 1);
				}

				goto LBL_ABRT;
			}
		} else {
			ae2f_expected_but_else(CTX->m_count.m_execmode = aclutil_emitx_6(
						&CTX->m_section.m_execmode
						, CTX->m_count.m_execmode
						, XYZ.m_flag_specid ? SpvOpExecutionModeId : SpvOpExecutionMode
						, THIS_ENTRY_POINT.m_id
						, XYZ.m_flag_specid
							? SpvExecutionModeLocalSizeId
							: SpvExecutionModeLocalSize
						, XYZ.m_0, XYZ.m_1, XYZ.m_2
						)) goto LBL_ABRT;
		}
	}

LBL_ABRT:
	clang_disposeString(NAME);
	return THIS_ENTRY_POINT;
}
