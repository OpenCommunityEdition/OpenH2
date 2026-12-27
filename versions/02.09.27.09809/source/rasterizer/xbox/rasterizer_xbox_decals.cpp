#ifdef _XBOX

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
#include "rasterizer/rasterizer_decals.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "tag_files/tag_groups.h"

#include <xtl.h>

/* ---------- constants */

enum
{
	k_maximum_decal_vertices = 5120,
	k_decal_vertex_cache_page_size_bits = 6
};

enum
{
	_rasterizer_profile_decals = 43
};

/* ---------- macros */

#define THIS_FILE "\\halo2\\source\\rasterizer\\xbox\\rasterizer_xbox_decals.cpp"

/* ---------- globals */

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
static IDirect3DVertexBuffer8 *local_d3d_vertex_buffer;
static s_lruv_cache *local_vertex_cache;
#ifdef DEBUG
static bool permanent_warning_issued;
static bool locked_warning_issued;
#endif

/* ---------- inline code */

static inline unsigned long FtoDW(real f)
{
	return *(unsigned long *)&f;
}

/* ---------- private code */

static void rasterizer_decal_vertices_purge_proc(long cache_index)
{
	long decal_index= local_decal_indices[DATUM_INDEX_TO_ABSOLUTE_INDEX(cache_index)];

	if (decal_index == NONE)
	{
		return;
	}

	match_assert(THIS_FILE, 82, lruv_has_locked_proc(local_vertex_cache));
	match_assert(THIS_FILE, 84, decal_index!=NONE);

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

	match_assert(THIS_FILE, 125, decal_index!=NONE);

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

	match_assert(THIS_FILE, 141, decal->master_decal_index!=0);
	match_assert(THIS_FILE, 142, decal->master_decal_index!=NONE);

	if (decal->master_decal_index == decal_index)
	{
		long absolute_cache_index= DATUM_INDEX_TO_ABSOLUTE_INDEX(decal->cache_index);

		match_assert(THIS_FILE, 148, absolute_cache_index>=0);

		local_decal_indices[absolute_cache_index]= decal_index;
	}
}

void rasterizer_decal_clear_at_cache_index(long cache_index)
{
	if (cache_index != NONE)
	{
		long absolute_cache_index= DATUM_INDEX_TO_ABSOLUTE_INDEX(cache_index);

		if (IN_RANGE(absolute_cache_index, 0, MAXIMUM_DECALS_PER_MAP - 1))
		{
			local_decal_indices[absolute_cache_index]= NONE;
		}
	}
}

void rasterizer_decals_initialize(void)
{
	match_assert(THIS_FILE, 176, global_d3d_device);

	local_d3d_vertex_buffer= (IDirect3DVertexBuffer8 *)match_malloc(THIS_FILE, 178, sizeof(IDirect3DVertexBuffer8));
	match_assert(THIS_FILE, 179, local_d3d_vertex_buffer);
	local_d3d_vertex_buffer->Common= D3DCOMMON_TYPE_VERTEXBUFFER | 1;
	local_d3d_vertex_buffer->Data= (unsigned long)game_state_gpu_malloc("decal vertices", NULL, k_maximum_decal_vertices * sizeof(decal_vertex));
	local_d3d_vertex_buffer->D3DResource::Lock= 0;
	match_assert(THIS_FILE, 183, local_d3d_vertex_buffer->Data);

	IDirect3DVertexBuffer8_Register(local_d3d_vertex_buffer, NULL);

	local_vertex_cache= lruv_new(
		"decal vertex cache",
		k_maximum_decal_vertices * sizeof(decal_vertex) / FLAG(k_decal_vertex_cache_page_size_bits),
		k_decal_vertex_cache_page_size_bits,
		MAXIMUM_DECALS_PER_MAP,
		rasterizer_decal_vertices_purge_proc,
		rasterizer_decal_vertices_locked_proc,
		NULL,
		THIS_FILE,
		194,
		g_gamestate_allocation);
	lruv_debug_register(local_vertex_cache);
	match_assert(THIS_FILE, 195, local_vertex_cache);

	csmemset(local_decal_indices, NONE, sizeof(local_decal_indices));
}

void rasterizer_decals_update_function_pointers(long game_state_proc_flags)
{
	match_assert(THIS_FILE, 207, local_vertex_cache);

	lruv_update_function_pointers(local_vertex_cache, rasterizer_decal_vertices_purge_proc, rasterizer_decal_vertices_locked_proc);
}

void rasterizer_decals_initialize_for_new_map(void)
{
}

void rasterizer_decals_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 222, local_vertex_cache);

	decals_unlock(true);
	lruv_flush(local_vertex_cache);
}

void rasterizer_decals_flush(void)
{
	match_assert(THIS_FILE, 235, local_vertex_cache);

	decals_unlock(false);
	lruv_flush(local_vertex_cache);
	decals_flush();
}

void rasterizer_decals_dispose(void)
{
	match_assert(THIS_FILE, 247, local_vertex_cache);
	match_assert(THIS_FILE, 248, local_d3d_vertex_buffer);
	match_assert(THIS_FILE, 249, global_d3d_device);

	if (local_d3d_vertex_buffer)
	{
		IDirect3DVertexBuffer8_Release(local_d3d_vertex_buffer);
		local_d3d_vertex_buffer= NULL;
	}

	lruv_delete(local_vertex_cache, THIS_FILE, 253);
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
	match_assert(THIS_FILE, 298, cache_size>sizeof(struct decal_vertex));
	match_assert(THIS_FILE, 299, cache_size%sizeof(struct decal_vertex)==0);

	return lruv_block_new(local_vertex_cache, cache_size, 1);
}

void *rasterizer_decal_vertices_lock(long cache_index, long cache_size)
{
	bool success= true;
	void *result= NULL;

	match_assert(THIS_FILE, 311, cache_index!=NONE);
	match_assert(THIS_FILE, 312, local_vertex_cache);
	match_assert(THIS_FILE, 313, global_d3d_device);

	{
		unsigned long cache_offset= lruv_block_get_address(local_vertex_cache, cache_index);

		lruv_block_touch(local_vertex_cache, cache_index);

		rasterizer_profile_lock_begin(_rasterizer_lock_decal_vertices);
		RASTERIZER_XBOX_CALL(327, IDirect3DVertexBuffer8_Lock(local_d3d_vertex_buffer, cache_offset, cache_size, (unsigned char**)&result, D3DLOCK_READONLY));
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

	RASTERIZER_XBOX_CALL(345, IDirect3DVertexBuffer8_Unlock(local_d3d_vertex_buffer));

	if (!success)
	{
		error(_error_silent, "### ERROR failed to unlock decal vertex buffer");
	}
}

void rasterizer_decal_vertices_delete(long cache_index)
{
	match_assert(THIS_FILE, 358, cache_index!=NONE);
	match_assert(THIS_FILE, 359, local_vertex_cache);

	lruv_block_delete(local_vertex_cache, cache_index);
}

void rasterizer_decal_check_index(long decal_index)
{
	decal_datum *decal= decal_get(decal_index);
	long cache_index= decal->cache_index;

	match_assert(THIS_FILE, 381, decal->master_decal_index==decal_index);
	match_assert(THIS_FILE, 382, decal_index==local_decal_indices[DATUM_INDEX_TO_ABSOLUTE_INDEX(cache_index)]);
}

void rasterizer_decals_begin(long layer)
{
	bool success= true;
	long draw_layer= layer;

	match_assert(THIS_FILE, 393, global_d3d_device);
	match_assert(THIS_FILE, 394, layer>=0 && layer<k_decal_layer_count);

	x_local_decal_layer= layer;
	local_bitmap_group_index= NONE;
	local_bitmap_index= 0;
	local_color= 0;
	local_color_dirty= true;

	if (rasterizer_debug_options.decal_debug_draw_grid < 0)
	{
		draw_layer= PIN(-(rasterizer_debug_options.decal_debug_draw_grid + 1), 0, k_decal_layer_count - 1);
	}

	match_assert(THIS_FILE, 409, x_local_decal_layer>=0 && x_local_decal_layer<NUMBEROF(k_decal_profiles));
	rasterizer_profile_begin(k_decal_profiles[x_local_decal_layer]);
	rasterizer_profile_insert_section_begin(k_decal_layer_names[x_local_decal_layer], NULL);

	rasterizer_shader_submit_initialize();

	if (!rasterizer_debug_options.mode && rasterizer_debug_options.decals)
	{
		rasterizer_set_target(global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, NONE, 0, 0.0f);

		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPMAPLODBIAS, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAXMIPLEVEL, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAXANISOTROPY, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
		rasterizer_submit_texture_stage_state(0, D3DTSS_COLORSIGN, 0);

		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);

		if (draw_layer != _decal_layer_error)
		{
			rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		}
		else
		{
			rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
			rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
			rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		}

		switch (draw_layer)
		{
		case _decal_layer_lit_alpha_blend_prelight:
		case _decal_layer_lit_alpha_blend:
			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_EF_PROD, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, 0);
			rasterizer_submit_pixel_shader(&pixel_shader);

			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			break;
		case _decal_layer_double_multiply:
		case _decal_layer_multiply:
			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, draw_layer == _decal_layer_double_multiply ? PS_REGISTER_ZERO | PS_INPUTMAPPING_HALFBIAS_NEGATE : PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT);
			pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
			rasterizer_submit_pixel_shader(&pixel_shader);

			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, draw_layer == _decal_layer_double_multiply ? D3DBLEND_SRCCOLOR : D3DBLEND_ZERO);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			break;
		case _decal_layer_max:
			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
			rasterizer_submit_pixel_shader(&pixel_shader);

			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_MAX);
			break;
		case _decal_layer_add:
			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader.definition.PSConstant0[0]= D3DCOLOR_ARGB(0, 0, 0, 255);
			pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_V1, PS_REGISTER_C0);
			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_T3 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T3);
			pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSAlphaInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_BLUE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_EF_PROD, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, 0);
			rasterizer_submit_pixel_shader(&pixel_shader);

			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			break;
		default:
			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader.definition.PSFinalCombinerConstant0= D3DCOLOR_ARGB(0, 255, 0, 0);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, 0);
			rasterizer_submit_pixel_shader(&pixel_shader);

			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
			break;
		}

		if (rasterizer_debug_options.decal_z_offset_slopescale_enabled && draw_layer != _decal_layer_error)
		{
			rasterizer_submit_renderstate(D3DRS_SOLIDOFFSETENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_POLYGONOFFSETZOFFSET, FtoDW(rasterizer_debug_options.decal_z_offset));
			rasterizer_submit_renderstate(D3DRS_POLYGONOFFSETZSLOPESCALE, FtoDW(rasterizer_debug_options.decal_z_slopescale));
		}
		else
		{
			rasterizer_submit_renderstate(D3DRS_SOLIDOFFSETENABLE, FALSE);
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

	match_assert(THIS_FILE, 630, global_d3d_device);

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
				_shader_decal *shader= &definition->shader;
				unsigned long vertex_data_offset;

				master_decal->last_rendered_frame_index= (short)render_globals.view_index;

				if (local_bitmap_group_index != shader->map.index || local_bitmap_index != decal->bitmap_index)
				{
					local_bitmap_group_index= shader->map.index;
					local_bitmap_index= decal->bitmap_index;

					rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, local_bitmap_group_index, local_bitmap_index, 0.0f);
					rasterizer_synchronize_textures();
				}

				if (local_color != decal->color || local_color_dirty)
				{
					local_color= decal->color;
					local_color_dirty= false;

					D3DDevice::SetVertexData4ub(D3DVSDE_TEXCOORD1, (byte)((local_color >> 16) & 0xFF), (byte)((local_color >> 8) & 0xFF), (byte)(local_color & 0xFF), (byte)(local_color >> 24));
					D3DDevice::SetVertexData4ub(D3DVSDE_TEXCOORD2, 0, 0, 0, 0);
				}

				vertex_data_offset= lruv_block_get_address(local_vertex_cache, decal->cache_index);
				match_assert(THIS_FILE, 690, vertex_data_offset%sizeof(struct decal_vertex)==0);

				RASTERIZER_XBOX_CALL_STRING(721, IDirect3DDevice8_DrawPrimitive(global_d3d_device, D3DPT_QUADLIST, vertex_data_offset/sizeof(struct decal_vertex), decal->quad_count),
					"IDirect3DDevice8_DrawPrimitive(global_d3d_device, D3DPT_QUADLIST, vertex_data_offset/sizeof(struct decal_vertex), decal->quad_count)");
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
	rasterizer_submit_renderstate(D3DRS_SOLIDOFFSETENABLE, FALSE);

	match_assert(THIS_FILE, 743, x_local_decal_layer>=0 && x_local_decal_layer<NUMBEROF(k_decal_profiles));
	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(k_decal_profiles[x_local_decal_layer]);
}

#endif // _XBOX
