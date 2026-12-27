/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/geometry_cache.h"
#include "game/game_globals.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/xbox/rasterizer_xbox_environment.h"
#include "rasterizer/xbox/rasterizer_xbox_lights.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_models.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_structure.h"
#include "render/render_submit.h"
#include "scenario/scenario.h"
#include "shaders/old_shader_definitions.h"
#include "shaders/old_shaders.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_setup.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <math.h>
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_environment.cpp"

enum
{
	RASTERIZER_MAXIMUM_COMBINER_STAGES = 8
};

enum
{
	VSH_CONSTANTS__TEXSCALE_OFFSET = -84,
	VSH_CONSTANTS__TEXSCALE_COUNT = 3
};

/* the vertex shader of the lightmaps, by its index in the table of the ones that are written in assembly */
enum
{
	_vertex_shader_lightmap_environment = 131
};

enum
{
	MAXIMUM_ANISOTROPY = 4,
	MAXIMUM_BELOW_FOG_PLANE_WARNINGS = 20
};

/* rasterizer_debug_options.debug_view */
enum
{
	_debug_view_diffuse_maps = 1
};

/* ---------- prototypes */

static void environment_bump_begin_pass(void);
static bool environment_bump_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data);
static bool environment_bump_begin_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part);
static bool get_the_fucking_shader(long material_index, long *shader_index, long *shader_index_new);
static void environment_bump_end_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part);
static void environment_bump_end_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data);
static void environment_bump_end_pass(void);
static void environment_draw_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part, long index_count, word const *indices, long shader_index);
static void environment_texaccum_begin_pass(void);
static bool environment_texaccum_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data);
static bool environment_texaccum_begin_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part);
static void environment_debug_view_begin_pass(void);
static bool environment_debug_view_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data);
static bool environment_debug_view_begin_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part);
static void environment_dpndnt_setup_begin_pass(void);
static bool environment_dpndnt_setup_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data);
static bool environment_dpndnt_setup_begin_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part);
static void environment_dpndnt_light_begin_pass(void);
static bool environment_dpndnt_light_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data);
static bool environment_dpndnt_light_begin_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part);
static void environment_dpndnt_light_end_pass(void);
static void environment_env_dprs_begin_pass(void);
static bool environment_env_dprs_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data);
static bool environment_env_dprs_begin_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part);
static void environment_emissive_begin_pass(void);
static bool environment_emissive_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data);
static bool environment_emissive_begin_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part);
static void environment_fog_begin_pass(void);
static bool environment_fog_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data);
static void environment_dof_prepare_begin_pass(void);
static bool environment_dof_prepare_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data);
static bool environment_transparent_begin_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part);

/* ---------- code */

void environment_dpndnt_setup_shader(void)
{
	bool light_frustum = !light_type_is_spherical(global_rasterizer_state.light.type);
	bool light_projected = light_frustum;
	bool use_shadows = !TEST_FLAG(global_rasterizer_state.light.definition->flags, _light_no_shadow_bit);
	bool stencil_enabled = stencilshadow_control.shadow && use_shadows;
	bool clear_target = false;

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_EQUAL);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, stencil_enabled);
	rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
	rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
	rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
	rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
	rasterizer_submit_renderstate(D3DRS_STENCILREF, 128);
	rasterizer_submit_renderstate(D3DRS_STENCILMASK, 255);
	rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0);
	rasterizer_set_target(_rasterizer_target_diffuse_accumulate, 0, true);

	if (clear_target)
	{
		rasterizer_clear(FLAG(_rasterizer_clear_target_bit), 0, 0.0f, 0);
	}

	rasterizer_set_target_as_texture(0, _rasterizer_target_bump_accumulate, 0);
	rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);
	rasterizer_set_texture_direct(1, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
	rasterizer_set_texture_stage_usage(1, _texture_stage_usage_target_trilinear);
	rasterizer_set_texture_direct(2, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
	rasterizer_set_texture_stage_usage(2, _texture_stage_usage_target_trilinear);

	if (!light_projected)
	{
		rasterizer_set_texture_direct(3, global_rasterizer_data->distance_attenuation.index, global_rasterizer_state.light.definition->falloff.falloff_function, 0.0f);
		rasterizer_set_texture_stage_usage(3, _texture_stage_usage_target_border);
	}

	{
		long diffuse_contrast_power_table[] =
		{
			PS_REGISTER_R0,
			PS_REGISTER_R0 | PS_CHANNEL_ALPHA,
			PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT,
			PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA
		};
		long specular_contrast_power_table[] =
		{
			PS_REGISTER_ONE,
			PS_REGISTER_R0,
			PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT,
			PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA
		};
		long stage_3_specular_inputs[] =
		{
			PS_REGISTER_T1,
			PS_REGISTER_ONE,
			PS_REGISTER_T1,
			PS_REGISTER_T1,
			PS_REGISTER_T1,
			PS_REGISTER_T1,
			PS_REGISTER_T1,
			PS_REGISTER_T1,
			PS_REGISTER_T1,
			PS_REGISTER_T1,
			PS_REGISTER_T1,
			PS_REGISTER_T1
		};
		long stage_4_specular_inputs[] =
		{
			PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
			PS_REGISTER_ONE,
			PS_REGISTER_ONE,
			PS_REGISTER_T1,
			PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
			PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
			PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
			PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
			PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
			PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
			PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
			PS_REGISTER_T1 | PS_CHANNEL_ALPHA
		};
		long stage_5_specular_inputs[] =
		{
			PS_REGISTER_T2,
			PS_REGISTER_ONE,
			PS_REGISTER_ONE,
			PS_REGISTER_ONE,
			PS_REGISTER_ONE,
			PS_REGISTER_T1,
			PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
			PS_REGISTER_T2,
			PS_REGISTER_T2,
			PS_REGISTER_T2,
			PS_REGISTER_T2,
			PS_REGISTER_T2
		};
		long final_specular_inputs[] =
		{
			PS_REGISTER_ONE,
			PS_REGISTER_ONE,
			PS_REGISTER_ONE,
			PS_REGISTER_ONE,
			PS_REGISTER_ONE,
			PS_REGISTER_ONE,
			PS_REGISTER_ONE,
			PS_REGISTER_ONE,
			PS_REGISTER_T1,
			PS_REGISTER_T1 | PS_CHANNEL_ALPHA,
			PS_REGISTER_T2,
			PS_REGISTER_T2 | PS_CHANNEL_ALPHA
		};
		long mask_input[] =
		{
			PS_REGISTER_R1,
			PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA
		};
		long diffuse_falloff_index = global_rasterizer_state.light.definition->falloff.diffuse_contrast;
		long specular_falloff_index = global_rasterizer_state.light.definition->falloff.specular_contrast;
		long specular_power = 0;
		long mask_level = 0;
		real alpha_scale = 1.0f;
		long combiner_index = 0;
		bool use_pad3 = rasterizer_debug_options.pad3 > 0;

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP, light_projected ? PS_TEXTUREMODES_PASSTHRU : PS_TEXTUREMODES_PROJECT3D);

		pixel_shader.definition.PSRGBInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL);
		pixel_shader.definition.PSRGBOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		combiner_index++;

		pixel_shader.definition.PSRGBInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_HALFBIAS_NEGATE);
		pixel_shader.definition.PSRGBOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		pixel_shader.definition.PSAlphaInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_BLUE, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_CHANNEL_BLUE, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V0, PS_COMBINEROUTPUT_SHIFTLEFT_2);
		combiner_index++;

		pixel_shader.definition.PSRGBInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_V0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T1, PS_COMBINEROUTPUT_SHIFTLEFT_1);
		pixel_shader.definition.PSAlphaInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_BLUE, PS_REGISTER_T0 | PS_CHANNEL_BLUE, light_projected ? PS_REGISTER_T3 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA : PS_REGISTER_T3 | PS_CHANNEL_ALPHA, stencilshadow_control.light_n_dot_e_mask ? PS_REGISTER_V0 | PS_CHANNEL_ALPHA : PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_DISCARD, 0);
		combiner_index++;

		pixel_shader.definition.PSConstant0[combiner_index] = D3DCOLOR_ARGB(0, 0, 255, 0);
		pixel_shader.definition.PSConstant1[combiner_index] = D3DCOLOR_ARGB(0, 0, 0, 255);
		pixel_shader.definition.PSRGBInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_C1, PS_REGISTER_V0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSRGBOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_V1, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSAlphaInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_BLUE, PS_REGISTER_R1 | PS_INPUTMAPPING_EXPAND_NEGATE | PS_CHANNEL_BLUE, PS_REGISTER_T1 | PS_CHANNEL_BLUE, stage_3_specular_inputs[specular_power]);
		pixel_shader.definition.PSAlphaOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_T1, PS_REGISTER_DISCARD, 0);
		combiner_index++;

		pixel_shader.definition.PSConstant0[combiner_index] = real_alpha_intensity_to_pixel32(alpha_scale, 0.25f);
		pixel_shader.definition.PSRGBInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_V1, specular_contrast_power_table[specular_falloff_index], PS_REGISTER_T1 | PS_CHANNEL_ALPHA, stage_4_specular_inputs[specular_power]);
		pixel_shader.definition.PSRGBOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_V1, PS_REGISTER_T2, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSAlphaInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_BLUE, PS_REGISTER_R0 | PS_CHANNEL_BLUE, PS_REGISTER_C0 | PS_INPUTMAPPING_SIGNED_NEGATE | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSAlphaOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTLEFT_2);
		combiner_index++;

		pixel_shader.definition.PSRGBInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_V0, diffuse_contrast_power_table[diffuse_falloff_index], PS_REGISTER_C0, mask_input[mask_level]);
		pixel_shader.definition.PSRGBOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V0, 0);

		if (use_pad3)
		{
			pixel_shader.definition.PSConstant0[combiner_index] = D3DCOLOR_ARGB(255, 255, 0, 0);
			pixel_shader.definition.PSConstant1[combiner_index] = D3DCOLOR_ARGB(165, 0, 0, 0);
			pixel_shader.definition.PSAlphaInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_BLUE, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_C1 | PS_INPUTMAPPING_SIGNED_NEGATE | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSAlphaOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T1, PS_COMBINEROUTPUT_SHIFTLEFT_1);
		}
		else
		{
			pixel_shader.definition.PSConstant0[combiner_index] = D3DCOLOR_ARGB(0, 255, 0, 0);
			pixel_shader.definition.PSAlphaInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_BLUE, stage_5_specular_inputs[specular_power], PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
		}

		combiner_index++;

		if (use_pad3)
		{
			pixel_shader.definition.PSAlphaInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
			combiner_index++;

			pixel_shader.definition.PSAlphaInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
			combiner_index++;

			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_V1, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_V0);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T3 | PS_CHANNEL_BLUE, 0);
		}
		else
		{
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_V1, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_V0);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, final_specular_inputs[specular_power], PS_REGISTER_T3 | PS_CHANNEL_BLUE, 0);
		}

		match_assert(THIS_FILE, 872, combiner_index>0 && combiner_index<=RASTERIZER_MAXIMUM_COMBINER_STAGES);
		pixel_shader.definition.PSCombinerCount = combiner_index | (PS_COMBINERCOUNT_UNIQUE_C0 << 8) | (PS_COMBINERCOUNT_UNIQUE_C1 << 8);
		rasterizer_submit_pixel_shader(&pixel_shader);
	}
}

void environment_dpndnt_light_shader(void)
{
	bool light_frustum = !light_type_is_spherical(global_rasterizer_state.light.type);
	bool bloom_on = global_rasterizer_state.light.definition->color.bloom_lower_bound > 0.0f
		|| global_rasterizer_state.light.definition->color.bloom_upper_bound > 0.0f
		|| stencilshadow_control.bloom_lights_always_bloom;
	bool plasma = false;
	bool use_shadows = !TEST_FLAG(global_rasterizer_state.light.definition->flags, _light_no_shadow_bit);
	bool stencil_enabled = stencilshadow_control.shadow && use_shadows;
	bool animated_gel = TEST_FLAG(global_rasterizer_state.light.definition->flags, _light_animated_gel_bit);

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, bloom_on ? D3DCOLORWRITEENABLE_ALL : D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_EQUAL);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, stencil_enabled);
	rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
	rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
	rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
	rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
	rasterizer_submit_renderstate(D3DRS_STENCILREF, 128);
	rasterizer_submit_renderstate(D3DRS_STENCILMASK, 255);
	rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0);
	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	rasterizer_set_target_as_texture(0, _rasterizer_target_texture_accumulate, 0);
	rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);
	rasterizer_set_target_as_texture(1, _rasterizer_target_diffuse_accumulate, 0);
	rasterizer_set_texture_stage_usage(1, _texture_stage_usage_target_point);
	rasterizer_submit_texture_stage_state(1, D3DTSS_ALPHAKILL, D3DTALPHAKILL_ENABLE);
	rasterizer_set_texture(3, light_frustum ? _bitmap_type_2d : _bitmap_type_cube_map, _bitmap_usage_multiplicative, stencilshadow_control.light_gel ? global_rasterizer_state.light.definition->gel.map.index : NONE, 0, 0.0f);
	rasterizer_set_texture_stage_usage(3, light_frustum ? _texture_stage_usage_border : _texture_stage_usage_target_trilinear);

	if (plasma)
	{
		rasterizer_set_texture(2, _bitmap_type_cube_map, _bitmap_usage_multiplicative, global_rasterizer_data->test[0].index, 3, 0.0f);
		rasterizer_set_texture_stage_usage(2, _texture_stage_usage_target_trilinear);
		rasterizer_set_texture(3, _bitmap_type_cube_map, _bitmap_usage_multiplicative, global_rasterizer_data->test[0].index, 3, 0.0f);
		rasterizer_set_texture_stage_usage(3, _texture_stage_usage_target_trilinear);
	}

	{
		long specular_mask_registers[] =
		{
			PS_REGISTER_ZERO,
			PS_REGISTER_ONE,
			PS_REGISTER_T3 | PS_CHANNEL_ALPHA,
			PS_REGISTER_T3
		};
		long overbrighten_table[] =
		{
			PS_COMBINEROUTPUT_IDENTITY,
			PS_COMBINEROUTPUT_SHIFTLEFT_1,
			PS_COMBINEROUTPUT_SHIFTLEFT_2
		};
		long specular_mask_mode = global_rasterizer_state.light.definition->gel.specular_mask;
		long overbrighten_output = global_rasterizer_state.light.overbrighten_scale;
		long bloom_texture_sources[] =
		{
			PS_REGISTER_ONE,
			PS_REGISTER_T2 | PS_CHANNEL_BLUE,
			PS_REGISTER_T0 | PS_CHANNEL_ALPHA,
			PS_REGISTER_ZERO
		};
		long bloom_fresnel_modes[] =
		{
			PS_REGISTER_ONE,
			PS_REGISTER_R1,
			PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT,
			PS_REGISTER_ZERO
		};
		long specular_mask_sources[] =
		{
			PS_REGISTER_ZERO,
			PS_REGISTER_ONE,
			PS_REGISTER_T3 | PS_CHANNEL_ALPHA,
			PS_REGISTER_ONE
		};
		real bloom_texture_response = PIN(stencilshadow_control.bloom_diffuse_texture_response, 0.0f, 4.0f);
		long bloom_output_scale = PS_COMBINEROUTPUT_IDENTITY;
		long bloom_diff_tex = bloom_texture_sources[PIN(stencilshadow_control.bloom_diffuse_texture_mode, 0, 3)];
		long bloom_diff_fresnel = bloom_fresnel_modes[PIN(stencilshadow_control.bloom_diffuse_fresnel_mode, 0, 3)];
		long bloom_spec_tex = bloom_texture_sources[PIN(stencilshadow_control.bloom_specular_texture_mode, 0, 3)];
		long bloom_spec_fresnel = bloom_fresnel_modes[PIN(stencilshadow_control.bloom_specular_fresnel_mode, 0, 3)];
		long bloom_gel_mask = specular_mask_sources[global_rasterizer_state.light.definition->gel.specular_mask];
		long combiner_index = 0;

		if (bloom_texture_response <= 1.0f)
		{
			bloom_output_scale = PS_COMBINEROUTPUT_IDENTITY;
		}
		else if (bloom_texture_response <= 2.0f)
		{
			bloom_texture_response *= 0.5f;
			bloom_output_scale = PS_COMBINEROUTPUT_SHIFTLEFT_1;
		}
		else
		{
			bloom_texture_response *= 0.25f;
			bloom_output_scale = PS_COMBINEROUTPUT_SHIFTLEFT_2;
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, plasma ? PS_TEXTUREMODES_CUBEMAP : PS_TEXTUREMODES_NONE, light_frustum ? PS_TEXTUREMODES_PROJECT2D : PS_TEXTUREMODES_CUBEMAP);

		if (plasma)
		{
			pixel_shader.definition.PSAlphaInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_BLUE, PS_REGISTER_ONE, PS_REGISTER_T3 | PS_INPUTMAPPING_HALFBIAS_NEGATE | PS_CHANNEL_BLUE, PS_REGISTER_ONE);
			pixel_shader.definition.PSAlphaOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSRGBInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T2 | PS_INPUTMAPPING_HALFBIAS_NEGATE | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
			pixel_shader.definition.PSRGBOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			combiner_index++;

			pixel_shader.definition.PSAlphaInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_BLUE, PS_REGISTER_R0 | PS_CHANNEL_BLUE);
			pixel_shader.definition.PSAlphaOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTLEFT_2 | PS_COMBINEROUTPUT_AB_CD_MUX);
			combiner_index++;

			pixel_shader.definition.PSConstant0[combiner_index] = D3DCOLOR_ARGB(0, 128, 255, 255);
			pixel_shader.definition.PSConstant1[combiner_index] = D3DCOLOR_ARGB(0, 0, 0, 48);
			pixel_shader.definition.PSRGBInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0, PS_REGISTER_ONE, PS_REGISTER_C1);
			pixel_shader.definition.PSRGBOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T3, 0);
			pixel_shader.definition.PSAlphaInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T3, PS_COMBINEROUTPUT_SHIFTLEFT_1);
			combiner_index++;

			if (specular_mask_mode == 1)
			{
				specular_mask_mode = 2;
			}
		}

		pixel_shader.definition.PSConstant0[combiner_index] = D3DCOLOR_ARGB(0, 0, 255, 0);
		pixel_shader.definition.PSConstant1[combiner_index] = D3DCOLOR_ARGB(0, 255, 0, 0);
		pixel_shader.definition.PSRGBInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_T1, PS_REGISTER_C0, PS_REGISTER_T1, PS_REGISTER_C1);
		pixel_shader.definition.PSRGBOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		pixel_shader.definition.PSAlphaInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_BLUE, PS_REGISTER_ONE, PS_REGISTER_T1 | PS_CHANNEL_BLUE, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSAlphaOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_DISCARD, 0);
		combiner_index++;

		pixel_shader.definition.PSConstant0[combiner_index] = real_rgb_color_to_pixel32(&global_rasterizer_state.light.constants.diffuse_color);
		pixel_shader.definition.PSRGBInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_T3);
		pixel_shader.definition.PSRGBOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSAlphaInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_BLUE, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_BLUE);
		pixel_shader.definition.PSAlphaOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, 0);
		combiner_index++;

		pixel_shader.definition.PSRGBInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_V1);
		pixel_shader.definition.PSRGBOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V1, 0);
		combiner_index++;

		if (bloom_on)
		{
			pixel_shader.definition.PSConstant0[combiner_index] = real_alpha_to_pixel32(bloom_texture_response);
			pixel_shader.definition.PSRGBInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, bloom_output_scale | PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			pixel_shader.definition.PSAlphaInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_BLUE, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_V1 | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSAlphaOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_V1, PS_REGISTER_DISCARD, 0);
			combiner_index++;

			pixel_shader.definition.PSRGBInputs[combiner_index] = PS_COMBINERINPUTS(bloom_diff_fresnel, bloom_gel_mask, bloom_spec_fresnel, bloom_gel_mask);
			pixel_shader.definition.PSRGBOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_R0, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSAlphaInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA, bloom_diff_tex, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, bloom_spec_tex);
			pixel_shader.definition.PSAlphaOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_V1, PS_REGISTER_DISCARD, 0);
			combiner_index++;
		}

		pixel_shader.definition.PSRGBInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_V1, specular_mask_registers[specular_mask_mode]);
		pixel_shader.definition.PSRGBOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, overbrighten_table[overbrighten_output]);
		pixel_shader.definition.PSAlphaInputs[combiner_index] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_T2 | PS_CHANNEL_BLUE, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_BLUE);
		pixel_shader.definition.PSAlphaOutputs[combiner_index] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, 0);
		combiner_index++;

		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_R1);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, bloom_on ? PS_REGISTER_R1 | PS_CHANNEL_ALPHA : PS_REGISTER_ZERO, 0);

		match_assert(THIS_FILE, 1185, combiner_index<=RASTERIZER_MAXIMUM_COMBINER_STAGES);
		pixel_shader.definition.PSCombinerCount = combiner_index | (PS_COMBINERCOUNT_UNIQUE_C0 << 8) | (PS_COMBINERCOUNT_UNIQUE_C1 << 8) | (PS_COMBINERCOUNT_MUX_MSB << 8);
		rasterizer_submit_pixel_shader(&pixel_shader);

		if (plasma)
		{
			global_d3d_device->SetVertexData4f(7, global_plasma_matrix[0].i, global_plasma_matrix[0].j, global_plasma_matrix[0].k, 0.0f);
			global_d3d_device->SetVertexData4f(8, global_plasma_matrix[1].i, global_plasma_matrix[1].j, global_plasma_matrix[1].k, 0.0f);
			global_d3d_device->SetVertexData4f(9, global_plasma_matrix[2].i, global_plasma_matrix[2].j, global_plasma_matrix[2].k, 0.0f);
		}

		if (animated_gel)
		{
			real time = render_globals.frame_index / 30.0f;
			real x_offset = time / global_rasterizer_state.light.definition->gel_u_animation_period;
			real y_offset = time / global_rasterizer_state.light.definition->gel_v_animation_period;

			global_d3d_device->SetVertexData2f(9, fmod(x_offset, 1.0f), fmod(y_offset, 1.0f));
		}
		else
		{
			IDirect3DDevice8_SetVertexData2f(global_d3d_device, 9, 0.0f, 0.0f);
		}
	}
}

/* immediate: the triangles are not the ones of the geometry, and the lightmap comes first */
void environment_lightmap_shader(bool immediate)
{
	long lightmap_rgb = immediate ? PS_REGISTER_T3 : PS_REGISTER_T0;
	long lightmap_alpha = immediate ? PS_REGISTER_T3 | PS_CHANNEL_ALPHA : PS_REGISTER_T0 | PS_CHANNEL_ALPHA;

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, immediate ? PS_TEXTUREMODES_PROJECT2D : PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(7, 0);
	pixel_shader.definition.PSConstant0[0] = D3DCOLOR_ARGB(0, 85, 85, 85);
	pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
	pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
	pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
	pixel_shader.definition.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_R1, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
	pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, 0);
	pixel_shader.definition.PSRGBInputs[3] = PS_COMBINERINPUTS(immediate ? PS_REGISTER_T0 : PS_REGISTER_V0, PS_REGISTER_R1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
	pixel_shader.definition.PSRGBInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_T2, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSRGBOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
	pixel_shader.definition.PSRGBInputs[5] = PS_COMBINERINPUTS(immediate ? PS_REGISTER_T0 : PS_REGISTER_V0, PS_REGISTER_R1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSRGBOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
	pixel_shader.definition.PSAlphaInputs[5] = PS_COMBINERINPUTS(lightmap_alpha, PS_REGISTER_T2 | PS_CHANNEL_BLUE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSAlphaOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
	pixel_shader.definition.PSRGBInputs[6] = PS_COMBINERINPUTS(lightmap_rgb, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSRGBOutputs[6] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);

	switch (stencilshadow_control.lightmap_control)
	{
	case 1:
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T2);
		break;
	case 2:
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0 | PS_CHANNEL_ALPHA);
		break;
	case 3:
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, lightmap_rgb);
		break;
	case 5:
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, immediate ? PS_REGISTER_T0 : PS_REGISTER_V0);
		break;
	case 6:
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R1);
		break;
	default:
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		break;
	}

	pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);

	rasterizer_set_target_as_texture(1, _rasterizer_target_bump_accumulate, 0);
	rasterizer_set_texture_stage_usage(1, _texture_stage_usage_target_point);
	rasterizer_set_texture_direct(2, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
	rasterizer_set_texture_stage_usage(2, _texture_stage_usage_target_trilinear);
	rasterizer_set_target_as_texture(immediate ? 3 : 0, _rasterizer_target_texture_accumulate, 0);
	rasterizer_set_texture_stage_usage(immediate ? 3 : 0, _texture_stage_usage_target_point);
}

void environment_lightmaps_begin_pass(void)
{
	if (rasterizer_lightmaps_available())
	{
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CW);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ZERO);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHAREF, 0);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_EQUAL);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		environment_lightmap_shader(true);
	}
}

bool environment_lightmaps_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data)
{
	if (rasterizer_lightmaps_available())
	{
		structure_lightmap const *lightmap = global_structure_lightmap_get();
		structure_lightmap_group const *lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
		structure_lightmap_section *lightmap_cluster = NULL;
		long triangle_count;
		long const *duplicate_vertices = NULL;
		word const *indices = NULL;
		real_point2d const *texcoords = NULL;
		long lightmap_mode = stencilshadow_control.lightmap_control;
		long cluster_index = 0;

		while (cluster != TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->clusters, cluster_index, structure_cluster))
		{
			cluster_index++;
		}

		if (cluster_index >= 0 && cluster_index < lightmap_group->sections.count)
		{
			lightmap_cluster = TAG_BLOCK_GET_ELEMENT(&lightmap_group->sections, cluster_index, structure_lightmap_section);

			if (lightmap_cluster->bitmap_index != NONE && geometry_cache_block_load(&lightmap_cluster->block_info))
			{
				structure_lightmap_section_data const *lightmap_section_data = structure_lightmap_section_get_cached_data(lightmap_cluster);

				duplicate_vertices = (long const *)lightmap_section_data->raw_vertex_map.address;
				indices = (word const *)lightmap_section_data->raw_indices.address;
				texcoords = (real_point2d const *)lightmap_section_data->raw_texcoords.address;
				triangle_count = lightmap_section_data->raw_indices.count / 3;

				if (lightmap_cluster->section_palette.count == 1 && lightmap_cluster->hack_palette_index != NONE)
				{
					rasterizer_set_hack_palette(0, lightmap_cluster->hack_palette_index);
				}

				rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, lightmap_group->bitmap_group.index, (short)lightmap_cluster->bitmap_index, 0.0f);
				rasterizer_set_texture_stage_usage(0, _texture_stage_usage_clamp);

				if (cluster_data->geometry.lightmap_texcoord_vertex_buffer.count > 0)
				{
					rasterizer_submit_vertex_shader_code(_vertex_shader_lightmap_environment);
					rasterizer_submit_vertex_buffer(&cluster_data->geometry.vertex_buffers_OLD[_geometry_vertex_buffer_position]);
					rasterizer_submit_vertex_buffer(&cluster_data->geometry.lightmap_texcoord_vertex_buffer);

					if (cluster_data->geometry.incident_radiosity_vertex_buffer.count > 0)
					{
						rasterizer_submit_vertex_buffer(&cluster_data->geometry.incident_radiosity_vertex_buffer);
					}
					else
					{
						lightmap_mode = 5;
					}

					if (cluster_data->geometry.fake_direct_illumination_vertex_buffer.count > 0)
					{
						rasterizer_submit_vertex_buffer(&cluster_data->geometry.fake_direct_illumination_vertex_buffer);
					}
					else
					{
						global_d3d_device->SetVertexData4f(9, 0.0f, 0.0f, 0.0f, 1.0f);
					}

					rasterizer_submit_stream_and_declaration_flush();
					rasterizer_synchronize_textures();
					global_d3d_device->DrawIndexedVertices(D3DPT_TRIANGLELIST, triangle_count * 3, indices);
				}
				else
				{
					error(_error_silent, "failed to make lightmap texcoord buffers");
				}

				if (lightmap_cluster->section_palette.count == 1)
				{
					rasterizer_unset_hack_palette(0);
				}
			}
		}
	}

	return false;
}

void environment_lightmaps_end_pass(void)
{
}

void rasterizer_xbox_stencilshadow_draw_environment_bump(void)
{
	render_structure(global_rasterizer_state.environment_scene_type, environment_bump_begin_pass, environment_bump_begin_cluster, environment_bump_begin_material, environment_draw_material, environment_bump_end_material, environment_bump_end_cluster, environment_bump_end_pass);
}

static void environment_bump_begin_pass(void)
{
	rasterizer_set_target(_rasterizer_target_bump_accumulate, 0, true);
}

static bool environment_bump_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data)
{
	match_vassert(THIS_FILE, 54, false, "dead");

	return true;
}

static bool environment_bump_begin_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part)
{
	bool draw = false;
	long shader_index;
	long shader_index_new;

	if (!geometry_part_type_is_shadow_only(part->type)
		&& geometry_part_type_is_opaque(part->type)
		&& get_the_fucking_shader(part->material_index, &shader_index, &shader_index_new))
	{
		if (rasterizer_shader_draw_geometry(shader_index_new, 0, false, 0, 0, NULL, NULL, 0))
		{
			/* the shader has drawn it */
		}
		else if (shader_index != NONE)
		{
			_shader_environment const *environment = &((shader_environment const *)shader_get_and_verify_type((shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, shader_index), _shader_type_environment))->environment;
			bool use_anisotropy = stencilshadow_control.bump_aniso > 0 && !(environment->diffuse.bump_map_flags & FLAG(_shader_environment_bump_map_not_anisotropic_bit));

			rasterizer_set_target(_rasterizer_target_bump_accumulate, 0, true);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ALPHAREF, 128);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
			rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

			if (stencilshadow_control.bump_mode < 0 && stencilshadow_control.bump_mode_debug)
			{
				csmemset(&pixel_shader, 0, sizeof(pixel_shader));
				pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
				pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
				pixel_shader.definition.PSFinalCombinerConstant0 = 0;
				pixel_shader.definition.PSFinalCombinerConstant1 = 0;

				if (global_rasterizer_state.model)
				{
					if (stencilshadow_control.bump_mode == -1)
					{
						pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0);
					}

					if (stencilshadow_control.bump_mode == -2)
					{
						pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C1 | PS_CHANNEL_ALPHA);
					}
				}
				else
				{
					pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
				}

				pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
				rasterizer_submit_pixel_shader(&pixel_shader);
			}
			else if (stencilshadow_control.bump_mode == 0 && stencilshadow_control.bump_mode_debug)
			{
				csmemset(&pixel_shader, 0, sizeof(pixel_shader));
				pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
				pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
				pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
				pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
				rasterizer_submit_pixel_shader(&pixel_shader);
			}
			else if (stencilshadow_control.bump_mode == 1)
			{
				rasterizer_set_texture_direct(1, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
				rasterizer_set_texture_stage_usage(1, _texture_stage_usage_target_trilinear);

				csmemset(&pixel_shader, 0, sizeof(pixel_shader));
				pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
				pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
				pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_V0 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_V1 | PS_INPUTMAPPING_EXPAND_NEGATE);
				pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_BIAS | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
				pixel_shader.definition.PSConstant0[1] = D3DCOLOR_ARGB(0, 255, 0, 0);
				pixel_shader.definition.PSConstant1[1] = D3DCOLOR_ARGB(0, 0, 255, 0);
				pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C0, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C1);
				pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
				pixel_shader.definition.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_BIAS | PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
				pixel_shader.definition.PSConstant0[3] = D3DCOLOR_ARGB(0, 0, 0, 255);
				pixel_shader.definition.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C0);
				pixel_shader.definition.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
				pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
				pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
				rasterizer_submit_pixel_shader(&pixel_shader);
			}
			else if (stencilshadow_control.bump_mode == 3)
			{
				rasterizer_set_texture_direct(1, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
				rasterizer_set_texture_stage_usage(1, _texture_stage_usage_target_trilinear);
				rasterizer_set_texture_direct(2, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
				rasterizer_set_texture_stage_usage(2, _texture_stage_usage_target_trilinear);
				rasterizer_set_texture_direct(3, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
				rasterizer_set_texture_stage_usage(3, _texture_stage_usage_target_trilinear);

				csmemset(&pixel_shader, 0, sizeof(pixel_shader));
				pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP);
				pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
				pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NEGATE);
				pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_BIAS | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
				pixel_shader.definition.PSConstant0[1] = D3DCOLOR_ARGB(0, 255, 0, 0);
				pixel_shader.definition.PSConstant1[1] = D3DCOLOR_ARGB(0, 0, 255, 0);
				pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C0, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C1);
				pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
				pixel_shader.definition.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_BIAS | PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
				pixel_shader.definition.PSConstant0[3] = D3DCOLOR_ARGB(0, 0, 0, 255);
				pixel_shader.definition.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C0);
				pixel_shader.definition.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
				pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
				pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
				rasterizer_submit_pixel_shader(&pixel_shader);
			}
			else
			{
				rasterizer_set_texture_direct(3, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
				rasterizer_set_texture_stage_usage(3, _texture_stage_usage_target_trilinear);

				csmemset(&pixel_shader, 0, sizeof(pixel_shader));
				pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOT_STR_CUBE);
				pixel_shader.definition.PSDotMapping = PS_DOTMAPPING(0, PS_DOTMAPPING_MINUS1_TO_1_D3D, PS_DOTMAPPING_MINUS1_TO_1_D3D, PS_DOTMAPPING_MINUS1_TO_1_D3D);
				pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
				pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T3);
				pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
				rasterizer_submit_pixel_shader(&pixel_shader);
			}

			rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_vector, environment->diffuse.bump_map.index, 0, 0.0f);
			rasterizer_set_texture_stage_usage(0, _texture_stage_usage_wrap);
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, TEST_FLAG(environment->flags, _shader_environment_alpha_tested_bit));

			{
				real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4] =
				{
					{ 1.0f, 1.0f, 1.0f, 1.0f },
					{ 1.0f, 0.0f, 1.0f, 0.0f },
					{ 0.0f, 1.0f, 1.0f, 0.0f }
				};

				rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT);
			}

			if (use_anisotropy)
			{
				long anisotropy = stencilshadow_control.bump_aniso < MAXIMUM_ANISOTROPY ? stencilshadow_control.bump_aniso : MAXIMUM_ANISOTROPY;

				rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, anisotropy);
				rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_ANISOTROPIC);
			}

			if (stencilshadow_control.bump_aniso == 1000)
			{
				rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_POINT);
				rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_POINT);
				rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
			}
		}

		draw = true;
	}

	return draw;
}

/* What the part is drawn with: a new shader, or an old one of the environment. */
static bool get_the_fucking_shader(long material_index, long *shader_index, long *shader_index_new)
{
	bool valid = true;
	structure_bsp const *structure = global_structure_bsp_get();
	geometry_material const *material = TAG_BLOCK_GET_ELEMENT(&structure->materials, material_index, geometry_material);

	if (material->old_shader.index == NONE && material->shader.index == NONE)
	{
		valid = false;
	}
	else if (material->shader.index == NONE)
	{
		shader const *old_shader = (shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, material->old_shader.index);

		if (old_shader->base.type != _shader_type_environment)
		{
			valid = false;
		}
	}

	if (valid)
	{
		*shader_index = material->old_shader.index;
		*shader_index_new = material->shader.index;
	}
	else
	{
		*shader_index = NONE;
		*shader_index_new = NONE;
	}

	return valid;
}

static void environment_bump_end_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part)
{
	rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
}

static void environment_bump_end_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data)
{
}

static void environment_bump_end_pass(void)
{
}

static void environment_draw_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part, long index_count, word const *indices, long shader_index)
{
	rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, indices, index_count, shader_index);
}

void rasterizer_xbox_stencilshadow_draw_environment_texaccum(void)
{
	render_structure(global_rasterizer_state.environment_scene_type, environment_texaccum_begin_pass, environment_texaccum_begin_cluster, environment_texaccum_begin_material, environment_draw_material, NULL, NULL, NULL);
}

static void environment_texaccum_begin_pass(void)
{
	global_d3d_device->SetVertexData4f(10, 1.0f, 1.0f, 1.0f, 0.0f);
}

static bool environment_texaccum_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data)
{
	match_vassert(THIS_FILE, 391, false, "dead");

	return true;
}

static bool environment_texaccum_begin_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part)
{
	bool draw = false;
	long shader_index;
	long shader_index_new;

	if (!geometry_part_type_is_shadow_only(part->type)
		&& geometry_part_type_is_opaque(part->type)
		&& get_the_fucking_shader(part->material_index, &shader_index, &shader_index_new))
	{
		if (rasterizer_shader_draw_geometry(shader_index_new, 1, false, 0, 0, NULL, NULL, 0))
		{
			/* the shader has drawn it */
		}
		else if (shader_index != NONE)
		{
			_shader_environment const *environment = &((shader_environment const *)shader_get_and_verify_type((shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, shader_index), _shader_type_environment))->environment;

			rasterizer_set_target(_rasterizer_target_texture_accumulate, 0, true);
			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
			rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_EQUAL);
			rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_PROJECT2D);
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(4, 0);
			pixel_shader.definition.PSConstant0[0] = real_alpha_intensity_to_pixel32(stencilshadow_control.texture_specular, stencilshadow_control.texture_diffuse);

			switch (stencilshadow_control.texture_mode)
			{
			case 0:
				pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE_HALF, PS_REGISTER_C0, PS_REGISTER_T0);
				pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T0, 0);
				pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_ONE_HALF, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
				pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T0, 0);
				pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE_HALF, PS_REGISTER_C0, PS_REGISTER_T1);
				pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T1, 0);
				pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_ONE_HALF, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA);
				pixel_shader.definition.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T1, 0);
				pixel_shader.definition.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T3, PS_REGISTER_V0, PS_REGISTER_T3 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE);
				pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, 0);
				pixel_shader.definition.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
				pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
				break;
			}

			rasterizer_submit_pixel_shader(&pixel_shader);

			rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
			rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_EQUAL);
			rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
			rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, environment->diffuse.base_map.index, 0, 0.0f);
			rasterizer_set_texture_stage_usage(0, _texture_stage_usage_wrap);
			rasterizer_set_texture(1, _bitmap_type_2d, _bitmap_usage_detail, environment->diffuse.primary_detail_map.index, 0, 0.0f);
			rasterizer_set_texture_stage_usage(1, _texture_stage_usage_wrap);

			{
				real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4] =
				{
					{ environment->diffuse.primary_detail_map_scale, environment->diffuse.primary_detail_map_scale, environment->diffuse.primary_detail_map_scale, environment->diffuse.primary_detail_map_scale },
					{ 1.0f, 0.0f, environment->diffuse.primary_detail_map_scale, 0.0f },
					{ 0.0f, 1.0f, environment->diffuse.primary_detail_map_scale, 0.0f }
				};

				rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT);
			}
		}

		draw = true;
	}

	return draw;
}

void rasterizer_xbox_stencilshadow_draw_environment_debug_view(void)
{
	render_structure(global_rasterizer_state.environment_scene_type, environment_debug_view_begin_pass, environment_debug_view_begin_cluster, environment_debug_view_begin_material, environment_draw_material, NULL, NULL, NULL);
}

static void environment_debug_view_begin_pass(void)
{
}

static bool environment_debug_view_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data)
{
	if (rasterizer_debug_options.debug_view == _debug_view_diffuse_maps)
	{
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
	}

	return true;
}

static bool environment_debug_view_begin_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part)
{
	bool draw = false;

	if (rasterizer_debug_options.debug_view == _debug_view_diffuse_maps)
	{
		long shader_index;
		long shader_index_new;

		if (get_the_fucking_shader(part->material_index, &shader_index, &shader_index_new)
			&& geometry_part_type_is_opaque(part->type))
		{
			structure_bsp const *structure = global_structure_bsp_get();
			geometry_material const *material = TAG_BLOCK_GET_ELEMENT(&structure->materials, part->material_index, geometry_material);
			long bitmap_group_index = geometry_material_get_diffuse_map_index(material);

			rasterizer_set_texture(1, _bitmap_type_2d, _bitmap_usage_multiplicative, bitmap_group_index, 0, 0.0f);
			rasterizer_set_texture_stage_usage(1, _texture_stage_usage_wrap);

			{
				real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4] =
				{
					{ 0.0f, 0.0f, 0.0f, 0.0f },
					{ 1.0f, 0.0f, 0.0f, 0.0f },
					{ 0.0f, 1.0f, 0.0f, 0.0f }
				};

				rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT);
			}

			draw = true;
		}
	}

	return draw;
}

void rasterizer_xbox_stencilshadow_draw_environment_dpndnt_setup(void)
{
	render_structure(global_rasterizer_state.environment_scene_type, environment_dpndnt_setup_begin_pass, environment_dpndnt_setup_begin_cluster, environment_dpndnt_setup_begin_material, environment_draw_material, NULL, NULL, NULL);
}

static void environment_dpndnt_setup_begin_pass(void)
{
}

static bool environment_dpndnt_setup_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data)
{
	return true;
}

static bool environment_dpndnt_setup_begin_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part)
{
	long shader_index;
	long shader_index_new;

	if (!geometry_part_type_is_shadow_only(part->type)
		&& geometry_part_type_is_opaque(part->type)
		&& get_the_fucking_shader(part->material_index, &shader_index, &shader_index_new))
	{
		if (rasterizer_shader_draw_geometry(shader_index_new, 1, true, 0, 0, NULL, NULL, 0))
		{
			/* the shader has drawn it */
		}
		else if (shader_index != NONE)
		{
			environment_dpndnt_setup_shader();
		}
	}

	return true;
}

void rasterizer_xbox_stencilshadow_draw_environment_dpndnt_light(void)
{
	if (rasterizer_get_light_type() == _light_type_spherical)
	{
		render_structure(global_rasterizer_state.environment_scene_type, environment_dpndnt_light_begin_pass, environment_dpndnt_light_begin_cluster, environment_dpndnt_light_begin_material, environment_draw_material, NULL, NULL, environment_dpndnt_light_end_pass);
	}
}

static void environment_dpndnt_light_begin_pass(void)
{
	environment_dpndnt_light_shader();
}

static bool environment_dpndnt_light_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data)
{
	return true;
}

static bool environment_dpndnt_light_begin_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part)
{
	bool draw = false;
	long shader_index;
	long shader_index_new;

	if (!geometry_part_type_is_shadow_only(part->type)
		&& geometry_part_type_is_opaque(part->type)
		&& get_the_fucking_shader(part->material_index, &shader_index, &shader_index_new))
	{
		if (rasterizer_shader_draw_geometry(shader_index_new, 0, true, 0, 0, NULL, NULL, 0))
		{
			draw = true;
		}
		else if (shader_index != NONE)
		{
			_shader_environment const *environment = &((shader_environment const *)shader_get_and_verify_type((shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, shader_index), _shader_type_environment))->environment;
			bool draw_specular = !TEST_FLAG(global_rasterizer_state.light.definition->flags, _light_no_specular_bit);
			real_rgb_color diffuse_color;
			real_rgb_color specular_color;
			real diffuse_bloom;
			real specular_bloom;

			if (draw_specular)
			{
				diffuse_color = specular_color = global_rasterizer_state.light.constants.specular_color;
				diffuse_color.red *= environment->specular.view_perpendicular_color.red * environment->specular.brightness;
				diffuse_color.green *= environment->specular.view_perpendicular_color.green * environment->specular.brightness;
				diffuse_color.blue *= environment->specular.view_perpendicular_color.blue * environment->specular.brightness;
				specular_color.red *= environment->specular.view_parallel_color.red * environment->specular.brightness;
				specular_color.green *= environment->specular.view_parallel_color.green * environment->specular.brightness;
				specular_color.blue *= environment->specular.view_parallel_color.blue * environment->specular.brightness;
			}
			else
			{
				diffuse_color = *global_real_rgb_black;
				specular_color = *global_real_rgb_black;
			}

			if (environment->flags & FLAG(_shader_environment_no_bloom_bit))
			{
				diffuse_bloom = specular_bloom = 0.0f;
			}
			else
			{
				rasterizer_screen_effect_bloom_parameters bloom_parameters;

				rasterizer_screen_effect_get_bloom_parameters(&bloom_parameters);
				diffuse_bloom = bloom_parameters.diffuse * stencilshadow_control.bloom_diffuse * environment->specular.bloom_diffuse;
				specular_bloom = bloom_parameters.specular * stencilshadow_control.bloom_specular * environment->specular.bloom_specular;

				if (!stencilshadow_control.bloom_lights_always_bloom)
				{
					diffuse_bloom *= global_rasterizer_state.light.bloom;
					specular_bloom *= global_rasterizer_state.light.bloom;
				}
			}

			IDirect3DDevice8_SetVertexData4f(global_d3d_device, 10, diffuse_color.red, diffuse_color.green, diffuse_color.blue, diffuse_bloom);
			IDirect3DDevice8_SetVertexData4f(global_d3d_device, 11, specular_color.red, specular_color.green, specular_color.blue, specular_bloom);

			draw = true;
		}
	}

	return draw;
}

static void environment_dpndnt_light_end_pass(void)
{
	rasterizer_submit_texture_stage_state(1, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
}

void rasterizer_xbox_stencilshadow_draw_environment_env_dprs(void)
{
	render_structure(global_rasterizer_state.environment_scene_type, environment_env_dprs_begin_pass, environment_env_dprs_begin_cluster, environment_env_dprs_begin_material, environment_draw_material, NULL, NULL, NULL);
}

static void environment_env_dprs_begin_pass(void)
{
}

static bool environment_env_dprs_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data)
{
	return true;
}

static bool environment_env_dprs_begin_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part)
{
	bool draw = false;
	long shader_index;
	long shader_index_new;

	if (!geometry_part_type_is_shadow_only(part->type)
		&& geometry_part_type_is_opaque(part->type)
		&& get_the_fucking_shader(part->material_index, &shader_index, &shader_index_new))
	{
		if (rasterizer_shader_draw_geometry(shader_index_new, 2, false, 0, 0, NULL, NULL, 0))
		{
			draw = true;
		}
		else if (shader_index != NONE)
		{
			_shader_environment const *environment = &((shader_environment const *)shader_get_and_verify_type((shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, shader_index), _shader_type_environment))->environment;
			real perpendicular_brightness = environment->reflection.view_perpendicular_brightness;
			real parallel_brightness = environment->reflection.view_parallel_brightness;

			rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_DESTALPHA);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
			rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_EQUAL);
			rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
			rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOT_RFLCT_DIFF, PS_TEXTUREMODES_DOT_RFLCT_SPEC);
			pixel_shader.definition.PSDotMapping = PS_DOTMAPPING(0, PS_DOTMAPPING_MINUS1_TO_1_D3D, PS_DOTMAPPING_MINUS1_TO_1_D3D, PS_DOTMAPPING_MINUS1_TO_1_D3D);
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(5, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);

			{
				real_rgb_color eye_vector;

				eye_vector.red = PIN(-global_window_parameters.camera.forward.i * 0.5f + 0.5f, 0.0f, 1.0f);
				eye_vector.green = PIN(-global_window_parameters.camera.forward.j * 0.5f + 0.5f, 0.0f, 1.0f);
				eye_vector.blue = PIN(-global_window_parameters.camera.forward.k * 0.5f + 0.5f, 0.0f, 1.0f);
				pixel_shader.definition.PSConstant0[0] = real_rgb_color_to_pixel32(&eye_vector);
			}

			pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_C0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T3, PS_REGISTER_T3);
			pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_R1);
			pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_R1);
			pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSAlphaInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_BLUE, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_BLUE, PS_REGISTER_V0 | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSAlphaOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1, PS_REGISTER_R0, PS_REGISTER_V0);
			pixel_shader.definition.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSRGBInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R1, PS_REGISTER_R0, PS_REGISTER_T3);
			pixel_shader.definition.PSRGBOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
			rasterizer_submit_pixel_shader(&pixel_shader);

			rasterizer_set_target_as_texture(0, _rasterizer_target_bump_accumulate, 0);
			rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
			rasterizer_set_texture_direct(1, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
			rasterizer_set_texture_stage_usage(1, _texture_stage_usage_target_trilinear);
			rasterizer_set_texture_direct(2, global_rasterizer_data->vector_normalization.index, 0, 0.0f);
			rasterizer_set_texture_stage_usage(2, _texture_stage_usage_target_trilinear);
			perpendicular_brightness *= stencilshadow_control.ambient_envmap;
			parallel_brightness *= stencilshadow_control.ambient_envmap;

			if (environment->reflection.map.index != NONE && (perpendicular_brightness != 0.0f || parallel_brightness != 0.0f))
			{
				IDirect3DDevice8_SetVertexData4f(global_d3d_device, 10, 1.0f, 1.0f, 1.0f, perpendicular_brightness);
				IDirect3DDevice8_SetVertexData4f(global_d3d_device, 11, 1.0f, 1.0f, 1.0f, parallel_brightness);

				draw = true;
			}

			if (environment->reflection.map.index != NONE)
			{
				rasterizer_set_texture(3, _bitmap_type_cube_map, _bitmap_usage_additive, environment->reflection.map.index, 0, 0.0f);
				rasterizer_set_texture_stage_usage(3, _texture_stage_usage_target_trilinear);
			}
		}
	}

	return draw;
}

void rasterizer_xbox_stencilshadow_draw_environment_emissive(void)
{
	render_structure(global_rasterizer_state.environment_scene_type, environment_emissive_begin_pass, environment_emissive_begin_cluster, environment_emissive_begin_material, environment_draw_material, NULL, NULL, NULL);
}

static void environment_emissive_begin_pass(void)
{
}

static bool environment_emissive_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data)
{
	return true;
}

static bool environment_emissive_begin_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part)
{
	bool draw = false;
	long shader_index;
	long shader_index_new;

	if (!geometry_part_type_is_shadow_only(part->type)
		&& geometry_part_type_is_opaque(part->type)
		&& get_the_fucking_shader(part->material_index, &shader_index, &shader_index_new))
	{
		if (rasterizer_shader_draw_geometry(shader_index_new, 3, false, 0, 0, NULL, NULL, 0))
		{
			draw = true;
		}
		else if (shader_index != NONE)
		{
			_shader_environment const *environment = &((shader_environment const *)shader_get_and_verify_type((shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, shader_index), _shader_type_environment))->environment;

			rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
			rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_EQUAL);
			rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
			rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
			rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_EQUAL);
			rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
			rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);

			if (environment->self_illumination.map.index != NONE)
			{
				shader_environment_self_illumination_properties const *illumination = &environment->self_illumination;
				real_rgb_color primary_color;
				real plasma_animation;
				real_rgb_color secondary_color;
				real_rgb_color plasma_on_color;
				real_rgb_color bloom_filter;
				real_rgb_color plasma_off_color;
				real bloom_intensity;

				draw = true;

				rasterizer_set_texture(1, _bitmap_type_2d, _bitmap_usage_additive, environment->self_illumination.map.index, 0, 0.0f);
				rasterizer_set_texture_stage_usage(1, _texture_stage_usage_wrap);

				bloom_intensity = 0.0f;

				match_assert(THIS_FILE, 1705, illumination->primary_animation_period!=0.0f);
				match_assert(THIS_FILE, 1706, illumination->secondary_animation_period!=0.0f);
				match_assert(THIS_FILE, 1707, illumination->plasma_animation_period!=0.0f);

				{
					real primary_animation = periodic_function_evaluate(illumination->primary_animation_function, (global_frame_parameters.time + illumination->primary_animation_phase) / illumination->primary_animation_period);
					real secondary_animation = periodic_function_evaluate(illumination->secondary_animation_function, (global_frame_parameters.time + illumination->secondary_animation_phase) / illumination->secondary_animation_period);
					rasterizer_screen_effect_bloom_parameters bloom_parameters;
					real intensity;

					plasma_animation = periodic_function_evaluate(illumination->plasma_animation_function, (global_frame_parameters.time + illumination->plasma_animation_phase) / illumination->plasma_animation_period);
					intensity = 1.0f;

					scale_vector3d((real_vector3d const *)&illumination->primary_off_color, (1.0f - primary_animation) * intensity, (real_vector3d *)&primary_color);
					scale_vector3d((real_vector3d const *)&illumination->secondary_off_color, (1.0f - secondary_animation) * intensity, (real_vector3d *)&secondary_color);
					point_from_line3d((real_point3d const *)&primary_color, (real_vector3d const *)&illumination->primary_on_color, intensity * primary_animation, (real_point3d *)&primary_color);
					point_from_line3d((real_point3d const *)&secondary_color, (real_vector3d const *)&illumination->secondary_on_color, intensity * secondary_animation, (real_point3d *)&secondary_color);
					scale_vector3d((real_vector3d const *)&illumination->plasma_on_color, intensity, (real_vector3d *)&plasma_on_color);
					scale_vector3d((real_vector3d const *)&illumination->plasma_off_color, intensity, (real_vector3d *)&plasma_off_color);
					bloom_filter = illumination->bloom_color;
					rasterizer_screen_effect_get_bloom_parameters(&bloom_parameters);
					bloom_intensity = bloom_parameters.emissive * stencilshadow_control.bloom_emissive;
				}

				csmemset(&pixel_shader, 0, sizeof(pixel_shader));
				pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
				pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(8, PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
				pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T1 | PS_INPUTMAPPING_HALFBIAS_NEGATE | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
				pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
				pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_INPUTMAPPING_HALFBIAS_NEGATE | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
				pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
				pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_BLUE, PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_BLUE);
				pixel_shader.definition.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTLEFT_2 | PS_COMBINEROUTPUT_AB_CD_MUX);
				pixel_shader.definition.PSConstant0[2] = D3DCOLOR_ARGB(0, 255, 0, 0);
				pixel_shader.definition.PSConstant1[2] = D3DCOLOR_ARGB(0, 0, 255, 0);
				pixel_shader.definition.PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_BLUE, PS_REGISTER_ONE);
				pixel_shader.definition.PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_T1, PS_REGISTER_DISCARD, 0);
				pixel_shader.definition.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T1, PS_REGISTER_C0, PS_REGISTER_T1, PS_REGISTER_C1);
				pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
				pixel_shader.definition.PSAlphaInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_INPUTMAPPING_EXPAND_NORMAL | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_INPUTMAPPING_EXPAND_NORMAL | PS_CHANNEL_ALPHA);
				pixel_shader.definition.PSAlphaOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_AB_CD_MUX);
				pixel_shader.definition.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0, PS_REGISTER_R1, PS_REGISTER_C1);
				pixel_shader.definition.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, 0);
				pixel_shader.definition.PSRGBInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C1, PS_REGISTER_ONE);
				pixel_shader.definition.PSRGBOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
				pixel_shader.definition.PSRGBInputs[5] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1, PS_REGISTER_ONE);
				pixel_shader.definition.PSRGBOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
				pixel_shader.definition.PSRGBInputs[6] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSRGBOutputs[6] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
				pixel_shader.definition.PSAlphaInputs[7] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_BLUE, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaOutputs[7] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
				pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
				pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, 0);
				pixel_shader.definition.PSConstant0[0] = real_alpha_to_pixel32(plasma_animation);
				pixel_shader.definition.PSConstant0[3] = real_rgb_color_to_pixel32(&primary_color);
				pixel_shader.definition.PSConstant1[3] = real_rgb_color_to_pixel32(&secondary_color);
				pixel_shader.definition.PSConstant0[4] = real_rgb_color_to_pixel32(&plasma_on_color);
				pixel_shader.definition.PSConstant1[4] = real_rgb_color_to_pixel32(&plasma_off_color);
				pixel_shader.definition.PSConstant0[6] = real_rgb_color_to_pixel32(&bloom_filter);
				pixel_shader.definition.PSConstant0[7] = real_alpha_to_pixel32(bloom_intensity);
				rasterizer_submit_pixel_shader(&pixel_shader);

				{
					real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4] =
					{
						{ 1.0f, 1.0f, illumination->map_scale, 1.0f },
						{ 1.0f, 0.0f, 0.0f, 0.0f },
						{ 0.0f, 1.0f, 0.0f, 0.0f }
					};

					shader_environment_texture_animation_evaluate((shader const *)tag_get(OLD_SHADER_DEFINITION_TAG, shader_index), global_frame_parameters.time, &vsh_constants__texscale[1][3], &vsh_constants__texscale[2][3]);
					rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT);
				}
			}
		}
	}

	return draw;
}

void rasterizer_xbox_stencilshadow_draw_environment_fog(void)
{
	render_structure(global_rasterizer_state.environment_scene_type, environment_fog_begin_pass, environment_fog_begin_cluster, NULL, environment_draw_material, NULL, NULL, NULL);
}

static void environment_fog_begin_pass(void)
{
	real distance;
	real atmospheric_density;
	real planar_density;

	match_assert(THIS_FILE, 1825, global_window_parameters.fog.atmospheric_maximum_distance>0.0f);
	match_assert(THIS_FILE, 1826, global_window_parameters.fog.planar_maximum_distance>0.0f);
	match_assert(THIS_FILE, 1827, global_window_parameters.fog.planar_maximum_depth>0.0f);
	match_assert(THIS_FILE, 1828, global_d3d_device);

	distance = plane3d_distance_to_point(&global_window_parameters.fog.plane, &global_window_parameters.camera.position);
	atmospheric_density = PIN(distance / global_window_parameters.fog.atmospheric_maximum_distance, 0.0f, 1.0f);
	planar_density = PIN(-distance / global_window_parameters.fog.planar_maximum_depth, 0.0f, 1.0f);

	if (global_window_parameters.fog.fog_definition_flags & FLAG(_fog_definition_atmosphere_dominant_bit))
	{
		static short below_fog_plane_warning_count = 0;

		atmospheric_density = 1.0f;

		if (distance < -0.3f && below_fog_plane_warning_count < MAXIMUM_BELOW_FOG_PLANE_WARNINGS)
		{
			error(_error_silent, "### WARNING camera went below atmosphere-dominant fog plane");
			below_fog_plane_warning_count++;
		}
	}

	rasterizer_set_texture_direct(0, global_rasterizer_data->atmospheric_fog_density.index, 0, 0.0f);
	rasterizer_set_texture_stage_usage(0, _texture_stage_usage_clamp);
	rasterizer_set_texture_direct(1, global_rasterizer_data->planar_fog_density.index, 0, 0.0f);
	rasterizer_set_texture_stage_usage(1, _texture_stage_usage_clamp);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CW);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_ALPHAREF, 0);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_EQUAL);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
	pixel_shader.definition.PSConstant0[0] = real_alpha_intensity_to_pixel32(atmospheric_density * global_window_parameters.fog.atmospheric_maximum_density, global_window_parameters.fog.atmospheric_maximum_density);
	pixel_shader.definition.PSConstant1[0] = real_alpha_intensity_to_pixel32(planar_density * global_window_parameters.fog.planar_maximum_density, (1.0f - planar_density) * global_window_parameters.fog.planar_maximum_density);
	pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C1 | PS_CHANNEL_BLUE, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_BLUE);
	pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
	pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
	pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_T0, PS_REGISTER_DISCARD, 0);
	pixel_shader.definition.PSConstant0[1] = real_a_rgb_color_to_pixel32(atmospheric_density, &global_window_parameters.fog.atmospheric_color);
	pixel_shader.definition.PSConstant1[1] = real_rgb_color_to_pixel32(&global_window_parameters.fog.planar_color);
	pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_BLUE, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA);
	pixel_shader.definition.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, 0);
	pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_T0, PS_REGISTER_C1, PS_REGISTER_R0 | PS_CHANNEL_ALPHA);
	pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, 0);
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_EF_PROD);
	pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);

	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
}

static bool environment_fog_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data)
{
	return true;
}

void rasterizer_xbox_stencilshadow_draw_environment_lightmaps(void)
{
	render_structure(global_rasterizer_state.environment_scene_type, environment_lightmaps_begin_pass, environment_lightmaps_begin_cluster, NULL, environment_draw_material, NULL, NULL, environment_lightmaps_end_pass);
}

void rasterizer_xbox_stencilshadow_draw_environment_dof_prepare(void)
{
	render_structure(global_rasterizer_state.environment_scene_type, environment_dof_prepare_begin_pass, environment_dof_prepare_begin_cluster, NULL, environment_draw_material, NULL, NULL, NULL);
}

static void environment_dof_prepare_begin_pass(void)
{
	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_EQUAL);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, _cull_front);
}

static bool environment_dof_prepare_begin_cluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data)
{
	return true;
}

void rasterizer_xbox_stencilshadow_draw_environment_transparent(void)
{
	render_structure(global_rasterizer_state.environment_scene_type, NULL, NULL, environment_transparent_begin_material, environment_draw_material, NULL, NULL, NULL);
}

static bool environment_transparent_begin_material(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part)
{
	bool draw = false;
	structure_bsp const *structure = global_structure_bsp_get();
	geometry_material const *material = TAG_BLOCK_GET_ELEMENT(&structure->materials, part->material_index, geometry_material);

	match_assert(THIS_FILE, 2235, cluster);

	if (rasterizer_transparent_geometry_BAGEL_DOG(&cluster_data->geometry, &cluster->section_info, part, NULL, material->shader.index, 0)
		|| rasterizer_transparent_geometry_TACO_SALAD(&cluster_data->geometry, &cluster->section_info, part, NULL, material->old_shader.index, 0))
	{
		draw = true;
	}

	return draw;
}

void rasterize_environment_strip(long shader_index, long scene_type, long level_of_detail, long layer_index, long pass_index, long strip_reference)
{
	s_render_structure_built_geometry const *built_geometry = render_structure_get_built_geometry(scene_type);
	s_render_structure_material_strip const *strip = (s_render_structure_material_strip const *)strip_reference;
	structure_bsp const *structure = global_structure_bsp_get();
	structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, strip->cluster_index, structure_cluster);
	structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);
	geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.parts, strip->part_index, geometry_part);
	real lod_ratio = 0.0f;

	if (part->uv_space_per_world_unit_magic_number != 0.0f)
	{
		lod_ratio = built_geometry->diameter_in_pixels / part->uv_space_per_world_unit_magic_number;
	}

	global_rasterizer_state.lightmap_bitmap_index = NONE;

	if ((layer_index == _render_layer_lightmap_indirect || layer_index == _render_layer_lightmap_diffuse) && rasterizer_lightmaps_available())
	{
		structure_lightmap const *lightmap = global_structure_lightmap_get();
		structure_lightmap_group const *lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);

		if (strip->cluster_index >= 0 && strip->cluster_index < lightmap_group->sections.count)
		{
			structure_lightmap_section const *lightmap_section = TAG_BLOCK_GET_ELEMENT(&lightmap_group->sections, strip->cluster_index, structure_lightmap_section);

			global_rasterizer_state.lightmap_bitmap_index = lightmap_section->bitmap_index;
		}
	}

	if (g_valid_part_types_from_render_layer[layer_index] & FLAG(part->type))
	{
		s_shader_definition const *shader_tag = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
		s_shader_postprocess_global_lighting_model const *postprocess_definition = TAG_BLOCK_GET_ELEMENT(&shader_tag->postprocess_definition, level_of_detail, s_shader_postprocess_global_lighting_model);
		s_shader_postprocess_layer const *layer = TAG_BLOCK_GET_ELEMENT(&postprocess_definition->layers, layer_index, s_shader_postprocess_layer);
		structure_lightmap_section *lightmap_section = NULL;
		structure_lightmap_section_data const *section_data = NULL;
		bool draw_strip = true;

		global_rasterizer_state.model = NULL;

		match_assert(THIS_FILE, 2509, pass_index<layer->passes.count);

		if (layer_index == _render_layer_lightmap_indirect)
		{
			draw_strip = false;

			if (rasterizer_lightmaps_available())
			{
				structure_lightmap const *lightmap = global_structure_lightmap_get();
				structure_lightmap_group const *lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);

				if (strip->cluster_index >= 0 && strip->cluster_index < lightmap_group->sections.count)
				{
					lightmap_section = TAG_BLOCK_GET_ELEMENT(&lightmap_group->sections, strip->cluster_index, structure_lightmap_section);

					if (lightmap_section->bitmap_index != NONE && geometry_cache_block_load(&lightmap_section->block_info))
					{
						section_data = structure_lightmap_section_get_cached_data(lightmap_section);
						draw_strip = true;
					}
				}
			}
		}

		if (!geometry_part_type_is_transparent(part->type))
		{
			rasterizer_shader_program_frontend(layer_index, postprocess_definition->lighting_model, 0, &cluster->section_info, &cluster_data->geometry, NULL, NULL);
		}
		else
		{
			rasterizer_transparent_geometry_TIMBITS(&cluster_data->geometry, &cluster->section_info, part, NULL, shader_index, 0);
		}

		if (draw_strip)
		{
			s_shader_setup_data data;

			shader_setup(shader_index, level_of_detail, layer_index, pass_index, 0, lod_ratio, &data);
			rasterizer_shader_submit(&data);

			if (layer_index == _render_layer_lightmap_indirect)
			{
				long first_triangle_index;
				long part_index;

				match_assert(THIS_FILE, 2569, lightmap_section);

				if (lightmap_section->section_palette.count == 1)
				{
					rasterizer_set_hack_palette(0, lightmap_section->hack_palette_index);
				}

				first_triangle_index = 0;

				for (part_index = 0; part_index < strip->part_index; part_index++)
				{
					geometry_part const *previous_part = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.parts, part_index, geometry_part);

					first_triangle_index += previous_part->triangle_count;
				}

				rasterizer_submit_indices(D3DPT_TRIANGLELIST, (word const *)section_data->raw_indices.address + first_triangle_index * 3, part->triangle_count * 3, shader_index);
				render_submit_profile_increment(scene_type, _render_submit_geometry_type_environment, _render_submit_attribute_calls);
				render_submit_profile_add(scene_type, _render_submit_geometry_type_environment, _render_submit_attribute_indices, strip->strip_index_count);
			}
			else
			{
				rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, &built_geometry->strip_indices[strip->first_strip_index_offset], strip->strip_index_count, shader_index);
				render_submit_profile_increment(scene_type, _render_submit_geometry_type_environment, _render_submit_attribute_calls);
				render_submit_profile_add(scene_type, _render_submit_geometry_type_environment, _render_submit_attribute_indices, strip->strip_index_count);
			}
		}
	}
}
