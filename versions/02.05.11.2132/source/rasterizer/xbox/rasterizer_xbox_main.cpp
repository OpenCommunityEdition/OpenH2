/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_palettes.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "game/game_globals.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_dynamic_reflect.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_lights.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/rasterizer_primitive.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_stipple.h"
#include "rasterizer/rasterizer_swizzle.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_active_camouflage.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "rasterizer/xbox/rasterizer_xbox_detail_objects.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_bloom.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_stencilshadow_draw.h"
#include "rasterizer/xbox/rasterizer_xbox_stencilshadow_helpers.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders_initialize.h"
#include "rasterizer/xbox/rasterizer_xbox_water.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "scenario/scenario_fog.h"
#include "shaders/shader_definitions.h"
#include "shell/shell_xbox.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <xtl.h>
#include <xgraphics.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_main.cpp"

#define KILO 1024

enum
{
	k_rasterizer_e3_hack_palette_count = 128,
	RASTERIZER_MAXIMUM_TEXTURE_STAGES = 4,
	RASTERIZER_TARGET_WATER_MAX_MIPMAP_LEVELS = 4,
	RASTERIZER_TARGET_SUN_GLOW_SIZE = 64,
	RASTERIZER_TARGET_BLOOM_SOURCE_WIDTH = 128,
	RASTERIZER_TARGET_BLOOM_SOURCE_HEIGHT = 96,
	RASTERIZER_TARGET_BLOOM_TARGET_WIDTH = 160,
	RASTERIZER_TARGET_BLOOM_TARGET_HEIGHT = 120,
	RASTERIZER_DYNAMIC_CUBEMAP_WIDTH = 128,
	RASTERIZER_DYNAMIC_CUBEMAP_HEIGHT = 128,
	NUMBER_OF_BLOOM_STREAMS = 8,
	NUMBER_OF_RASTERIZER_BUFFER_USAGES = 3
};

enum
{
	VSH_CONSTANTS__VIEWPORT_TRANSFORM_OFFSET = -86,
	VSH_CONSTANTS__VIEWPORT_TRANSFORM_COUNT = 2,
	VSH_CONSTANTS__NODE_MATRICES_START_INDEX = -36
};

/* rasterizer_profile.cpp has no description for this one */
enum
{
	_rasterizer_profile_clear = k_rasterizer_profile_count
};

enum
{
	_rasterizer_clear_target = FLAG(_rasterizer_clear_target_bit),
	_rasterizer_clear_z = FLAG(_rasterizer_clear_z_bit),
	_rasterizer_clear_stencil = FLAG(_rasterizer_clear_stencil_bit)
};

/* ---------- macros */

#define RASTERIZER_XBOX_CALL_NAMED(line, name, call) \
	do \
	{ \
		RASTERIZER_XBOX_CALL_STRING(line, call, name); \
	} while (0)

#define RASTERIZER_XBOX_CREATE(line, name, call) \
	do \
	{ \
		RASTERIZER_XBOX_CALL_NAMED(line, name, call); \
	} while (0)

#define BEGIN_TRACKING_NONHEAP_ALLOCATION(information) \
	do \
	{ \
		debug_begin_tracking_nonheap_allocation(information); \
	} while (0)

#define END_TRACKING_NONHEAP_ALLOCATION(information, resource, line, type, subtype, name) \
	do \
	{ \
		debug_end_tracking_nonheap_allocation(information, resource, THIS_FILE, line, type, subtype, name); \
	} while (0)

/* ---------- prototypes */

static long rasterizer_get_refresh_rate(void);
static bool rasterizer_device_initialize(rasterizer_device_parameters const *parameters);
static bool rasterizer_primary_targets_initialize(void);
static bool rasterizer_secondary_targets_initialize(void);
static void rasterizer_primary_targets_dispose(void);
static void rasterizer_secondary_targets_dispose(void);

/* ---------- globals */

long current_vertex_shader_index= NONE;
long current_flicker_filter= NONE;
long current_soft_display_filter= NONE;
static short current_stencil_mode= NONE;

static DWORD const texture_usage_flags[NUMBER_OF_RASTERIZER_TEXTURE_USAGES]= { 0, D3DUSAGE_RENDERTARGET, D3DUSAGE_DEPTHSTENCIL };
static D3DPOOL const texture_usage_pools[NUMBER_OF_RASTERIZER_TEXTURE_USAGES]= { D3DPOOL_MANAGED, D3DPOOL_MANAGED, D3DPOOL_MANAGED };
static DWORD const buffer_usage_flags[NUMBER_OF_RASTERIZER_BUFFER_USAGES]= { D3DUSAGE_WRITEONLY, D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC, D3DUSAGE_WRITEONLY };
static D3DPOOL const buffer_usage_pools[NUMBER_OF_RASTERIZER_BUFFER_USAGES]= { D3DPOOL_MANAGED, D3DPOOL_DEFAULT, D3DPOOL_MANAGED };
static D3DPALETTESIZE const palette_type_sizes[NUMBER_OF_RASTERIZER_PALETTE_TYPES]= { D3DPALETTE_32, D3DPALETTE_64, D3DPALETTE_128, D3DPALETTE_256 };
static long const palette_type_entry_counts[NUMBER_OF_RASTERIZER_PALETTE_TYPES]= { 32, 64, 128, 256 };

D3DBaseTexture *texture_table[D3DTSS_MAXSTAGES];
unsigned long texturestagestate_table[D3DTSS_MAXSTAGES * D3DTSS_MAX];
unsigned long renderstate_table[D3DRS_MAX];
D3DCAPS8 global_d3d_caps;
D3DPalette *global_bump_map_palette;
D3DPalette global_e3_hack_palettes[k_rasterizer_e3_hack_palette_count];
struct pixel_shader pixel_shader;

static Direct3D *d3d;
static IDirect3DTexture8 *global_d3d_texture_render_primary[2];
static IDirect3DSurface8 *global_d3d_surface_render_primary;
static IDirect3DSurface8 *global_d3d_surface_render_primary_z;
static IDirect3DTexture8 *global_d3d_texture_z_as_target;
static IDirect3DSurface8 *global_d3d_surface_z_as_target;
static IDirect3DTexture8 *global_d3d_texture_render_secondary;
static IDirect3DSurface8 *global_d3d_surface_render_secondary;
static IDirect3DSurface8 *global_d3d_surface_render_secondary_z;
static IDirect3DTexture8 *global_d3d_texture_shadow_primary;
static IDirect3DSurface8 *global_d3d_surface_shadow_primary;
static IDirect3DTexture8 *global_d3d_texture_shadow_secondary;
static IDirect3DSurface8 *global_d3d_surface_shadow_secondary;
static IDirect3DTexture8 *global_d3d_texture_sun_glow_primary;
static IDirect3DSurface8 *global_d3d_surface_sun_glow_primary;
static IDirect3DTexture8 *global_d3d_texture_sun_glow_secondary;
static IDirect3DSurface8 *global_d3d_surface_sun_glow_secondary;
static IDirect3DTexture8 *global_d3d_texture_water;
static IDirect3DSurface8 *global_d3d_surface_water[RASTERIZER_TARGET_WATER_MAX_MIPMAP_LEVELS];

D3DTexture *global_d3d_texture_b;
D3DSurface *global_d3d_surface_b;
D3DTexture *global_d3d_texture_d;
D3DSurface *global_d3d_surface_d;
D3DTexture *global_d3d_texture_t;
D3DSurface *global_d3d_surface_t;
D3DTexture *global_d3d_texture_dof_near;
D3DSurface *global_d3d_surface_dof_near;
D3DTexture *global_d3d_texture_bloom_source;
D3DSurface *global_d3d_surface_bloom_source;
D3DTexture *global_d3d_texture_bloom_target;
D3DSurface *global_d3d_surface_bloom_target;
D3DVertexBuffer *global_d3d_stream_bloom_source[NUMBER_OF_BLOOM_STREAMS];
D3DVertexBuffer *global_d3d_stream_bloom_position[NUMBER_OF_BLOOM_STREAMS];
D3DCubeTexture *global_d3d_texture_dynamic_cubemap;
D3DSurface *global_d3d_surface_dynamic_cubemap[6];

static D3DSurface *global_d3d_surface_dynamic_cubemap_z;

long global_e3_hack_palette_allocation_count;
D3DDevice *global_d3d_device;
long _cull_front;
long _cull_back;

static bool window_continues_previous_window;
static short previous_window_index;
static DWORD last_swap_index;
static short last_texture_width;
static short last_texture_height;

/* ---------- code */

inline void SetRenderStateSmart(D3DRENDERSTATETYPE State, unsigned long Value)
{
	IDirect3DDevice8_SetRenderState(global_d3d_device, State, Value);
}

inline void SetTextureStageStateSmart(unsigned long stage, D3DTEXTURESTAGESTATETYPE State, unsigned long Value)
{
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, State, Value);
}

bool rasterizer_is_initialized(void)
{
	return global_d3d_device != NULL;
}

bool rasterizer_preinitialize(void)
{
	bool success= true;

	d3d= Direct3DCreate8(D3D_SDK_VERSION);
	if (!d3d)
	{
		error(_error_delayed, "### ERROR failed to create D3D object");
		success= false;
	}
	if (success)
	{
		D3DPRESENT_PARAMETERS d3d_present_parameters;

		csmemset(&d3d_present_parameters, 0, sizeof(d3d_present_parameters));
		d3d_present_parameters.Flags= D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
		d3d_present_parameters.Windowed= FALSE;
		d3d_present_parameters.SwapEffect= D3DSWAPEFFECT_DISCARD;
		d3d_present_parameters.EnableAutoDepthStencil= TRUE;
		d3d_present_parameters.AutoDepthStencilFormat= D3DFMT_D24S8;
		d3d_present_parameters.BackBufferFormat= D3DFMT_A8R8G8B8;
		d3d_present_parameters.BackBufferWidth= RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH;
		d3d_present_parameters.BackBufferHeight= RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT;
		d3d_present_parameters.FullScreen_PresentationInterval= D3DPRESENT_INTERVAL_IMMEDIATE;
		d3d_present_parameters.FullScreen_RefreshRateInHz= rasterizer_get_refresh_rate();
		RASTERIZER_XBOX_CALL_NAMED(211, "CreateDevice", d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, NULL, D3DCREATE_HARDWARE_VERTEXPROCESSING, &d3d_present_parameters, &global_d3d_device));
		if (!global_d3d_device)
		{
			success= false;
		}
		if (!success)
		{
			global_d3d_device= NULL;
		}
		if (!success)
		{
			error(_error_delayed, "### ERROR failed to create D3D device");
		}
		else
		{
			RASTERIZER_XBOX_CALL(223, IDirect3DDevice8_GetDeviceCaps(global_d3d_device, &global_d3d_caps));
		}
	}
	if (success)
	{
		RASTERIZER_XBOX_CALL(232, IDirect3DDevice8_Present(global_d3d_device, NULL, NULL, NULL, NULL));
	}
	if (success && global_d3d_device)
	{
		IDirect3DDevice8_Release(global_d3d_device);
		global_d3d_device= NULL;
	}
	if (!success)
	{
		error(_error_delayed, "### ERROR rasterizer_preinitialize failed");
	}

	return success;
}

static long rasterizer_get_refresh_rate(void)
{
	long refresh_rate= D3DPRESENT_RATE_DEFAULT;

	if ((XGetVideoStandard() & XC_VIDEO_STANDARD_PAL_I) && (XGetVideoFlags() & XC_VIDEO_FLAGS_PAL_60Hz))
	{
		refresh_rate= 60;
	}

	return refresh_rate;
}

void rasterizer_initialize(void)
{
	bool success= true;

	if (!rasterizer_globals.initialized)
	{
		match_assert(THIS_FILE, 263, d3d);
		rasterizer_globals.frame_index= 1;
		rasterizer_globals.clip_planes.z_near= rasterizer_clip_defaults.z_near;
		rasterizer_globals.clip_planes.z_far= rasterizer_clip_defaults.z_far;

		short const safe_frame_x= 48;
		short const safe_frame_y= 36;

		rasterizer_globals.screen_bounds.x0= 0;
		rasterizer_globals.screen_bounds.y0= 0;
		rasterizer_globals.screen_bounds.x1= RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH;
		rasterizer_globals.screen_bounds.y1= RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT;
		rasterizer_globals.frame_bounds.x0= rasterizer_globals.screen_bounds.x0 + safe_frame_x;
		rasterizer_globals.frame_bounds.x1= rasterizer_globals.screen_bounds.x1 - safe_frame_x;
		rasterizer_globals.frame_bounds.y0= rasterizer_globals.screen_bounds.y0 + safe_frame_y;
		rasterizer_globals.frame_bounds.y1= rasterizer_globals.screen_bounds.y1 - safe_frame_y;

		{
			DWORD pushbuffer_size= 2048*KILO;
			DWORD pushbuffer_kickoff_size= 32*KILO;

			match_assert(THIS_FILE, 290, (pushbuffer_kickoff_size % KILO) == 0);
			match_assert(THIS_FILE, 291, pushbuffer_kickoff_size>=16*KILO);
			match_assert(THIS_FILE, 292, ((pushbuffer_kickoff_size/KILO) & (pushbuffer_kickoff_size/KILO - 1)) == 0);
			match_assert(THIS_FILE, 295, pushbuffer_size % pushbuffer_kickoff_size == 0);
			match_assert(THIS_FILE, 296, pushbuffer_size>=256*KILO);
			RASTERIZER_XBOX_CALL_NAMED(298, "SetPushBufferSize", d3d->SetPushBufferSize(pushbuffer_size, pushbuffer_kickoff_size));
		}

		success= success && rasterizer_device_initialize((rasterizer_device_parameters const *)&rasterizer_debug_options);
		if (success)
		{
			SetupSmartStates();
			rasterizer_shader_submit_initialize();
			rasterizer_stencilshadow_isq_initialize();
			rasterizer_xbox_stencilshadow_draw_initialize();
			rasterizer_stipple_initialize();
			rasterizer_submit_initialize();
		}
		if (success)
		{
			success= rasterizer_palette_new(_rasterizer_palette_type_256, global_vector_palette, (void **)&global_bump_map_palette);
			if (success)
			{
				system_debug_memory("after CreatePalette");
				RASTERIZER_XBOX_CALL(334, IDirect3DDevice8_SetPalette(global_d3d_device, 0, global_bump_map_palette));
				RASTERIZER_XBOX_CALL(335, IDirect3DDevice8_SetPalette(global_d3d_device, 1, global_bump_map_palette));
				RASTERIZER_XBOX_CALL(336, IDirect3DDevice8_SetPalette(global_d3d_device, 2, global_bump_map_palette));
				RASTERIZER_XBOX_CALL(337, IDirect3DDevice8_SetPalette(global_d3d_device, 3, global_bump_map_palette));
			}
			csmemset(global_e3_hack_palettes, 0, sizeof(global_e3_hack_palettes));
		}
		if (success)
		{
			RASTERIZER_XBOX_CALL(346, IDirect3DDevice8_SetShaderConstantMode(global_d3d_device, D3DSCM_192CONSTANTS));
			SetRenderStateSmart(D3DRS_ZENABLE, D3DZB_USEW);
			SetRenderStateSmart(D3DRS_ZWRITEENABLE, TRUE);
			SetRenderStateSmart(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			SetRenderStateSmart(D3DRS_ZBIAS, 0);
			SetRenderStateSmart(D3DRS_SOLIDOFFSETENABLE, TRUE);
			SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
			SetRenderStateSmart(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
			SetRenderStateSmart(D3DRS_ALPHAREF, 0);
			SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, FALSE);
			SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_ONE);
			SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_ZERO);
			SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			SetRenderStateSmart(D3DRS_FOGENABLE, TRUE);
			SetRenderStateSmart(D3DRS_LIGHTING, FALSE);
			SetRenderStateSmart(D3DRS_SPECULARENABLE, TRUE);
			SetTextureStageStateSmart(0, D3DTSS_TEXCOORDINDEX, 0);
			SetTextureStageStateSmart(1, D3DTSS_TEXCOORDINDEX, 1);
			SetTextureStageStateSmart(2, D3DTSS_TEXCOORDINDEX, 2);
			SetTextureStageStateSmart(3, D3DTSS_TEXCOORDINDEX, 3);
		}
		rasterizer_memory_initialize();
		system_debug_memory("after rasterizer_memory_initialize()");
		success= success && rasterizer_primary_targets_initialize();
		system_debug_memory("after rasterizer_primary_targets_initialize()");
		success= success && rasterizer_secondary_targets_initialize();
		system_debug_memory("after rasterizer_secondary_targets_initialize()");
		success= success && rasterizer_default_bitmaps_initialize();
		system_debug_memory("after rasterizer_default_bitmaps_initialize()");
		success= success && rasterizer_transparent_geometry_initialize();
		system_debug_memory("after rasterizer_transparent_geometry_initialize()");
		success= success && rasterizer_vertex_shaders_initialize();
		system_debug_memory("after rasterizer_vertex_shaders_initialize()");
		success= success && rasterizer_debug_initialize();
		system_debug_memory("after rasterizer_debug_initialize()");
		success= success && rasterizer_text_cache_initialize();
		system_debug_memory("after rasterizer_text_cache_initialize()");
		success= success && rasterizer_detail_objects_initialize();
		system_debug_memory("after rasterizer_detail_objects_initialize()");
		success= success && rasterizer_profile_initialize();
		system_debug_memory("after rasterizer_profile_initialize()");
		success= success && rasterizer_dynamic_reflect_initialize();
		system_debug_memory("after rasterizer_dynamic_reflect_initialize()");
		c_rasterizer_primitive_list::initialize_for_game();
		system_debug_memory("after c_rasterizer_primitive_list::initialize_for_game()");
		rasterizer_progress_bar_initialize();
		system_debug_memory("after rasterizer_progress_bar_initialize()");
		rasterizer_cinematics_initialize();
		system_debug_memory("after rasterizer_cinematics_initialize()");
		geometry_cache_new();
		system_debug_memory("after geometry_cache_new()");
		texture_cache_new();
		system_debug_memory("after texture_cache_new()");
		rasterizer_debug_begin();
		if (success)
		{
			rasterizer_globals.initialized= true;
		}
		else
		{
			error(_error_delayed, "### ERROR failed to initialize rasterizer");
		}
	}
}

inline void rasterizer_progress_bar_initialize(void)
{
}

static bool rasterizer_device_initialize(rasterizer_device_parameters const *parameters)
{
	bool success= true;
	D3DPRESENT_PARAMETERS d3d_present_parameters;

	match_assert(THIS_FILE, 502, parameters);
	csmemcpy(&rasterizer_globals.device_parameters, parameters, sizeof(rasterizer_device_parameters));
	csmemset(&d3d_present_parameters, 0, sizeof(d3d_present_parameters));
	d3d_present_parameters.Flags= D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
	d3d_present_parameters.Windowed= FALSE;
	d3d_present_parameters.SwapEffect= D3DSWAPEFFECT_DISCARD;
	d3d_present_parameters.EnableAutoDepthStencil= TRUE;
	d3d_present_parameters.AutoDepthStencilFormat= rasterizer_globals.device_parameters.floating_point_zbuffer ? D3DFMT_F24S8 : D3DFMT_D24S8;
	d3d_present_parameters.BackBufferFormat= D3DFMT_A8R8G8B8;
	d3d_present_parameters.BackBufferWidth= rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
	d3d_present_parameters.BackBufferHeight= rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;
	switch (rasterizer_globals.device_parameters.vblank_interval)
	{
	case 0:
		d3d_present_parameters.FullScreen_PresentationInterval= D3DPRESENT_INTERVAL_IMMEDIATE;
		break;
	case 1:
		d3d_present_parameters.FullScreen_PresentationInterval= D3DPRESENT_INTERVAL_ONE_OR_IMMEDIATE;
		break;
	case 2:
		d3d_present_parameters.FullScreen_PresentationInterval= D3DPRESENT_INTERVAL_TWO_OR_IMMEDIATE;
		break;
	default:
		error(_error_silent, "### ERROR unsupported vblank interval (%d), allowed values are 0, 1 or 2", rasterizer_globals.device_parameters.vblank_interval);
		rasterizer_globals.device_parameters.vblank_interval= 1;
		d3d_present_parameters.FullScreen_PresentationInterval= D3DPRESENT_INTERVAL_DEFAULT;
		break;
	}
	d3d_present_parameters.FullScreen_RefreshRateInHz= rasterizer_get_refresh_rate();
	if (!global_d3d_device)
	{
		s_system_memory_information memory_information;

		BEGIN_TRACKING_NONHEAP_ALLOCATION(&memory_information);
		RASTERIZER_XBOX_CALL_NAMED(553, "CreateDevice", d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, NULL, D3DCREATE_HARDWARE_VERTEXPROCESSING, &d3d_present_parameters, &global_d3d_device));
		END_TRACKING_NONHEAP_ALLOCATION(&memory_information, global_d3d_device, 555, "d3d", "global d3d device", NULL);
	}
	else
	{
		RASTERIZER_XBOX_CALL(562, IDirect3DDevice8_Reset(global_d3d_device, &d3d_present_parameters));
	}
	if (!global_d3d_device)
	{
		success= false;
	}
	if (!success)
	{
		global_d3d_device= NULL;
	}
	system_debug_memory("after CreateDevice/ResetDevice");
	if (success)
	{
		RASTERIZER_XBOX_CALL(572, IDirect3DDevice8_GetDeviceCaps(global_d3d_device, &global_d3d_caps));
		if (rasterizer_globals.device_parameters.flicker_filter < 0 || rasterizer_globals.device_parameters.flicker_filter > 5)
		{
			error(_error_silent, "### ERROR unsupported flicker filter (%d), must be 0-5", rasterizer_globals.device_parameters.flicker_filter);
			rasterizer_globals.device_parameters.flicker_filter= 3;
		}
		current_flicker_filter= NONE;
		current_soft_display_filter= NONE;
	}
	if (!success)
	{
		error(_error_delayed, "### ERROR rasterizer_device_initialize() failed");
	}

	return success;
}

bool rasterizer_recreate_device(void)
{
	rasterizer_device_parameters const *parameters= (rasterizer_device_parameters const *)&rasterizer_debug_options;
	bool success= true;

	if (csmemcmp(&rasterizer_globals.device_parameters, parameters, sizeof(rasterizer_device_parameters)))
	{
		rasterizer_primary_targets_dispose();
		rasterizer_device_initialize(parameters);
		rasterizer_primary_targets_initialize();
	}

	return success;
}

void rasterizer_reset_state(void)
{
}

void rasterizer_frame_begin(rasterizer_frame_begin_parameters const *parameters)
{
	bool success= true;

	match_assert(THIS_FILE, 633, global_d3d_device);
	match_assert(THIS_FILE, 635, parameters);
	match_assert(THIS_FILE, 636, parameters->frame_type>_render_frame_none && parameters->frame_type<NUMBER_OF_RENDER_FRAME_TYPES);
	match_assert(THIS_FILE, 637, parameters->time>=0.0f);
	match_assert(THIS_FILE, 638, parameters->dt>=0.0f);
	global_frame_parameters= *parameters;
	if (rasterizer_globals.clip_planes.z_near == 0.0f)
	{
		rasterizer_globals.clip_planes.z_near= rasterizer_clip_defaults.z_near;
	}
	if (rasterizer_globals.clip_planes.z_far == 0.0f)
	{
		rasterizer_globals.clip_planes.z_far= rasterizer_clip_defaults.z_far;
	}
	rasterizer_globals.clip_planes.z_near= rasterizer_get_near_clip_distance();
	rasterizer_globals.clip_planes.z_far= rasterizer_get_far_clip_distance();
	rasterizer_profile_frame_begin();
	rasterizer_water_set_visibility_for_frame(false);
	rasterizer_lens_flares_begin_for_new_frame();
	rasterizer_stencilshadow_isq_begin_frame();
	rasterizer_dynamic_geometry_frame_begin();
	geometry_cache_idle();
	texture_cache_idle();
	SetRenderStateSmart(D3DRS_DXT1NOISEENABLE, rasterizer_debug_options.DXTC_noise);
	RASTERIZER_XBOX_CALL(663, IDirect3DDevice8_BeginScene(global_d3d_device));
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_frame_begin failed");
	}
}

bool rasterizer_window_begin(rasterizer_window_begin_parameters const *parameters)
{
	bool success= true;

	match_assert(THIS_FILE, 681, parameters);
	match_assert(THIS_FILE, 682, global_d3d_device);
	global_window_parameters= *parameters;
	window_continues_previous_window= previous_window_index != NONE && parameters->player_window_index == NONE;
	previous_window_index= parameters->player_window_index;
	if (rasterizer_debug_options.tiny && parameters->player_window_index != NONE)
	{
		rasterizer_clear(_rasterizer_clear_target | _rasterizer_clear_z | _rasterizer_clear_stencil, 0, 1.0f, 0);
		global_window_parameters.camera.viewport_bounds.x0= (global_window_parameters.camera.viewport_bounds.x0 + 3 * global_window_parameters.camera.viewport_bounds.x1) / 4;
		global_window_parameters.camera.viewport_bounds.y0= (global_window_parameters.camera.viewport_bounds.y0 + 3 * global_window_parameters.camera.viewport_bounds.y1) / 4;
	}
	switch (parameters->rasterizer_target)
	{
	case _rasterizer_window_target_render_primary:
	case _rasterizer_window_target_dynamic_environment_map:
		global_rasterizer_state.rasterizer_target= _rasterizer_target_render_primary;
		break;
	case _rasterizer_window_target_render_secondary:
		global_rasterizer_state.rasterizer_target= _rasterizer_target_render_secondary;
		break;
	default:
		match_unreachable(THIS_FILE, 716);
		break;
	}
	if (parameters->rasterizer_target == _rasterizer_window_target_render_primary)
	{
		match_assert(THIS_FILE, 721, parameters->camera.z_near!=0.0f);
	}
	else
	{
		rasterizer_profile_enable(false);
	}
	if (!window_continues_previous_window)
	{
		rasterizer_transparent_geometry_begin();
		rasterizer_lights_begin();
	}
	rasterizer_water_set_visibility_for_window(false);
	rasterizer_active_camouflage_set_visibility(false);
	rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);
	rasterizer_window_set_fog(&parameters->fog);
	if (false)
	{
		_cull_front= D3DCULL_CW;
		_cull_back= D3DCULL_CCW;
	}
	else
	{
		_cull_front= D3DCULL_CCW;
		_cull_back= D3DCULL_CW;
	}
	if (global_window_parameters.rasterizer_target == _rasterizer_window_target_dynamic_environment_map)
	{
		real vsh_constants__viewport_transform[4*VSH_CONSTANTS__VIEWPORT_TRANSFORM_COUNT]=
		{
			64.0f, 0.0f, 0.0f, 64.5f,
			0.0f, -64.0f, 0.0f, 64.5f
		};

		rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__VIEWPORT_TRANSFORM_OFFSET, vsh_constants__viewport_transform, VSH_CONSTANTS__VIEWPORT_TRANSFORM_COUNT);
	}
	else
	{
		long viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		long viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
		real vsh_constants__viewport_transform[4*VSH_CONSTANTS__VIEWPORT_TRANSFORM_COUNT]=
		{
			viewport_width * 0.5f * stencilshadow_control.viewport_scale, 0.0f, 0.0f, (viewport_width + 2 * global_window_parameters.camera.viewport_bounds.x0 + 1) * 0.5f * stencilshadow_control.viewport_scale + 0.03125f,
			0.0f, viewport_height * -0.5f * stencilshadow_control.viewport_scale, 0.0f, (viewport_height + 2 * global_window_parameters.camera.viewport_bounds.y0 + 1) * 0.5f * stencilshadow_control.viewport_scale + 0.03125f
		};

		rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__VIEWPORT_TRANSFORM_OFFSET, vsh_constants__viewport_transform, VSH_CONSTANTS__VIEWPORT_TRANSFORM_COUNT);
	}
	rasterizer_profile_begin(_rasterizer_profile_clear);
	switch (global_window_parameters.clear_mode)
	{
	case _rasterizer_window_clear_none:
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		break;
	case _rasterizer_window_clear_color:
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_clear(_rasterizer_clear_target | _rasterizer_clear_z | _rasterizer_clear_stencil, real_rgb_color_to_pixel32(&global_window_parameters.clear_color), 1.0f, 0);
		break;
	case _rasterizer_window_clear_accumulate:
		if (stencilshadow_control.bump_mode_debug)
		{
			rasterizer_set_target(_rasterizer_target_bump_accumulate, 0, true);
			rasterizer_clear(_rasterizer_clear_target, 0, 1.0f, 0);
		}
		else
		{
			rasterizer_set_target(_rasterizer_target_diffuse_accumulate, 0, true);
			rasterizer_clear(_rasterizer_clear_target, 0, 1.0f, 0);
			rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
			rasterizer_clear(_rasterizer_clear_target | _rasterizer_clear_z | _rasterizer_clear_stencil, 0xFF000000, 1.0f, 0);
		}
		break;
	default:
		match_unreachable(THIS_FILE, 839);
		break;
	}
	rasterizer_profile_end(_rasterizer_profile_clear);
	rasterizer_set_frustum_z(-1.0f, -1.0f);
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, 15, 0.0f, 0.5f, 1.0f, 42.0f);
	SetRenderStateSmart(D3DRS_FILLMODE, rasterizer_debug_options.wireframe_enabled ? D3DFILL_WIREFRAME : D3DFILL_SOLID);
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_window_begin failed");
	}

	return true;
}

void rasterizer_window_get_fog(render_fog *fog)
{
	match_assert(THIS_FILE, 862, fog);
	*fog= global_window_parameters.fog;
}

void rasterizer_window_set_fog(render_fog const *fog)
{
	bool success= true;

	match_assert(THIS_FILE, 874, fog);
	global_window_parameters.fog= *fog;
	if (global_window_parameters.fog.atmospheric_maximum_density <= 0.0f)
	{
		global_window_parameters.fog.atmospheric_maximum_density= 1.0f;
	}
	if (global_window_parameters.fog.atmospheric_maximum_distance == 0.0f || !rasterizer_debug_options.fog_atmosphere)
	{
		global_window_parameters.fog.atmospheric_maximum_density= 0.0f;
		global_window_parameters.fog.atmospheric_minimum_distance= global_window_parameters.camera.z_far;
		global_window_parameters.fog.atmospheric_maximum_distance= global_window_parameters.camera.z_far * 2.0f;
	}
	if (global_window_parameters.fog.planar_maximum_density <= 0.0f)
	{
		global_window_parameters.fog.planar_maximum_density= 1.0f;
	}
	if (global_window_parameters.fog.planar_mode == _render_planar_fog_mode_off || TEST_FLAG(fog->fog_definition_flags, _fog_definition_screen_effect_only_bit) || !rasterizer_debug_options.fog_plane)
	{
		global_window_parameters.fog.planar_mode= _render_planar_fog_mode_off;
		global_window_parameters.fog.planar_maximum_density= 0.0f;
		global_window_parameters.fog.planar_maximum_distance= 1.0f;
		global_window_parameters.fog.planar_maximum_depth= 1.0f;
		global_window_parameters.fog.planar_color= *global_real_rgb_white;
		plane3d_from_point_and_normal(&global_window_parameters.fog.plane, &global_window_parameters.camera.position, &global_window_parameters.camera.forward);
	}
	else if (global_window_parameters.fog.planar_mode == _render_planar_fog_mode_fully_fogged)
	{
		match_assert(THIS_FILE, 919, global_window_parameters.fog.planar_maximum_distance!=0.0f);
		global_window_parameters.fog.planar_maximum_depth= 1.0f;
		plane3d_from_point_and_normal(&global_window_parameters.fog.plane, &global_window_parameters.camera.position, &global_window_parameters.camera.forward);
		global_window_parameters.fog.plane.d+= global_window_parameters.camera.z_far;
	}
	match_assert(THIS_FILE, 932, global_window_parameters.fog.atmospheric_maximum_distance>=global_window_parameters.fog.atmospheric_minimum_distance);
	match_assert(THIS_FILE, 933, global_window_parameters.fog.planar_maximum_distance>0.0f);
	match_assert(THIS_FILE, 934, global_window_parameters.fog.planar_maximum_depth>0.0f);

	{
		real vsh_constants__fog[4*VSH_CONSTANTS__FOG_COUNT];
		real planar_fog_inverse_distance;
		real planar_fog_inverse_depth;
		real eye_distance_to_fog_plane;
		real atmospheric_fog_depth;
		real eye_distance_to_camera_plane;
		real one_over_atmospheric_range;

		one_over_atmospheric_range= 1.0f/(global_window_parameters.fog.atmospheric_maximum_distance - global_window_parameters.fog.atmospheric_minimum_distance);
		eye_distance_to_fog_plane= plane3d_distance_to_point(&global_window_parameters.fog.plane, &global_window_parameters.camera.position);
		eye_distance_to_camera_plane= dot_product3d((real_vector3d const *)&global_window_parameters.camera.position, &global_window_parameters.camera.forward);
		planar_fog_inverse_distance= 1.0f/global_window_parameters.fog.planar_maximum_distance;
		planar_fog_inverse_depth= 1.0f/global_window_parameters.fog.planar_maximum_depth;
		vsh_constants__fog[0]= one_over_atmospheric_range * global_window_parameters.camera.forward.i;
		vsh_constants__fog[1]= one_over_atmospheric_range * global_window_parameters.camera.forward.j;
		vsh_constants__fog[2]= one_over_atmospheric_range * global_window_parameters.camera.forward.k;
		vsh_constants__fog[3]= -one_over_atmospheric_range * (eye_distance_to_camera_plane + global_window_parameters.fog.atmospheric_minimum_distance);
		vsh_constants__fog[4]= -planar_fog_inverse_depth * global_window_parameters.fog.plane.n.i;
		vsh_constants__fog[5]= -planar_fog_inverse_depth * global_window_parameters.fog.plane.n.j;
		vsh_constants__fog[6]= -planar_fog_inverse_depth * global_window_parameters.fog.plane.n.k;
		vsh_constants__fog[7]= planar_fog_inverse_depth * global_window_parameters.fog.plane.d;
		vsh_constants__fog[8]= planar_fog_inverse_distance * global_window_parameters.camera.forward.i;
		vsh_constants__fog[9]= planar_fog_inverse_distance * global_window_parameters.camera.forward.j;
		vsh_constants__fog[10]= planar_fog_inverse_distance * global_window_parameters.camera.forward.k;
		vsh_constants__fog[11]= -planar_fog_inverse_distance * eye_distance_to_camera_plane;
		vsh_constants__fog[12]= PIN(global_window_parameters.fog.atmospheric_maximum_density, 0.0f, 1.0f);
		vsh_constants__fog[13]= PIN(-eye_distance_to_fog_plane * planar_fog_inverse_depth, 0.0f, 1.0f);
		vsh_constants__fog[14]= PIN(global_window_parameters.fog.planar_maximum_density, 0.0f, 1.0f);
		vsh_constants__fog[15]= 0.0f;
		RASTERIZER_XBOX_CALL(970, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__FOG_OFFSET, vsh_constants__fog, VSH_CONSTANTS__FOG_COUNT));
	}

	SetRenderStateSmart(D3DRS_FOGCOLOR, real_rgb_color_to_pixel32(&global_window_parameters.fog.atmospheric_color));
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_fog failed");
	}
}

bool rasterizer_scene_begin(rasterizer_scene_begin_parameters const *parameters)
{
	bool success= true;

	match_assert(THIS_FILE, 988, parameters);
	match_assert(THIS_FILE, 989, global_d3d_device);
	global_scene_parameters= *parameters;
	rasterizer_globals.z_near_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_near, _rasterizer_z_value_w_buffer);
	rasterizer_globals.z_far_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_far, _rasterizer_z_value_w_buffer);
	if (rasterizer_debug_options.far_clip_nudge)
	{
		rasterizer_globals.z_far_value= rasterizer_distance_to_z_value(0.99f * rasterizer_globals.clip_planes.z_far, _rasterizer_z_value_w_buffer);
	}
	if (parameters->depth_range == _render_scene_depth_range_far)
	{
		rasterizer_globals.z_near_value= rasterizer_distance_to_z_value(parameters->depth, _rasterizer_z_value_w_buffer);
	}
	else if (parameters->depth_range == _render_scene_depth_range_near)
	{
		global_rasterizer_state.rasterizer_target= _rasterizer_target_depth_of_field_near;
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_clear(_rasterizer_clear_target | _rasterizer_clear_z | _rasterizer_clear_stencil, 0, 1.0f, 0);
	}
	rasterizer_set_z_clipping(false, 0.0f, 0.0f);

	return success;
}

void rasterizer_scene_end(void)
{
	if (global_scene_parameters.depth_range)
	{
		global_rasterizer_state.rasterizer_target= _rasterizer_target_render_primary;
		rasterizer_globals.z_near_value= 0.0f;
		rasterizer_globals.z_far_value= 16777215.0f;
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_set_z_clipping(false, 0.0f, 0.0f);
	}
}

void rasterizer_render_scene(void)
{
	rasterizer_screen_effect_parameters const *cinematic_parameters= NULL;

	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_rasterizer);
	cinematic_parameters= rasterizer_screen_effect_get_cinematic_parameters(cinematic_parameters);
	if (stencilshadow_control.bump_mode_debug)
	{
		render_scene(_render_scene_type_bumpaccum, false, false, false, _render_scene_depth_range_all, _render_scene_depth_range_all, 0.0f);
	}
	else if (rasterizer_debug_options.debug_view)
	{
		render_scene(_render_scene_type_debug_view, false, false, false, _render_scene_depth_range_all, _render_scene_depth_range_all, 0.0f);
	}
	else if (global_window_parameters.rasterizer_target == _rasterizer_window_target_dynamic_environment_map)
	{
		render_scene(_render_scene_type_normal, true, false, false, _render_scene_depth_range_all, _render_scene_depth_range_all, 0.0f);
	}
	else if (cinematic_parameters && cinematic_parameters->depth_of_field_enabled && rasterizer_debug_options.screen_effects && !rasterizer_multiple_page_screenshot_in_progress())
	{
		bool lens_flares_near= rasterizer_debug_options.lens_flares_dof_region == _lens_flares_dof_region_near;
		bool lens_flares_far= rasterizer_debug_options.lens_flares_dof_region == _lens_flares_dof_region_far;

		render_scene(_render_scene_type_normal, true, lens_flares_near, false, _render_scene_depth_range_far, _render_scene_depth_range_far, cinematic_parameters->depth_of_field_separation_distance);
		render_scene(_render_scene_type_normal, true, lens_flares_far, false, _render_scene_depth_range_near, _render_scene_depth_range_near, cinematic_parameters->depth_of_field_separation_distance);
		rasterizer_dof_blur_far_field(cinematic_parameters->depth_of_field_far_blur);
		rasterizer_dof_blur_near_field(cinematic_parameters->depth_of_field_near_blur, cinematic_parameters->depth_of_field_separation_distance);
		rasterizer_dof_composite();
	}
	else
	{
		render_scene(_render_scene_type_normal, true, true, true, _render_scene_depth_range_all, _render_scene_depth_range_all, 0.0f);
	}
	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_rasterizer);
}

bool rasterizer_multiple_page_screenshot_in_progress(void)
{
	return global_frame_parameters.frame_type >= _render_frame_screenshot_page && global_frame_parameters.frame_type <= _render_frame_screenshot_page_no_bloom;
}

void rasterizer_postprocess_scene(long user_index, bool draw_lens_flares, bool draw_bloom)
{
	rasterizer_shader_submit_initialize();
	rasterizer_xbox_stencilshadow_do_screenspace_effects();
	if (draw_bloom)
	{
		rasterizer_bloom();
	}
	if (draw_lens_flares)
	{
		rasterizer_lens_flares_draw();
	}
}

void rasterizer_postprocess_frame(void)
{
}

void rasterizer_window_end(void)
{
	bool success= true;

	match_assert(THIS_FILE, 1139, global_d3d_device);
	if (render_globals.player_window_count > 1 && !rasterizer_debug_options.pad3)
	{
		RASTERIZER_XBOX_CALL(1166, IDirect3DDevice8_Clear(global_d3d_device, 0, NULL, D3DCLEAR_TARGET_A, 0, 1.0f, 0x00));
	}
	if (global_window_parameters.has_mirror)
	{
		rectangle2d bounds;

		bounds.x0= RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH - RASTERIZER_SECONDARY_RENDER_TARGET_DEBUG_WIDTH;
		bounds.x1= RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH;
		bounds.y0= 0;
		bounds.y1= RASTERIZER_SECONDARY_RENDER_TARGET_DEBUG_HEIGHT;
		rasterizer_secondary_render_target_debug(&bounds);
	}
	if (!window_continues_previous_window)
	{
		rasterizer_transparent_geometry_end();
		rasterizer_lights_end();
		rasterizer_debug_end();
		rasterizer_debug_begin();
	}
	if (global_window_parameters.rasterizer_target)
	{
		rasterizer_profile_enable(true);
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_window_end failed");
	}
}

void rasterizer_frame_end(void)
{
	bool success= true;

	match_assert(THIS_FILE, 1221, global_d3d_device);
	RASTERIZER_XBOX_CALL(1224, IDirect3DDevice8_EndScene(global_d3d_device));
	if (rasterizer_debug_options.frame_dump)
	{
		rasterizer_debug_options.frame_dump= false;
	}
	rasterizer_profile_frame_end();
	rasterizer_stencilshadow_isq_end_frame();
	current_vertex_shader_index= NONE;
	for (short stage= 0; stage < RASTERIZER_MAXIMUM_TEXTURE_STAGES; stage++)
	{
		rasterizer_submit_texture(stage, NULL);
	}
	rasterizer_synchronize_textures();
	RASTERIZER_XBOX_CALL(1257, IDirect3DDevice8_SetIndices(global_d3d_device, NULL, 0));
	RASTERIZER_XBOX_CALL(1260, IDirect3DDevice8_SetPixelShader(global_d3d_device, 0));
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_frame_end failed");
	}
}

void rasterizer_present(bitmap_data *screenshot_bitmap)
{
	bool success= true;

	match_assert(THIS_FILE, 1276, global_d3d_device);
	if (screenshot_bitmap && screenshot_bitmap->base_address)
	{
		rectangle2d bounds= rasterizer_globals.screen_bounds;

		if ((screenshot_bitmap->format == _bitmap_format_a8r8g8b8 || screenshot_bitmap->format == _bitmap_format_x8r8g8b8) && screenshot_bitmap->mipmap_count == 0 && bounds.x0 >= 0 && bounds.y0 >= 0 && bounds.x1 <= screenshot_bitmap->width && bounds.y1 <= screenshot_bitmap->height)
		{
			IDirect3DSurface8 *d3d_surface= NULL;
			D3DSURFACE_DESC d3d_surfacedesc;

			RASTERIZER_XBOX_CALL(1293, IDirect3DDevice8_GetBackBuffer(global_d3d_device, 0, D3DBACKBUFFER_TYPE_MONO, &d3d_surface));
			RASTERIZER_XBOX_CALL(1294, IDirect3DSurface8_GetDesc(d3d_surface, &d3d_surfacedesc));
			if (success && d3d_surfacedesc.Size == d3d_surfacedesc.Width * d3d_surfacedesc.Height * 4)
			{
				D3DLOCKED_RECT d3d_locked_rect;

				RASTERIZER_XBOX_CALL(1299, IDirect3DSurface8_LockRect(d3d_surface, &d3d_locked_rect, NULL, D3DLOCK_READONLY|D3DLOCK_TILED));
				if (success && d3d_locked_rect.pBits)
				{
					short screen_width= rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
					short screen_height= rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;
					short row;

					match_assert(THIS_FILE, 1308, d3d_locked_rect.Pitch==bitmap_format_get_bits_per_pixel(screenshot_bitmap->format)*screen_width/CHAR_BITS);
					for (row= 0; row < screen_height; row++)
					{
						void *destination_pixels= bitmap_2d_address(screenshot_bitmap, bounds.x0, (short)(bounds.y0 + row), 0);
						void const *source_pixels= (byte *)d3d_locked_rect.pBits + d3d_locked_rect.Pitch * row;

						csmemcpy(destination_pixels, source_pixels, d3d_locked_rect.Pitch);
					}
					RASTERIZER_XBOX_CALL(1318, IDirect3DSurface8_UnlockRect(d3d_surface));
				}
				else
				{
					error(_error_silent, "### ERROR rasterizer_present: failed to lock backbuffer surface");
					success= false;
				}
			}
			else
			{
				error(_error_silent, "### ERROR rasterizer_present: failed to get backbuffer surface");
				success= false;
			}
		}
		else
		{
			error(_error_silent, "### ERROR rasterizer_present: invalid bitmap");
			success= false;
		}
	}
	RASTERIZER_XBOX_CALL(1378, IDirect3DDevice8_SetBackBufferScale(global_d3d_device, stencilshadow_control.viewport_scale, stencilshadow_control.viewport_scale));
	RASTERIZER_XBOX_CALL(1379, IDirect3DDevice8_Present(global_d3d_device, NULL, NULL, window_globals.hWndPresentTarget, NULL));
	RASTERIZER_XBOX_CALL(1380, IDirect3DDevice8_SetBackBufferScale(global_d3d_device, 1.f, 1.f));
	if (current_flicker_filter != rasterizer_globals.device_parameters.flicker_filter || current_soft_display_filter != rasterizer_globals.device_parameters.soft_display_filter)
	{
		IDirect3DDevice8_SetFlickerFilter(global_d3d_device, rasterizer_globals.device_parameters.flicker_filter);
		IDirect3DDevice8_SetSoftDisplayFilter(global_d3d_device, rasterizer_globals.device_parameters.soft_display_filter);
		current_flicker_filter= rasterizer_globals.device_parameters.flicker_filter;
		current_soft_display_filter= rasterizer_globals.device_parameters.soft_display_filter;
	}
	rasterizer_globals.frame_index++;
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_present failed");
	}
}

void rasterizer_dispose(void)
{
	bool success= true;

	c_rasterizer_primitive_list::dispose_from_game();
	rasterizer_primary_targets_dispose();
	rasterizer_secondary_targets_dispose();
	rasterizer_default_bitmaps_dispose();
	rasterizer_transparent_geometry_dispose();
	rasterizer_vertex_shaders_dispose();
	rasterizer_debug_dispose();
	rasterizer_text_cache_dispose();
	rasterizer_detail_objects_dispose();
	rasterizer_profile_dispose();
	rasterizer_cinematics_dispose();
	rasterizer_progress_bar_dispose();
	texture_cache_delete();
	geometry_cache_delete();
	if (global_d3d_device)
	{
		IDirect3DDevice8_Release(global_d3d_device);
		global_d3d_device= NULL;
	}
	if (d3d)
	{
		IDirect3D8_Release(d3d);
		d3d= NULL;
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_dispose failed");
	}
}

inline void rasterizer_progress_bar_dispose(void)
{
}

void rasterizer_set_vblank_callback(rasterizer_vblank_proc vblank_proc)
{
	IDirect3DDevice8_SetVerticalBlankCallback(global_d3d_device, (D3DVBLANKCALLBACK)vblank_proc);
}

void rasterizer_set_wait_callback(rasterizer_wait_proc wait_proc)
{
	IDirect3DDevice8_SetWaitCallback(global_d3d_device, wait_proc);
}

bool rasterizer_wait_complete(void)
{
	bool pending= IDirect3DDevice8_GetPushDistance(global_d3d_device, D3DDISTANCE_FENCES_TOWAIT) > 0;

	return !pending;
}

long rasterizer_vblank_callback(void const *data)
{
	D3DVBLANKDATA const *vblank_data= (D3DVBLANKDATA const *)data;
	long vblanks_since_swap= 0;

	rasterizer_globals.vblank_index++;
	if (vblank_data->Swap != last_swap_index)
	{
		vblanks_since_swap= (long)(rasterizer_globals.vblank_index - rasterizer_globals.last_swap_vblank_index);
		rasterizer_globals.last_swap_vblank_index= rasterizer_globals.vblank_index;
		last_swap_index= vblank_data->Swap;
	}

	return vblanks_since_swap;
}

void rasterizer_hud_begin(void)
{
}

void rasterizer_hud_end(void)
{
}

void rasterizer_ui_begin(void)
{
}

void rasterizer_ui_end(void)
{
}

void rasterizer_set_framebuffer_blend_function(short framebuffer_blend_function)
{
	static long const srcblend_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS + 1]=
	{
		D3DBLEND_SRCALPHA,
		D3DBLEND_DESTCOLOR,
		D3DBLEND_DESTCOLOR,
		D3DBLEND_ONE,
		D3DBLEND_ONE,
		D3DBLEND_ONE,
		D3DBLEND_ONE,
		D3DBLEND_ONE,
		NONE
	};
	static long const destblend_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS + 1]=
	{
		D3DBLEND_INVSRCALPHA,
		D3DBLEND_ZERO,
		D3DBLEND_SRCCOLOR,
		D3DBLEND_ONE,
		D3DBLEND_ONE,
		D3DBLEND_ONE,
		D3DBLEND_ONE,
		D3DBLEND_INVSRCALPHA,
		NONE
	};
	static long const blendop_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS + 1]=
	{
		D3DBLENDOP_ADD,
		D3DBLENDOP_ADD,
		D3DBLENDOP_ADD,
		D3DBLENDOP_ADD,
		D3DBLENDOP_REVSUBTRACT,
		D3DBLENDOP_MIN,
		D3DBLENDOP_MAX,
		D3DBLENDOP_ADD,
		NONE
	};
	bool success= true;

	match_assert(THIS_FILE, 1574, framebuffer_blend_function>=0 && framebuffer_blend_function<NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS);
	match_assert(THIS_FILE, 1575, srcblend_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS]==NONE);
	match_assert(THIS_FILE, 1576, destblend_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS]==NONE);
	match_assert(THIS_FILE, 1577, blendop_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS]==NONE);
	SetRenderStateSmart(D3DRS_SRCBLEND, srcblend_table[framebuffer_blend_function]);
	SetRenderStateSmart(D3DRS_DESTBLEND, destblend_table[framebuffer_blend_function]);
	SetRenderStateSmart(D3DRS_BLENDOP, blendop_table[framebuffer_blend_function]);
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_framebuffer_blend_function failed");
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture_bitmap_data failed");
	}
}

bool rasterizer_set_texture_bitmap_data(short stage, bitmap_data const *bitmap, real lod_bias)
{
	bool success= true;

	match_assert(THIS_FILE, 1603, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
	if (bitmap)
	{
		void *hardware_format= texture_cache_bitmap_load((bitmap_data *)bitmap, lod_bias);

		rasterizer_submit_texture(stage, (D3DBaseTexture *)hardware_format);
	}
	else
	{
		match_vwarn(THIS_FILE, 1613, false, "### YOU GOT FUCKED in rasterizer_set_texture_bitmap_data");
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}

	return success;
}

bool rasterizer_set_texture_direct(short stage, long bitmap_group_index, short bitmap_index, real lod_bias)
{
	bool success= true;
	bool texture_found= false;

	match_assert(THIS_FILE, 1629, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
	if (bitmap_group_index != NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

		if (group && group->bitmaps.count > 0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index % group->bitmaps.count));

			if (bitmap)
			{
				rasterizer_set_texture_bitmap_data(stage, bitmap, lod_bias);
				texture_found= true;
				rasterizer_shader_override_texture_cached_state(stage, bitmap_group_index, bitmap_index);
			}
		}
	}
	if (!texture_found)
	{
		match_vwarn(THIS_FILE, 1659, false, "### YOU GOT FUCKED in rasterizer_set_texture_direct");
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture_direct failed");
	}

	return texture_found;
}

bool rasterizer_set_texture_direct_non_blocking(short stage, long bitmap_group_index, short bitmap_index)
{
	bool success= true;
	bool texture_found= false;
	bool would_block= false;

	match_assert(THIS_FILE, 1680, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
	if (bitmap_group_index != NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count > 0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index % group->bitmaps.count));

			if (bitmap)
			{
				texture_found= true;
				if (texture_cache_bitmap_precache(bitmap, 0.0f))
				{
					rasterizer_set_texture_bitmap_data(stage, bitmap, 0.0f);
					rasterizer_shader_override_texture_cached_state(stage, bitmap_group_index, bitmap_index);
				}
				else
				{
					would_block= true;
				}
			}
		}
	}
	if (!texture_found)
	{
		match_vwarn(THIS_FILE, 1713, false, "### YOU GOT FUCKED in rasterizer_set_texture_direct_non_blocking");
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture_direct failed");
	}

	return would_block;
}

void rasterizer_set_texture(short stage, short type, short usage, long bitmap_group_index, short bitmap_index, real lod_bias)
{
	bool success= true;
	bool texture_found= false;

	match_assert(THIS_FILE, 1736, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
	match_assert(THIS_FILE, 1737, type>=0 && type<NUMBER_OF_BITMAP_TYPES);
	match_assert(THIS_FILE, 1738, usage>=0 && usage<NUMBER_OF_BITMAP_USAGES);
	if ((rasterizer_debug_options.bump_mapping || usage != _bitmap_usage_vector) && bitmap_group_index != NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count > 0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index % group->bitmaps.count));

			if (bitmap->type == type)
			{
				if (bitmap)
				{
					rasterizer_set_texture_bitmap_data(stage, bitmap, lod_bias);
					texture_found= true;
					rasterizer_shader_override_texture_cached_state(stage, bitmap_group_index, bitmap_index);
				}
			}
			else
			{
				error(_error_silent, "### ERROR incompatible bitmap type in shader got %s expected %s", bitmap_type_get_string(bitmap->type), bitmap_type_get_string(type));
			}
		}
	}
	if (!texture_found)
	{
		long default_bitmap_group_index= global_rasterizer_data->default_textures[type].index;

		if (default_bitmap_group_index != NONE)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(default_bitmap_group_index, usage);

			if (bitmap)
			{
				rasterizer_set_texture_bitmap_data(stage, bitmap, lod_bias);
				texture_found= true;
				rasterizer_shader_override_texture_cached_state(stage, default_bitmap_group_index, usage);
			}
		}
		if (!texture_found)
		{
			match_vwarn(THIS_FILE, 1791, false, "### YOU GOT FUCKED in rasterizer_set_texture");
			error(_error_silent, "### ERROR default texture not found (stage=%d, type=%d, usage=%d)", stage, type, usage);
		}
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture failed");
	}
}

bool rasterizer_set_texture_non_blocking(short stage, short type, short usage, long bitmap_group_index, short bitmap_index)
{
	bool success= true;
	bool texture_found= false;
	bool would_block= false;

	match_assert(THIS_FILE, 1816, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
	match_assert(THIS_FILE, 1817, type>=0 && type<NUMBER_OF_BITMAP_TYPES);
	match_assert(THIS_FILE, 1818, usage>=0 && usage<NUMBER_OF_BITMAP_USAGES);
	if ((rasterizer_debug_options.bump_mapping || usage != _bitmap_usage_vector) && bitmap_group_index != NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count > 0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index % group->bitmaps.count));

			if (texture_cache_bitmap_precache(bitmap, 0.0f))
			{
				if (bitmap->type == type)
				{
					if (bitmap)
					{
						rasterizer_set_texture_bitmap_data(stage, bitmap, 0.0f);
						texture_found= true;
						last_texture_width= bitmap->width;
						last_texture_height= bitmap->height;
					}
				}
				else
				{
					error(_error_silent, "### ERROR incompatible bitmap type in shader got %s expected %s", bitmap_type_get_string(bitmap->type), bitmap_type_get_string(type));
				}
			}
			else
			{
				would_block= true;
				texture_found= true;
			}
		}
	}
	if (!texture_found)
	{
		long default_bitmap_group_index= global_rasterizer_data->default_textures[type].index;

		if (default_bitmap_group_index != NONE)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(default_bitmap_group_index, usage);

			if (bitmap)
			{
				rasterizer_set_texture_bitmap_data(stage, bitmap, 0.0f);
				texture_found= true;
				last_texture_width= bitmap->width;
				last_texture_height= bitmap->height;
			}
		}
		if (!texture_found)
		{
			match_vwarn(THIS_FILE, 1884, false, "### YOU GOT FUCKED in rasterizer_set_texture_non_blocking");
			error(_error_silent, "### ERROR default texture not found (stage=%d, type=%d, usage=%d)", stage, type, usage);
		}
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture_non_blocking failed");
	}

	return would_block;
}

static bool rasterizer_primary_targets_initialize(void)
{
	bool success= true;

	RASTERIZER_XBOX_CALL(1904, IDirect3DDevice8_GetBackBuffer(global_d3d_device, 0, D3DBACKBUFFER_TYPE_MONO, &global_d3d_surface_render_primary));
	RASTERIZER_XBOX_CALL(1905, IDirect3DDevice8_GetDepthStencilSurface(global_d3d_device, &global_d3d_surface_render_primary_z));
	if (!global_d3d_surface_render_primary || !global_d3d_surface_render_primary_z)
	{
		success= false;
	}
	global_d3d_texture_render_primary[0]= (IDirect3DTexture8 *)debug_malloc(sizeof(IDirect3DTexture8), 0, THIS_FILE, 1916, "render primary", "0", "");
	global_d3d_texture_render_primary[1]= (IDirect3DTexture8 *)debug_malloc(sizeof(IDirect3DTexture8), 0, THIS_FILE, 1917, "render primary", "1", "");
	system_debug_memory("after malloc() global_d3d_texture_render_...");
	if (global_d3d_texture_render_primary[0] && global_d3d_texture_render_primary[1])
	{
		for (short index= 0; index < 2; index++)
		{
			IDirect3DTexture8 *d3d_texture= global_d3d_texture_render_primary[index];
			DWORD reference_count= 1;

			d3d_texture->Common= reference_count | D3DCOMMON_TYPE_TEXTURE;
			d3d_texture->Data= index == 1 ? global_d3d_surface_render_primary->Data : 0;
			d3d_texture->Lock= 0;
			d3d_texture->Size= 0x271DF27F;
			d3d_texture->Format= 0x00011229;
		}
	}
	else
	{
		success= false;
	}
	global_d3d_surface_z_as_target= (IDirect3DSurface8 *)debug_malloc(sizeof(IDirect3DSurface8), 0, THIS_FILE, 1957, "d3d surface as target", "", "");
	if (global_d3d_surface_z_as_target)
	{
		*global_d3d_surface_z_as_target= *global_d3d_surface_render_primary;
		global_d3d_surface_z_as_target->Data= global_d3d_surface_render_primary_z->Data;
	}
	else
	{
		success= false;
	}
	global_d3d_texture_z_as_target= (IDirect3DTexture8 *)debug_malloc(sizeof(IDirect3DTexture8), 0, THIS_FILE, 1970, "d3d texture as target", "", "");
	system_debug_memory("after malloc() global_d3d_texture_z_as_target");
	if (global_d3d_texture_z_as_target)
	{
		IDirect3DTexture8 *d3d_texture= global_d3d_texture_z_as_target;
		DWORD reference_count= 1;

		d3d_texture->Common= reference_count | D3DCOMMON_TYPE_TEXTURE;
		d3d_texture->Data= global_d3d_surface_render_primary_z->Data;
		d3d_texture->Lock= 0;
		d3d_texture->Size= 0x271DF27F;
		d3d_texture->Format= 0x00011229;
	}
	else
	{
		success= false;
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_primary_targets_initialize() failed to capture D3D render surface(s)");
	}

	return success;
}

static bool rasterizer_secondary_targets_initialize(void)
{
	bool success= true;

	rasterizer_allocate_texture(RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH, RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT, 0, _rasterizer_texture_usage_render_target, _bitmap_format_a8r8g8b8, true, (void **)&global_d3d_texture_b);
	RASTERIZER_XBOX_CALL_NAMED(2028, "GetSurfaceLevel", global_d3d_texture_b->GetSurfaceLevel(0, &global_d3d_surface_b));
	rasterizer_allocate_texture(RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH, RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT, 0, _rasterizer_texture_usage_render_target, _bitmap_format_a8r8g8b8, true, (void **)&global_d3d_texture_d);
	RASTERIZER_XBOX_CALL_NAMED(2040, "GetSurfaceLevel", global_d3d_texture_d->GetSurfaceLevel(0, &global_d3d_surface_d));
	rasterizer_allocate_texture(RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH, RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT, 0, _rasterizer_texture_usage_render_target, _bitmap_format_a8r8g8b8, true, (void **)&global_d3d_texture_t);
	RASTERIZER_XBOX_CALL_NAMED(2052, "GetSurfaceLevel", global_d3d_texture_t->GetSurfaceLevel(0, &global_d3d_surface_t));
	rasterizer_allocate_texture(RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH, RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT, 0, _rasterizer_texture_usage_render_target, _bitmap_format_a8r8g8b8, true, (void **)&global_d3d_texture_dof_near);
	RASTERIZER_XBOX_CALL_NAMED(2064, "GetSurfaceLevel", global_d3d_texture_dof_near->GetSurfaceLevel(0, &global_d3d_surface_dof_near));
	if (!global_d3d_texture_b || !global_d3d_surface_b || !global_d3d_texture_d || !global_d3d_surface_d || !global_d3d_texture_t || !global_d3d_surface_t || !global_d3d_texture_dof_near || !global_d3d_surface_dof_near)
	{
		success= false;
	}
	else
	{
		D3DTILE rendertarget_tile;

		rendertarget_tile.Flags= 0;
		rendertarget_tile.pMemory= NULL;
		rendertarget_tile.Size= RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH * RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT * 4;
		rendertarget_tile.Pitch= RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH * 4;
		rendertarget_tile.ZStartTag= 0;
		rendertarget_tile.ZOffset= 0;
		rendertarget_tile.pMemory= (void *)(global_d3d_surface_b->Data | 0x80000000);
		RASTERIZER_XBOX_CALL(2090, IDirect3DDevice8_SetTile(global_d3d_device, 2, &rendertarget_tile));
		rendertarget_tile.pMemory= (void *)(global_d3d_surface_d->Data | 0x80000000);
		RASTERIZER_XBOX_CALL(2093, IDirect3DDevice8_SetTile(global_d3d_device, 3, &rendertarget_tile));
		rendertarget_tile.pMemory= (void *)(global_d3d_surface_t->Data | 0x80000000);
		RASTERIZER_XBOX_CALL(2096, IDirect3DDevice8_SetTile(global_d3d_device, 4, &rendertarget_tile));
		rendertarget_tile.pMemory= (void *)(global_d3d_surface_dof_near->Data | 0x80000000);
		RASTERIZER_XBOX_CALL(2099, IDirect3DDevice8_SetTile(global_d3d_device, 5, &rendertarget_tile));
	}
	system_debug_memory("after allocating offscreen render targets");
	rasterizer_allocate_texture(RASTERIZER_TARGET_BLOOM_SOURCE_WIDTH, RASTERIZER_TARGET_BLOOM_SOURCE_HEIGHT, 0, _rasterizer_texture_usage_render_target, _bitmap_format_a8r8g8b8, true, (void **)&global_d3d_texture_bloom_source);
	RASTERIZER_XBOX_CALL_NAMED(2118, "GetSurfaceLevel", global_d3d_texture_bloom_source->GetSurfaceLevel(0, &global_d3d_surface_bloom_source));
	rasterizer_allocate_texture(RASTERIZER_TARGET_BLOOM_TARGET_WIDTH, RASTERIZER_TARGET_BLOOM_TARGET_HEIGHT, 0, _rasterizer_texture_usage_render_target, _bitmap_format_a8r8g8b8, true, (void **)&global_d3d_texture_bloom_target);
	RASTERIZER_XBOX_CALL_NAMED(2179, "GetSurfaceLevel", global_d3d_texture_bloom_target->GetSurfaceLevel(0, &global_d3d_surface_bloom_target));

	{
		long row_count= RASTERIZER_TARGET_BLOOM_SOURCE_HEIGHT / NUMBER_OF_BLOOM_STREAMS;
		long vertices_per_stream= RASTERIZER_TARGET_BLOOM_SOURCE_WIDTH * (RASTERIZER_TARGET_BLOOM_SOURCE_HEIGHT / NUMBER_OF_BLOOM_STREAMS);
		long stream_index;

		for (stream_index= 0; stream_index < NUMBER_OF_BLOOM_STREAMS; stream_index++)
		{
			long y;
			long x;
			short *vertex_data;

			global_d3d_stream_bloom_source[stream_index]= (D3DVertexBuffer *)debug_malloc(sizeof(D3DVertexBuffer), 0, THIS_FILE, 2193, "bloom source", "", "");
			csmemset(global_d3d_stream_bloom_source[stream_index], 0, sizeof(D3DVertexBuffer));
			global_d3d_stream_bloom_source[stream_index]->Common= 1 | D3DCOMMON_TYPE_VERTEXBUFFER | D3DCOMMON_D3DCREATED;
			global_d3d_stream_bloom_source[stream_index]->Data= global_d3d_texture_bloom_source->Data + stream_index * vertices_per_stream * 4;
			RASTERIZER_XBOX_CREATE(2203, "CreateVertexBuffer", global_d3d_device->CreateVertexBuffer(vertices_per_stream * 4, 0, 0, D3DPOOL_DEFAULT, &global_d3d_stream_bloom_position[stream_index]));
			if (success)
			{
				debug_track_nonheap_alloc(global_d3d_stream_bloom_position[stream_index], vertices_per_stream * 4, _debug_memory_type_normal, THIS_FILE, 2212, "vertex buffer", "bloom positions", NULL);
			}
			RASTERIZER_XBOX_CALL_NAMED(2219, "Lock", global_d3d_stream_bloom_position[stream_index]->Lock(0, vertices_per_stream * 4, (BYTE **)&vertex_data, 0));
			for (y= 0; y < row_count; y++)
			{
				for (x= 0; x < RASTERIZER_TARGET_BLOOM_SOURCE_WIDTH; x++)
				{
					*vertex_data++= (short)x;
					*vertex_data++= (short)(y + stream_index * row_count);
				}
			}
			RASTERIZER_XBOX_CALL_NAMED(2230, "Unlock", global_d3d_stream_bloom_position[stream_index]->Unlock());
		}
	}

	rasterizer_allocate_texture(RASTERIZER_TARGET_SUN_GLOW_SIZE, RASTERIZER_TARGET_SUN_GLOW_SIZE, 0, _rasterizer_texture_usage_render_target, _bitmap_format_a8r8g8b8, false, (void **)&global_d3d_texture_sun_glow_primary);
	RASTERIZER_XBOX_CALL_NAMED(2246, "GetSurfaceLevel", global_d3d_texture_sun_glow_primary->GetSurfaceLevel(0, &global_d3d_surface_sun_glow_primary));
	rasterizer_allocate_texture(RASTERIZER_TARGET_SUN_GLOW_SIZE, RASTERIZER_TARGET_SUN_GLOW_SIZE, 0, _rasterizer_texture_usage_render_target, _bitmap_format_a8r8g8b8, false, (void **)&global_d3d_texture_sun_glow_secondary);
	RASTERIZER_XBOX_CALL_NAMED(2258, "GetSurfaceLevel", global_d3d_texture_sun_glow_secondary->GetSurfaceLevel(0, &global_d3d_surface_sun_glow_secondary));
	if (!global_d3d_texture_sun_glow_primary || !global_d3d_surface_sun_glow_primary || !global_d3d_texture_sun_glow_secondary || !global_d3d_surface_sun_glow_secondary)
	{
		success= false;
	}
	system_debug_memory("after allocating sun-glow render targets");

	{
		s_system_memory_information memory_information;
		short face;

		BEGIN_TRACKING_NONHEAP_ALLOCATION(&memory_information);
		match_assert(THIS_FILE, 2278, RASTERIZER_DYNAMIC_CUBEMAP_WIDTH==RASTERIZER_DYNAMIC_CUBEMAP_HEIGHT);
		RASTERIZER_XBOX_CREATE(2285, "CreateCubeTexture", global_d3d_device->CreateCubeTexture(RASTERIZER_DYNAMIC_CUBEMAP_WIDTH, 0, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &global_d3d_texture_dynamic_cubemap));
		END_TRACKING_NONHEAP_ALLOCATION(&memory_information, global_d3d_texture_dynamic_cubemap, 2287, "texture", "dynamic cube map", NULL);
		BEGIN_TRACKING_NONHEAP_ALLOCATION(&memory_information);
		RASTERIZER_XBOX_CREATE(2296, "CreateDepthStencilSurface", global_d3d_device->CreateDepthStencilSurface(RASTERIZER_DYNAMIC_CUBEMAP_WIDTH, RASTERIZER_DYNAMIC_CUBEMAP_HEIGHT, D3DFMT_LIN_D24S8, 0, &global_d3d_surface_dynamic_cubemap_z));
		END_TRACKING_NONHEAP_ALLOCATION(&memory_information, global_d3d_surface_dynamic_cubemap_z, 2298, "texture", "dynamic cube map z", NULL);
		if (global_d3d_texture_dynamic_cubemap && global_d3d_surface_dynamic_cubemap_z)
		{
			for (face= 0; face < 6; face++)
			{
				BEGIN_TRACKING_NONHEAP_ALLOCATION(&memory_information);
				RASTERIZER_XBOX_CALL_NAMED(2311, "GetCubeMapSurface", global_d3d_texture_dynamic_cubemap->GetCubeMapSurface((D3DCUBEMAP_FACES)face, 0, &global_d3d_surface_dynamic_cubemap[face]));
				END_TRACKING_NONHEAP_ALLOCATION(&memory_information, global_d3d_surface_dynamic_cubemap[face], 2313, "texture", "get cube map surface", NULL);
			}
		}
		else
		{
			success= false;
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_secondary_targets_initialize() failed to create offscreen surface(s)");
	}

	return success;
}

static void rasterizer_primary_targets_dispose(void)
{
	if (global_d3d_surface_render_primary)
	{
		IDirect3DSurface8_Release(global_d3d_surface_render_primary);
		global_d3d_surface_render_primary= NULL;
	}
	if (global_d3d_surface_render_primary_z)
	{
		IDirect3DSurface8_Release(global_d3d_surface_render_primary_z);
		global_d3d_surface_render_primary_z= NULL;
	}
	for (long index= 0; index < 2; index++)
	{
		if (global_d3d_texture_render_primary[index])
		{
			match_free(THIS_FILE, 2345, global_d3d_texture_render_primary[index]);
			global_d3d_texture_render_primary[index]= NULL;
		}
	}
	if (global_d3d_texture_z_as_target)
	{
		match_free(THIS_FILE, 2354, global_d3d_texture_z_as_target);
		global_d3d_texture_z_as_target= NULL;
	}
	if (global_d3d_surface_z_as_target)
	{
		match_free(THIS_FILE, 2359, global_d3d_surface_z_as_target);
		global_d3d_surface_z_as_target= NULL;
	}
}

static void rasterizer_secondary_targets_dispose(void)
{
}

void *rasterizer_get_target(short rasterizer_target, short mipmap_index)
{
	IDirect3DSurface8 *surface= NULL;

	switch (rasterizer_target)
	{
	case _rasterizer_target_render_primary:
		match_assert(THIS_FILE, 2383, mipmap_index==0);
		surface= global_d3d_surface_render_primary;
		break;
	case _rasterizer_target_render_secondary:
		match_assert(THIS_FILE, 2387, mipmap_index==0);
		surface= global_d3d_surface_render_secondary;
		break;
	case _rasterizer_target_shadow_primary:
		match_assert(THIS_FILE, 2391, mipmap_index==0);
		surface= global_d3d_surface_shadow_primary;
		break;
	case _rasterizer_target_shadow_secondary:
		match_assert(THIS_FILE, 2395, mipmap_index==0);
		surface= global_d3d_surface_shadow_secondary;
		break;
	case _rasterizer_target_sun_glow_primary:
	case _rasterizer_target_motion_sensor:
		match_assert(THIS_FILE, 2400, mipmap_index==0);
		surface= global_d3d_surface_sun_glow_primary;
		break;
	case _rasterizer_target_sun_glow_secondary:
		match_assert(THIS_FILE, 2404, mipmap_index==0);
		surface= global_d3d_surface_sun_glow_secondary;
		break;
	case _rasterizer_target_water:
		match_assert(THIS_FILE, 2408, mipmap_index>=0 && mipmap_index<RASTERIZER_TARGET_WATER_MAX_MIPMAP_LEVELS);
		surface= global_d3d_surface_water[mipmap_index];
		break;
	case _rasterizer_target_dynamic_environment_map_face0:
		match_assert(THIS_FILE, 2412, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[0];
		break;
	case _rasterizer_target_dynamic_environment_map_face1:
		match_assert(THIS_FILE, 2416, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[1];
		break;
	case _rasterizer_target_dynamic_environment_map_face2:
		match_assert(THIS_FILE, 2420, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[2];
		break;
	case _rasterizer_target_dynamic_environment_map_face3:
		match_assert(THIS_FILE, 2424, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[3];
		break;
	case _rasterizer_target_dynamic_environment_map_face4:
		match_assert(THIS_FILE, 2428, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[4];
		break;
	case _rasterizer_target_dynamic_environment_map_face5:
		match_assert(THIS_FILE, 2432, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[5];
		break;
	default:
		match_vassert(THIS_FILE, 2436, false, "### ERROR unsupported rasterizer target");
		break;
	}

	return surface;
}

void rasterizer_clear(long clear_flags, unsigned long color_clear, real depth_clear, byte stencil_clear)
{
	bool success= true;
	DWORD flags= 0;

	flags|= TEST_BIT(clear_flags, _rasterizer_clear_target_bit) ? D3DCLEAR_TARGET : 0;
	flags|= TEST_BIT(clear_flags, _rasterizer_clear_z_bit) ? D3DCLEAR_ZBUFFER : 0;
	flags|= TEST_BIT(clear_flags, _rasterizer_clear_stencil_bit) ? D3DCLEAR_STENCIL : 0;
	if (flags)
	{
		RASTERIZER_XBOX_CALL(2462, IDirect3DDevice8_Clear(global_d3d_device, 0, NULL, flags, color_clear, depth_clear, stencil_clear));
	}
}

void rasterizer_set_target(short rasterizer_target, short mipmap_index, bool zbuffer)
{
	bool success= true;
	D3DSurface *d3d_surface= NULL;
	D3DSurface *d3d_surface_z= NULL;
	bool primary= false;

	switch (rasterizer_target)
	{
	case _rasterizer_target_render_primary:
		match_assert(THIS_FILE, 2480, mipmap_index==0);
		d3d_surface= global_d3d_surface_render_primary;
		d3d_surface_z= global_d3d_surface_render_primary_z;
		match_assert(THIS_FILE, 2483, d3d_surface);
		primary= true;
		break;
	case _rasterizer_target_render_secondary:
		match_assert(THIS_FILE, 2487, mipmap_index==0);
		d3d_surface= global_d3d_surface_render_secondary;
		d3d_surface_z= global_d3d_surface_render_secondary_z ? global_d3d_surface_render_secondary_z : global_d3d_surface_render_primary_z;
		match_assert(THIS_FILE, 2490, d3d_surface);
		primary= true;
		break;
	case _rasterizer_target_shadow_primary:
		match_assert(THIS_FILE, 2494, mipmap_index==0);
		d3d_surface= global_d3d_surface_shadow_primary;
		match_assert(THIS_FILE, 2496, d3d_surface);
		break;
	case _rasterizer_target_shadow_secondary:
		match_assert(THIS_FILE, 2499, mipmap_index==0);
		d3d_surface= global_d3d_surface_shadow_secondary;
		match_assert(THIS_FILE, 2501, d3d_surface);
		break;
	case _rasterizer_target_sun_glow_primary:
	case _rasterizer_target_motion_sensor:
		match_assert(THIS_FILE, 2505, mipmap_index==0);
		d3d_surface= global_d3d_surface_sun_glow_primary;
		match_assert(THIS_FILE, 2507, d3d_surface);
		break;
	case _rasterizer_target_sun_glow_secondary:
		match_assert(THIS_FILE, 2510, mipmap_index==0);
		d3d_surface= global_d3d_surface_sun_glow_secondary;
		match_assert(THIS_FILE, 2512, d3d_surface);
		break;
	case _rasterizer_target_water:
		match_assert(THIS_FILE, 2515, mipmap_index>=0 && mipmap_index<RASTERIZER_TARGET_WATER_MAX_MIPMAP_LEVELS);
		d3d_surface= global_d3d_surface_water[mipmap_index];
		match_assert(THIS_FILE, 2517, d3d_surface);
		break;
	case _rasterizer_target_z:
		match_assert(THIS_FILE, 2520, mipmap_index==0);
		d3d_surface= global_d3d_surface_z_as_target;
		d3d_surface_z= global_d3d_surface_render_primary_z;
		match_assert(THIS_FILE, 2523, d3d_surface);
		primary= true;
		break;
	case _rasterizer_target_bump_accumulate:
		match_assert(THIS_FILE, 2527, mipmap_index==0);
		d3d_surface= global_d3d_surface_b;
		d3d_surface_z= global_d3d_surface_render_primary_z;
		match_assert(THIS_FILE, 2530, zbuffer);
		match_assert(THIS_FILE, 2531, d3d_surface);
		primary= true;
		break;
	case _rasterizer_target_diffuse_accumulate:
		match_assert(THIS_FILE, 2535, mipmap_index==0);
		d3d_surface= global_d3d_surface_d;
		d3d_surface_z= global_d3d_surface_render_primary_z;
		match_assert(THIS_FILE, 2538, zbuffer);
		match_assert(THIS_FILE, 2539, d3d_surface);
		primary= true;
		break;
	case _rasterizer_target_texture_accumulate:
		match_assert(THIS_FILE, 2543, mipmap_index==0);
		d3d_surface= global_d3d_surface_t;
		d3d_surface_z= global_d3d_surface_render_primary_z;
		match_assert(THIS_FILE, 2546, zbuffer);
		match_assert(THIS_FILE, 2547, d3d_surface);
		primary= true;
		break;
	case _rasterizer_target_depth_of_field_near:
		match_assert(THIS_FILE, 2551, mipmap_index==0);
		d3d_surface= global_d3d_surface_dof_near;
		d3d_surface_z= global_d3d_surface_render_primary_z;
		match_assert(THIS_FILE, 2555, d3d_surface);
		primary= true;
		break;
	case _rasterizer_target_bloom_source:
		match_assert(THIS_FILE, 2559, mipmap_index==0);
		d3d_surface= global_d3d_surface_bloom_source;
		d3d_surface_z= NULL;
		match_assert(THIS_FILE, 2562, d3d_surface);
		break;
	case _rasterizer_target_bloom_target:
		match_assert(THIS_FILE, 2565, mipmap_index==0);
		d3d_surface= global_d3d_surface_bloom_target;
		d3d_surface_z= NULL;
		match_assert(THIS_FILE, 2568, d3d_surface);
		break;
	case _rasterizer_target_dynamic_environment_map_face0:
		match_assert(THIS_FILE, 2571, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[0];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face1:
		match_assert(THIS_FILE, 2576, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[1];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face2:
		match_assert(THIS_FILE, 2581, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[2];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face3:
		match_assert(THIS_FILE, 2586, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[3];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face4:
		match_assert(THIS_FILE, 2591, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[4];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face5:
		match_assert(THIS_FILE, 2596, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[5];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	default:
		match_vassert(THIS_FILE, 2601, false, "### ERROR unsupported rasterizer target");
		break;
	}
	rasterizer_submit_render_target(d3d_surface, zbuffer ? d3d_surface_z : NULL, primary);
	if (true)
	{
		D3DVIEWPORT8 d3d_viewport;

		if (global_window_parameters.rasterizer_target == _rasterizer_window_target_dynamic_environment_map)
		{
			d3d_viewport.X= 0;
			d3d_viewport.Y= 0;
			d3d_viewport.Width= RASTERIZER_DYNAMIC_CUBEMAP_WIDTH;
			d3d_viewport.Height= RASTERIZER_DYNAMIC_CUBEMAP_HEIGHT;
			d3d_viewport.MinZ= 0.0f;
			d3d_viewport.MaxZ= 1.0f;
		}
		else if (rasterizer_target == _rasterizer_target_render_primary || rasterizer_target == _rasterizer_target_bump_accumulate || rasterizer_target == _rasterizer_target_diffuse_accumulate || rasterizer_target == _rasterizer_target_texture_accumulate || rasterizer_target == _rasterizer_target_depth_of_field_near)
		{
			d3d_viewport.X= (DWORD)(global_window_parameters.camera.viewport_bounds.x0 * stencilshadow_control.viewport_scale);
			d3d_viewport.Y= (DWORD)(global_window_parameters.camera.viewport_bounds.y0 * stencilshadow_control.viewport_scale);
			d3d_viewport.Width= (DWORD)((global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0) * stencilshadow_control.viewport_scale);
			d3d_viewport.Height= (DWORD)((global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0) * stencilshadow_control.viewport_scale);
			d3d_viewport.MinZ= 0.0f;
			d3d_viewport.MaxZ= 1.0f;
		}
		else
		{
			D3DSURFACE_DESC d3d_surface_desc;

			RASTERIZER_XBOX_CALL(2643, IDirect3DSurface8_GetDesc(d3d_surface, &d3d_surface_desc));
			d3d_viewport.X= 0;
			d3d_viewport.Y= 0;
			d3d_viewport.Width= d3d_surface_desc.Width;
			d3d_viewport.Height= d3d_surface_desc.Height;
			d3d_viewport.MinZ= 0.0f;
			d3d_viewport.MaxZ= 1.0f;
		}
		RASTERIZER_XBOX_CALL(2653, IDirect3DDevice8_SetViewport(global_d3d_device, &d3d_viewport));
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_target failed");
	}
}

void rasterizer_set_target_as_texture(short stage, short rasterizer_target, short max_mipmap)
{
	bool success= true;
	D3DBaseTexture *d3d_texture= NULL;

	switch (rasterizer_target)
	{
	case _rasterizer_target_render_primary:
	{
		IDirect3DTexture8 *render_primary_texture= global_d3d_texture_render_primary[rasterizer_globals.frame_index & 1];

		match_assert(THIS_FILE, 2679, max_mipmap==0);
		if (!render_primary_texture->Data)
		{
			DWORD reference_count= 1;
			IDirect3DSurface8 *d3d_backbuffer;

			RASTERIZER_XBOX_CALL(2688, IDirect3DDevice8_GetBackBuffer(global_d3d_device, 0, D3DBACKBUFFER_TYPE_MONO, &d3d_backbuffer));
			render_primary_texture->Common= reference_count | D3DCOMMON_TYPE_TEXTURE;
			render_primary_texture->Data= d3d_backbuffer->Data;
			render_primary_texture->Lock= 0;
			render_primary_texture->Size= 0x271DF27F;
			render_primary_texture->Format= 0x00011229;
			RASTERIZER_XBOX_CALL(2708, IDirect3DSurface8_Release(d3d_backbuffer));
		}
		d3d_texture= global_d3d_texture_render_primary[rasterizer_globals.frame_index & 1];
		break;
	}
	case _rasterizer_target_render_secondary:
		match_assert(THIS_FILE, 2715, max_mipmap==0);
		d3d_texture= global_d3d_texture_render_secondary;
		break;
	case _rasterizer_target_shadow_primary:
		match_assert(THIS_FILE, 2719, max_mipmap==0);
		d3d_texture= global_d3d_texture_shadow_primary;
		break;
	case _rasterizer_target_shadow_secondary:
		match_assert(THIS_FILE, 2723, max_mipmap==0);
		d3d_texture= global_d3d_texture_shadow_secondary;
		break;
	case _rasterizer_target_sun_glow_primary:
	case _rasterizer_target_motion_sensor:
		match_assert(THIS_FILE, 2728, max_mipmap==0);
		d3d_texture= global_d3d_texture_sun_glow_primary;
		break;
	case _rasterizer_target_sun_glow_secondary:
		match_assert(THIS_FILE, 2732, max_mipmap==0);
		d3d_texture= global_d3d_texture_sun_glow_secondary;
		break;
	case _rasterizer_target_water:
		match_assert(THIS_FILE, 2736, max_mipmap>=0 && max_mipmap<=RASTERIZER_TARGET_WATER_MAX_MIPMAP_LEVELS);
		d3d_texture= global_d3d_texture_water;
		break;
	case _rasterizer_target_z:
		match_assert(THIS_FILE, 2740, max_mipmap==0);
		d3d_texture= global_d3d_texture_z_as_target;
		break;
	case _rasterizer_target_bump_accumulate:
		match_assert(THIS_FILE, 2744, max_mipmap==0);
		d3d_texture= global_d3d_texture_b;
		break;
	case _rasterizer_target_diffuse_accumulate:
		match_assert(THIS_FILE, 2748, max_mipmap==0);
		d3d_texture= global_d3d_texture_d;
		break;
	case _rasterizer_target_texture_accumulate:
		match_assert(THIS_FILE, 2752, max_mipmap==0);
		d3d_texture= global_d3d_texture_t;
		break;
	case _rasterizer_target_depth_of_field_near:
		match_assert(THIS_FILE, 2756, max_mipmap==0);
		d3d_texture= global_d3d_texture_dof_near;
		break;
	case _rasterizer_target_bloom_source:
		match_assert(THIS_FILE, 2760, max_mipmap==0);
		d3d_texture= global_d3d_texture_bloom_source;
		break;
	case _rasterizer_target_bloom_target:
		match_assert(THIS_FILE, 2764, max_mipmap==0);
		d3d_texture= global_d3d_texture_bloom_target;
		break;
	case _rasterizer_target_dynamic_environment_map_face0:
		d3d_texture= global_d3d_texture_dynamic_cubemap;
		break;
	case _rasterizer_target_dynamic_environment_map_face1:
		d3d_texture= global_d3d_texture_dynamic_cubemap;
		break;
	case _rasterizer_target_dynamic_environment_map_face2:
		d3d_texture= global_d3d_texture_dynamic_cubemap;
		break;
	case _rasterizer_target_dynamic_environment_map_face3:
		d3d_texture= global_d3d_texture_dynamic_cubemap;
		break;
	case _rasterizer_target_dynamic_environment_map_face4:
		d3d_texture= global_d3d_texture_dynamic_cubemap;
		break;
	case _rasterizer_target_dynamic_environment_map_face5:
		d3d_texture= global_d3d_texture_dynamic_cubemap;
		break;
	default:
		match_vassert(THIS_FILE, 2786, false, "### ERROR unsupported rasterizer target");
		break;
	}
	match_assert(THIS_FILE, 2789, d3d_texture);
	rasterizer_submit_texture(stage, d3d_texture);
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_target_as_texture failed");
	}
}

void rasterizer_secondary_render_target_debug(rectangle2d const *bounds)
{
}

void rasterizer_set_vertex_shader(short vertex_shader_index)
{
	bool success= true;

	match_assert(THIS_FILE, 2888, vertex_shader_index>=0);
	match_assert(THIS_FILE, 2889, vertex_shader_index<NUMBER_OF_VERTEX_SHADERS);
	success= rasterizer_submit_vertex_shader(vertex_shader_index);
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_vertex_shader failed");
	}
}

void rasterizer_set_pixel_shader(struct pixel_shader const *pixel_shader)
{
	bool success= true;

	match_assert(THIS_FILE, 2907, pixel_shader);
	match_assert(THIS_FILE, 2908, sizeof(struct pixel_shader)==sizeof(D3DPIXELSHADERDEF));
	RASTERIZER_XBOX_CALL(2910, IDirect3DDevice8_SetPixelShaderProgram(global_d3d_device, (D3DPIXELSHADERDEF*)pixel_shader));
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_pixel_shader failed");
	}
}

void rasterizer_set_model_skinning(long region_index)
{
	long count= 0;

	if (region_index != NONE)
	{
		s_model_skinning_matrix const *matrices= model_skinning_get_region_matrices(global_rasterizer_state.model_skinning, region_index, &count);

		match_assert(THIS_FILE, 2932, count>0 && count<MAXIMUM_NODES_PER_RENDER_MODEL_SECTION);
		rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, matrices, count * 3);
	}
	else
	{
		s_model_skinning_matrix identity=
		{
			{ 1.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f },
			{ 0.0f, 0.0f, 1.0f }
		};

		count= 1;
		rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, &identity, count * 3);
	}
}

void rasterizer_set_model_lighting(render_lighting const *lighting)
{
}

void rasterizer_set_frustum_z(real z_near, real z_far)
{
	bool success= true;

	match_assert(THIS_FILE, 3136, global_d3d_device);

	{
		real vsh_constants__viewproj[4*VSH_CONSTANTS__VIEWPROJ_COUNT];
		real const *world_to_view_matrix= global_window_parameters.projection.world_to_view.n[0];
		real const (*projection_matrix)[4]= global_window_parameters.projection.projection_matrix;
		real z_scale= 1.0f;
		long i;
		long j;

		if (TRUE)
		{
			z_scale*= 16777215.0f / global_window_parameters.camera.z_far;
		}
		for (j= 0; j < 4; j++)
		{
			for (i= 0; i < 4; i++)
			{
				vsh_constants__viewproj[j*4 + i]= (projection_matrix[0][j] * world_to_view_matrix[i*3 + 0] + projection_matrix[1][j] * world_to_view_matrix[i*3 + 1] + projection_matrix[2][j] * world_to_view_matrix[i*3 + 2]) * z_scale;
			}
			vsh_constants__viewproj[j*4 + 3]+= (projection_matrix[3][j]) * z_scale;
		}
		vsh_constants__viewproj[16]= global_window_parameters.camera.position.x;
		vsh_constants__viewproj[17]= global_window_parameters.camera.position.y;
		vsh_constants__viewproj[18]= global_window_parameters.camera.position.z;
		vsh_constants__viewproj[19]= 2.0f;
		vsh_constants__viewproj[20]= global_window_parameters.camera.forward.i;
		vsh_constants__viewproj[21]= global_window_parameters.camera.forward.j;
		vsh_constants__viewproj[22]= global_window_parameters.camera.forward.k;
		vsh_constants__viewproj[23]= 0.5f;
		vsh_constants__viewproj[24]= global_window_parameters.projection.view_to_world.forward.i;
		vsh_constants__viewproj[25]= global_window_parameters.projection.view_to_world.forward.j;
		vsh_constants__viewproj[26]= global_window_parameters.projection.view_to_world.forward.k;
		vsh_constants__viewproj[27]= 1.0f;
		vsh_constants__viewproj[28]= global_window_parameters.projection.view_to_world.left.i;
		vsh_constants__viewproj[29]= global_window_parameters.projection.view_to_world.left.j;
		vsh_constants__viewproj[30]= global_window_parameters.projection.view_to_world.left.k;
		vsh_constants__viewproj[31]= 767.8125f;
		RASTERIZER_XBOX_CALL(3188, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__VIEWPROJ_OFFSET, vsh_constants__viewproj, VSH_CONSTANTS__VIEWPROJ_COUNT));
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_frustum_z failed");
	}
}

void rasterizer_set_stencil_mode(short stencil_mode)
{
	bool success= true;

	match_assert(THIS_FILE, 3206, global_d3d_device);
	if (!rasterizer_debug_options.stencil_mask)
	{
		stencil_mode= _rasterizer_stencil_mode_none;
	}
	if (stencil_mode != current_stencil_mode)
	{
		switch (stencil_mode)
		{
		case _rasterizer_stencil_mode_none:
			SetRenderStateSmart(D3DRS_STENCILENABLE, FALSE);
			break;
		case _rasterizer_stencil_mode_write:
			SetRenderStateSmart(D3DRS_STENCILENABLE, TRUE);
			SetRenderStateSmart(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
			SetRenderStateSmart(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
			SetRenderStateSmart(D3DRS_STENCILREF, 1);
			SetRenderStateSmart(D3DRS_STENCILMASK, 1);
			SetRenderStateSmart(D3DRS_STENCILWRITEMASK, 1);
			break;
		case _rasterizer_stencil_mode_reject:
			SetRenderStateSmart(D3DRS_STENCILENABLE, TRUE);
			SetRenderStateSmart(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
			SetRenderStateSmart(D3DRS_STENCILREF, 0);
			SetRenderStateSmart(D3DRS_STENCILMASK, 1);
			SetRenderStateSmart(D3DRS_STENCILWRITEMASK, 0);
			break;
		case _rasterizer_stencil_mode_reject_invert:
			SetRenderStateSmart(D3DRS_STENCILENABLE, TRUE);
			SetRenderStateSmart(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILFUNC, D3DCMP_NOTEQUAL);
			SetRenderStateSmart(D3DRS_STENCILREF, 0);
			SetRenderStateSmart(D3DRS_STENCILMASK, 1);
			SetRenderStateSmart(D3DRS_STENCILWRITEMASK, 0);
			break;
		case _rasterizer_stencil_mode_write_alpha_tested_decal:
			SetRenderStateSmart(D3DRS_STENCILENABLE, TRUE);
			SetRenderStateSmart(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
			SetRenderStateSmart(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
			SetRenderStateSmart(D3DRS_STENCILREF, 2);
			SetRenderStateSmart(D3DRS_STENCILMASK, 1);
			SetRenderStateSmart(D3DRS_STENCILWRITEMASK, 2);
			break;
		case _rasterizer_stencil_mode_reject_alpha_tested_decal:
			SetRenderStateSmart(D3DRS_STENCILENABLE, TRUE);
			SetRenderStateSmart(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
			SetRenderStateSmart(D3DRS_STENCILREF, 0);
			SetRenderStateSmart(D3DRS_STENCILMASK, 3);
			SetRenderStateSmart(D3DRS_STENCILWRITEMASK, 0);
			break;
		default:
			match_vassert(THIS_FILE, 3271, false, "### ERROR unsupported stencil mode");
			break;
		}
		current_stencil_mode= stencil_mode;
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_stencil_mode failed");
	}
}

real rasterizer_distance_to_z_value(real distance, long z_value_type)
{
	real const z_buffer_maximum= 16777215.0f;
	real z_value;

	if (z_value_type == _rasterizer_z_value_w_buffer)
	{
		z_value= (distance / rasterizer_globals.clip_planes.z_far) * z_buffer_maximum;
	}
	else
	{
		real q= rasterizer_globals.clip_planes.z_far / (rasterizer_globals.clip_planes.z_far - rasterizer_globals.clip_planes.z_near);

		match_assert(THIS_FILE, 3300, distance!=0.0f);
		z_value= (distance * q - q * rasterizer_globals.clip_planes.z_near) * z_buffer_maximum / distance;
	}
	z_value= PIN(z_value, 0.0f, z_buffer_maximum);

	return z_value;
}

void rasterizer_set_z_clipping(bool enable, real z_near, real z_far)
{
	if (TRUE && !rasterizer_debug_options.wbuffer_clip_enable)
	{
		enable= false;
	}
	if (enable)
	{
		z_near= rasterizer_distance_to_z_value(z_near, _rasterizer_z_value_w_buffer);
		z_far= rasterizer_distance_to_z_value(z_far, _rasterizer_z_value_w_buffer);
		z_near= PIN(z_near, rasterizer_globals.z_near_value, rasterizer_globals.z_far_value);
		z_far= PIN(z_far, rasterizer_globals.z_near_value, rasterizer_globals.z_far_value);
	}
	else
	{
		z_near= rasterizer_globals.z_near_value;
		z_far= rasterizer_globals.z_far_value;
	}
	IDirect3DDevice8_SetDepthClipPlanes(global_d3d_device, z_near, z_far, D3DSDCP_SET_VERTEXPROGRAM_PLANES);
}

short rasterizer_get_stencil_mode(void)
{
	return current_stencil_mode;
}

void SetupSmartStates(void)
{
	long index;
	long stage;

	for (index= 0; index < D3DRS_MAX; index++)
	{
		IDirect3DDevice8_GetRenderState(global_d3d_device, (D3DRENDERSTATETYPE)index, &renderstate_table[index]);
	}
	for (index= 0; index < D3DTSS_MAX; index++)
	{
		for (stage= 0; stage < D3DTSS_MAXSTAGES; stage++)
		{
			IDirect3DDevice8_GetTextureStageState(global_d3d_device, stage, (D3DTEXTURESTAGESTATETYPE)index, &texturestagestate_table[stage * D3DTSS_MAX + index]);
		}
	}
	for (index= 0; index < D3DTSS_MAXSTAGES; index++)
	{
		texture_table[index]= NULL;
	}
}

void rasterizer_set_texture_stage_usage(long stage, long usage)
{
	rasterizer_submit_texture_stage_state(stage, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_submit_texture_stage_state(stage, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_submit_texture_stage_state(stage, D3DTSS_MAXMIPLEVEL, 0);
	switch (usage)
	{
	case _texture_stage_usage_point:
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MAGFILTER, D3DTEXF_POINT);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MINFILTER, D3DTEXF_POINT);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MIPFILTER, D3DTEXF_NONE);
		break;
	case _texture_stage_usage_clamp:
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		break;
	case _texture_stage_usage_wrap:
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSW, D3DTADDRESS_WRAP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		break;
	case _texture_stage_usage_border:
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSW, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		break;
	case _texture_stage_usage_target_point:
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MAGFILTER, D3DTEXF_POINT);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MINFILTER, D3DTEXF_POINT);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MIPFILTER, D3DTEXF_NONE);
		break;
	case _texture_stage_usage_target_linear:
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MIPFILTER, D3DTEXF_NONE);
		break;
	case _texture_stage_usage_target_trilinear:
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		break;
	case _texture_stage_usage_target_border:
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_ADDRESSW, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		break;
	default:
		match_unreachable(THIS_FILE, 3451);
		break;
	}
}

#ifdef DEBUG
void xbox_memory_consumer_end(void)
{
	debug_xbox_memory_consumer("", "", 0);
}
#endif

void rasterizer_dump_target_to_file(short rasterizer_target, char *file_name, rectangle2d *bounds)
{
	IDirect3DSurface8 *d3d_surface= NULL;

	switch (rasterizer_target)
	{
	case _rasterizer_target_render_primary:
		d3d_surface= global_d3d_surface_render_primary;
		break;
	case _rasterizer_target_render_secondary:
		d3d_surface= global_d3d_surface_render_secondary;
		break;
	case _rasterizer_target_shadow_primary:
		d3d_surface= global_d3d_surface_shadow_primary;
		break;
	case _rasterizer_target_shadow_secondary:
		d3d_surface= global_d3d_surface_shadow_secondary;
		break;
	case _rasterizer_target_sun_glow_primary:
	case _rasterizer_target_motion_sensor:
		d3d_surface= global_d3d_surface_sun_glow_primary;
		break;
	case _rasterizer_target_sun_glow_secondary:
		d3d_surface= global_d3d_surface_sun_glow_secondary;
		break;
	case _rasterizer_target_z:
		d3d_surface= global_d3d_surface_z_as_target;
		match_assert(THIS_FILE, 3487, d3d_surface);
		break;
	case _rasterizer_target_bump_accumulate:
		d3d_surface= global_d3d_surface_b;
		match_assert(THIS_FILE, 3491, d3d_surface);
		break;
	case _rasterizer_target_diffuse_accumulate:
		d3d_surface= global_d3d_surface_d;
		match_assert(THIS_FILE, 3495, d3d_surface);
		break;
	case _rasterizer_target_texture_accumulate:
		d3d_surface= global_d3d_surface_t;
		match_assert(THIS_FILE, 3499, d3d_surface);
		break;
	case _rasterizer_target_depth_of_field_near:
		d3d_surface= global_d3d_surface_dof_near;
		match_assert(THIS_FILE, 3503, d3d_surface);
		break;
	default:
		match_vassert(THIS_FILE, 3506, false, "### ERROR unsupported rasterizer target");
		break;
	}
	rasterizer_dump_surface_to_file(d3d_surface, file_name, bounds);
}

void rasterizer_dump_surface_to_file(void const *surface, char *file_name, rectangle2d *bounds)
{
}

bool rasterizer_allocate_texture(long width, long height, long mipmap_count, long usage, short format, bool linear, void **out_hardware_format)
{
	IDirect3DTexture8 *texture= NULL;
	bool success= true;

	match_assert(THIS_FILE, 3654, out_hardware_format);
	match_assert(THIS_FILE, 3655, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_TEXTURE_USAGES));
	RASTERIZER_XBOX_CREATE(3665, "CreateTexture", global_d3d_device->CreateTexture(width, height, mipmap_count + 1, texture_usage_flags[usage], (D3DFORMAT)rasterizer_bitmap_format_to_hardware_format(format, 0, linear), texture_usage_pools[usage], &texture));
	success= success && texture != NULL;
	if (success)
	{
		debug_track_nonheap_alloc(texture, rasterizer_xbox_bitmap_size_get_pixel_data_size((short)width, (short)height, 1, _bitmap_type_2d, format, linear, (short)mipmap_count), _debug_memory_type_normal, THIS_FILE, 3682, "texture", "2d", NULL);
	}
	*out_hardware_format= texture;

	return success;
}

bool rasterizer_allocate_cube_texture(long width, long mipmap_count, long usage, short format, void **out_hardware_format)
{
	IDirect3DCubeTexture8 *texture= NULL;
	bool success= true;

	match_assert(THIS_FILE, 3699, out_hardware_format);
	match_assert(THIS_FILE, 3700, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_TEXTURE_USAGES));
	RASTERIZER_XBOX_CREATE(3708, "CreateCubeTexture", global_d3d_device->CreateCubeTexture(width, mipmap_count + 1, texture_usage_flags[usage], (D3DFORMAT)rasterizer_bitmap_format_to_hardware_format(format, 0, false), texture_usage_pools[usage], &texture));
	success= success && texture != NULL;
	if (success)
	{
		debug_track_nonheap_alloc(texture, rasterizer_xbox_bitmap_size_get_pixel_data_size((short)width, (short)width, 1, _bitmap_type_cube_map, format, false, (short)mipmap_count), _debug_memory_type_normal, THIS_FILE, 3725, "texture", "cubemap", NULL);
	}
	*out_hardware_format= texture;

	return success;
}

bool rasterizer_allocate_volume_texture(long width, long height, long depth, long mipmap_count, long usage, short format, void **out_hardware_format)
{
	IDirect3DVolumeTexture8 *texture= NULL;
	bool success= true;

	match_assert(THIS_FILE, 3744, out_hardware_format);
	match_assert(THIS_FILE, 3745, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_TEXTURE_USAGES));
	RASTERIZER_XBOX_CREATE(3755, "CreateVolumeTexture", global_d3d_device->CreateVolumeTexture(width, height, depth, mipmap_count + 1, texture_usage_flags[usage], (D3DFORMAT)rasterizer_bitmap_format_to_hardware_format(format, 0, false), texture_usage_pools[usage], &texture));
	success= success && texture != NULL;
	if (success)
	{
		debug_track_nonheap_alloc(texture, rasterizer_xbox_bitmap_size_get_pixel_data_size((short)width, (short)height, (short)depth, _bitmap_type_3d, format, false, (short)mipmap_count), _debug_memory_type_normal, THIS_FILE, 3772, "texture", "volume", NULL);
	}
	*out_hardware_format= texture;

	return success;
}

bool rasterizer_allocate_palette(long palette_type, void **out_hardware_format)
{
	IDirect3DPalette8 *palette= NULL;
	bool success= true;

	match_assert(THIS_FILE, 3786, out_hardware_format);
	match_assert(THIS_FILE, 3787, (palette_type >= 0) && (palette_type < NUMBER_OF_RASTERIZER_PALETTE_TYPES));
	RASTERIZER_XBOX_CREATE(3791, "CreatePalette", global_d3d_device->CreatePalette(palette_type_sizes[palette_type], &palette));
	success= success && palette != NULL;
	if (success)
	{
		debug_track_nonheap_alloc(palette, rasterizer_palette_type_get_data_size(palette_type), _debug_memory_type_normal, THIS_FILE, 3801, "palette", NULL, NULL);
	}
	*out_hardware_format= palette;

	return success;
}

bool rasterizer_allocate_index_buffer(long index_count, long usage, void **out_hardware_format)
{
	IDirect3DIndexBuffer8 *index_buffer= NULL;
	bool success= true;
	long size= index_count * 2;

	match_assert(THIS_FILE, 3817, out_hardware_format);
	match_assert(THIS_FILE, 3818, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_BUFFER_USAGES));
	RASTERIZER_XBOX_CREATE(3825, "CreateIndexBuffer", global_d3d_device->CreateIndexBuffer(size, buffer_usage_flags[usage], D3DFMT_INDEX16, buffer_usage_pools[usage], &index_buffer));
	success= success && index_buffer != NULL;
	*out_hardware_format= index_buffer;

	return success;
}

bool rasterizer_allocate_vertex_buffer(long vertex_count, long vertex_size, long extra_size, long usage, void **out_hardware_format)
{
	IDirect3DVertexBuffer8 *d3d_vertex_buffer= NULL;
	bool success= true;
	long buffer_size= vertex_count * vertex_size + extra_size;

	match_assert(THIS_FILE, 3843, global_d3d_device);
	match_assert(THIS_FILE, 3844, out_hardware_format);
	match_assert(THIS_FILE, 3845, usage>=0 && usage<NUMBER_OF_RASTERIZER_BUFFER_USAGES);
	RASTERIZER_XBOX_CREATE(3853, "CreateVertexBuffer", global_d3d_device->CreateVertexBuffer(buffer_size, buffer_usage_flags[usage], 0, buffer_usage_pools[usage], &d3d_vertex_buffer));
	success= success && d3d_vertex_buffer != NULL;
	if (success)
	{
		debug_track_nonheap_alloc(d3d_vertex_buffer, buffer_size, _debug_memory_type_normal, THIS_FILE, 3863, "vertex buffer", "", NULL);
	}
	*out_hardware_format= d3d_vertex_buffer;

	return success;
}

void rasterizer_deallocate_texture(void *hardware_format)
{
	match_assert(THIS_FILE, 3875, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 3876);
	if (hardware_format)
	{
		IDirect3DBaseTexture8_Release((IDirect3DBaseTexture8 *)hardware_format);
		hardware_format= NULL;
	}
}

void rasterizer_deallocate_palette(void *hardware_format)
{
	match_assert(THIS_FILE, 3885, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 3886);
	if (hardware_format)
	{
		IDirect3DPalette8_Release((IDirect3DPalette8 *)hardware_format);
		hardware_format= NULL;
	}
}

void rasterizer_deallocate_index_buffer(void *hardware_format)
{
	match_assert(THIS_FILE, 3895, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 3896);
	if (hardware_format)
	{
		IDirect3DIndexBuffer8_Release((IDirect3DIndexBuffer8 *)hardware_format);
		hardware_format= NULL;
	}
}

void rasterizer_deallocate_vertex_buffer(void *hardware_format)
{
	match_assert(THIS_FILE, 3905, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 3906);
	if (hardware_format)
	{
		IDirect3DVertexBuffer8_Release((IDirect3DVertexBuffer8 *)hardware_format);
		hardware_format= NULL;
	}
}

long rasterizer_palette_type_get_data_size(long palette_type)
{
	match_assert(THIS_FILE, 3915, (palette_type >= 0) && (palette_type < NUMBER_OF_RASTERIZER_PALETTE_TYPES));

	return palette_type_entry_counts[palette_type] * sizeof(unsigned long);
}

unsigned long rasterizer_insert_fence(void)
{
	return global_d3d_device->InsertFence();
}

void rasterizer_block_on_fence(unsigned long fence)
{
	global_d3d_device->BlockOnFence(fence);
}

void rasterizer_begin_visibility_test(void)
{
	global_d3d_device->BeginVisibilityTest();
}

void rasterizer_end_visibility_test(long visibility_test_index)
{
	global_d3d_device->EndVisibilityTest(visibility_test_index);
}

long rasterizer_get_visibility_test_result(long visibility_test_index, bool wait, unsigned __int64 *out_timestamp)
{
	UINT result= NONE;
	ULONGLONG timestamp= 0;
	HRESULT hr= global_d3d_device->GetVisibilityTestResult(visibility_test_index, &result, &timestamp);

	if (hr == D3DERR_TESTINCOMPLETE)
	{
		if (wait)
		{
			rasterizer_profile_stall_spin_begin(_rasterizer_profile_stall_occlusion_test);
			while (hr == D3DERR_TESTINCOMPLETE)
			{
				hr= global_d3d_device->GetVisibilityTestResult(visibility_test_index, &result, &timestamp);
			}
			rasterizer_profile_stall_spin_end();
		}
		else
		{
			result= NONE;
		}
	}
	if (out_timestamp)
	{
		*out_timestamp= timestamp;
	}

	return result;
}

void rasterizer_flush_palettes_for_bsp_load(void)
{
}

void rasterizer_flush_palettes_for_new_bsp(void)
{
	tag_iterator iterator;
	long structure_lightmap_index;
	long stage_index;

	for (stage_index= 0; stage_index < RASTERIZER_MAXIMUM_TEXTURE_STAGES; stage_index++)
	{
		rasterizer_unset_hack_palette(stage_index);
	}
	global_e3_hack_palette_allocation_count= 0;
	structure_lightmap_index= NONE;
	tag_iterator_new(&iterator, STRUCTURE_LIGHTMAP_TAG);
	while ((structure_lightmap_index= tag_iterator_next(&iterator)) != NONE)
	{
		structure_lightmap const *lightmap= (structure_lightmap const *)tag_get(STRUCTURE_LIGHTMAP_TAG, structure_lightmap_index);

		for (long group_index= 0; group_index < lightmap->groups.count; group_index++)
		{
			structure_lightmap_group const *group= TAG_BLOCK_GET_ELEMENT(&lightmap->groups, group_index, structure_lightmap_group const);

			for (long section_index= 0; section_index < group->sections.count; section_index++)
			{
				structure_lightmap_section *section= TAG_BLOCK_GET_ELEMENT(&group->sections, section_index, structure_lightmap_section);
				long allocation_index= NONE;

				if (section->section_palette.count != 1)
				{
				}
				else if (global_e3_hack_palette_allocation_count >= 0 && global_e3_hack_palette_allocation_count < k_rasterizer_e3_hack_palette_count)
				{
					D3DPalette *palette= &global_e3_hack_palettes[global_e3_hack_palette_allocation_count];

					palette->Common= 1 | D3DCOMMON_TYPE_PALETTE;
					palette->Data= (DWORD)section->section_palette.address & 0x7FFFFFFF;
					palette->D3DResource::Lock= 0;
					allocation_index= global_e3_hack_palette_allocation_count;
					global_e3_hack_palette_allocation_count++;
				}
				else
				{
					match_vassert(THIS_FILE, 4052, false, "blew k_rasterizer_e3_hack_palette_count");
				}
				section->hack_palette_index= allocation_index;
			}
		}
	}
}

long rasterizer_build_hack_palette(unsigned long *palette_data)
{
	long palette_index= NONE;

	return palette_index;
}

void rasterizer_set_hack_palette(long stage_index, long palette_index)
{
	if (palette_index >= 0 && palette_index < global_e3_hack_palette_allocation_count)
	{
		D3DPalette *palette= &global_e3_hack_palettes[palette_index];

		global_d3d_device->SetPalette(stage_index, palette);
	}
	else
	{
		match_vwarn(THIS_FILE, 4114, false, "rasterizer_set_hack_palette: invalid palette index");
	}
}

void rasterizer_unset_hack_palette(long stage_index)
{
	global_d3d_device->SetPalette(stage_index, global_bump_map_palette);
}

unsigned long rasterizer_sample_hack_palette(long palette_index, long entry)
{
	bool success= true;
	unsigned long color= 0x00FF4060;

	if (palette_index >= 0 && palette_index < global_e3_hack_palette_allocation_count)
	{
		unsigned long *palette_data_pointer= NULL;
		D3DPalette *palette= &global_e3_hack_palettes[palette_index];

		RASTERIZER_XBOX_CALL(4147, IDirect3DPalette8_Lock(palette, &palette_data_pointer, D3DLOCK_READONLY));
		if (palette_data_pointer)
		{
			match_assert(THIS_FILE, 4150, entry>=0 && entry<256);
			color= palette_data_pointer[entry];
		}
		RASTERIZER_XBOX_CALL(4154, IDirect3DPalette8_Unlock(palette));
	}
	else
	{
		match_vwarn(THIS_FILE, 4158, false, "rasterizer_sample_hack_palette: invalid palette index");
	}

	return color;
}
