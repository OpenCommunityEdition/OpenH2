#include "mcc/vista.h"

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
#include "rasterizer/rasterizer_decals.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer_dx11_constants.h"
#undef memset
#include "render/render.h"
#include "shell/shell.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "tag_files/tag_groups.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_decals.cpp"

void **rasterizer_get_device_address(void);
void rasterizer_submit_renderstate(unsigned long state, unsigned long value);
#define global_d3d_device (*rasterizer_get_device_address())

enum
{
	k_maximum_decal_vertices = 10240,
	_rasterizer_profile_decals = 43,
	k_local_pixel_shader_count = 5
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

extern long x_local_decal_layer;
static long local_decal_indices[MAXIMUM_DECALS_PER_MAP];
static ID3D11Buffer *local_d3d_vertex_buffer;
static ID3D11PixelShader *local_pixel_shaders[k_local_pixel_shader_count];
static s_lruv_cache *local_vertex_cache;
extern byte local_decal_vertex_data[k_maximum_decal_vertices * sizeof(decal_vertex)];
extern bool local_decal_vertices_dirty;

#ifdef DEBUG
static bool permanent_warning_issued;
static bool locked_warning_issued;
#endif

void rasterizer_decal_vertices_purge_proc(long cache_index)
{
	long decal_index= local_decal_indices[DATUM_INDEX_TO_ABSOLUTE_INDEX(cache_index)];

	if (decal_index == NONE)
	{
		return;
	}

	match_assert(THIS_FILE, 96, lruv_has_locked_proc(local_vertex_cache));
	match_assert(THIS_FILE, 98, decal_index!=NONE);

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

bool rasterizer_decal_vertices_locked_proc(long cache_index)
{
	long decal_index= local_decal_indices[DATUM_INDEX_TO_ABSOLUTE_INDEX(cache_index)];
	word flags;

	match_assert(THIS_FILE, 139, decal_index!=NONE);

	flags= decal_get(decal_index)->flags;
#ifdef DEBUG
	last_decal_index_queried_by_lruv_cache= decal_index;
#endif

	return TEST_BIT(flags, _decal_locked_bit) || TEST_BIT(flags, _decal_permanent_bit);
}

void rasterizer_decal_update_index(long decal_index)
{
	decal_datum *decal= decal_get(decal_index);

	match_assert(THIS_FILE, 155, decal->master_decal_index!=0);
	match_assert(THIS_FILE, 156, decal->master_decal_index!=NONE);

	if (decal->master_decal_index == decal_index)
	{
		long absolute_cache_index= DATUM_INDEX_TO_ABSOLUTE_INDEX(decal->cache_index);

		match_assert(THIS_FILE, 162, absolute_cache_index>=0);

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

void rasterizer_decals_allocate_vertex_buffer(void)
{
	if (shell_application_type() == _shell_application_tool || local_d3d_vertex_buffer)
	{
		return;
	}

	match_assert(THIS_FILE, 195, global_d3d_device);

	D3D11_BUFFER_DESC desc;
	desc.ByteWidth = k_maximum_decal_vertices * sizeof(decal_vertex);
	desc.Usage = D3D11_USAGE_DYNAMIC;
	desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	desc.MiscFlags = 0;
	desc.StructureByteStride = 0;
	HRESULT result = global_d3d->CreateBuffer(&desc, NULL, &local_d3d_vertex_buffer);
	if (result < 0)
		rasterizer_dx11_error(result, "global_d3d->CreateBuffer(&desc, NULL, &local_d3d_vertex_buffer)");
}

void rasterizer_decals_release_vertex_buffer(void)
{
	if (shell_application_type() == _shell_application_tool)
	{
		return;
	}

	match_assert(THIS_FILE, 217, global_d3d_device);

	if (local_d3d_vertex_buffer)
	{
		local_d3d_vertex_buffer->Release();
		local_d3d_vertex_buffer= NULL;
	}
}

void rasterizer_decals_update_function_pointers(long game_state_proc_flags)
{
	match_assert(THIS_FILE, 273, local_vertex_cache);

	lruv_update_function_pointers(local_vertex_cache, rasterizer_decal_vertices_purge_proc, rasterizer_decal_vertices_locked_proc);
	local_decal_vertices_dirty = true;
}

void rasterizer_decals_dispose_from_old_map(void)
{
	if (shell_application_type() == _shell_application_tool)
	{
		return;
	}

	match_assert(THIS_FILE, 295, local_vertex_cache);

	decals_unlock(true);
	lruv_flush(local_vertex_cache);
}

void rasterizer_decals_flush(void)
{
	match_assert(THIS_FILE, 308, local_vertex_cache);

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

	match_assert(THIS_FILE, 325, local_vertex_cache);
	match_assert(THIS_FILE, 326, local_d3d_vertex_buffer);
	match_assert(THIS_FILE, 327, global_d3d_device);

	rasterizer_decals_release_vertex_buffer();

	for (long shader= 0; shader < k_local_pixel_shader_count; shader++)
	{
		if (local_pixel_shaders[shader])
		{
			local_pixel_shaders[shader]->Release();
			local_pixel_shaders[shader]= NULL;
		}
	}

	lruv_delete(local_vertex_cache, THIS_FILE, 336);
	lruv_debug_unregister(local_vertex_cache);
}

void rasterizer_decal_vertices_begin_update(void)
{
	lruv_idle(local_vertex_cache);
}

long rasterizer_decal_vertices_new(long cache_size)
{
	match_assert(THIS_FILE, 358, cache_size>sizeof(struct decal_vertex));
	match_assert(THIS_FILE, 359, cache_size%sizeof(struct decal_vertex)==0);

	return lruv_block_new(local_vertex_cache, cache_size, 1);
}

void *rasterizer_decal_vertices_lock(long cache_index, long cache_size)
{
	match_assert(THIS_FILE, 371, cache_index!=NONE);
	match_assert(THIS_FILE, 372, local_vertex_cache);

	local_decal_vertices_dirty = true;
	unsigned long cache_offset = lruv_block_get_address(local_vertex_cache, cache_index);
	lruv_block_touch(local_vertex_cache, cache_index);
	return local_decal_vertex_data + cache_offset;
}

void rasterizer_decal_vertices_delete(long cache_index)
{
	match_assert(THIS_FILE, 401, cache_index!=NONE);
	match_assert(THIS_FILE, 402, local_vertex_cache);

	lruv_block_delete(local_vertex_cache, cache_index);
}

void rasterizer_decal_check_index(long decal_index)
{
	decal_datum *decal= decal_get(decal_index);
	long cache_index= decal->cache_index;

	match_assert(THIS_FILE, 427, decal->master_decal_index==decal_index);
	match_assert(THIS_FILE, 428, decal_index==local_decal_indices[DATUM_INDEX_TO_ABSOLUTE_INDEX(cache_index)]);
}

void rasterizer_decals_end(void)
{
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_SLOPESCALEDEPTHBIAS, 0);

	match_assert(THIS_FILE, 857, x_local_decal_layer>=0 && x_local_decal_layer<NUMBEROF(k_decal_profiles));
	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(k_decal_profiles[x_local_decal_layer]);
}

extern void const *rasterizer_dx11_decal_shaders[k_local_pixel_shader_count];
extern size_t const rasterizer_dx11_decal_shader_sizes[k_local_pixel_shader_count];

void rasterizer_decals_initialize(void)
{
	if (shell_application_type() == _shell_application_tool)
	{
		return;
	}

	match_assert(THIS_FILE, 230, global_d3d_device);

	HRESULT hr = 0;

	rasterizer_decals_allocate_vertex_buffer();

	for (long shader= 0; shader < k_local_pixel_shader_count; shader++)
	{
		hr= global_d3d->CreatePixelShader(rasterizer_dx11_decal_shaders[shader], rasterizer_dx11_decal_shader_sizes[shader], NULL, &local_pixel_shaders[shader]);
		match_assert(THIS_FILE, 239, SUCCEEDED(shader));
	}

	long const k_vert_per_decal= 6;
	long const k_decal_count= k_maximum_decal_vertices / k_vert_per_decal;

	match_assert(THIS_FILE, 245, sizeof(decal_vertex) == 16);

	long const k_page_shift= 5;
	long const k_pages_per_decal= 3;

	match_assert(THIS_FILE, 250, (k_pages_per_decal * (1 << k_page_shift)) == k_vert_per_decal * sizeof(struct decal_vertex));

	local_vertex_cache= lruv_new(
		"decal vertex cache",
		k_decal_count * k_pages_per_decal,
		k_page_shift,
		MAXIMUM_DECALS_PER_MAP,
		rasterizer_decal_vertices_purge_proc,
		rasterizer_decal_vertices_locked_proc,
		NULL,
		THIS_FILE,
		260,
		g_gamestate_allocation);
	lruv_debug_register(local_vertex_cache);
	match_assert(THIS_FILE, 261, local_vertex_cache);

	memset(local_decal_indices, NONE, sizeof(local_decal_indices));
}

enum { k_vertex_shader_input_constants = 192 };
static long local_bitmap_group_index;
static long local_bitmap_index;
extern bool local_color_dirty;
extern pixel32 local_color;
bool rasterizer_submit_primitive(unsigned long type, short start_vertex, long primitive_count);

void rasterizer_decals_draw(long cluster_index, short flags)
{
	bool success= true;

	match_assert(THIS_FILE, 758, global_d3d_device);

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
				match_assert(THIS_FILE, 773, definition);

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
					g_vertex_shader_constants.set(k_vertex_shader_input_constants + k_first_register, v_10_11, k_register_count);
				}

				unsigned long vertex_data_offset= lruv_block_get_address(local_vertex_cache, decal->cache_index);
				match_assert(THIS_FILE, 818, vertex_data_offset%sizeof(struct decal_vertex)==0);

				rasterizer_submit_primitive(D3DPT_TRIANGLELIST, (long)vertex_data_offset/(long)sizeof(struct decal_vertex), decal->triangle_count);
			}

			decal_index= decal->next_decal_index;
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_decals_draw failed");
	}
}
