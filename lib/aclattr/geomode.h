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

/** @file geomode.h
 *
 * which geometry / tessellation execution modes an entry point declares.
 *
 * a topology is an `aclspv_execmode0` marker, and `aclspv/geomode.h` only
 * gives each one a name. the three modes that carry a `LiteralInteger` are
 * annotations of their own — `aclspv_num_outvtx`, `aclspv_num_invtx`,
 * `aclspv_hint_vec_ty` — because their grammar is one bare integer.
 *
 * this collects all of them so the stage rules can be checked BEFORE the
 * entry point's id exists.
 *
 * `Triangles` (22) is the one number two stages share: for a geometry stage it
 * is an input topology, for a tessellation evaluation stage it is the
 * primitive. the collector keeps it in its own flag and every group test takes
 * the stage, so the same source annotation answers differently per stage.
 * */

#ifndef	aclattr_geomode_h
#define	aclattr_geomode_h

#include <aclspv.h>
#include <aclscan/scan.h>
#include <aclctx/capability.h>

#include <ae2f/cc.h>

#include <string.h>

/** every execution mode this collects. */
enum aclattr_geomode_ {
	ACLATTR_GEOMODE_NONE = 0,

	/** geometry input topology */
	ACLATTR_GEOMODE_INPUT_POINTS,
	ACLATTR_GEOMODE_INPUT_LINES,
	ACLATTR_GEOMODE_INPUT_LINES_ADJ,
	ACLATTR_GEOMODE_INPUT_TRIANGLES_ADJ,

	/** geometry output topology */
	ACLATTR_GEOMODE_OUTPUT_POINTS,
	ACLATTR_GEOMODE_OUTPUT_LINE_STRIP,
	ACLATTR_GEOMODE_OUTPUT_TRIANGLE_STRIP,

	/** tessellation evaluation primitive other than Triangles */
	ACLATTR_GEOMODE_QUADS,
	ACLATTR_GEOMODE_ISOLINES,

	/** tessellation evaluation spacing */
	ACLATTR_GEOMODE_SPACING_EQUAL,
	ACLATTR_GEOMODE_SPACING_FRACTIONAL_EVEN,
	ACLATTR_GEOMODE_SPACING_FRACTIONAL_ODD,

	/** the corner order, and the point output, of an evaluation stage */
	ACLATTR_GEOMODE_VERTEX_ORDER_CW,
	ACLATTR_GEOMODE_VERTEX_ORDER_CCW,
	ACLATTR_GEOMODE_POINT_MODE,

	/** `VecTypeHint` is the same kind of integer operand, kept apart because
	 * no stage rule asks about it. */
	ACLATTR_GEOMODE_VEC_TYPE_HINT
};

/** what an entry point declares. */
struct aclattr_geomode_t {
	h_aclspv_ctx_t	m_ctx;

	/** one `enum aclattr_geomode_` per mode the source names, in the order
	 * it named them. */
	aclspv_wrd_t	m_mode[8];
	aclspv_wrd_t	m_num;

	/** `Triangles`(22), which is a geometry INPUT topology and a
	 * tessellation PRIMITIVE at once. */
	aclspv_bool_t	m_flag_triangles;

	/** one of the three integer annotations broke its one-operand grammar.
	 * the diagnostic is already recorded; the entry point is refused. */
	aclspv_bool_t	m_flag_malformed;

	/** the stage the modes belong to, so an integer mode can resolve the
	 * capability it needs. set from the entry point's execution model. */
	aclspv_wrd_t	m_exec;

	/** the operand `aclspv_num_outvtx(n)` carries. the mode takes a
	 * `LiteralInteger` and spir-v defines no id form of it, so the operand
	 * is always a literal and there is no spec-constant flag. */
	aclspv_wrd_t	m_out_vertices;
	aclspv_bool_t	m_flag_out_vertices;

	/** the operand `aclspv_num_invtx(n)` carries, likewise a literal. */
	aclspv_wrd_t	m_invocations;
	aclspv_bool_t	m_flag_invocations;

	/** the operand `aclspv_hint_vec_ty(n)` carries, likewise a literal. */
	aclspv_wrd_t	m_hint_vec_ty;
	aclspv_bool_t	m_flag_hint_vec_ty;
};

/** true when `c_mode` is one of the geometry input topologies. */
ae2f_inline_f static aclspv_bool_t aclattr_geomode_is_input_topology(aclspv_wrd_t c_mode) {
	return (aclspv_bool_t)(c_mode >= ACLATTR_GEOMODE_INPUT_POINTS
			&& c_mode <= ACLATTR_GEOMODE_INPUT_TRIANGLES_ADJ);
}

/** true when `c_mode` is one of the geometry output topologies. */
ae2f_inline_f static aclspv_bool_t aclattr_geomode_is_output_topology(aclspv_wrd_t c_mode) {
	return (aclspv_bool_t)(c_mode >= ACLATTR_GEOMODE_OUTPUT_POINTS
			&& c_mode <= ACLATTR_GEOMODE_OUTPUT_TRIANGLE_STRIP);
}

/** true when `c_mode` is a tessellation spacing. */
ae2f_inline_f static aclspv_bool_t aclattr_geomode_is_spacing(aclspv_wrd_t c_mode) {
	return (aclspv_bool_t)(c_mode >= ACLATTR_GEOMODE_SPACING_EQUAL
			&& c_mode <= ACLATTR_GEOMODE_SPACING_FRACTIONAL_ODD);
}

/** does the entry point name a geometry input topology? */
ae2f_inline_f static aclspv_bool_t aclattr_geomode_has_input_topology(
		const struct aclattr_geomode_t* ae2f_restrict rd) {
	aclspv_wrd_t i;

	if(rd->m_flag_triangles)
		return 1;

	for(i = rd->m_num; i --> 0; ) {
		if(aclattr_geomode_is_input_topology(rd->m_mode[i]))
			return 1;
	}

	return 0;
}

/** does the entry point name a geometry output topology? */
ae2f_inline_f static aclspv_bool_t aclattr_geomode_has_output_topology(
		const struct aclattr_geomode_t* ae2f_restrict rd) {
	aclspv_wrd_t i;

	for(i = rd->m_num; i --> 0; ) {
		if(aclattr_geomode_is_output_topology(rd->m_mode[i]))
			return 1;
	}

	return 0;
}

/** does the entry point name a tessellation primitive? */
ae2f_inline_f static aclspv_bool_t aclattr_geomode_has_primitive(
		const struct aclattr_geomode_t* ae2f_restrict rd) {
	aclspv_wrd_t i;

	if(rd->m_flag_triangles)
		return 1;

	for(i = rd->m_num; i --> 0; ) {
		if(rd->m_mode[i] == ACLATTR_GEOMODE_QUADS
				|| rd->m_mode[i] == ACLATTR_GEOMODE_ISOLINES)
			return 1;
	}

	return 0;
}

/** does the entry point name a tessellation spacing? */
ae2f_inline_f static aclspv_bool_t aclattr_geomode_has_spacing(
		const struct aclattr_geomode_t* ae2f_restrict rd) {
	aclspv_wrd_t i;

	for(i = rd->m_num; i --> 0; ) {
		if(aclattr_geomode_is_spacing(rd->m_mode[i]))
			return 1;
	}

	return 0;
}

/** the `enum aclattr_geomode_` a `SpvExecutionMode_` number stands for, or
 * `ACLATTR_GEOMODE_NONE` when this collector does not track it. */
ae2f_inline_f static aclspv_wrd_t aclattr_geomode_of(aclspv_wrd_t c_exec) {
	switch(c_exec) {
		case SpvExecutionModeInputPoints:		return ACLATTR_GEOMODE_INPUT_POINTS;
		case SpvExecutionModeInputLines:		return ACLATTR_GEOMODE_INPUT_LINES;
		case SpvExecutionModeInputLinesAdjacency:	return ACLATTR_GEOMODE_INPUT_LINES_ADJ;
		case SpvExecutionModeInputTrianglesAdjacency:	return ACLATTR_GEOMODE_INPUT_TRIANGLES_ADJ;
		case SpvExecutionModeOutputPoints:		return ACLATTR_GEOMODE_OUTPUT_POINTS;
		case SpvExecutionModeOutputLineStrip:		return ACLATTR_GEOMODE_OUTPUT_LINE_STRIP;
		case SpvExecutionModeOutputTriangleStrip:	return ACLATTR_GEOMODE_OUTPUT_TRIANGLE_STRIP;
		case SpvExecutionModeQuads:			return ACLATTR_GEOMODE_QUADS;
		case SpvExecutionModeIsolines:			return ACLATTR_GEOMODE_ISOLINES;
		case SpvExecutionModeSpacingEqual:		return ACLATTR_GEOMODE_SPACING_EQUAL;
		case SpvExecutionModeSpacingFractionalEven:	return ACLATTR_GEOMODE_SPACING_FRACTIONAL_EVEN;
		case SpvExecutionModeSpacingFractionalOdd:	return ACLATTR_GEOMODE_SPACING_FRACTIONAL_ODD;
		case SpvExecutionModeVertexOrderCw:		return ACLATTR_GEOMODE_VERTEX_ORDER_CW;
		case SpvExecutionModeVertexOrderCcw:		return ACLATTR_GEOMODE_VERTEX_ORDER_CCW;
		case SpvExecutionModePointMode:			return ACLATTR_GEOMODE_POINT_MODE;
		case SpvExecutionModeVecTypeHint:		return ACLATTR_GEOMODE_VEC_TYPE_HINT;
		default:					return ACLATTR_GEOMODE_NONE;
	}
}

/** the capability an integer execution mode needs, resolved against the
 * stage that states it.
 *
 * spir-v lists one capability SET per execution mode, and the set is a
 * disjunction: `OutputVertices` names `Geometry`, `Tessellation`,
 * `MeshShadingNV` and `MeshShadingEXT`, and a module states only the one its
 * execution model selects. so the mode alone cannot decide it — the stage
 * does, and that is why this runs at the annotation's own cursor instead of
 * as a fixed per-tag table.
 *
 * `LocalSizeHint` and `VecTypeHint` are the Kernel lane's, which this VP
 * (Vulkan) lane does not emit, so they resolve to no capability here.
 * */
ae2f_inline_f static enum SpvCapability_ aclattr_geomode_cap_for(
		aclspv_wrd_t		c_mode,
		aclspv_wrd_t		c_exec
		) {
	switch(c_mode) {
		/** `OutputVertices` names four capabilities and the stage selects
		 * one. */
		case SpvExecutionModeOutputVertices:
			switch(c_exec) {
				case SpvExecutionModelGeometry:
					return SpvCapabilityGeometry;
				case SpvExecutionModelTessellationControl:
				case SpvExecutionModelTessellationEvaluation:
					return SpvCapabilityTessellation;
				case SpvExecutionModelMeshEXT:
					return SpvCapabilityMeshShadingEXT;
				case SpvExecutionModelMeshNV:
					return SpvCapabilityMeshShadingNV;
				default:
					return (enum SpvCapability_)0;
			}

		/** `Triangles` is a geometry INPUT topology and a tessellation
		 * PRIMITIVE at once: the stage picks the capability. */
		case SpvExecutionModeTriangles:
			return c_exec == SpvExecutionModelGeometry
				? SpvCapabilityGeometry
				: SpvCapabilityTessellation;

		/** the adjacency inputs and the line/triangle outputs are the
		 * geometry stage's alone. */
		case SpvExecutionModeInputPoints:
		case SpvExecutionModeInputLines:
		case SpvExecutionModeInputLinesAdjacency:
		case SpvExecutionModeInputTrianglesAdjacency:
		case SpvExecutionModeInvocations:
		case SpvExecutionModeOutputLineStrip:
			return SpvCapabilityGeometry;

		/** `OutputPoints` is shared with the mesh stages. */
		case SpvExecutionModeOutputPoints:
			switch(c_exec) {
				case SpvExecutionModelMeshEXT:
					return SpvCapabilityMeshShadingEXT;
				case SpvExecutionModelMeshNV:
					return SpvCapabilityMeshShadingNV;
				default:
					return SpvCapabilityGeometry;
			}

		/** the tessellation domain and its spacing/order/point flags. */
		case SpvExecutionModeSpacingEqual:
		case SpvExecutionModeSpacingFractionalEven:
		case SpvExecutionModeSpacingFractionalOdd:
		case SpvExecutionModeVertexOrderCw:
		case SpvExecutionModeVertexOrderCcw:
		case SpvExecutionModePointMode:
		case SpvExecutionModeQuads:
		case SpvExecutionModeIsolines:
			return SpvCapabilityTessellation;

		default:
			/** no capability, or one this lane does not state */
			return (enum SpvCapability_)0;
	}
}

static enum CXChildVisitResult s_aclattr_geomode(
		CXCursor			c_cur,
		ae2f_unused CXCursor		c_par,
		CXClientData			rdwr
		) {
	struct aclattr_geomode_t* ae2f_restrict R = rdwr;
	CXString	ATTR;
	const char*	src;
	aclspv_wrd2_t	V[3];
	char		F[3];
	aclspv_wrd_t	k;
	aclspv_wrd_t	mode;

	if(c_cur.kind != CXCursor_AnnotateAttr)
		return CXChildVisit_Continue;

	ATTR = clang_getCursorSpelling(c_cur);
	src = clang_getCString(ATTR);

	if(!src) {
		clang_disposeString(ATTR);
		return CXChildVisit_Continue;
	}

	/**
	 * the three modes a `LiteralInteger` alone spells.
	 *
	 * they are scanned FIRST and by their own tags: their grammar is one bare
	 * integer, so a sigil is a malformed annotation rather than a mode this
	 * collector quietly ignores. spir-v defines no id form for any of them
	 * (`OutputVertices`, `Invocations` and `VecTypeHint` take a
	 * `LiteralInteger`; only `LocalSize`, `LocalSizeHint` and
	 * `SubgroupsPerWorkgroup` have an `…Id` companion mode), which is why the
	 * operand carries no `#` and no `&`.
	 * */
	{
		/** C90 wants a static initializer, and an address of a member is not
		 * one, so the three are read one at a time. */
		aclspv_bool_t	c_any = 0;
		aclspv_wrd_t	n;

		for(n = 0; n < (aclspv_wrd_t)3; ++n) {
			const char*		tag;
			aclspv_wrd_t		taglen;
			aclspv_wrd_t		v = 0;
			aclscan_result_t	R2;

			switch(n) {
				case 0:
					tag = "aclspv_num_outvtx";
					taglen = (aclspv_wrd_t)(sizeof("aclspv_num_outvtx") - 1u);
					break;
				case 1:
					tag = "aclspv_num_invtx";
					taglen = (aclspv_wrd_t)(sizeof("aclspv_num_invtx") - 1u);
					break;
				default:
					tag = "aclspv_hint_vec_ty";
					taglen = (aclspv_wrd_t)(sizeof("aclspv_hint_vec_ty") - 1u);
					break;
			}

			R2 = aclscan_tag_u32_at(R->m_ctx, c_cur, src
					, (aclspv_wrd_t)strlen(src)
					, tag, taglen, &v);

			if(R2 == ACLSCAN_OK) {
				/** the annotation states the mode, so it also states the
				 * capability the mode needs: the stage selects which one
				 * out of the mode's capability set. */
				{
					const enum SpvCapability_ cap = aclattr_geomode_cap_for(
							n == (aclspv_wrd_t)0
								? (aclspv_wrd_t)SpvExecutionModeOutputVertices
								: n == (aclspv_wrd_t)1
									? (aclspv_wrd_t)SpvExecutionModeInvocations
									: (aclspv_wrd_t)SpvExecutionModeVecTypeHint
							, R->m_exec);

					if(cap && !aclctx_add_capability_by_flag_cursor(
								R->m_ctx, cap, c_cur)) {
						R->m_flag_malformed = 1;
						break;
					}
				}

				if(n == (aclspv_wrd_t)0) {
					R->m_out_vertices	= v;
					R->m_flag_out_vertices	= 1;
				} else if(n == (aclspv_wrd_t)1) {
					R->m_invocations	= v;
					R->m_flag_invocations	= 1;
				} else {
					R->m_hint_vec_ty	= v;
					R->m_flag_hint_vec_ty	= 1;
				}

				c_any = 1;
				break;
			}

			/** a sigil, or more than one operand: the scanner already
			 * recorded the diagnostic and its removal fix. */
			if(R2 == ACLSCAN_MALFORMED) {
				R->m_flag_malformed = 1;
				break;
			}
		}

		if(c_any || R->m_flag_malformed) {
			clang_disposeString(ATTR);
			return CXChildVisit_Continue;
		}
	}

	/** the four spellings `s_execmode` reads; a mode's operand count is the
	 * tag's own. */
	for(k = 0; k <= (aclspv_wrd_t)3; ++k) {
		static const char* const TAG[4] = {
			"aclspv_execmode0",
			"aclspv_execmode1",
			"aclspv_execmode2",
			"aclspv_execmode3"
		};
		static const aclspv_wrd_t TAGLEN[4] = {
			(aclspv_wrd_t)(sizeof("aclspv_execmode0") - 1u),
			(aclspv_wrd_t)(sizeof("aclspv_execmode1") - 1u),
			(aclspv_wrd_t)(sizeof("aclspv_execmode2") - 1u),
			(aclspv_wrd_t)(sizeof("aclspv_execmode3") - 1u)
		};
		aclspv_wrd2_t OP;

		if(aclscan_tag_u64_marked_n_at(R->m_ctx, c_cur, src
					, (aclspv_wrd_t)strlen(src)
					, TAG[k], TAGLEN[k]
					, &OP, V, F, k) != ACLSCAN_OK)
			continue;

		/** the one number two stages share */
		if((aclspv_wrd_t)OP == (aclspv_wrd_t)SpvExecutionModeTriangles) {
			R->m_flag_triangles = 1;
			break;
		}

		mode = aclattr_geomode_of((aclspv_wrd_t)OP);

		if(mode == ACLATTR_GEOMODE_NONE)
			break;

		if(R->m_num < (aclspv_wrd_t)(sizeof(R->m_mode) / sizeof(R->m_mode[0])))
			R->m_mode[R->m_num++] = mode;

		break;
	}

	clang_disposeString(ATTR);
	return CXChildVisit_Continue;
}

/** collect every geometry / tessellation mode `c_fn` declares. */
ae2f_inline_f static void aclattr_geomode2(
		CXCursor			c_fn,
		struct aclattr_geomode_t*	rdwr,
		const h_aclspv_ctx_t		h_ctx,
		aclspv_wrd_t			c_exec
		) {
	memset(rdwr, 0, sizeof(*rdwr));
	rdwr->m_ctx = h_ctx;
	rdwr->m_exec = c_exec;
	clang_visitChildren(c_fn, s_aclattr_geomode, rdwr);
}

/** collect, with no stage: an integer mode then resolves no capability. */
ae2f_inline_f static void aclattr_geomode(
		CXCursor			c_fn,
		struct aclattr_geomode_t*	rdwr,
		const h_aclspv_ctx_t		h_ctx
		) {
	aclattr_geomode2(c_fn, rdwr, h_ctx, (aclspv_wrd_t)0);
}

#endif
