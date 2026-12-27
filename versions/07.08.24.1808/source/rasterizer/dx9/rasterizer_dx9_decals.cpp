/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "effects/decal_definitions.h"
#include "effects/decals.h"
#include "math/color_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_decals.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "render/render.h"
#include "shell/shell.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_maximum_decal_vertices = 10240,

	/* where the vertex shader finds what the Xbox had in v0 to v15 */
	k_vertex_shader_input_constants = 192
};

enum
{
	_rasterizer_profile_decals = 43
};

enum
{
	_shader_decal_layer_add = 0,
	_shader_decal_layer_error,
	_shader_decal_layer_lit_alpha_blend,
	_shader_decal_layer_max,
	_shader_decal_layer_multiply,
	k_local_pixel_shader_count
};

/* ---------- macros */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_decals.cpp"

/* ---------- globals */

/* compiled shaders, which are not source; the name is ours */
extern DWORD const *const rasterizer_dx9_decal_shaders[k_local_pixel_shader_count];

char const *k_decal_layer_names[k_decal_layer_count]=
{
	"lit alpha-blend prelight",
	"lit alpha-blend",
	"double multiply",
	"multiply",
	"max",
	"add",
	"error"
};

#ifdef DEBUG
static long last_decal_index_queried_by_lruv_cache= NONE;
#endif

static short const k_decal_profiles[k_decal_layer_count]=
{
	_rasterizer_profile_decals,
	_rasterizer_profile_decals,
	_rasterizer_profile_decals,
	_rasterizer_profile_decals,
	_rasterizer_profile_decals,
	_rasterizer_profile_decals,
	_rasterizer_profile_decals
};

static bool local_color_dirty;
static pixel32 local_color;
static long local_bitmap_index;
static long local_bitmap_group_index;
static long x_local_decal_layer;
static long local_decal_indices[MAXIMUM_DECALS_PER_MAP];
static IDirect3DVertexBuffer9 *local_d3d_vertex_buffer;
static IDirect3DPixelShader9 *local_pixel_shaders[k_local_pixel_shader_count];
static s_lruv_cache *local_vertex_cache;
#ifdef DEBUG
static bool permanent_warning_issued;
static bool locked_warning_issued;
#endif

/* ---------- private code */

static void rasterizer_decal_vertices_purge_proc(long cache_index)
{
	long decal_index= local_decal_indices[DATUM_INDEX_TO_ABSOLUTE_INDEX(cache_index)];

	if (decal_index == NONE)
	{
		return;
	}

	match_assert(THIS_FILE, 86, lruv_has_locked_proc(local_vertex_cache));
	match_assert(THIS_FILE, 88, decal_index!=NONE);

#ifdef DEBUG
	if (TEST_BIT(decal_get(decal_index)->flags, _decal_locked_bit) && !locked_warning_issued)
	{
		error(_error_silent, "### ERROR decals: deleting locked decal (#%d, queried=#%d) in rasterizer -- tell Bernie!!", decal_index, last_decal_index_queried_by_lruv_cache);
		locked_warning_issued= true;
	}

	if (TEST_BIT(decal_get(decal_index)->flags, _decal_permanent_bit) && !permanent_warning_issued)
	{
		error(_error_silent, "### ERROR decals: deleting permanent decal (#%d, queried=#%d) in rasterizer -- tell Bernie!!", decal_index, last_decal_index_queried_by_lruv_cache);
		permanent_warning_issued= true;
	}
#endif

	decal_delete(decal_index);

	local_decal_indices[DATUM_INDEX_TO_ABSOLUTE_INDEX(cache_index)]= NONE;
}

static bool rasterizer_decal_vertices_locked_proc(long cache_index)
{
	long decal_index= local_decal_indices[DATUM_INDEX_TO_ABSOLUTE_INDEX(cache_index)];
	word flags;

	match_assert(THIS_FILE, 129, decal_index!=NONE);

	flags= decal_get(decal_index)->flags;
#ifdef DEBUG
	last_decal_index_queried_by_lruv_cache= decal_index;
#endif

	return TEST_BIT(flags, _decal_locked_bit) || TEST_BIT(flags, _decal_permanent_bit);
}

/* ---------- public code */

void rasterizer_decal_update_index(long decal_index)
{
	decal_datum *decal= decal_get(decal_index);

	match_assert(THIS_FILE, 145, decal->master_decal_index!=0);
	match_assert(THIS_FILE, 146, decal->master_decal_index!=NONE);

	if (decal->master_decal_index == decal_index)
	{
		long absolute_cache_index= DATUM_INDEX_TO_ABSOLUTE_INDEX(decal->cache_index);

		match_assert(THIS_FILE, 152, absolute_cache_index>=0);

		local_decal_indices[absolute_cache_index]= decal_index;
	}
}

void rasterizer_decal_clear_at_cache_index(long cache_index)
{
	if (cache_index != NONE)
	{
		long absolute_cache_index= DATUM_INDEX_TO_ABSOLUTE_INDEX(cache_index);

		if (_tmpl_IN_RANGE<long>(absolute_cache_index, 0, MAXIMUM_DECALS_PER_MAP - 1))
		{
			local_decal_indices[absolute_cache_index]= NONE;
		}
	}
}

/* the names of these two are ours */
static void rasterizer_decals_allocate_vertex_buffer(void)
{
	if (shell_application_type() == _shell_application_tool || local_d3d_vertex_buffer)
	{
		return;
	}

	match_assert(THIS_FILE, 185, global_d3d_device);

	HRESULT hr= S_OK;

	if (rasterizer_globals.use_d3d9_ex)
	{
		hr= global_d3d_device->CreateVertexBuffer(k_maximum_decal_vertices * sizeof(decal_vertex), 0, 0, D3DPOOL_DEFAULT, &local_d3d_vertex_buffer, NULL);
	}
	else
	{
		hr= global_d3d_device->CreateVertexBuffer(k_maximum_decal_vertices * sizeof(decal_vertex), 0, 0, D3DPOOL_MANAGED, &local_d3d_vertex_buffer, NULL);
	}
	match_assert(THIS_FILE, 197, SUCCEEDED(hr));
}

static void rasterizer_decals_release_vertex_buffer(void)
{
	if (shell_application_type() == _shell_application_tool)
	{
		return;
	}

	match_assert(THIS_FILE, 208, global_d3d_device);

	if (local_d3d_vertex_buffer)
	{
		local_d3d_vertex_buffer->Release();
		local_d3d_vertex_buffer= NULL;
	}
}

void rasterizer_decals_initialize(void)
{
	if (shell_application_type() == _shell_application_tool)
	{
		return;
	}

	match_assert(THIS_FILE, 221, global_d3d_device);

	HRESULT hr= S_OK;

	rasterizer_decals_allocate_vertex_buffer();

	for (long shader= 0; shader < k_local_pixel_shader_count; shader++)
	{
		hr= global_d3d_device->CreatePixelShader(rasterizer_dx9_decal_shaders[shader], &local_pixel_shaders[shader]);
		match_assert(THIS_FILE, 230, SUCCEEDED(shader));
	}

	long const k_vert_per_decal= 6;
	long const k_decal_count= k_maximum_decal_vertices / k_vert_per_decal;

	match_assert(THIS_FILE, 236, sizeof(decal_vertex) == 16);

	long const k_page_shift= 5;
	long const k_pages_per_decal= 3;

	match_assert(THIS_FILE, 241, (k_pages_per_decal * (1 << k_page_shift)) == k_vert_per_decal * sizeof(struct decal_vertex));

	local_vertex_cache= lruv_new(
		"decal vertex cache",
		k_decal_count * k_pages_per_decal,
		k_page_shift,
		MAXIMUM_DECALS_PER_MAP,
		rasterizer_decal_vertices_purge_proc,
		rasterizer_decal_vertices_locked_proc,
		NULL,
		THIS_FILE,
		251,
		g_gamestate_allocation);
	lruv_debug_register(local_vertex_cache);
	match_assert(THIS_FILE, 252, local_vertex_cache);

	csmemset(local_decal_indices, NONE, sizeof(local_decal_indices));
}

void rasterizer_decals_update_function_pointers(long game_state_proc_flags)
{
	match_assert(THIS_FILE, 264, local_vertex_cache);

	lruv_update_function_pointers(local_vertex_cache, rasterizer_decal_vertices_purge_proc, rasterizer_decal_vertices_locked_proc);
}

void rasterizer_decals_initialize_for_new_map(void)
{
}

void rasterizer_decals_dispose_from_old_map(void)
{
	if (shell_application_type() == _shell_application_tool)
	{
		return;
	}

	match_assert(THIS_FILE, 284, local_vertex_cache);

	decals_unlock(true);
	lruv_flush(local_vertex_cache);
}

void rasterizer_decals_flush(void)
{
	match_assert(THIS_FILE, 297, local_vertex_cache);

	decals_unlock(false);
	lruv_flush(local_vertex_cache);
	decals_flush();
}

void rasterizer_decals_dispose(void)
{
	if (shell_application_type() == _shell_application_tool)
	{
		return;
	}

	match_assert(THIS_FILE, 314, local_vertex_cache);
	match_assert(THIS_FILE, 315, local_d3d_vertex_buffer);
	match_assert(THIS_FILE, 316, global_d3d_device);

	rasterizer_decals_release_vertex_buffer();

	for (long shader= 0; shader < k_local_pixel_shader_count; shader++)
	{
		if (local_pixel_shaders[shader])
		{
			local_pixel_shaders[shader]->Release();
			local_pixel_shaders[shader]= NULL;
		}
	}

	lruv_delete(local_vertex_cache, THIS_FILE, 325);
	lruv_debug_unregister(local_vertex_cache);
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
	match_assert(THIS_FILE, 347, cache_size>sizeof(struct decal_vertex));
	match_assert(THIS_FILE, 348, cache_size%sizeof(struct decal_vertex)==0);

	return lruv_block_new(local_vertex_cache, cache_size, 1);
}

void *rasterizer_decal_vertices_lock(long cache_index, long cache_size)
{
	bool success= true;
	void *result= NULL;

	match_assert(THIS_FILE, 360, cache_index!=NONE);
	match_assert(THIS_FILE, 361, local_vertex_cache);
	match_assert(THIS_FILE, 362, global_d3d_device);

	{
		unsigned long cache_offset= lruv_block_get_address(local_vertex_cache, cache_index);

		lruv_block_touch(local_vertex_cache, cache_index);

		rasterizer_profile_lock_begin(_rasterizer_lock_decal_vertices);
		RASTERIZER_DX9_CALL(local_d3d_vertex_buffer->Lock( cache_offset, cache_size, (void**)&result, 0));
		rasterizer_profile_lock_end();
	}

	if (!success)
	{
		error(_error_silent, "### ERROR failed to lock decal vertex buffer");
		result= NULL;
	}

	return result;
}

void rasterizer_decal_vertices_unlock(void)
{
	bool success= true;

	RASTERIZER_DX9_CALL(local_d3d_vertex_buffer->Unlock());

	if (!success)
	{
		error(_error_silent, "### ERROR failed to unlock decal vertex buffer");
	}
}

void rasterizer_decal_vertices_delete(long cache_index)
{
	match_assert(THIS_FILE, 407, cache_index!=NONE);
	match_assert(THIS_FILE, 408, local_vertex_cache);

	lruv_block_delete(local_vertex_cache, cache_index);
}

void rasterizer_decal_check_index(long decal_index)
{
	decal_datum *decal= decal_get(decal_index);
	long cache_index= decal->cache_index;

	match_assert(THIS_FILE, 433, decal->master_decal_index==decal_index);
	match_assert(THIS_FILE, 434, decal_index==local_decal_indices[DATUM_INDEX_TO_ABSOLUTE_INDEX(cache_index)]);
}

void rasterizer_decals_begin(long layer)
{
	bool success= true;
	long draw_layer= layer;

	match_assert(THIS_FILE, 445, global_d3d_device);
	match_assert(THIS_FILE, 446, layer>=0 && layer<k_decal_layer_count);

	x_local_decal_layer= layer;
	local_bitmap_group_index= NONE;
	local_bitmap_index= 0;
	local_color= 0;
	local_color_dirty= true;

	if (rasterizer_debug_options.decal_debug_draw_grid < 0)
	{
		draw_layer= PIN(-(rasterizer_debug_options.decal_debug_draw_grid + 1), 0, k_decal_layer_count - 1);
	}

	match_assert(THIS_FILE, 461, x_local_decal_layer>=0 && x_local_decal_layer<NUMBEROF(k_decal_profiles));
	rasterizer_profile_begin(k_decal_profiles[x_local_decal_layer]);
	rasterizer_profile_insert_section_begin(k_decal_layer_names[x_local_decal_layer], NULL);

	rasterizer_shader_submit_reset();

	if (!rasterizer_debug_options.mode && rasterizer_debug_options.decals)
	{
		rasterizer_set_target(global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, NONE, 0, 0.0f);

		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);

		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);

		real depth_bias= rasterizer_debug_options.decal_depth_bias;
		real depth_bias_slope_scale= rasterizer_debug_options.decal_depth_bias_slope_scale;

		if (draw_layer != _decal_layer_error)
		{
			rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, *(DWORD *)&depth_bias);
			rasterizer_submit_renderstate(D3DRS_SLOPESCALEDEPTHBIAS, *(DWORD *)&depth_bias_slope_scale);
		}
		else
		{
			rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
			rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, *(DWORD *)&depth_bias);
			rasterizer_submit_renderstate(D3DRS_SLOPESCALEDEPTHBIAS, *(DWORD *)&depth_bias_slope_scale);
		}

		real c0_register[4]= { 0.0f, 0.0f, 0.0f, 0.0f };

		switch (draw_layer)
		{
		case _decal_layer_lit_alpha_blend_prelight:
		case _decal_layer_lit_alpha_blend:
			RASTERIZER_DX9_CALL(global_d3d_device->SetPixelShader(local_pixel_shaders[_shader_decal_layer_lit_alpha_blend]));

			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			break;
		case _decal_layer_double_multiply:
		case _decal_layer_multiply:
			RASTERIZER_DX9_CALL(global_d3d_device->SetPixelShader(local_pixel_shaders[_shader_decal_layer_multiply]));

			c0_register[0]= draw_layer == _decal_layer_double_multiply ? 0.5f : 1.0f;
			rasterizer_submit_pixel_shader_constants(0, c0_register, 1, true);

			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, draw_layer == _decal_layer_double_multiply ? D3DBLEND_SRCCOLOR : D3DBLEND_ZERO);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			break;
		case _decal_layer_max:
			RASTERIZER_DX9_CALL(global_d3d_device->SetPixelShader(local_pixel_shaders[_shader_decal_layer_max]));

			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_MAX);
			break;
		case _decal_layer_add:
			RASTERIZER_DX9_CALL(global_d3d_device->SetPixelShader(local_pixel_shaders[_shader_decal_layer_add]));

			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			break;
		default:
			RASTERIZER_DX9_CALL(global_d3d_device->SetPixelShader(local_pixel_shaders[_shader_decal_layer_error]));

			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
			break;
		}

		if (rasterizer_debug_options.decal_z_offset_slopescale_enabled && draw_layer != _decal_layer_error)
		{
			/* The render states for this are those of the Xbox. */
		}

		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_decal);
		rasterizer_submit_stream_and_declaration(local_d3d_vertex_buffer, sizeof(decal_vertex), 0, rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_decal));
		rasterizer_submit_stream_and_declaration_flush();
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_decals_begin failed");
	}
}

void rasterizer_decals_draw(long cluster_index, short flags)
{
	bool success= true;

	match_assert(THIS_FILE, 645, global_d3d_device);

	if (!rasterizer_debug_options.mode && rasterizer_debug_options.decals)
	{
		long decal_index= decal_get_first_decal_index(cluster_index, x_local_decal_layer);

		while (decal_index != NONE)
		{
			decal_datum *decal= decal_get(decal_index);
			decal_datum *master_decal= decal_get(decal->master_decal_index);

			if (master_decal->last_rendered_frame_index != (short)render_globals.view_index)
			{
				decal_definition *definition= decal_definition_get(decal->definition_index);
				match_assert(THIS_FILE, 660, definition);

				_shader_decal *shader= &definition->shader;

				master_decal->last_rendered_frame_index= (short)render_globals.view_index;

				if (local_bitmap_group_index != shader->map.index || local_bitmap_index != decal->bitmap_index)
				{
					local_bitmap_group_index= shader->map.index;
					local_bitmap_index= decal->bitmap_index;

					rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, local_bitmap_group_index, local_bitmap_index, 0.0f);
				}

				if (local_color != decal->color || local_color_dirty)
				{
					local_color= decal->color;
					local_color_dirty= false;

					long const k_first_register= 10;
					long const k_register_count= 2;
					real v_10_11[k_register_count][4];

					v_10_11[0][0]= (real)((local_color >> 16) & 0xFF) / 255.0f;
					v_10_11[0][1]= (real)((local_color >> 8) & 0xFF) / 255.0f;
					v_10_11[0][2]= (real)(local_color & 0xFF) / 255.0f;
					v_10_11[0][3]= (real)(local_color >> 24) / 255.0f;
					v_10_11[1][0]= 0.0f;
					v_10_11[1][1]= 0.0f;
					v_10_11[1][2]= 0.0f;
					v_10_11[1][3]= 0.0f;
					rasterizer_submit_vertex_shader_constants(k_vertex_shader_input_constants + k_first_register, v_10_11, k_register_count, true);
				}

				unsigned long vertex_data_offset= lruv_block_get_address(local_vertex_cache, decal->cache_index);
				match_assert(THIS_FILE, 705, vertex_data_offset%sizeof(struct decal_vertex)==0);

				rasterizer_submit_primitive(D3DPT_TRIANGLELIST, vertex_data_offset/sizeof(struct decal_vertex), decal->triangle_count);
			}

			decal_index= decal->next_decal_index;
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_decals_draw failed");
	}
}

void rasterizer_decals_end(void)
{
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_SLOPESCALEDEPTHBIAS, 0);

	match_assert(THIS_FILE, 744, x_local_decal_layer>=0 && x_local_decal_layer<NUMBEROF(k_decal_profiles));
	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(k_decal_profiles[x_local_decal_layer]);
}
