/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/geometry_cache.h"
#include "cseries/profile.h"
#include "game/game_globals.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_stipple.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render_layers.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_setup.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_shader_submit.cpp"

enum
{
	k_maximum_shader_submit_textures = 4,
	k_maximum_shader_submit_vertex_shader_constants = 192
};

/* the vertex streams that a vertex shader reads */
enum
{
	_shader_stream_position_bit = 0,
	_shader_stream_node_weights_bit,
	_shader_stream_tangent_space_bit,
	_shader_stream_texcoord_bit,
	_shader_stream_lightmap_texcoord_bit,
	_shader_stream_lightmap_section_texcoord_bit,
	_shader_stream_incident_radiosity_bit
};

/* ---------- structures */

struct s_shader_submit_texture
{
	long bitmap_group_index;
	long bitmap_index;
	long texture_extern;
	real lod_bias;
	unsigned long states[D3DTSS_MAX];
};

struct s_shader_submit_globals
{
	real_vector4d vertex_shader_constants[k_maximum_shader_submit_vertex_shader_constants];

	/* What pixel_shader was copied from, or NULL. */
	XBOX_D3DPixelShaderDef const *pixel_shader_data;

	D3DPIXELSHADERDEF pixel_shader;
	s_shader_submit_texture textures[k_maximum_shader_submit_textures];
	unsigned long render_states[D3DRS_MAX];
	real stipple_value;
};

struct s_shader_submit_default_states
{
	unsigned long render_states[D3DRS_MAX];
	unsigned long texture_stage_states[k_maximum_shader_submit_textures][D3DTSS_MAX];
};

/* ---------- globals */

static s_shader_submit_globals g_shader_submit_globals;
static s_shader_submit_default_states g_shader_submit_default_states;

/* ---------- public code */

inline void rasterizer_shader_set_render_state(long state, unsigned long value)
{
	match_assert(THIS_FILE, 57, state>=0 && state<D3DRS_MAX);

	if (g_shader_submit_globals.render_states[state] != value)
	{
		g_shader_submit_globals.render_states[state] = value;
		D3DDevice::SetRenderState((D3DRENDERSTATETYPE)state, value);
	}
}

void rasterizer_submit_renderstate(unsigned long state, unsigned long value)
{
	match_assert(THIS_FILE, 75, state>=0 && state<D3DRS_MAX);

	if (g_shader_submit_globals.render_states[state] != value)
	{
		g_shader_submit_globals.render_states[state] = value;
		D3DDevice::SetRenderState((D3DRENDERSTATETYPE)state, value);
	}
}

void rasterizer_submit_stipple(real stipple_value)
{
	match_assert(THIS_FILE, 85, stipple_value>=0.0f && stipple_value<=1.0f);

	if (g_shader_submit_globals.stipple_value != stipple_value)
	{
		unsigned long const *stipple_pattern = rasterizer_get_stipple_pattern(stipple_value);
		match_assert(THIS_FILE, 90, stipple_pattern);

		D3DDevice::SetStipple(stipple_pattern);
		g_shader_submit_globals.stipple_value = stipple_value;
	}
}

inline void rasterizer_shader_set_texture_stage_state(long texture_stage, long state, unsigned long value)
{
	match_assert(THIS_FILE, 98, state>=0 && state<D3DTSS_MAX);
	match_assert(THIS_FILE, 99, texture_stage>=0 && texture_stage<NUMBEROF(g_shader_submit_globals.textures));

	if (g_shader_submit_globals.textures[texture_stage].states[state] != value)
	{
		g_shader_submit_globals.textures[texture_stage].states[state] = value;
		D3DDevice::SetTextureStageState(texture_stage, (D3DTEXTURESTAGESTATETYPE)state, value);
	}
}

void rasterizer_submit_texture_stage_state(unsigned long texture_stage, unsigned long state, unsigned long value)
{
	match_assert(THIS_FILE, 125, state>=0 && state<D3DTSS_MAX);
	match_assert(THIS_FILE, 126, texture_stage>=0 && texture_stage<NUMBEROF(g_shader_submit_globals.textures));

	if (g_shader_submit_globals.textures[texture_stage].states[state] != value)
	{
		g_shader_submit_globals.textures[texture_stage].states[state] = value;
		D3DDevice::SetTextureStageState(texture_stage, (D3DTEXTURESTAGESTATETYPE)state, value);
	}
}

void rasterizer_shader_override_texture_cached_state(long texture_stage_index, long bitmap_group_index, long bitmap_index)
{
	match_assert(THIS_FILE, 141, texture_stage_index>=0 && texture_stage_index<4);

	s_shader_submit_texture *texture = &g_shader_submit_globals.textures[texture_stage_index];

	texture->bitmap_group_index = bitmap_group_index;
	texture->bitmap_index = bitmap_index;
	texture->texture_extern = NONE;
}

inline void rasterizer_shader_set_texture_stage_usage(long texture_stage, long usage)
{
	rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAXMIPLEVEL, 0);

	switch (usage)
	{
	case _texture_stage_usage_point:
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAGFILTER, D3DTEXF_POINT);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MINFILTER, D3DTEXF_POINT);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPFILTER, D3DTEXF_NONE);
		break;

	case _texture_stage_usage_clamp:
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		break;

	case _texture_stage_usage_wrap:
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSW, D3DTADDRESS_WRAP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		break;

	case _texture_stage_usage_border:
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSW, D3DTADDRESS_BORDER);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		break;

	case _texture_stage_usage_target_point:
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAGFILTER, D3DTEXF_POINT);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MINFILTER, D3DTEXF_POINT);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPFILTER, D3DTEXF_NONE);
		break;

	case _texture_stage_usage_target_linear:
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPFILTER, D3DTEXF_NONE);
		break;

	case _texture_stage_usage_target_trilinear:
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		break;

	case _texture_stage_usage_target_border:
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_ADDRESSW, D3DTADDRESS_BORDER);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_shader_set_texture_stage_state(texture_stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		break;

	default:
		match_unreachable(THIS_FILE, 225);
		break;
	}
}

void rasterizer_shader_set_default_texture(long texture_stage, long type, long usage)
{
	match_assert(THIS_FILE, 233, texture_stage>=0 && texture_stage<4);
	match_assert(THIS_FILE, 234, type>=0 && type<NUMBER_OF_BITMAP_TYPES);
	match_assert(THIS_FILE, 235, usage>=0 && usage<NUMBER_OF_BITMAP_USAGES);

	long bitmap_group_index = global_rasterizer_data->default_textures[type].index;
	match_vassert(THIS_FILE, 239, bitmap_group_index != NONE, "rasterizer_shader_set_default_texture - received NONE default bitmap tag");

	if (bitmap_group_index != NONE)
	{
		s_shader_submit_texture *texture = &g_shader_submit_globals.textures[texture_stage];

		if (texture->bitmap_group_index != bitmap_group_index || texture->bitmap_index != usage)
		{
			bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)usage);
			match_vassert(THIS_FILE, 250, bitmap_group_index != NONE, "rasterizer_shader_set_default_texture - default bitmap doesn't have enough usage bitmaps");

			rasterizer_set_texture_bitmap_data((short)texture_stage, bitmap, 0.0f);

			texture->bitmap_group_index = bitmap_group_index;
			texture->bitmap_index = usage;
			texture->texture_extern = NONE;
		}
	}
}

void rasterizer_shader_set_texture(long texture_stage_index, s_shader_setup_texture const *setup_texture)
{
	match_assert(THIS_FILE, 265, texture_stage_index>=0 && texture_stage_index<NUMBEROF(g_shader_submit_globals.textures));

	s_shader_submit_texture *texture = &g_shader_submit_globals.textures[texture_stage_index];

	if (texture->bitmap_group_index != setup_texture->bitmap_group_index ||
		texture->bitmap_index != setup_texture->bitmap_index ||
		texture->texture_extern != setup_texture->texture_extern)
	{
		texture->bitmap_group_index = setup_texture->bitmap_group_index;
		texture->bitmap_index = setup_texture->bitmap_index;
		texture->texture_extern = setup_texture->texture_extern;

		if (texture->bitmap_group_index != NONE)
		{
			rasterizer_set_texture_direct((short)texture_stage_index, texture->bitmap_group_index, (short)texture->bitmap_index, setup_texture->lod_bias);
		}
		else if (texture->texture_extern != NONE)
		{
			switch (texture->texture_extern)
			{
			case _shader_texture_extern_vector_normalization:
				rasterizer_set_texture_direct((short)texture_stage_index, global_rasterizer_data->vector_normalization.index, 0, setup_texture->lod_bias);
				rasterizer_shader_set_texture_stage_usage(texture_stage_index, _texture_stage_usage_target_trilinear);
				break;

			case _shader_texture_extern_target_bump_accumulate:
				rasterizer_set_target_as_texture((short)texture_stage_index, _rasterizer_target_bump_accumulate, 0);
				rasterizer_shader_set_texture_stage_usage(texture_stage_index, _texture_stage_usage_target_point);
				break;

			case _shader_texture_extern_target_texture_accumulate:
				rasterizer_set_target_as_texture((short)texture_stage_index, _rasterizer_target_texture_accumulate, 0);
				rasterizer_shader_set_texture_stage_usage(texture_stage_index, _texture_stage_usage_target_point);
				break;

			case _shader_texture_extern_target_utility:
				rasterizer_set_target_as_texture((short)texture_stage_index, _rasterizer_target_diffuse_accumulate, 0);
				rasterizer_shader_set_texture_stage_usage(texture_stage_index, _texture_stage_usage_target_point);
				break;

			case _shader_texture_extern_target_light_accumulate:
				rasterizer_set_target_as_texture((short)texture_stage_index, (short)global_rasterizer_state.rasterizer_target, 0);
				rasterizer_shader_set_texture_stage_usage(texture_stage_index, _texture_stage_usage_target_point);
				break;

			case _shader_texture_extern_target_z:
				rasterizer_set_target_as_texture((short)texture_stage_index, _rasterizer_target_z, 0);
				rasterizer_shader_set_texture_stage_usage(texture_stage_index, _texture_stage_usage_target_point);
				break;

			case _shader_texture_extern_light_falloff:
				rasterizer_set_texture_direct((short)texture_stage_index, global_rasterizer_data->distance_attenuation.index, 0, 0.0f);
				rasterizer_shader_set_texture_stage_usage(texture_stage_index, _texture_stage_usage_target_border);
				break;

			case _shader_texture_extern_light_gel:
				rasterizer_set_texture(
					(short)texture_stage_index,
					light_type_is_spherical(global_rasterizer_state.light.type) ? _bitmap_type_cube_map : _bitmap_type_2d,
					_bitmap_usage_multiplicative,
					stencilshadow_control.light_gel ? global_rasterizer_state.light.definition->gel.map.index : NONE,
					0,
					setup_texture->lod_bias);
				rasterizer_shader_set_texture_stage_usage(texture_stage_index, light_type_is_spherical(global_rasterizer_state.light.type) ? _texture_stage_usage_target_trilinear : _texture_stage_usage_border);
				break;

			case _shader_texture_extern_lightmap:
				if (rasterizer_lightmaps_available() && global_rasterizer_state.lightmap_bitmap_index != NONE)
				{
					structure_lightmap const *lightmap = global_structure_lightmap_get();
					structure_lightmap_group const *lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);

					rasterizer_set_texture((short)texture_stage_index, _bitmap_type_2d, _bitmap_usage_multiplicative, lightmap_group->bitmap_group.index, (short)global_rasterizer_state.lightmap_bitmap_index, setup_texture->lod_bias);
					rasterizer_set_texture_stage_usage(texture_stage_index, _texture_stage_usage_clamp);
				}
				else
				{
					match_vassert(THIS_FILE, 343, false, "shader uses lightmap texture but there are no lightmaps available");
				}
				break;

			default:
				match_unreachable(THIS_FILE, 347);
				break;
			}
		}
		else
		{
			rasterizer_submit_texture(texture_stage_index, NULL);
		}
	}
}

inline void rasterizer_shader_set_pixel_shader(long pixel_shader_type, XBOX_D3DPixelShaderDef const *pixel_shader_data, long constant_count, s_shader_setup_ps_constant const *constants)
{
	profile_function_enter(rasterizer_set_pixel_shader);

	if (pixel_shader_type == _pixel_shader_type_data)
	{
		match_assert(THIS_FILE, 367, pixel_shader_data!=NULL);

		if (pixel_shader_data != g_shader_submit_globals.pixel_shader_data)
		{
			g_shader_submit_globals.pixel_shader_data = pixel_shader_data;
			csmemcpy(&g_shader_submit_globals.pixel_shader, pixel_shader_data, sizeof(g_shader_submit_globals.pixel_shader));

			for (long constant_index = 0; constant_index < constant_count; constant_index++)
			{
				s_shader_setup_ps_constant const *constant = &constants[constant_index];
				unsigned long *address = (unsigned long *)((byte *)&g_shader_submit_globals.pixel_shader + constant->offset);

				*address = constant->value;
			}

			D3DDevice::SetPixelShaderProgram(&g_shader_submit_globals.pixel_shader);
		}
		else
		{
			for (long constant_index = 0; constant_index < constant_count; constant_index++)
			{
				s_shader_setup_ps_constant const *constant = &constants[constant_index];
				byte *address = (byte *)&g_shader_submit_globals.pixel_shader + constant->offset;
				unsigned long *destination = (unsigned long *)address;

				if (*destination != constant->value)
				{
					*destination = constant->value;
					D3DDevice::SetRenderState((D3DRENDERSTATETYPE)constant->render_state, constant->value);
				}
			}
		}
	}
	else
	{
		D3DPIXELSHADERDEF local_pixel_shader;

		csmemset(&local_pixel_shader, 0, sizeof(local_pixel_shader));
		g_shader_submit_globals.pixel_shader_data = NULL;

		switch (pixel_shader_type)
		{
		case _pixel_shader_type_bump_lightmap:
			rasterizer_shader_set_default_texture(0, _bitmap_type_2d, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(1, _bitmap_type_2d, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(1, _texture_stage_usage_target_trilinear);
			local_pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			local_pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			local_pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_V0 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_V1 | PS_INPUTMAPPING_EXPAND_NEGATE);
			local_pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_BIAS | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
			local_pixel_shader.PSConstant0[1] = 0xff0000;
			local_pixel_shader.PSConstant1[1] = 0xff00;
			local_pixel_shader.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C0, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C1);
			local_pixel_shader.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			local_pixel_shader.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_BIAS | PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			local_pixel_shader.PSConstant0[3] = 0xff;
			local_pixel_shader.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C0);
			local_pixel_shader.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
			local_pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
			break;

		case _pixel_shader_type_reflection_cube_map:
			rasterizer_shader_set_default_texture(0, _bitmap_type_2d, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(3, _bitmap_type_cube_map, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(3, _texture_stage_usage_target_trilinear);
			local_pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOT_STR_CUBE);
			local_pixel_shader.PSDotMapping = PS_DOTMAPPING(0, PS_DOTMAPPING_MINUS1_TO_1_D3D, PS_DOTMAPPING_MINUS1_TO_1_D3D, PS_DOTMAPPING_MINUS1_TO_1_D3D);
			local_pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
			local_pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T3);
			local_pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
			break;

		case _pixel_shader_type_bump_cube_maps:
			rasterizer_shader_set_default_texture(0, _bitmap_type_2d, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(1, _bitmap_type_cube_map, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(1, _texture_stage_usage_target_trilinear);
			rasterizer_shader_set_default_texture(2, _bitmap_type_cube_map, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(2, _texture_stage_usage_target_trilinear);
			rasterizer_shader_set_default_texture(3, _bitmap_type_cube_map, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(3, _texture_stage_usage_target_trilinear);
			local_pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP);
			local_pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			local_pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NEGATE);
			local_pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_BIAS | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
			local_pixel_shader.PSConstant0[1] = 0xff0000;
			local_pixel_shader.PSConstant1[1] = 0xff00;
			local_pixel_shader.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C0, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C1);
			local_pixel_shader.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			local_pixel_shader.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_BIAS | PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			local_pixel_shader.PSConstant0[3] = 0xff;
			local_pixel_shader.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_C0);
			local_pixel_shader.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
			local_pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
			break;

		case _pixel_shader_type_texture_accumulate:
			rasterizer_shader_set_default_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(1, _bitmap_type_2d, _bitmap_usage_detail);
			rasterizer_shader_set_texture_stage_usage(1, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(3, _bitmap_type_2d, _bitmap_usage_additive);
			rasterizer_shader_set_texture_stage_usage(3, _texture_stage_usage_wrap);
			local_pixel_shader.PSConstant0[0] = real_alpha_intensity_to_pixel32(PIN(stencilshadow_control.texture_specular, 0.0f, 1.0f), PIN(stencilshadow_control.texture_diffuse, 0.0f, 1.0f));
			local_pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_PROJECT2D);
			local_pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
			local_pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE_HALF, PS_REGISTER_C0, PS_REGISTER_T0);
			local_pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
			local_pixel_shader.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE_HALF, PS_REGISTER_C0, PS_REGISTER_T1);
			local_pixel_shader.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T1, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA);
			local_pixel_shader.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T1, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T3, PS_REGISTER_V0, PS_REGISTER_T3 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE);
			local_pixel_shader.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			local_pixel_shader.PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			local_pixel_shader.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
			local_pixel_shader.PSFinalCombinerConstant0 = 0xffffff;
			local_pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			local_pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_C0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
			break;

		case _pixel_shader_type_detail_textures:
			rasterizer_shader_set_default_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(1, _bitmap_type_2d, _bitmap_usage_detail);
			rasterizer_shader_set_texture_stage_usage(1, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(2, _bitmap_type_2d, _bitmap_usage_detail);
			rasterizer_shader_set_texture_stage_usage(2, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(3, _bitmap_type_2d, _bitmap_usage_detail);
			rasterizer_shader_set_texture_stage_usage(3, _texture_stage_usage_wrap);
			local_pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
			local_pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			local_pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T1, PS_REGISTER_T0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T2, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
			local_pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
			local_pixel_shader.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
			local_pixel_shader.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			local_pixel_shader.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
			local_pixel_shader.PSConstant0[2] = 0xff000000;
			local_pixel_shader.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T3, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE_HALF, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT);
			local_pixel_shader.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T3 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C0);
			local_pixel_shader.PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSConstant0[3] = 0xffffff;
			local_pixel_shader.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_C0);
			local_pixel_shader.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSFinalCombinerConstant0 = 0xffffffff;
			local_pixel_shader.PSFinalCombinerConstant1 = 0xffffffff;
			local_pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_C1);
			local_pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
			break;

		case _pixel_shader_type_environment_map:
		{
			rasterizer_shader_set_default_texture(0, _bitmap_type_2d, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_target_point);
			rasterizer_shader_set_default_texture(3, _bitmap_type_cube_map, _bitmap_usage_additive);
			rasterizer_shader_set_texture_stage_usage(3, _texture_stage_usage_target_trilinear);

			real_rgb_color reflection_color;

			reflection_color.red = PIN(global_window_parameters.camera.forward.i * 0.5f + 0.5f, 0.0f, 1.0f);
			reflection_color.green = PIN(global_window_parameters.camera.forward.j * 0.5f + 0.5f, 0.0f, 1.0f);
			reflection_color.blue = PIN(global_window_parameters.camera.forward.k * 0.5f + 0.5f, 0.0f, 1.0f);

			local_pixel_shader.PSConstant0[0] = real_rgb_color_to_pixel32(&reflection_color);
			local_pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOT_RFLCT_SPEC);
			local_pixel_shader.PSDotMapping = PS_DOTMAPPING(0, PS_DOTMAPPING_MINUS1_TO_1_D3D, PS_DOTMAPPING_MINUS1_TO_1_D3D, PS_DOTMAPPING_MINUS1_TO_1_D3D);
			local_pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(6, PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			local_pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_C0 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_T3, PS_REGISTER_T3);
			local_pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			local_pixel_shader.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			local_pixel_shader.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_R1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			local_pixel_shader.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_ONE, PS_REGISTER_ONE);
			local_pixel_shader.PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_R1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			local_pixel_shader.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSConstant0[3] = 0;
			local_pixel_shader.PSAlphaInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
			local_pixel_shader.PSAlphaOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTLEFT_1 | PS_COMBINEROUTPUT_AB_CD_MUX);
			local_pixel_shader.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0);
			local_pixel_shader.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSConstant0[4] = 0;
			local_pixel_shader.PSAlphaInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA);
			local_pixel_shader.PSAlphaOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSRGBInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_C0);
			local_pixel_shader.PSRGBOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSRGBInputs[5] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R1, PS_REGISTER_R0, PS_REGISTER_T3);
			local_pixel_shader.PSRGBOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSFinalCombinerConstant0 = real_alpha_to_pixel32(stencilshadow_control.ambient_envmap);
			local_pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			local_pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			break;
		}

		case _pixel_shader_type_environment_map_bumped:
			rasterizer_shader_set_default_texture(0, _bitmap_type_2d, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_target_point);
			rasterizer_shader_set_default_texture(2, _bitmap_type_cube_map, _bitmap_usage_vector);
			rasterizer_shader_set_texture_stage_usage(2, _texture_stage_usage_target_trilinear);
			rasterizer_shader_set_default_texture(3, _bitmap_type_cube_map, _bitmap_usage_additive);
			rasterizer_shader_set_texture_stage_usage(3, _texture_stage_usage_target_trilinear);
			local_pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP);
			local_pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(6, PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			local_pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T3, PS_REGISTER_T3);
			local_pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			local_pixel_shader.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_R0);
			local_pixel_shader.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_R1, PS_REGISTER_R1 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V0 | PS_CHANNEL_ALPHA);
			local_pixel_shader.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_ONE, PS_REGISTER_ONE);
			local_pixel_shader.PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_R1, PS_REGISTER_R1 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1 | PS_CHANNEL_ALPHA);
			local_pixel_shader.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_T2, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSConstant0[3] = 0;
			local_pixel_shader.PSAlphaInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
			local_pixel_shader.PSAlphaOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTLEFT_1 | PS_COMBINEROUTPUT_AB_CD_MUX);
			local_pixel_shader.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0);
			local_pixel_shader.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSConstant0[4] = 0;
			local_pixel_shader.PSAlphaInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T1, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T2);
			local_pixel_shader.PSAlphaOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSRGBInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_C0);
			local_pixel_shader.PSRGBOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSRGBInputs[5] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R1, PS_REGISTER_R0, PS_REGISTER_T3);
			local_pixel_shader.PSRGBOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSFinalCombinerConstant0 = real_alpha_to_pixel32(stencilshadow_control.ambient_envmap);
			local_pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			local_pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			break;

		case _pixel_shader_type_light:
		case _pixel_shader_type_light_specular:
		case _pixel_shader_type_light_diffuse:
		{
			unsigned long diffuse_contrast_input[] =
			{
				PS_REGISTER_R0,
				PS_REGISTER_R0 | PS_CHANNEL_ALPHA,
				PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT,
				PS_REGISTER_T0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT
			};
			unsigned long specular_contrast_table[] =
			{
				PS_REGISTER_ONE,
				PS_REGISTER_R0,
				PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT,
				PS_REGISTER_T0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT
			};
			unsigned long stage3_table[] =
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
			unsigned long rgb4_inputs[] =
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
			unsigned long stage5_registers[] =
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
			unsigned long output_registers[] =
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
			unsigned long pad3_lookup[] =
			{
				PS_REGISTER_R1,
				PS_REGISTER_R1 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT
			};
			bool projective = !light_type_is_spherical(global_rasterizer_state.light.type);
			bool is_projected = !light_type_is_spherical(global_rasterizer_state.light.type);
			long light_diffuse_contrast = global_rasterizer_state.light.definition->falloff.diffuse_contrast;
			long light_specular_contrast = global_rasterizer_state.light.definition->falloff.specular_contrast;
			long mask_index = 0;
			long pad3_index = PIN(rasterizer_debug_options.pad3, 0, 1);

			if (pixel_shader_type == _pixel_shader_type_light_specular)
			{
				mask_index = 10;
			}

			if (pixel_shader_type == _pixel_shader_type_light_diffuse)
			{
				mask_index = 3;
			}

			local_pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP, projective ? PS_TEXTUREMODES_PASSTHRU : PS_TEXTUREMODES_PROJECT3D);
			local_pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(6, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			local_pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL);
			local_pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
			local_pixel_shader.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_HALFBIAS_NEGATE);
			local_pixel_shader.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
			local_pixel_shader.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_ONE, PS_REGISTER_R1, PS_REGISTER_ONE);
			local_pixel_shader.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V0, PS_COMBINEROUTPUT_SHIFTLEFT_2);
			local_pixel_shader.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_V0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_ONE);
			local_pixel_shader.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_T1, PS_COMBINEROUTPUT_SHIFTLEFT_1);
			local_pixel_shader.PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T0, is_projected ? PS_REGISTER_T3 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT : PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
			local_pixel_shader.PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSConstant0[3] = 0xff00;
			local_pixel_shader.PSConstant1[3] = 0xff;
			local_pixel_shader.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_C1, PS_REGISTER_V0 | PS_CHANNEL_ALPHA);
			local_pixel_shader.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_V1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSAlphaInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R1 | PS_INPUTMAPPING_EXPAND_NEGATE, PS_REGISTER_T1, stage3_table[mask_index]);
			local_pixel_shader.PSAlphaOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSConstant0[4] = real_alpha_intensity_to_pixel32(1.0f, 0.25f);
			local_pixel_shader.PSRGBInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_V1, specular_contrast_table[light_specular_contrast], PS_REGISTER_T1 | PS_CHANNEL_ALPHA, rgb4_inputs[mask_index]);
			local_pixel_shader.PSRGBOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_V1, PS_REGISTER_T2, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSAlphaInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_R0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_SIGNED_NEGATE, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
			local_pixel_shader.PSAlphaOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTLEFT_2);
			local_pixel_shader.PSConstant0[5] = 0xff0000;
			local_pixel_shader.PSRGBInputs[5] = PS_COMBINERINPUTS(PS_REGISTER_V0, diffuse_contrast_input[light_diffuse_contrast], PS_REGISTER_C0, pad3_lookup[pad3_index]);
			local_pixel_shader.PSRGBOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSAlphaInputs[5] = PS_COMBINERINPUTS(PS_REGISTER_T2, stage5_registers[mask_index], PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			local_pixel_shader.PSAlphaOutputs[5] = PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_V1, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_V0);
			local_pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, output_registers[mask_index], PS_REGISTER_T3, PS_REGISTER_ZERO);
			break;
		}

		case _pixel_shader_type_light_utility:
		{
			unsigned long gel_inputs[] =
			{
				PS_REGISTER_ZERO,
				PS_REGISTER_ONE,
				PS_REGISTER_T3 | PS_CHANNEL_ALPHA,
				PS_REGISTER_T3
			};
			unsigned long overbrighten_shifts[] =
			{
				PS_COMBINEROUTPUT_IDENTITY,
				PS_COMBINEROUTPUT_SHIFTLEFT_1,
				PS_COMBINEROUTPUT_SHIFTLEFT_2
			};
			bool projective = !light_type_is_spherical(global_rasterizer_state.light.type);
			long gel_specular_mask = global_rasterizer_state.light.definition->gel.specular_mask;
			long overbright = global_rasterizer_state.light.overbrighten_scale;

			local_pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, projective ? PS_TEXTUREMODES_PROJECT2D : PS_TEXTUREMODES_CUBEMAP);
			local_pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(5, PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			local_pixel_shader.PSConstant0[0] = 0xff00;
			local_pixel_shader.PSConstant1[0] = 0xff0000;
			local_pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T1, PS_REGISTER_C0, PS_REGISTER_T1, PS_REGISTER_C1);
			local_pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
			local_pixel_shader.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T1, PS_REGISTER_ONE, PS_REGISTER_T1, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
			local_pixel_shader.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSConstant0[1] = real_rgb_color_to_pixel32(&global_rasterizer_state.light.constants.diffuse_color);
			local_pixel_shader.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_T3);
			local_pixel_shader.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT);
			local_pixel_shader.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_V1);
			local_pixel_shader.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V1, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSConstant0[3] = real_rgb_color_to_pixel32(&global_rasterizer_state.light.constants.specular_color);
			local_pixel_shader.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_V1, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			local_pixel_shader.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_V1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSRGBInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_V1, gel_inputs[gel_specular_mask]);
			local_pixel_shader.PSRGBOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, overbrighten_shifts[overbright]);
			local_pixel_shader.PSAlphaInputs[4] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_T2, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0);
			local_pixel_shader.PSAlphaOutputs[4] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_EF_PROD);
			local_pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			break;
		}

		case _pixel_shader_type_texture:
			rasterizer_shader_set_default_texture(0, _bitmap_type_2d, _bitmap_usage_additive);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_wrap);
			local_pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			local_pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
			local_pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			local_pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
			break;

		case _pixel_shader_type_self_illumination:
			rasterizer_shader_set_default_texture(0, _bitmap_type_cube_map, _bitmap_usage_additive);
			rasterizer_shader_set_texture_stage_usage(0, _texture_stage_usage_target_trilinear);
			rasterizer_shader_set_default_texture(1, _bitmap_type_2d, _bitmap_usage_additive);
			rasterizer_shader_set_texture_stage_usage(1, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(2, _bitmap_type_2d, _bitmap_usage_additive);
			rasterizer_shader_set_texture_stage_usage(2, _texture_stage_usage_wrap);
			rasterizer_shader_set_default_texture(3, _bitmap_type_2d, _bitmap_usage_additive);
			rasterizer_shader_set_texture_stage_usage(3, _texture_stage_usage_wrap);
			local_pixel_shader.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
			local_pixel_shader.PSCombinerCount = PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			local_pixel_shader.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_T3, PS_REGISTER_C1);
			local_pixel_shader.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T3, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			local_pixel_shader.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_T3, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_T2, PS_REGISTER_C0);
			local_pixel_shader.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			local_pixel_shader.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_T3, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_R0);
			local_pixel_shader.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
			break;

		default:
			match_unreachable(THIS_FILE, 848);
			break;
		}

		for (long constant_index = 0; constant_index < constant_count; constant_index++)
		{
			s_shader_setup_ps_constant const *constant = &constants[constant_index];
			unsigned long *address = (unsigned long *)((byte *)&local_pixel_shader + constant->offset);

			*address = constant->value;
		}

		if (csmemcmp(&local_pixel_shader, &g_shader_submit_globals.pixel_shader, sizeof(local_pixel_shader)) != 0)
		{
			csmemcpy(&g_shader_submit_globals.pixel_shader, &local_pixel_shader, sizeof(g_shader_submit_globals.pixel_shader));
			D3DDevice::SetPixelShaderProgram(&g_shader_submit_globals.pixel_shader);
		}
	}

	profile_function_exit(rasterizer_set_pixel_shader);
}

void rasterizer_shader_submit(s_shader_setup_data const *data)
{
	profile_function_enter(rasterizer_shader_submit);

	rasterizer_shader_set_pixel_shader(data->pixel_shader_type, data->pixel_shader_data, data->ps_constant_count, data->ps_constants);

	s_shader_setup_state const *state = data->states;

	for (long state_index = 0; state_index < data->state_count; state_index++)
	{
		if (state->texture_stage == NONE)
		{
			unsigned long value = state->value;

			if (state->state == D3DRS_ZENABLE && (state->value == D3DZB_TRUE || state->value == D3DZB_USEW))
			{
				value = D3DZB_USEW;
			}

			rasterizer_shader_set_render_state(state->state, value);
		}
		else
		{
			rasterizer_shader_set_texture_stage_state(state->texture_stage, state->state, state->value);
		}

		state++;
	}

	state = data->override_states;

	for (long override_state_index = 0; override_state_index < data->override_state_count; override_state_index++)
	{
		if (state->texture_stage == NONE)
		{
			rasterizer_shader_set_render_state(state->state, state->value);
		}
		else
		{
			rasterizer_shader_set_texture_stage_state(state->texture_stage, state->state, state->value);
		}

		state++;
	}

	for (long texture_index = 0; texture_index < data->texture_count; texture_index++)
	{
		rasterizer_shader_set_texture(texture_index, &data->textures[texture_index]);
	}

	for (long vs_Vn_constant_index = 0; vs_Vn_constant_index < data->vs_Vn_constant_count; vs_Vn_constant_index++)
	{
		s_shader_setup_vs_Vn_constant const *vs_Vn_constant = &data->vs_Vn_constants[vs_Vn_constant_index];

		D3DDevice::SetVertexData4f(
			vs_Vn_constant->register_index,
			data->vs_constants[vs_Vn_constant->constant_index].i,
			data->vs_constants[vs_Vn_constant->constant_index].j,
			data->vs_constants[vs_Vn_constant->constant_index].k,
			data->vs_constants[vs_Vn_constant->constant_index].l);
	}

	for (long vs_Cn_constant_index = 0; vs_Cn_constant_index < data->vs_Cn_constant_count; vs_Cn_constant_index++)
	{
		s_shader_setup_vs_Cn_constant const *vs_Cn_constant = &data->vs_Cn_constants[vs_Cn_constant_index];

		D3DDevice::SetVertexShaderConstant(vs_Cn_constant->register_index, &data->vs_constants[vs_Cn_constant->constant_index], vs_Cn_constant->count);
		csmemcpy(&g_shader_submit_globals.vertex_shader_constants[vs_Cn_constant->register_index + 96], &data->vs_constants[vs_Cn_constant->constant_index], vs_Cn_constant->count * sizeof(real_vector4d));
	}

	profile_function_exit(rasterizer_shader_submit);
}

void rasterizer_shader_submit_initialize(void)
{
	profile_function_enter(rasterizer_shader_submit_initialize);

	for (long state_index = 0; state_index < D3DRS_MAX; state_index++)
	{
		D3DDevice::GetRenderState((D3DRENDERSTATETYPE)state_index, &g_shader_submit_default_states.render_states[state_index]);
		g_shader_submit_globals.render_states[state_index] = g_shader_submit_default_states.render_states[state_index];
	}

	for (long texture_stage = 0; texture_stage < k_maximum_shader_submit_textures; texture_stage++)
	{
		g_shader_submit_globals.textures[texture_stage].bitmap_group_index = NONE;
		g_shader_submit_globals.textures[texture_stage].bitmap_index = NONE;
		g_shader_submit_globals.textures[texture_stage].texture_extern = NONE;
		rasterizer_submit_texture(texture_stage, NULL);

		for (long state_index = 0; state_index < D3DTSS_MAX; state_index++)
		{
			D3DDevice::GetTextureStageState(texture_stage, (D3DTEXTURESTAGESTATETYPE)state_index, &g_shader_submit_default_states.texture_stage_states[texture_stage][state_index]);
			g_shader_submit_globals.textures[texture_stage].states[state_index] = g_shader_submit_default_states.texture_stage_states[texture_stage][state_index];
		}
	}

	g_shader_submit_globals.pixel_shader_data = NULL;

	profile_function_exit(rasterizer_shader_submit_initialize);
}

void rasterizer_shader_submit_set_to_default_state(void)
{
	g_shader_submit_globals.pixel_shader_data = NULL;

	for (long state_index = 0; state_index < D3DRS_MAX; state_index++)
	{
		rasterizer_shader_set_render_state(state_index, g_shader_submit_default_states.render_states[state_index]);
	}

	for (long texture_stage = 0; texture_stage < k_maximum_shader_submit_textures; texture_stage++)
	{
		rasterizer_submit_texture(texture_stage, NULL);

		for (long state_index = 0; state_index < D3DTSS_MAX; state_index++)
		{
			rasterizer_shader_set_texture_stage_state(texture_stage, state_index, g_shader_submit_default_states.texture_stage_states[texture_stage][state_index]);
		}
	}
}

/* Which vertex streams a layer needs. */
static unsigned long rasterizer_shader_get_stream_flags(long layer_index, long lighting_model, long lightmap_type)
{
	unsigned long flags = NONE;

	match_assert(THIS_FILE, 1011, layer_index!=_render_layer_none);

	switch (layer_index)
	{
	case _render_layer_texaccum:
	case _render_layer_self_illumination:
		flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_texcoord_bit);
		break;

	case _render_layer_lightaccum:
		flags = FLAG(_shader_stream_position_bit);
		break;

	case _render_layer_transparent:
		flags = 0;
		break;
	}

	if (flags == NONE)
	{
		if (lighting_model == _shader_lighting_model_accumulated_bump)
		{
			switch (global_rasterizer_state.pass_index)
			{
			case _render_layer_bumpaccum:
				flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_node_weights_bit) | FLAG(_shader_stream_tangent_space_bit) | FLAG(_shader_stream_texcoord_bit);
				break;

			case _render_layer_environment_map:
			case _render_layer_lightaccum_utility:
				flags = FLAG(_shader_stream_position_bit);
				break;

			case _render_layer_lightmap_indirect:
				switch (lightmap_type)
				{
				case _shader_lightmap_type_texture:
					flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_lightmap_texcoord_bit) | FLAG(_shader_stream_incident_radiosity_bit);
					break;

				case _shader_lightmap_type_section_texture:
					flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_lightmap_section_texcoord_bit) | FLAG(_shader_stream_incident_radiosity_bit);
					break;

				case _shader_lightmap_type_constant:
					flags = FLAG(_shader_stream_position_bit);
					break;

				default:
					match_unreachable(THIS_FILE, 1059);
					break;
				}
				break;
			}
		}
		else if (lighting_model == _shader_lighting_model_bump)
		{
			switch (global_rasterizer_state.pass_index)
			{
			case _render_layer_bumpaccum:
				flags = 0;
				break;

			case _render_layer_lightmap_indirect:
			case _render_layer_environment_map:
			case _render_layer_lightaccum_utility:
				flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_node_weights_bit) | FLAG(_shader_stream_tangent_space_bit) | FLAG(_shader_stream_texcoord_bit);
				break;
			}
		}
		else if (lighting_model == _shader_lighting_model_no_bump)
		{
			switch (global_rasterizer_state.pass_index)
			{
			case _render_layer_bumpaccum:
			case _render_layer_environment_map:
				flags = 0;
				break;

			case _render_layer_lightmap_indirect:
				flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_texcoord_bit);
				break;

			case _render_layer_lightaccum_utility:
				flags = FLAG(_shader_stream_position_bit) | FLAG(_shader_stream_node_weights_bit) | FLAG(_shader_stream_tangent_space_bit) | FLAG(_shader_stream_texcoord_bit);
				break;
			}
		}
	}

	match_assert(THIS_FILE, 1100, flags!=NONE);

	return flags;
}

static long rasterizer_shader_get_vertex_shader_index(long layer_index, long lighting_model, long lightmap_type, long geometry_classification, long maximum_nodes_per_vertex)
{
	long result = NONE;
	unsigned long debug_marker = 0;
	long vertex_shader_class;

	switch (geometry_classification)
	{
	case _geometry_classification_world:
		vertex_shader_class = _vertex_shader_class_worldspace;
		break;

	case _geometry_classification_rigid:
		vertex_shader_class = _vertex_shader_class_rigid;
		break;

	case _geometry_classification_rigid_boned:
		vertex_shader_class = _vertex_shader_class_rigid_boned;
		break;

	case _geometry_classification_skinned:
		vertex_shader_class = maximum_nodes_per_vertex + _vertex_shader_class_rigid_boned;
		break;

	default:
		match_unreachable(THIS_FILE, 1148);
		break;
	}

	switch (layer_index)
	{
	case _render_layer_bumpaccum:
	{
		long vertex_shader_indices[] = { 27, 21, 22, 23, 24, 25, 26 };

		result = vertex_shader_indices[vertex_shader_class];
		break;
	}

	case _render_layer_lightmap_indirect:
		switch (lightmap_type)
		{
		case _shader_lightmap_type_texture:
			switch (lighting_model)
			{
			case _shader_lighting_model_accumulated_bump:
			{
				long vertex_shader_indices[] = { 131, 129, 130, 131, 131, 131, 131 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			case _shader_lighting_model_bump:
			{
				long vertex_shader_indices[] = { 118, 112, 113, 114, 115, 116, 117 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			case _shader_lighting_model_no_bump:
			{
				long vertex_shader_indices[] = { 101, 99, 100, 101, 101, 101, 101 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			default:
				match_unreachable(THIS_FILE, 1176);
				break;
			}
			break;

		case _shader_lightmap_type_section_texture:
			switch (lighting_model)
			{
			case _shader_lighting_model_accumulated_bump:
			{
				long vertex_shader_indices[] = { 134, 132, 133, 134, 134, 134, 134 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			case _shader_lighting_model_bump:
			{
				long vertex_shader_indices[] = { 125, 119, 120, 121, 122, 123, 124 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			case _shader_lighting_model_no_bump:
			{
				long vertex_shader_indices[] = { 104, 102, 103, 104, 104, 104, 104 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			default:
				match_unreachable(THIS_FILE, 1196);
				break;
			}
			break;

		case _shader_lightmap_type_constant:
			switch (lighting_model)
			{
			case _shader_lighting_model_accumulated_bump:
			{
				long vertex_shader_indices[] = { 128, 126, 127, 128, 128, 128, 128 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			case _shader_lighting_model_bump:
			{
				long vertex_shader_indices[] = { 111, 105, 106, 107, 108, 109, 110 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			case _shader_lighting_model_no_bump:
			{
				long vertex_shader_indices[] = { 98, 92, 93, 98, 98, 98, 98 };

				result = vertex_shader_indices[vertex_shader_class];
				break;
			}

			default:
				match_unreachable(THIS_FILE, 1216);
				break;
			}
			break;

		default:
			match_unreachable(THIS_FILE, 1221);
			break;
		}
		break;

	case _render_layer_texaccum:
	{
		long vertex_shader_indices[] = { 149, 147, 148, 149, 149, 149, 149 };

		result = vertex_shader_indices[vertex_shader_class];
		break;
	}

	case _render_layer_self_illumination:
	{
		long vertex_shader_indices[] = { 71, 69, 70, 71, 71, 71, 71 };

		result = vertex_shader_indices[vertex_shader_class];
		break;
	}

	case _render_layer_lightaccum_utility:
		if (light_type_is_spherical(global_rasterizer_state.light.type))
		{
			if (lighting_model == _shader_lighting_model_accumulated_bump)
			{
				long vertex_shader_indices[] = { 68, 62, 63, 68, 68, 68, 68 };

				result = vertex_shader_indices[vertex_shader_class];
			}
			else
			{
				long vertex_shader_indices[] = { 54, 48, 49, 50, 51, 52, 53 };

				result = vertex_shader_indices[vertex_shader_class];
			}
		}
		else
		{
			if (lighting_model == _shader_lighting_model_accumulated_bump)
			{
				long vertex_shader_indices[] = { 61, 55, 56, 61, 61, 61, 61 };

				result = vertex_shader_indices[vertex_shader_class];
			}
			else
			{
				long vertex_shader_indices[] = { 47, 41, 42, 43, 44, 45, 46 };

				result = vertex_shader_indices[vertex_shader_class];
			}
		}
		break;

	case _render_layer_lightaccum:
		if (light_type_is_spherical(global_rasterizer_state.light.type))
		{
			long vertex_shader_indices[] = { 40, 38, 39, 40, 40, 40, 40 };

			result = vertex_shader_indices[vertex_shader_class];
		}
		else
		{
			long vertex_shader_indices[] = { 37, 35, 36, 37, 37, 37, 37 };

			result = vertex_shader_indices[vertex_shader_class];
		}
		break;

	case _render_layer_environment_map:
		if (lighting_model == _shader_lighting_model_accumulated_bump)
		{
			debug_marker = 0x201;

			long vertex_shader_indices[] = { 81, 79, 80, 81, 81, 81, 81 };

			result = vertex_shader_indices[vertex_shader_class];
		}
		else
		{
			long vertex_shader_indices[] = { 78, 72, 73, 74, 75, 76, 77 };

			result = vertex_shader_indices[vertex_shader_class];
		}
		break;

	default:
		match_unreachable(THIS_FILE, 1283);
		break;
	}

	D3DDevice::SetDebugMarker(debug_marker);

	return result;
}

void rasterizer_shader_program_frontend(long layer_index, long lighting_model, long lightmap_type, geometry_section_info const *section_info, geometry_section const *section, rasterizer_vertex_buffer const *skinned_position_buffer, structure_lightmap_section *lightmap_section)
{
	long vertex_buffer_count = 0;

	match_assert(THIS_FILE, 1305, layer_index!=_render_layer_none);

	unsigned long flags = rasterizer_shader_get_stream_flags(layer_index, lighting_model, lightmap_type);
	long vertex_shader_index = rasterizer_shader_get_vertex_shader_index(layer_index, lighting_model, lightmap_type, section_info->geometry_classification_OLD, (byte)section_info->opaque_maximum_nodes_per_vertex);

	if (vertex_shader_index != NONE)
	{
		rasterizer_submit_vertex_shader_code((short)vertex_shader_index);
	}
	else
	{
		match_vwarn(THIS_FILE, 1322, false, "no vertex shader - this is bad");
	}

	if (section_info->geometry_classification_OLD == _geometry_classification_skinned)
	{
		match_assert(THIS_FILE, 1330, skinned_position_buffer!=NULL);

		rasterizer_submit_stream_and_declaration((D3DVertexBuffer *)skinned_position_buffer->hardware_format, 12, 12, rasterizer_vertex_get_declaration(1));
		vertex_buffer_count++;
	}
	else if (section->vertex_buffers_OLD[_geometry_vertex_buffer_position].count > 0)
	{
		rasterizer_submit_vertex_buffer(&section->vertex_buffers_OLD[_geometry_vertex_buffer_position]);
		vertex_buffer_count++;
	}

	if (TEST_BIT(flags, _shader_stream_node_weights_bit) && section_info->geometry_classification_OLD == _geometry_classification_skinned && section->vertex_buffers_OLD[_geometry_vertex_buffer_position].count > 0)
	{
		rasterizer_submit_vertex_buffer(&section->vertex_buffers_OLD[_geometry_vertex_buffer_position]);
		vertex_buffer_count++;
	}

	if (TEST_BIT(flags, _shader_stream_tangent_space_bit) && section->vertex_buffers_OLD[_geometry_vertex_buffer_tangent_space].count > 0)
	{
		rasterizer_submit_vertex_buffer(&section->vertex_buffers_OLD[_geometry_vertex_buffer_tangent_space]);
		vertex_buffer_count++;
	}

	if (TEST_BIT(flags, _shader_stream_texcoord_bit) && section->vertex_buffers_OLD[_geometry_vertex_buffer_texcoord].count > 0)
	{
		rasterizer_submit_vertex_buffer(&section->vertex_buffers_OLD[_geometry_vertex_buffer_texcoord]);
		vertex_buffer_count++;
	}

	if (lightmap_section && (lightmap_section->type == 0 || lightmap_section->type == 1) && geometry_cache_block_load(&lightmap_section->block_info))
	{
		structure_lightmap_section_data const *lightmap_section_data = structure_lightmap_section_get_cached_data(lightmap_section);

		if (TEST_BIT(flags, _shader_stream_incident_radiosity_bit) && lightmap_section_data->incident_radiosity_vertex_buffer.count > 0)
		{
			rasterizer_submit_vertex_buffer(&lightmap_section_data->incident_radiosity_vertex_buffer);
		}

		if (TEST_BIT(flags, _shader_stream_lightmap_section_texcoord_bit) && lightmap_section_data->texcoord_vertex_buffer.count > 0)
		{
			rasterizer_submit_vertex_buffer(&lightmap_section_data->texcoord_vertex_buffer);
		}
	}
	else
	{
		if (TEST_BIT(flags, _shader_stream_lightmap_texcoord_bit) && section->lightmap_texcoord_vertex_buffer.count > 0)
		{
			rasterizer_submit_vertex_buffer(&section->lightmap_texcoord_vertex_buffer);
			vertex_buffer_count++;
		}

		if (TEST_BIT(flags, _shader_stream_incident_radiosity_bit) && section->incident_radiosity_vertex_buffer.count > 0)
		{
			rasterizer_submit_vertex_buffer(&section->incident_radiosity_vertex_buffer);
			vertex_buffer_count++;
		}
	}

	if (vertex_buffer_count > 0)
	{
		rasterizer_submit_stream_and_declaration_flush();
	}
}
