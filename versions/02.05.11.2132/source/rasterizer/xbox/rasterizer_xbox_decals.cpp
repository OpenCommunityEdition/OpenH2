/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "effects/decal_definitions.h"
#include "effects/decals.h"
#include "math/color_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "rasterizer/rasterizer_decals.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "saved_games/game_state.h"
#include "shaders/shader_definitions.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_decals.cpp"

enum
{
	MAXIMUM_DECAL_VERTICES_PER_MAP = 10240
};

/* the profiles of the old rasterizer's decal layers, with the names of Halo 1: e_rasterizer_profile has them after
   k_rasterizer_profile_count, as _rasterizer_profile_old_environment_decals_* */
enum
{
	_rasterizer_profile_environment_decals_light = 25,
	_rasterizer_profile_environment_decals_alpha_tested,
	_rasterizer_profile_environment_decals_primary = 28,
	_rasterizer_profile_environment_decals_secondary,
	_rasterizer_profile_environment_decals_water = 39
};

/* ---------- macros */

#define RED32(color) PIXEL32_RED(color)
#define GREEN32(color) PIXEL32_GREEN(color)
#define BLUE32(color) PIXEL32_BLUE(color)

/* ---------- globals */

static short local_layer = 0;
static long local_bitmap_group_index = 0;
static short local_bitmap_index = 0;
static short local_framebuffer_blend_function = 0;
static IDirect3DVertexBuffer8 *local_d3d_vertex_buffer = NULL;
static lruv_cache *local_vertex_cache = NULL;
static bool locked_warning_issued = false;
static bool permanent_warning_issued = false;
static bool local_filthy_decal_fog_hack_enabled = false;

static long last_decal_index_queried_by_lruv_cache = NONE;

/* ---------- private code */

static void rasterizer_decal_vertices_purge_proc(long cache_index)
{
	long decal_index = cache_index;

	match_assert(THIS_FILE, 32, lruv_has_locked_proc(local_vertex_cache));
	match_assert(THIS_FILE, 33, decal_index);
	match_assert(THIS_FILE, 34, decal_index!=NONE);
	match_assert(THIS_FILE, 35, decal_index!=0);

	if (TEST_FLAG(decal_get(decal_index)->flags, _decal_locked_bit) && !locked_warning_issued)
	{
		error(_error_silent, "### ERROR decals: deleting locked decal (#%d, queried=#%d) in rasterizer -- tell Bernie!!", decal_index, last_decal_index_queried_by_lruv_cache);
		locked_warning_issued = true;
	}

	if (TEST_FLAG(decal_get(decal_index)->flags, _decal_permanent_bit) && !permanent_warning_issued)
	{
		error(_error_silent, "### ERROR decals: deleting permanent decal (#%d, queried=#%d) in rasterizer -- tell Bernie!!", decal_index, last_decal_index_queried_by_lruv_cache);
		permanent_warning_issued = true;
	}

	decal_delete(decal_index);
}

static bool rasterizer_decal_vertices_locked_proc(long cache_index)
{
	long decal_index = cache_index;
	bool locked = false;
	word flags;

	match_assert(THIS_FILE, 74, decal_index);
	match_assert(THIS_FILE, 75, decal_index!=NONE);
	match_assert(THIS_FILE, 76, decal_index!=0);

	flags = decal_get(decal_index)->flags;
	locked = TEST_FLAG(flags, _decal_locked_bit) || TEST_FLAG(flags, _decal_permanent_bit);

	last_decal_index_queried_by_lruv_cache = decal_index;

	return locked;
}

/* ---------- public code */

void rasterizer_decals_initialize(void)
{
	match_assert(THIS_FILE, 92, global_d3d_device);

	local_d3d_vertex_buffer = (IDirect3DVertexBuffer8 *)match_malloc(THIS_FILE, 94, sizeof(IDirect3DVertexBuffer8));
	match_assert(THIS_FILE, 95, local_d3d_vertex_buffer);
	local_d3d_vertex_buffer->Common = D3DCOMMON_TYPE_VERTEXBUFFER | 1;
	local_d3d_vertex_buffer->Data = (unsigned long)game_state_gpu_malloc("decal vertices", NULL, MAXIMUM_DECAL_VERTICES_PER_MAP * sizeof(decal_vertex));
	local_d3d_vertex_buffer->D3DResource::Lock = 0;
	match_assert(THIS_FILE, 99, local_d3d_vertex_buffer->Data);

	IDirect3DVertexBuffer8_Register(local_d3d_vertex_buffer, NULL);

	local_vertex_cache = lruv_new_with_allocator(
		game_state_malloc,
		"decal vertex cache",
		MAXIMUM_DECAL_VERTICES_PER_MAP * sizeof(decal_vertex) / 64,
		6,
		MAXIMUM_DECALS_PER_MAP,
		rasterizer_decal_vertices_purge_proc,
		rasterizer_decal_vertices_locked_proc,
		NULL);
	match_assert(THIS_FILE, 111, local_vertex_cache);
}

void rasterizer_decals_update_function_pointers(void)
{
	match_assert(THIS_FILE, 121, local_vertex_cache);

	lruv_update_function_pointers(local_vertex_cache, rasterizer_decal_vertices_purge_proc, rasterizer_decal_vertices_locked_proc);
}

void rasterizer_decals_initialize_for_new_map(void)
{
}

void rasterizer_decals_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 136, local_vertex_cache);

	decals_unlock(true);
	lruv_flush(local_vertex_cache);
}

void rasterizer_decals_flush(void)
{
	match_assert(THIS_FILE, 147, local_vertex_cache);

	decals_unlock(false);
	lruv_flush(local_vertex_cache);
}

void rasterizer_decals_dispose(void)
{
	match_assert(THIS_FILE, 158, local_vertex_cache);
	match_assert(THIS_FILE, 159, local_d3d_vertex_buffer);
	match_assert(THIS_FILE, 160, global_d3d_device);

	if (local_d3d_vertex_buffer)
	{
		IDirect3DVertexBuffer8_Release(local_d3d_vertex_buffer);
		local_d3d_vertex_buffer = NULL;
	}

	lruv_delete(local_vertex_cache);
}

void rasterizer_decal_vertices_begin_update(void)
{
	lruv_idle(local_vertex_cache);
}

void rasterizer_decal_vertices_end_update(void)
{
}

long rasterizer_decal_vertices_new(long cache_size)
{
	match_assert(THIS_FILE, 209, cache_size>sizeof(struct decal_vertex));
	match_assert(THIS_FILE, 210, cache_size%sizeof(struct decal_vertex)==0);

	return lruv_block_new(local_vertex_cache, cache_size, 0);
}

void *rasterizer_decal_vertices_lock(long cache_index, long cache_size)
{
	bool success = true;
	void *result = NULL;

	match_assert(THIS_FILE, 222, cache_index!=NONE);
	match_assert(THIS_FILE, 223, local_vertex_cache);
	match_assert(THIS_FILE, 224, global_d3d_device);

	{
		unsigned long cache_offset = lruv_block_get_address(local_vertex_cache, cache_index);

		rasterizer_profile_lock_begin(_rasterizer_lock_decal_vertices);
		RASTERIZER_XBOX_CALL(236, IDirect3DVertexBuffer8_Lock(local_d3d_vertex_buffer, cache_offset, cache_size, (unsigned char**)&result, D3DLOCK_READONLY));
		rasterizer_profile_lock_end();
	}

	if (!success)
	{
		error(_error_silent, "### ERROR failed to lock decal vertex buffer");
		result = NULL;
	}

	return result;
}

void rasterizer_decal_vertices_unlock(void)
{
	bool success = true;

	RASTERIZER_XBOX_CALL(254, IDirect3DVertexBuffer8_Unlock(local_d3d_vertex_buffer));

	if (!success)
	{
		error(_error_silent, "### ERROR failed to unlock decal vertex buffer");
	}
}

void rasterizer_decal_vertices_delete(long cache_index)
{
	match_assert(THIS_FILE, 267, cache_index!=NONE);
	match_assert(THIS_FILE, 268, local_vertex_cache);

	lruv_block_delete(local_vertex_cache, cache_index);
}

void rasterizer_decals_begin(long layer)
{
	bool success = true;

	match_assert(THIS_FILE, 288, global_d3d_device);

	{
		short const decal_profiles[NUMBER_OF_DECAL_LAYERS] =
		{
			_rasterizer_profile_environment_decals_primary,
			_rasterizer_profile_environment_decals_secondary,
			_rasterizer_profile_environment_decals_light,
			_rasterizer_profile_environment_decals_alpha_tested,
			_rasterizer_profile_environment_decals_water
		};
		if (layer>=0 && layer<NUMBER_OF_DECAL_LAYERS)
		{
			rasterizer_profile_begin(decal_profiles[layer]);
		}
	}

	local_layer = (short)layer;

	if (layer == _decal_layer_light)
	{
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	}
	else
	{
		rasterizer_set_target(_rasterizer_target_texture_accumulate, 0, true);
	}

	if (!rasterizer_debug_options.mode && rasterizer_debug_options.decals)
	{
		match_assert(THIS_FILE, 321, layer>=0 && layer<NUMBER_OF_DECAL_LAYERS);

		local_framebuffer_blend_function = NONE;
		local_bitmap_index = NONE;
		local_bitmap_group_index = NONE;

		local_filthy_decal_fog_hack_enabled = false;

		rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, NONE, 0, 0.0f);

		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);

		rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);

		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);

		rasterizer_submit_renderstate(D3DRS_ZBIAS, rasterizer_debug_options.zbias);

		if (layer == _decal_layer_alpha_tested)
		{
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_ALPHAREF, 127);

			rasterizer_set_stencil_mode(_rasterizer_stencil_mode_write_alpha_tested_decal);
		}
		else
		{

			if (rasterizer_debug_options.filthy_decal_fog_hack && global_window_parameters.fog.atmospheric_maximum_density == 1.0f)
			{
				local_filthy_decal_fog_hack_enabled = true;
			}

			if (local_filthy_decal_fog_hack_enabled)
			{
				rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, TRUE);
				rasterizer_submit_renderstate(D3DRS_ALPHAREF, 0);
			}
			else
			{
				rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
			}
		}

		rasterizer_submit_vertex_shader_code(_rasterizer_global_vertex_shader_decal);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);

		if (local_filthy_decal_fog_hack_enabled)
		{
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(3, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
			pixel_shader.definition.PSConstant0[0] = D3DCOLOR_ARGB(1, 0, 0, 0);
			pixel_shader.definition.PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_V1 | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		}
		else
		{
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		}

		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);

		rasterizer_submit_stream_and_declaration(local_d3d_vertex_buffer, sizeof(decal_vertex), 0, rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_decal));
		rasterizer_submit_stream_and_declaration_flush();
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_decals_begin failed");
	}
}

void rasterizer_decals_draw(long cluster_index)
{
	bool success = true;

	match_assert(THIS_FILE, 422, global_d3d_device);

	if (!rasterizer_debug_options.mode && rasterizer_debug_options.decals)
	{
		long decal_index = decal_get_first_decal_index((short)cluster_index, local_layer);

		while (decal_index != NONE)
		{
			decal_datum *decal = decal_get(decal_index);
			decal_definition *definition = decal_definition_get(decal->definition_index);
			_shader_decal *shader = &definition->shader.decal;

			if (local_framebuffer_blend_function != shader->framebuffer_blend_function)
			{
				local_framebuffer_blend_function = shader->framebuffer_blend_function;

				if (local_framebuffer_blend_function == _shader_framebuffer_blend_function_multiply || local_framebuffer_blend_function == _shader_framebuffer_blend_function_double_multiply)
				{
					rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
				}
				else
				{
					rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
				}

				switch (local_framebuffer_blend_function)
				{
				case _shader_framebuffer_blend_function_add:
				case _shader_framebuffer_blend_function_subtract:
				case _shader_framebuffer_blend_function_component_max:
					pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					break;
				case _shader_framebuffer_blend_function_multiply:
				case _shader_framebuffer_blend_function_component_min:
					pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T0, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
					pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
					pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
					break;
				case _shader_framebuffer_blend_function_double_multiply:
					pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NEGATE, PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T0, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT);
					pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_HALFBIAS_NEGATE);
					pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO | PS_INPUTMAPPING_HALFBIAS_NEGATE);
					break;
				case _shader_framebuffer_blend_function_alpha_blend:
					pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					break;
				case _shader_framebuffer_blend_function_alpha_multiply_add:
					pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					break;
				default:
					match_vassert(THIS_FILE, 484, false, "### ERROR unsupported framebuffer blend function");
				}

				rasterizer_set_framebuffer_blend_function(local_framebuffer_blend_function);
				rasterizer_set_pixel_shader(&pixel_shader);

			}

			if (local_bitmap_group_index != shader->map.index || local_bitmap_index != decal->bitmap_index)
			{
				local_bitmap_group_index = shader->map.index;
				local_bitmap_index = decal->bitmap_index;

				rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, local_bitmap_group_index, local_bitmap_index, 0.0f);

			}

			if (success)
			{
				unsigned long vertex_data_offset = lruv_block_get_address(local_vertex_cache, decal_index);
				pixel32 color = decal->color;
				unsigned long intensity = (PIXEL32_ALPHA(color) * decal->intensity + CHAR_MAX) >> 8;

				match_assert(THIS_FILE, 524, intensity<=PIXEL32_COMPONENT_MASK);
				match_assert(THIS_FILE, 525, vertex_data_offset%sizeof(struct decal_vertex)==0);

				RASTERIZER_XBOX_CALL(528, IDirect3DDevice8_SetVertexData4ub(global_d3d_device, 9, RED32(color), GREEN32(color), BLUE32(color), PIXEL32_COMPONENT_MASK - intensity));
				rasterizer_synchronize_textures();
				RASTERIZER_XBOX_CALL(535, IDirect3DDevice8_DrawPrimitive(global_d3d_device, D3DPT_QUADLIST, vertex_data_offset/sizeof(struct decal_vertex), decal->quad_count));
			}

			decal_index = decal->next_decal_index;
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_decals_draw failed");
	}
}

void rasterizer_decals_end(void)
{
	if (local_layer == _decal_layer_alpha_tested)
	{
		rasterizer_set_stencil_mode(_rasterizer_stencil_mode_reject);
	}

	rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);

	{
		short const decal_profiles[NUMBER_OF_DECAL_LAYERS] =
		{
			_rasterizer_profile_environment_decals_primary,
			_rasterizer_profile_environment_decals_secondary,
			_rasterizer_profile_environment_decals_light,
			_rasterizer_profile_environment_decals_alpha_tested,
			_rasterizer_profile_environment_decals_water
		};
		if (local_layer>=0 && local_layer<NUMBER_OF_DECAL_LAYERS)
		{
			rasterizer_profile_end(decal_profiles[local_layer]);
		}
	}
}
