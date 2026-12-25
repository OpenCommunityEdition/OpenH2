/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_palettes.h"
#include "bitmaps/bitmaps.h"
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
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_dynamic_reflect.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/rasterizer_occlusion.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_screen_effects.h"
#include "rasterizer/rasterizer_stipple.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_fog.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "rasterizer/xbox/rasterizer_xbox_pushbuffer.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_shadowbuffer.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders_initialize.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_prt.h"
#include "render/render_texture_camera.h"
#include "render/render_visible_geometry.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "scenario/scenario_interpolators.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "shell/shell_xbox.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility_collection.h"

#include <xtl.h>
#include <xgraphics.h>
#include <xmmintrin.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\xbox\\rasterizer_xbox_main.cpp"
#define SHADER_POSTPROCESS_DEFINITIONS_H "..\\..\\source\\shaders\\shader_postprocess_definitions.h"

#define KILO 1024

enum
{
	k_rasterizer_e3_hack_palette_count = 32,
	RASTERIZER_MAX_NESTED_WINDOW_DEPTH = 2,
	k_maximum_pushbuffer_dword_count = 2048,
	k_sun_glow_target_size = 64,
	RASTERIZER_MAXIMUM_TEXTURE_STAGES = 4,
	VSH_CONSTANTS__NODE_MATRICES_START_INDEX = -46,
	MAXIMUM_NODES_PER_RENDER_MODEL_SECTION = 40,
	NUMBER_OF_RASTERIZER_BUFFER_USAGES = 3
};

enum
{
	VSH_CONSTANTS__WINDOW_START_INDEX = -96,
	VSH_CONSTANTS__WINDOW_COUNT = 12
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

#define xbox_memory_consumer_begin(name, line) \
	do \
	{ \
		debug_xbox_memory_consumer(name, THIS_FILE, line); \
	} while (0)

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

#define SYSTEM_DEBUG_MEMORY(description, line) system_debug_memory_internal(description, THIS_FILE, line)

/* ---------- structures */

struct s_rasterizer_xbox_sun_glow_targets
{
	IDirect3DTexture8 *primary_texture;
	IDirect3DSurface8 *primary_surface;
	IDirect3DTexture8 *secondary_texture;
	IDirect3DSurface8 *secondary_surface;
};

struct s_rasterizer_bloom_values
{
	real_bounds2d time_bounds;
	real_bounds2d brightness_bounds;
	real_bounds2d overbright_bounds;
};

struct s_rasterizer_bloom_globals
{
	bool in_cinematics;
	s_rasterizer_bloom_values values;
	s_rasterizer_bloom_values cinematic_values;
};

/* ---------- prototypes */

static void rasterizer_determine_display_parameters(void);
static bool rasterizer_initialize_simple(void);
void rasterizer_progress_bar_initialize(void);
static bool rasterizer_device_initialize(rasterizer_device_parameters const *parameters);
static void rasterizer_recreate_primary_targets(void);
static void rasterizer_setup_window(rasterizer_window_begin_parameters const *parameters);
void rasterizer_window_get_fog(s_render_fog *fog);
void rasterizer_window_set_fog(s_render_fog const *fog);
static void rasterizer_clear_primary_target_all_the_way_to_black(void);
void rasterizer_surface_clear(void const *surface, unsigned long color);
static void rasterizer_update_dynamic_gamma(void);
static void rasterizer_display_dirty_message(void);
static void rasterizer_secondary_targets_dispose(void);
void rasterizer_progress_bar_dispose(void);
static bool rasterizer_dump_surface_to_bmp_file_safe(void *surface, char const *file_name);
void rasterizer_surface_unlock(void const *surface);
void rasterizer_dump_surface_to_file(void const *surface, char *file_name, rectangle2d *bounds);
void *rasterizer_get_target(short rasterizer_target, short mipmap_index);
static long HACK_get_the_current_lightmap_index(void);
static void rasterizer_shader_submit_and_render_to_target_draw_all_mipmaps(long rasterizer_target);
static bool rasterizer_primary_targets_initialize(void);
static bool rasterizer_secondary_targets_initialize(void);
static void rasterizer_primary_targets_dispose(void);

static void rasterizer_get_bloom_values(real *brightness, real *overbright);

/* ---------- globals */

long global_e3_hack_palette_last_set_index= NONE;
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

D3DCAPS8 global_d3d_caps;
D3DPalette *global_bump_map_palette;
long global_e3_hack_palette_submitted_indices[RASTERIZER_MAXIMUM_TEXTURE_STAGES];
D3DPalette global_e3_hack_palettes[k_rasterizer_e3_hack_palette_count];

static D3DSurface global_d3d_surface_null;

struct pixel_shader pixel_shader;
s_rasterizer_bloom_globals *rasterizer_bloom_globals;

static Direct3D *d3d;
static IDirect3DTexture8 *global_d3d_texture_render_primary[2];
static IDirect3DSurface8 *global_d3d_surface_render_primary[2];
static IDirect3DSurface8 *global_d3d_surface_render_primary_z;
static IDirect3DTexture8 *global_d3d_texture_z_as_color_target;
static IDirect3DTexture8 *global_d3d_texture_z_as_target;
static IDirect3DSurface8 *global_d3d_surface_as_target;
static s_rasterizer_xbox_sun_glow_targets global_sun_glow_targets;
static IDirect3DSurface8 *global_d3d_surface_null_target;

D3DCubeTexture *global_d3d_texture_dynamic_cubemap;
D3DSurface *global_d3d_surface_dynamic_cubemap[6];

static D3DSurface *global_d3d_surface_dynamic_cubemap_z;

long global_e3_hack_palette_allocation_count;
D3DDevice *global_d3d_device;
long _cull_front;
long _cull_back;

static bool rasterizer_primary_targets_dirty;
static rectangle2d dirty_message_bounds;
static byte const *dirty_message;
static long dirty_message_pixel_intensity_scale;
static long current_model_skinning_region_index;
static c_rasterizer_autoexposure_controller autoexposure_controller;
static DWORD last_swap_index;
static short last_texture_width;
static short last_texture_height;

/* ---------- code */

bool rasterizer_is_initialized(void)
{
	return global_d3d_device != NULL;
}

bool rasterizer_preinitialize(void)
{
	bool success= true;

	rasterizer_determine_display_parameters();
	success= rasterizer_initialize_simple();
	if (success)
	{
		RASTERIZER_XBOX_CALL(239, IDirect3DDevice8_Present(global_d3d_device, NULL, NULL, NULL, NULL));
	}
	if (success && global_d3d_device)
	{
		IDirect3DDevice8_Release(global_d3d_device);
		global_d3d_device= NULL;
	}
	if (!success)
	{
		error(_error_log, "### ERROR rasterizer_preinitialize failed");
	}

	return success;
}

static void rasterizer_determine_display_parameters(void)
{
	DWORD video_standard= XGetVideoStandard();
	DWORD video_flags= XGetVideoFlags();

	if (video_standard == XC_VIDEO_STANDARD_PAL_I)
	{
		if (video_flags & XC_VIDEO_FLAGS_PAL_60Hz)
		{
			rasterizer_globals.vblank_rate= 60;
		}
		else
		{
			rasterizer_globals.vblank_rate= 50;
		}
	}
	rasterizer_globals.widescreen= (video_flags & XC_VIDEO_FLAGS_WIDESCREEN) != 0;
	rasterizer_globals.letterbox= (video_flags & XC_VIDEO_FLAGS_LETTERBOX) != 0;
	if ((video_flags & XC_VIDEO_FLAGS_HDTV_480p) || (video_flags & XC_VIDEO_FLAGS_HDTV_720p))
	{
		rasterizer_globals.progressive= true;
	}
	else
	{
		rasterizer_globals.progressive= false;
	}
	if (video_flags & (XC_VIDEO_FLAGS_HDTV_720p | XC_VIDEO_FLAGS_HDTV_1080i | XC_VIDEO_FLAGS_HDTV_480p))
	{
		rasterizer_globals.hdtv= true;
	}
	else
	{
		rasterizer_globals.hdtv= false;
	}
	rasterizer_globals.pal= video_standard == XC_VIDEO_STANDARD_PAL_I;
}

static bool rasterizer_initialize_simple(void)
{
	bool success= true;

	d3d= Direct3DCreate8(D3D_SDK_VERSION);
	if (!d3d)
	{
		error(_error_log, "### ERROR failed to create D3D object");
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
		d3d_present_parameters.BackBufferWidth= 640;
		d3d_present_parameters.BackBufferHeight= 480;
		d3d_present_parameters.FullScreen_PresentationInterval= D3DPRESENT_INTERVAL_IMMEDIATE;
		d3d_present_parameters.FullScreen_RefreshRateInHz= rasterizer_globals.vblank_rate;
		if (rasterizer_globals.widescreen)
		{
			d3d_present_parameters.Flags|= D3DPRESENTFLAG_WIDESCREEN;
		}
		if (rasterizer_globals.progressive)
		{
			d3d_present_parameters.Flags|= D3DPRESENTFLAG_PROGRESSIVE;
		}
		RASTERIZER_XBOX_CALL_NAMED(309, "CreateDevice", d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, NULL, D3DCREATE_HARDWARE_VERTEXPROCESSING, &d3d_present_parameters, &global_d3d_device));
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
			error(_error_log, "### ERROR failed to create D3D device");
		}
		else
		{
			RASTERIZER_XBOX_CALL(321, IDirect3DDevice8_GetDeviceCaps(global_d3d_device, &global_d3d_caps));
		}
	}

	return success;
}

void rasterizer_initialize(void)
{
	bool success= true;

	if (!rasterizer_globals.initialized)
	{
		short safe_frame_x;
		short safe_frame_y;

		match_assert(THIS_FILE, 340, d3d);
		rasterizer_globals_initialize();
		if (rasterizer_globals.hdtv && rasterizer_globals.progressive)
		{
			safe_frame_x= 32;
			safe_frame_y= 24;
		}
		else
		{
			safe_frame_x= 48;
			safe_frame_y= 36;
		}
		rasterizer_globals_set_bounds(safe_frame_x, safe_frame_y, 1.0f);

		{
			DWORD pushbuffer_size= 1024*KILO;
			DWORD pushbuffer_kickoff_size= 32*KILO;

			match_assert(THIS_FILE, 378, (pushbuffer_kickoff_size % KILO) == 0);
			match_assert(THIS_FILE, 379, pushbuffer_kickoff_size>=16*KILO);
			match_assert(THIS_FILE, 380, ((pushbuffer_kickoff_size/KILO) & (pushbuffer_kickoff_size/KILO - 1)) == 0);
			match_assert(THIS_FILE, 383, pushbuffer_size % pushbuffer_kickoff_size == 0);
			match_assert(THIS_FILE, 384, pushbuffer_size>=256*KILO);
			RASTERIZER_XBOX_CALL_NAMED(386, "SetPushBufferSize", d3d->SetPushBufferSize(pushbuffer_size, pushbuffer_kickoff_size));
		}

		success= success && rasterizer_device_initialize((rasterizer_device_parameters const *)&rasterizer_debug_options);
		if (success)
		{
			rasterizer_shader_submit_initialize();
			rasterizer_stipple_initialize();
			rasterizer_submit_initialize();
		}
		if (success)
		{
			success= rasterizer_palette_new(_rasterizer_palette_type_256, global_vector_palette, (void **)&global_bump_map_palette);
			if (success)
			{
				SYSTEM_DEBUG_MEMORY("after CreatePalette", 413);
				RASTERIZER_XBOX_CALL(416, IDirect3DDevice8_SetPalette(global_d3d_device, 0, global_bump_map_palette));
				RASTERIZER_XBOX_CALL(417, IDirect3DDevice8_SetPalette(global_d3d_device, 1, global_bump_map_palette));
				RASTERIZER_XBOX_CALL(418, IDirect3DDevice8_SetPalette(global_d3d_device, 2, global_bump_map_palette));
				RASTERIZER_XBOX_CALL(419, IDirect3DDevice8_SetPalette(global_d3d_device, 3, global_bump_map_palette));
			}
			csmemset(global_e3_hack_palettes, 0, sizeof(global_e3_hack_palettes));
		}
		if (success)
		{
			RASTERIZER_XBOX_CALL(428, IDirect3DDevice8_SetShaderConstantMode(global_d3d_device, D3DSCM_192CONSTANTS|D3DSCM_NORESERVEDCONSTANTS));
			global_d3d_device->SetRenderState(D3DRS_ZENABLE, D3DZB_USEW);
			global_d3d_device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
			global_d3d_device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			global_d3d_device->SetRenderState(D3DRS_ZBIAS, 0);
			global_d3d_device->SetRenderState(D3DRS_SOLIDOFFSETENABLE, FALSE);
			global_d3d_device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
			global_d3d_device->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
			global_d3d_device->SetRenderState(D3DRS_ALPHAREF, 0);
			global_d3d_device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
			global_d3d_device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
			global_d3d_device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ZERO);
			global_d3d_device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			global_d3d_device->SetRenderState(D3DRS_FOGENABLE, TRUE);
			global_d3d_device->SetRenderState(D3DRS_LIGHTING, FALSE);
			global_d3d_device->SetRenderState(D3DRS_SPECULARENABLE, TRUE);
			global_d3d_device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
			global_d3d_device->SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 1);
			global_d3d_device->SetTextureStageState(2, D3DTSS_TEXCOORDINDEX, 2);
			global_d3d_device->SetTextureStageState(3, D3DTSS_TEXCOORDINDEX, 3);
		}
		rasterizer_memory_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_memory_initialize()", 464);
		success= success && rasterizer_primary_targets_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_primary_targets_initialize()", 466);
		success= success && rasterizer_secondary_targets_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_secondary_targets_initialize()", 468);
		success= success && rasterizer_targets_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_targets_initialize()", 470);
		success= success && rasterizer_default_bitmaps_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_default_bitmaps_initialize()", 472);
		success= success && rasterizer_transparent_geometry_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_transparent_geometry_initialize()", 474);
		success= success && rasterizer_vertex_shaders_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_vertex_shaders_initialize()", 476);
		success= success && rasterizer_debug_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_debug_initialize()", 478);
		success= success && rasterizer_text_cache_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_text_cache_initialize()", 482);
		success= success && rasterizer_profile_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_profile_initialize()", 486);
		success= success && rasterizer_dynamic_reflect_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_dynamic_reflect_initialize()", 488);
		rasterizer_progress_bar_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_progress_bar_initialize()", 494);
		rasterizer_cinematics_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_cinematics_initialize()", 496);
		geometry_cache_new();
		SYSTEM_DEBUG_MEMORY("after geometry_cache_new()", 498);
		texture_cache_new();
		SYSTEM_DEBUG_MEMORY("after texture_cache_new()", 500);
		rasterizer_occlusion_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_occlusion_initialize()", 502);
		rasterizer_bloom_globals= (s_rasterizer_bloom_globals *)game_state_malloc("rasterizer bloom globals", NULL, sizeof(s_rasterizer_bloom_globals));
		rasterizer_bloom_override_globals_initialize();
		if (success)
		{
			rasterizer_globals.initialized= true;
		}
		else
		{
			error(_error_log, "### ERROR failed to initialize rasterizer");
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

	match_assert(THIS_FILE, 531, parameters);
	csmemcpy(&rasterizer_globals.device_parameters, parameters, sizeof(rasterizer_device_parameters));
	csmemset(&d3d_present_parameters, 0, sizeof(d3d_present_parameters));
	d3d_present_parameters.Flags= D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
	d3d_present_parameters.Windowed= FALSE;
	d3d_present_parameters.EnableAutoDepthStencil= TRUE;
	d3d_present_parameters.AutoDepthStencilFormat= rasterizer_globals.device_parameters.floating_point_zbuffer ? D3DFMT_F24S8 : D3DFMT_D24S8;
	d3d_present_parameters.BackBufferFormat= D3DFMT_A8R8G8B8;
	d3d_present_parameters.BackBufferWidth= rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
	d3d_present_parameters.BackBufferHeight= rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;
	switch (rasterizer_globals.device_parameters.vblank_interval)
	{
	case 0:
		d3d_present_parameters.SwapEffect= D3DSWAPEFFECT_FLIP;
		d3d_present_parameters.FullScreen_PresentationInterval= D3DPRESENT_INTERVAL_IMMEDIATE;
		break;
	case 1:
		d3d_present_parameters.SwapEffect= D3DSWAPEFFECT_DISCARD;
		d3d_present_parameters.FullScreen_PresentationInterval= rasterizer_globals.device_parameters.allow_lazy_swap ? D3DPRESENT_INTERVAL_ONE_OR_IMMEDIATE : D3DPRESENT_INTERVAL_ONE;
		break;
	case 2:
		d3d_present_parameters.SwapEffect= D3DSWAPEFFECT_DISCARD;
		d3d_present_parameters.FullScreen_PresentationInterval= rasterizer_globals.device_parameters.allow_lazy_swap ? D3DPRESENT_INTERVAL_TWO_OR_IMMEDIATE : D3DPRESENT_INTERVAL_TWO;
		break;
	default:
		error(_error_silent, "### ERROR unsupported vblank interval (%d), allowed values are 0, 1 or 2", rasterizer_globals.device_parameters.vblank_interval);
		rasterizer_globals.device_parameters.vblank_interval= 1;
		d3d_present_parameters.SwapEffect= D3DSWAPEFFECT_DISCARD;
		d3d_present_parameters.FullScreen_PresentationInterval= D3DPRESENT_INTERVAL_DEFAULT;
		break;
	}
	d3d_present_parameters.FullScreen_RefreshRateInHz= rasterizer_globals.vblank_rate;
	if (!global_d3d_device)
	{
		s_system_memory_information memory_information;

		BEGIN_TRACKING_NONHEAP_ALLOCATION(&memory_information);
		RASTERIZER_XBOX_CALL_NAMED(590, "CreateDevice", d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, NULL, D3DCREATE_HARDWARE_VERTEXPROCESSING, &d3d_present_parameters, &global_d3d_device));
		END_TRACKING_NONHEAP_ALLOCATION(&memory_information, global_d3d_device, 592, "d3d", "global d3d device", NULL);
	}
	else
	{
		RASTERIZER_XBOX_CALL(600, IDirect3DDevice8_Reset(global_d3d_device, &d3d_present_parameters));
	}
	if (!global_d3d_device)
	{
		success= false;
	}
	if (!success)
	{
		global_d3d_device= NULL;
	}
	SYSTEM_DEBUG_MEMORY("after CreateDevice/ResetDevice", 606);
	if (success)
	{
		RASTERIZER_XBOX_CALL(610, IDirect3DDevice8_GetDeviceCaps(global_d3d_device, &global_d3d_caps));
		if (rasterizer_globals.device_parameters.flicker_filter < 0 || rasterizer_globals.device_parameters.flicker_filter > 5)
		{
			error(_error_silent, "### ERROR unsupported flicker filter (%d), must be 0-5", rasterizer_globals.device_parameters.flicker_filter);
			rasterizer_globals.device_parameters.flicker_filter= 3;
		}
		current_flicker_filter= NONE;
		current_soft_display_filter= NONE;
	}
	if (success)
	{
		rasterizer_primary_targets_dirty= true;
	}
	if (!success)
	{
		error(_error_log, "### ERROR rasterizer_device_initialize() failed");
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
	if (!rasterizer_is_initialized())
	{
		rasterizer_initialize_simple();
	}
	if (!rasterizer_text_cache_is_initialized())
	{
		rasterizer_text_cache_initialize();
	}
	rasterizer_globals_initialize();
	rasterizer_profile_reset_state();
	rasterizer_transparent_geometry_reset();
	rasterizer_set_target(_rasterizer_target_render_primary, 0, true);
	g_rasterizer_window_stack_top= NONE;
}

void rasterizer_frame_begin(rasterizer_frame_begin_parameters const *parameters)
{
	bool success= true;

	match_assert(THIS_FILE, 699, global_d3d_device);
	match_assert(THIS_FILE, 701, parameters);
	match_assert(THIS_FILE, 702, parameters->frame_type>_render_frame_none && parameters->frame_type<NUMBER_OF_RENDER_FRAME_TYPES);
	match_assert(THIS_FILE, 703, parameters->time>=0.0f);
	global_frame_parameters= *parameters;
	rasterizer_globals.z_near_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_near, _rasterizer_z_value_w_buffer);
	rasterizer_globals.z_far_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_far, _rasterizer_z_value_w_buffer);
	if (rasterizer_frame_is_software())
	{
	}
	else
	{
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
		rasterizer_occlusion_frame_begin();
		geometry_cache_idle();
		texture_cache_idle();
		rasterizer_targets_idle();
		rasterizer_recreate_primary_targets();
		rasterizer_submit_renderstate(D3DRS_DXT1NOISEENABLE, rasterizer_debug_options.DXTC_noise);
		RASTERIZER_XBOX_CALL(741, IDirect3DDevice8_BeginScene(global_d3d_device));
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_frame_begin failed");
	}

	{
		static real last_gamma_power= 1.0f;
		real gamma_power= rasterizer_cinematices_globals_get_gamma_power();
		real bloom_override_amount= 0.0f;
		real bloom_override_gamma_power= 1.0f;

		scenario_get_fog_bloom_override_gamma_settings(&bloom_override_amount, &bloom_override_gamma_power);
		if (bloom_override_amount > 0.0f && rasterizer_is_fullscreen())
		{
			gamma_power= (bloom_override_gamma_power - gamma_power) * PIN(bloom_override_amount, 0.0f, 1.0f) + gamma_power;
		}
		if (gamma_power < 0.1f)
		{
			gamma_power= 1.0f;
		}
		if (last_gamma_power != gamma_power)
		{
			D3DGAMMARAMP gamma_ramp;

			for (long i= 0; i < 256; i++)
			{
				real value= pow(i / 255.0f, gamma_power) * 255.0f;

				gamma_ramp.red[i]= (BYTE)value;
				gamma_ramp.green[i]= (BYTE)value;
				gamma_ramp.blue[i]= (BYTE)value;
			}
			global_d3d_device->SetGammaRamp(D3DSGR_IMMEDIATE, &gamma_ramp);
			last_gamma_power= gamma_power;
		}
	}
	global_rasterizer_state.light.unknown189= false;
	global_rasterizer_state.light.rendering_lightmap_shadows= false;
	rasterizer_globals.geometry_decompression_dirty= true;
	rasterizer_globals.particle_constants_dirty= true;
	c_prt_manager::init_frame();
}

static void rasterizer_recreate_primary_targets(void)
{
	if (rasterizer_primary_targets_dirty && (rasterizer_globals.frame_index & 1))
	{
		rasterizer_primary_targets_dispose();
		rasterizer_primary_targets_initialize();
		rasterizer_primary_targets_dirty= false;
	}
}

bool rasterizer_frame_is_software(void)
{
	return false;
}

void rasterizer_setup_viewproj_xform(bool first_person_scale, render_projection const *projection, real *result)
{
	static bool last_first_person_scale;
	bool success= true;
	real matrix[16];

	global_d3d_device->SetDepthClipPlanes(rasterizer_globals.z_near_value * (first_person_scale ? rasterizer_debug_options.first_person_w_scale : 1.0f), rasterizer_globals.z_far_value, D3DSDCP_SET_VERTEXPROGRAM_PLANES);
	{
		render_projection const *view_projection= projection ? projection : &global_window_parameters.projection;
		long j;

		if (!result)
		{
			result= matrix;
		}

		{
			real const *world_to_view= view_projection->world_to_view.n[0];
			real const (*projection_matrix)[4]= view_projection->projection_matrix;
			real z_scale= TRUE ? 16777215.0f / global_window_parameters.camera.z_far : 1.0f;
			long k= 0;

			for (long i= 0; i < 4; i++)
			{
				for (j= 0; j < 4; j++)
				{
					match_assert(THIS_FILE, 851, k>=0 && k<16);
					result[k]= (projection_matrix[0][i] * world_to_view[j*3 + 0] + projection_matrix[1][i] * world_to_view[j*3 + 1] + projection_matrix[2][i] * world_to_view[j*3 + 2]) * z_scale;
					k++;
				}
				match_assert(THIS_FILE, 855, (k - 1)>=0 && (k - 1)<16);
				result[k - 1]+= projection_matrix[3][i] * z_scale;
			}
		}
		if (first_person_scale)
		{
			for (long i= 0; i < 16; i++)
			{
				result[i]*= rasterizer_debug_options.first_person_w_scale;
			}
		}
		if (result == matrix && first_person_scale != last_first_person_scale)
		{
			RASTERIZER_XBOX_CALL(878, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__WINDOW_START_INDEX, result, 4));
			last_first_person_scale= first_person_scale;
		}
	}
}

void rasterizer_setup_windows_vertex_shader_constants(bool is_texture_camera, render_camera const &camera, render_projection const &projection, long rasterizer_target)
{
	bool success= true;
	real viewport_width= (real)(camera.viewport_bounds.x1 - camera.viewport_bounds.x0);
	real viewport_height= (real)(camera.viewport_bounds.y1 - camera.viewport_bounds.y0);
	real x0= (real)camera.viewport_bounds.x0;
	real y0= (real)camera.viewport_bounds.y0;
	real viewport_scale= is_texture_camera && !g_render_texture_camera_view ? PIN(g_render_texture_camera_scale, 0.0625f, 1.0f) : stencilshadow_control.viewport_scale;
	real window_offset= 0.03125f;
	real vsh_constants__window[4*VSH_CONSTANTS__WINDOW_COUNT];

	if (rasterizer_target == _rasterizer_target_dynamic_environment_map)
	{
		viewport_width= 128.0f;
		viewport_height= 128.0f;
		x0= 0.0f;
		y0= 0.0f;
		viewport_scale= 1.0f;
		window_offset= 0.0f;
	}
	rasterizer_setup_viewproj_xform(false, &projection, vsh_constants__window);
	vsh_constants__window[16]= projection.view_to_world.forward.i;
	vsh_constants__window[17]= projection.view_to_world.forward.j;
	vsh_constants__window[18]= projection.view_to_world.forward.k;
	vsh_constants__window[19]= 1.0f;
	vsh_constants__window[20]= projection.view_to_world.left.i;
	vsh_constants__window[21]= projection.view_to_world.left.j;
	vsh_constants__window[22]= projection.view_to_world.left.k;
	vsh_constants__window[23]= 0.5f;
	vsh_constants__window[24]= projection.view_to_world.up.i;
	vsh_constants__window[25]= projection.view_to_world.up.j;
	vsh_constants__window[26]= projection.view_to_world.up.k;
	vsh_constants__window[27]= 2.0f;
	vsh_constants__window[28]= camera.position.x;
	vsh_constants__window[29]= camera.position.y;
	vsh_constants__window[30]= camera.position.z;
	vsh_constants__window[31]= 767.8125f;
	vsh_constants__window[32]= (viewport_width * 0.5f) * viewport_scale;
	vsh_constants__window[33]= 0.0f;
	vsh_constants__window[34]= 0.0f;
	vsh_constants__window[35]= ((viewport_width + 1.0f) * 0.5f + x0) * viewport_scale + window_offset;
	vsh_constants__window[36]= 0.0f;
	vsh_constants__window[37]= (-viewport_height * 0.5f) * viewport_scale;
	vsh_constants__window[38]= 0.0f;
	vsh_constants__window[39]= ((viewport_height + 1.0f) * 0.5f + y0) * viewport_scale + window_offset;
	vsh_constants__window[40]= (viewport_width * 0.5f) * viewport_scale;
	vsh_constants__window[41]= (-viewport_height * 0.5f) * viewport_scale;
	vsh_constants__window[42]= 16777215.0f;
	vsh_constants__window[43]= 0.0f;
	vsh_constants__window[44]= (viewport_width * 0.5f + x0) * viewport_scale + 0.5f;
	vsh_constants__window[45]= (viewport_height * 0.5f + y0) * viewport_scale + 0.5f;
	vsh_constants__window[46]= 0.0f;
	vsh_constants__window[47]= 0.0f;
	RASTERIZER_XBOX_CALL(961, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__WINDOW_START_INDEX, vsh_constants__window, VSH_CONSTANTS__WINDOW_COUNT));
}

bool rasterizer_window_begin(rasterizer_window_begin_parameters const *parameters)
{
	match_assert(THIS_FILE, 1134, parameters);
	match_assert(THIS_FILE, 1135, g_rasterizer_window_stack_top<RASTERIZER_MAX_NESTED_WINDOW_DEPTH);
	g_rasterizer_window_stack_top++;
	g_window_parameters_stack[g_rasterizer_window_stack_top]= *parameters;
	rasterizer_setup_window(&g_window_parameters_stack[g_rasterizer_window_stack_top]);

	return true;
}

static void rasterizer_setup_window(rasterizer_window_begin_parameters const *parameters)
{
	bool success= true;

	global_window_parameters= *parameters;
	if (rasterizer_debug_options.tiny && parameters->window_index != NONE)
	{
		rasterizer_clear(_rasterizer_clear_target | _rasterizer_clear_z | _rasterizer_clear_stencil, 0, 1.0f, 0);
		global_window_parameters.camera.viewport_bounds.x0= (global_window_parameters.camera.viewport_bounds.x0 + 3 * global_window_parameters.camera.viewport_bounds.x1) / 4;
		global_window_parameters.camera.viewport_bounds.y0= (global_window_parameters.camera.viewport_bounds.y0 + 3 * global_window_parameters.camera.viewport_bounds.y1) / 4;
	}
	switch (parameters->rasterizer_target)
	{
	case _rasterizer_target_render_primary:
	case _rasterizer_target_dynamic_environment_map:
		global_rasterizer_state.rasterizer_target= _rasterizer_target_render_primary;
		break;
	case _rasterizer_target_texture_accumulate:
		global_rasterizer_state.rasterizer_target= _rasterizer_target_render_secondary;
		break;
	default:
		match_unreachable(THIS_FILE, 999);
		break;
	}
	if (!parameters->rasterizer_target)
	{
		match_assert(THIS_FILE, 1004, parameters->camera.z_near!=0.0f);
	}
	else
	{
		rasterizer_profile_enable(false);
	}
	if (rasterizer_frame_is_software())
	{
		if (global_window_parameters.clear_mode == _rasterizer_window_clear_color)
		{
			IDirect3DSurface8 *target_surface= NULL;

			RASTERIZER_XBOX_CALL(1021, IDirect3DDevice8_GetBackBuffer(global_d3d_device, rasterizer_globals.gpu_crashed ? -1 : 0, D3DBACKBUFFER_TYPE_MONO, &target_surface));
			if (success && target_surface)
			{
				rasterizer_surface_clear(target_surface, real_rgb_color_to_pixel32(&global_window_parameters.clear_color));
			}
			if (target_surface)
			{
				IDirect3DSurface8_Release(target_surface);
				target_surface= NULL;
			}
		}
	}
	else
	{
		match_assert(THIS_FILE, 1033, global_d3d_device);
		rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);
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
		rasterizer_setup_windows_vertex_shader_constants(parameters->is_texture_camera, parameters->camera, parameters->projection, parameters->rasterizer_target);
		rasterizer_profile_begin(_rasterizer_profile_clear);
		switch (global_window_parameters.clear_mode)
		{
		case _rasterizer_window_clear_none:
			rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
			break;
		case _rasterizer_window_clear_color:
		case _rasterizer_window_clear_fog_color:
		{
			long flags= _rasterizer_clear_target;
			unsigned long clear_color= 0;

			if (!rasterizer_ui_progress_running())
			{
				flags|= _rasterizer_clear_z | _rasterizer_clear_stencil;
				clear_color= real_rgb_color_to_pixel32(&global_window_parameters.clear_color);
			}
			rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
			rasterizer_clear(flags, clear_color, 1.0f, 0);
			break;
		}
		default:
			match_unreachable(THIS_FILE, 1105);
			break;
		}
		rasterizer_profile_end(_rasterizer_profile_clear);
		IDirect3DDevice8_SetVertexData4f(global_d3d_device, 15, 0.0f, 0.5f, 1.0f, 42.0f);
		rasterizer_submit_renderstate(D3DRS_FILLMODE, rasterizer_debug_options.wireframe ? D3DFILL_WIREFRAME : D3DFILL_SOLID);
	}
	rasterizer_shader_submit_initialize();
	if (parameters->fog_valid)
	{
		rasterizer_window_set_fog(&parameters->fog);
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_window_begin failed");
	}
}

void rasterizer_window_get_fog(s_render_fog *fog)
{
	match_assert(THIS_FILE, 1148, fog);
	*fog= global_window_parameters.fog;
}

void rasterizer_window_set_fog(s_render_fog const *fog)
{
	bool success= true;

	match_assert(THIS_FILE, 1160, fog);
	global_window_parameters.fog= *fog;
	rasterizer_fog_scene_begin(&global_window_parameters.fog, &render.camera.position, &render.camera.forward);
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_fog failed");
	}
}

bool rasterizer_scene_begin(rasterizer_scene_begin_parameters const *parameters)
{
	bool success= true;

	match_assert(THIS_FILE, 1182, parameters);
	match_assert(THIS_FILE, 1183, global_d3d_device);
	global_scene_parameters= *parameters;
	global_rasterizer_state.selfibloomination= false;
	rasterizer_globals.z_near_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_near, _rasterizer_z_value_w_buffer);
	rasterizer_globals.z_far_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_far, _rasterizer_z_value_w_buffer);
	if (parameters->depth_range == _render_scene_depth_range_far || parameters->depth_range == _render_scene_depth_range_near)
	{
		if (parameters->depth_range == _render_scene_depth_range_far)
		{
			rasterizer_globals.z_near_value= rasterizer_distance_to_z_value(parameters->depth, _rasterizer_z_value_w_buffer);
		}
		else if (parameters->depth_range == _render_scene_depth_range_near)
		{
			rasterizer_globals.z_far_value= rasterizer_distance_to_z_value(parameters->depth, _rasterizer_z_value_w_buffer);
			global_rasterizer_state.rasterizer_target= _rasterizer_target_render_secondary;
			rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
			rasterizer_clear(_rasterizer_clear_target | _rasterizer_clear_z | _rasterizer_clear_stencil, 0, 1.0f, 0);
		}
	}
	rasterizer_set_z_clipping(false, 0.0f, 0.0f);
	rasterizer_submit_renderstate(D3DRS_DEPTHCLIPCONTROL, 0);
	rasterizer_transparent_geometry_begin();
	g_screen_distortion_distance= 0.0f;

	return success;
}

bool rasterizer_scene_end(void)
{
	bool success= true;

	rasterizer_transparent_geometry_end();
	if (global_scene_parameters.depth_range)
	{
		global_rasterizer_state.rasterizer_target= _rasterizer_target_render_primary;
		rasterizer_globals.z_near_value= 0.0f;
		rasterizer_globals.z_far_value= 16777215.0f;
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_set_z_clipping(false, 0.0f, 0.0f);
	}

	return success;
}

void rasterizer_render_scene(bool lightmaps_only)
{
	rasterizer_screen_effect_parameters_OLD const *cinematic_parameters= NULL;

	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_rasterizer);
	rasterizer_shader_signal_new_view();
	cinematic_parameters= rasterizer_screen_effect_get_cinematic_parameters(cinematic_parameters);
	if (stencilshadow_control.bump_mode_debug)
	{
		render_scene(_render_scene_type_stencil_shadows, false, false, false, _render_pass_all, _render_scene_depth_range_all, 0.0f);
	}
	else if (rasterizer_debug_options.debug_view)
	{
		render_scene(_render_scene_type_debug_view, false, false, false, _render_pass_all, _render_scene_depth_range_all, 0.0f);
	}
	else if (stencilshadow_control.shader_profile_mode > 0 && !(FLAG(stencilshadow_control.shader_profile_mode) & 0xC0))
	{
		render_scene(_render_scene_type_untextured, true, false, false, _render_pass_all, _render_scene_depth_range_all, 0.0f);
	}
	else if (global_window_parameters.rasterizer_target == _rasterizer_target_dynamic_environment_map)
	{
		render_scene(_render_scene_type_normal, true, false, false, _render_pass_all, _render_scene_depth_range_all, 0.0f);
	}
	else
	{
		bool lens_flares= !lightmaps_only && global_frame_parameters.frame_type != _render_frame_screenshot_page_bloom;
		bool screen_effects= !lightmaps_only && global_frame_parameters.frame_type != _render_frame_screenshot_page_no_bloom && rasterizer_is_fullscreen();
		bool do_depth_of_field= false;

		if (!rasterizer_multiple_page_screenshot_in_progress() && !lightmaps_only && rasterizer_debug_options.screen_effects && cinematic_parameters && cinematic_parameters->depth_of_field_enabled && cinematic_parameters->depth_of_field_separation_distance > 0.0f && rasterizer_is_fullscreen() && rasterizer_target_is_usable(_rasterizer_target_render_secondary))
		{
			do_depth_of_field= true;
		}
		if (do_depth_of_field)
		{
			bool lens_flares_near= lens_flares && rasterizer_debug_options.lens_flares_dof_region == _lens_flares_dof_region_near;
			bool lens_flares_far= lens_flares && rasterizer_debug_options.lens_flares_dof_region == _lens_flares_dof_region_far;

			render_scene(_render_scene_type_normal, true, lens_flares_far, screen_effects, _render_pass_first, _render_scene_depth_range_far, cinematic_parameters->depth_of_field_separation_distance);
			render_visible_geometry_visibility_frame_begin(visibility_collection_get_global_camera_collection());
			render_scene(_render_scene_type_normal, true, lens_flares_near, screen_effects, _render_pass_second, _render_scene_depth_range_near, cinematic_parameters->depth_of_field_separation_distance);
			rasterizer_depth_of_field(cinematic_parameters->depth_of_field_near_blur, cinematic_parameters->depth_of_field_far_blur, cinematic_parameters->depth_of_field_separation_distance);
		}
		else
		{
			render_scene(_render_scene_type_normal, true, lens_flares, screen_effects, _render_pass_all, _render_scene_depth_range_all, 0.0f);
		}
	}
	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_rasterizer);
}

void rasterizer_global_bloom_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 1356, rasterizer_bloom_globals!=NULL);
	/* this clears no more than the size of the pointer */
	csmemset(rasterizer_bloom_globals, 0, sizeof(rasterizer_bloom_globals));
	rasterizer_bloom_globals->values.brightness_bounds.max= 0.5f;
	rasterizer_bloom_globals->values.overbright_bounds.max= 0.5f;
	rasterizer_bloom_globals->cinematic_values.brightness_bounds.max= 0.5f;
	rasterizer_bloom_globals->cinematic_values.overbright_bounds.max= 0.5f;
	rasterizer_bloom_override_globals_initialize_for_new_map();
}

void rasterizer_global_bloom_enter_cinematics(bool enter)
{
	match_assert(THIS_FILE, 1385, rasterizer_bloom_globals!=NULL);
	rasterizer_bloom_globals->in_cinematics= enter;
}

void rasterizer_global_bloom_set_brightness(real brightness, real overbright, real time)
{
	real current_time= (real)rasterizer_time_get();
	real current_brightness;
	real current_overbright;

	rasterizer_get_bloom_values(&current_brightness, &current_overbright);
	time= MAX(0.0f, time);
	match_assert(THIS_FILE, 1402, rasterizer_bloom_globals!=NULL);
	rasterizer_bloom_globals->values.time_bounds.min= current_time;
	rasterizer_bloom_globals->values.time_bounds.max= current_time + time;
	rasterizer_bloom_globals->values.brightness_bounds.min= current_brightness;
	rasterizer_bloom_globals->values.brightness_bounds.max= brightness;
	rasterizer_bloom_globals->values.overbright_bounds.min= current_overbright;
	rasterizer_bloom_globals->values.overbright_bounds.max= overbright;
}

void rasterizer_global_bloom_set_cinematic_brightness(real brightness, real overbright, real time)
{
	real current_time= (real)rasterizer_time_get();
	real current_brightness;
	real current_overbright;

	rasterizer_get_bloom_values(&current_brightness, &current_overbright);
	time= MAX(0.0f, time);
	match_assert(THIS_FILE, 1426, rasterizer_bloom_globals!=NULL);
	rasterizer_bloom_globals->cinematic_values.time_bounds.min= current_time;
	rasterizer_bloom_globals->cinematic_values.time_bounds.max= current_time + time;
	rasterizer_bloom_globals->cinematic_values.brightness_bounds.min= current_brightness;
	rasterizer_bloom_globals->cinematic_values.brightness_bounds.max= brightness;
	rasterizer_bloom_globals->cinematic_values.overbright_bounds.min= current_overbright;
	rasterizer_bloom_globals->cinematic_values.overbright_bounds.max= overbright;
}

static void rasterizer_get_bloom_values(real *brightness, real *overbright)
{
	real current_time= (real)rasterizer_time_get();
	real current_brightness= 0.0f;
	real current_overbright= 0.0f;
	real_bounds2d const *time_bounds= NULL;
	real_bounds2d const *brightness_bounds= NULL;
	real_bounds2d const *overbright_bounds= NULL;

	match_assert(THIS_FILE, 1448, rasterizer_bloom_globals!=NULL);
	if (rasterizer_bloom_globals->in_cinematics)
	{
		time_bounds= &rasterizer_bloom_globals->cinematic_values.time_bounds;
		brightness_bounds= &rasterizer_bloom_globals->cinematic_values.brightness_bounds;
		overbright_bounds= &rasterizer_bloom_globals->cinematic_values.overbright_bounds;
	}
	else
	{
		time_bounds= &rasterizer_bloom_globals->values.time_bounds;
		brightness_bounds= &rasterizer_bloom_globals->values.brightness_bounds;
		overbright_bounds= &rasterizer_bloom_globals->values.overbright_bounds;
	}
	match_assert(THIS_FILE, 1462, time_bounds);
	match_assert(THIS_FILE, 1463, brightness_bounds);
	match_assert(THIS_FILE, 1464, overbright_bounds);
	if (current_time <= time_bounds->min)
	{
		current_brightness= brightness_bounds->min;
		current_overbright= overbright_bounds->min;
	}
	else if (current_time > time_bounds->max)
	{
		current_brightness= brightness_bounds->max;
		current_overbright= overbright_bounds->max;
	}
	else if (time_bounds->max - time_bounds->min > 0.0001f)
	{
		real t= (current_time - time_bounds->min) / (time_bounds->max - time_bounds->min);

		current_brightness= (brightness_bounds->max - brightness_bounds->min) * t + brightness_bounds->min;
		current_overbright= (overbright_bounds->max - overbright_bounds->min) * t + overbright_bounds->min;
	}
	else
	{
		current_brightness= brightness_bounds->max;
		current_overbright= overbright_bounds->max;
	}
	*brightness= current_brightness;
	*overbright= current_overbright;
}

void rasterizer_postprocess_scene(long user_index, bool draw_lens_flares, bool draw_bloom)
{
	rasterizer_profile_begin(_rasterizer_profile_screen_effect);
	rasterizer_profile_insert_section_begin("screen effects", NULL);
	rasterizer_shader_submit_initialize();
	rasterizer_update_dynamic_gamma();
	if (draw_bloom && !rasterizer_debug_options.solid_color_mode)
	{
		real bloom_brightness= 0.0f;
		real bloom_overbright= 0.0f;
		real bloom_threshold= rasterizer_debug_options.bloom_default_threshold;

		rasterizer_get_bloom_values(&bloom_brightness, &bloom_overbright);
		if (global_window_parameters.autoexposure_settings)
		{
			bloom_threshold*= 1.0f - (1.0f - global_window_parameters.autoexposure_settings->get_white_reference()) * rasterizer_debug_options.dynamic_gamma_bloom_scale;
		}
		if (bloom_brightness > 0.0f)
		{
			real bloom_blur_amount= 3.992f;
			real bloom_box_factor= 0.25f;
			real bloom_max_factor= 0.0f;

			bloom_brightness= PIN(0.5f * bloom_brightness * (1.0f + bloom_overbright), 0.0f, 1.0f);
			if (render.fog.bloom_override_amount > 0.0f)
			{
				bloom_threshold= (render.fog.bloom_override_threshold - bloom_threshold) * render.fog.bloom_override_amount + bloom_threshold;
				bloom_brightness= (render.fog.bloom_override_brightness - bloom_brightness) * render.fog.bloom_override_amount + bloom_brightness;
			}
			if (rasterizer_debug_options.pad4 == 0x1000)
			{
				error(_error_log, ">>> BLOOM BLUR AMOUNT= %f", bloom_blur_amount);
				error(_error_log, ">>> BLOOM THRESHOLD=   %f", bloom_threshold);
				error(_error_log, ">>> BLOOM BRIGHTNESS=  %f", bloom_brightness);
				error(_error_log, ">>> BLOOM BOXFACTOR=   %f", bloom_box_factor);
				error(_error_log, ">>> BLOOM MAXFACTOR=   %f", bloom_max_factor);
				rasterizer_debug_options.pad4= 0;
			}
			rasterizer_profile_insert_section_begin("bloom", NULL);
			rasterizer_bloom(bloom_blur_amount, bloom_threshold, bloom_brightness, bloom_box_factor, bloom_max_factor, true, global_frame_parameters.frame_type == _render_frame_screenshot_page_bloom);
			rasterizer_profile_insert_section_end();
		}
	}
	if (global_scenario && !rasterizer_multiple_page_screenshot_in_progress() && !global_window_parameters.is_texture_camera && !global_scene_parameters.depth_range && rasterizer_debug_options.screen_effects && rasterizer_is_fullscreen())
	{
		s_rasterizer_screen_effect_vertex vertices[4];
		long reference_index;

		set_real_point2d(&vertices[0].position, (real)render.camera.viewport_bounds.x0, (real)render.camera.viewport_bounds.y0);
		set_real_point2d(&vertices[1].position, (real)render.camera.viewport_bounds.x1, (real)render.camera.viewport_bounds.y0);
		set_real_point2d(&vertices[2].position, (real)render.camera.viewport_bounds.x0, (real)render.camera.viewport_bounds.y1);
		set_real_point2d(&vertices[3].position, (real)render.camera.viewport_bounds.x1, (real)render.camera.viewport_bounds.y1);
		set_real_point2d(&vertices[0].texcoord, 0.0f, 0.0f);
		set_real_point2d(&vertices[1].texcoord, 1.0f, 0.0f);
		set_real_point2d(&vertices[2].texcoord, 0.0f, 1.0f);
		set_real_point2d(&vertices[3].texcoord, 1.0f, 1.0f);
		for (reference_index= 0; reference_index < global_scenario->screen_effect_references.count; reference_index++)
		{
			s_scenario_screen_effect_reference const *reference= TAG_BLOCK_GET_ELEMENT(&global_scenario->screen_effect_references, reference_index, s_scenario_screen_effect_reference);

			if (reference->screen_effect.index != NONE && (reference->runtime_primary_input_interpolator_index != NONE || reference->runtime_secondary_input_interpolator_index != NONE))
			{
				real input_values[4]= { 0.0f, 0.0f, 0.0f, 0.0f };

				if (reference->runtime_primary_input_interpolator_index != NONE)
				{
					input_values[0]= scenario_interpolator_get_current_value(reference->runtime_primary_input_interpolator_index);
				}
				if (reference->runtime_secondary_input_interpolator_index != NONE)
				{
					input_values[1]= scenario_interpolator_get_current_value(reference->runtime_secondary_input_interpolator_index);
				}
				if (input_values[0] != 0.0f || input_values[1] != 0.0f)
				{
					rasterizer_screen_effect_draw(reference->screen_effect.index, input_values, 2, 2, vertices);
				}
			}
		}
	}
	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_screen_effect);
	if (draw_lens_flares)
	{
		rasterizer_lens_flares_draw();
	}
	if (rasterizer_debug_options.dynamic_gamma_mode && global_window_parameters.autoexposure_settings && rasterizer_debug_options.dynamic_gamma_debug)
	{
		real y= 0.1f;

		autoexposure_controller.render_histogram(0.075f, y, 0.2f, y + 0.15f, *global_window_parameters.autoexposure_settings);
		y+= 0.2f;
		autoexposure_controller.render_downsample_buffer(0.075f, y, 0.2f, y + 0.15f);
		y+= 0.2f;
		autoexposure_controller.render_gamma_lut(0.075f, y, 0.2f, y + 0.15f);
		y+= 0.2f;
		autoexposure_controller.render_gamma_curve(0.075f, y, 0.2f, y + 0.15f);
	}
}

static void rasterizer_update_dynamic_gamma(void)
{
	if (global_window_parameters.autoexposure_settings)
	{
		global_window_parameters.autoexposure_settings->set_view_index(global_window_parameters.window_index);
		autoexposure_controller.update(rasterizer_debug_options.dynamic_gamma_mode, global_window_parameters.autoexposure_settings);
	}
}

void rasterizer_postprocess_frame(void)
{
	rasterizer_screen_effect_parameters_OLD const *cinematic_parameters= NULL;

	rasterizer_profile_begin(_rasterizer_profile_screen_effect);
	rasterizer_profile_insert_section_begin("screen effects", NULL);
	cinematic_parameters= rasterizer_screen_effect_get_cinematic_parameters(cinematic_parameters);
	if (cinematic_parameters && cinematic_parameters->crossfade_amount > 0.0f)
	{
		rasterizer_profile_insert_section_begin("crossfade", NULL);
		if (cinematic_parameters->crossfade_capture)
		{
			bool allocated= true;

			if (!rasterizer_target_is_allocated(_rasterizer_target_render_secondary))
			{
				allocated= rasterizer_target_allocate_from_texture_cache(_rasterizer_target_render_secondary, RASTERIZER_TARGET_WIDTH, RASTERIZER_TARGET_HEIGHT);
			}
			if (allocated && rasterizer_target_is_usable(_rasterizer_target_render_secondary))
			{
				rasterizer_crossfade_capture();
				rasterizer_screen_effect_crossfade_capture_complete();
			}
			else
			{
				rasterizer_screen_effect_stop();
			}
		}
		rasterizer_crossfade(cinematic_parameters->crossfade_amount, cinematic_parameters->crossfade_exponent);
		rasterizer_profile_insert_section_end();
	}
	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_screen_effect);
}

void rasterizer_window_end(void)
{
	bool success= true;

	if (rasterizer_frame_is_software())
	{
	}
	else
	{
		match_assert(THIS_FILE, 1742, global_d3d_device);
		if (render_globals.player_window_count > 1)
		{
			RASTERIZER_XBOX_CALL(1768, IDirect3DDevice8_Clear(global_d3d_device, 0, NULL, D3DCLEAR_TARGET_A, 0, 1.0f, 0x00));
		}
	}
	if (global_window_parameters.rasterizer_target)
	{
		rasterizer_profile_enable(true);
	}
	match_assert(THIS_FILE, 1787, g_rasterizer_window_stack_top>=0);
	if (--g_rasterizer_window_stack_top >= 0)
	{
		real_rectangle2d frustum_bounds;

		rasterizer_setup_window(&g_window_parameters_stack[g_rasterizer_window_stack_top]);
		render.player_window_index= g_window_parameters_stack[g_rasterizer_window_stack_top].window_index;
		render.fog= g_window_parameters_stack[g_rasterizer_window_stack_top].fog;
		render.camera= g_window_parameters_stack[g_rasterizer_window_stack_top].camera;
		render_camera_build_viewport_frustum_bounds(&render.camera, &frustum_bounds);
		render_camera_build_projection(&render.camera, &frustum_bounds, &render.projection);
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_window_end failed");
	}
}

void rasterizer_frame_end(void)
{
	bool success= true;

	match_assert(THIS_FILE, 1818, global_d3d_device);
	if (rasterizer_frame_is_software())
	{
	}
	else
	{
		RASTERIZER_XBOX_CALL(1827, IDirect3DDevice8_EndScene(global_d3d_device));
		if (rasterizer_debug_options.frame_dump)
		{
			rasterizer_debug_options.frame_dump= false;
		}
		rasterizer_profile_frame_end();
		current_vertex_shader_index= NONE;
		for (short stage= 0; stage < RASTERIZER_MAXIMUM_TEXTURE_STAGES; stage++)
		{
			rasterizer_submit_texture(stage, NULL);
		}
		rasterizer_synchronize_textures();
		RASTERIZER_XBOX_CALL(1858, IDirect3DDevice8_SetIndices(global_d3d_device, NULL, 0));
		RASTERIZER_XBOX_CALL(1861, IDirect3DDevice8_SetPixelShader(global_d3d_device, 0));
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_frame_end failed");
	}
}

void rasterizer_set_dirty_message(rectangle2d const *bounds, byte const *message, long pixel_intensity_scale)
{
	match_assert(THIS_FILE, 1882, bounds);
	match_assert(THIS_FILE, 1883, pixel_intensity_scale>0 && pixel_intensity_scale<256);
	dirty_message= message;
	dirty_message_bounds= *bounds;
	dirty_message_pixel_intensity_scale= pixel_intensity_scale;
}

void rasterizer_present(bitmap_data *screenshot_bitmap, bool depth_buffer)
{
	bool success= true;

	match_assert(THIS_FILE, 1960, global_d3d_device);
	if (screenshot_bitmap && screenshot_bitmap->base_address)
	{
		rectangle2d bounds= rasterizer_globals.screen_bounds;
		long screenshot_width;
		long screenshot_height;

		bounds.x1= MIN(bounds.x1, bounds.x0 + screenshot_bitmap->width);
		bounds.y1= MIN(bounds.y1, bounds.y0 + screenshot_bitmap->height);
		screenshot_width= bounds.x1 - bounds.x0;
		screenshot_height= bounds.y1 - bounds.y0;
		match_assert(THIS_FILE, 1975, screenshot_width>0 && screenshot_width<=screenshot_bitmap->width);
		match_assert(THIS_FILE, 1976, screenshot_height>0 && screenshot_height<=screenshot_bitmap->height);
		if ((screenshot_bitmap->format == _bitmap_format_a8r8g8b8 || screenshot_bitmap->format == _bitmap_format_x8r8g8b8) && screenshot_bitmap->mipmap_count == 0)
		{
			IDirect3DSurface8 *d3d_surface= NULL;
			D3DSURFACE_DESC d3d_surfacedesc;

			if (depth_buffer)
			{
				RASTERIZER_XBOX_CALL(1987, IDirect3DDevice8_GetDepthStencilSurface(global_d3d_device, &d3d_surface));
			}
			else
			{
				RASTERIZER_XBOX_CALL(1992, IDirect3DDevice8_GetBackBuffer(global_d3d_device, 0, D3DBACKBUFFER_TYPE_MONO, &d3d_surface));
			}
			RASTERIZER_XBOX_CALL(1994, IDirect3DSurface8_GetDesc(d3d_surface, &d3d_surfacedesc));
			if (success && d3d_surfacedesc.Size == d3d_surfacedesc.Width * d3d_surfacedesc.Height * 4)
			{
				D3DLOCKED_RECT d3d_locked_rect;

				RASTERIZER_XBOX_CALL(1999, IDirect3DSurface8_LockRect(d3d_surface, &d3d_locked_rect, NULL, D3DLOCK_READONLY|D3DLOCK_TILED));
				if (success && d3d_locked_rect.pBits)
				{
					long screenshot_pitch= bitmap_format_get_bits_per_pixel(screenshot_bitmap->format) * screenshot_width / 8;
					long row;

					match_assert(THIS_FILE, 2007, d3d_locked_rect.Pitch>=screenshot_pitch);
					for (row= 0; row < screenshot_height; row++)
					{
						void *destination_pixels= bitmap_2d_address(screenshot_bitmap, 0, (short)row, 0);
						void const *source_pixels= (byte *)d3d_locked_rect.pBits + d3d_locked_rect.Pitch * row;

						csmemcpy(destination_pixels, source_pixels, screenshot_pitch);
					}
					RASTERIZER_XBOX_CALL(2017, IDirect3DSurface8_UnlockRect(d3d_surface));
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
			if (d3d_surface)
			{
				IDirect3DSurface8_Release(d3d_surface);
				d3d_surface= NULL;
			}
		}
		else
		{
			error(_error_silent, "### ERROR rasterizer_present: invalid bitmap");
			success= false;
		}
	}
	rasterizer_display_dirty_message();
	if (rasterizer_frame_is_software() && rasterizer_globals.gpu_crashed)
	{
	}
	else
	{
		RASTERIZER_XBOX_CALL(2050, IDirect3DDevice8_SetBackBufferScale(global_d3d_device, stencilshadow_control.viewport_scale, stencilshadow_control.viewport_scale));
		RASTERIZER_XBOX_CALL(2051, IDirect3DDevice8_Present(global_d3d_device, NULL, NULL, window_globals.hWndPresentTarget, NULL));
		RASTERIZER_XBOX_CALL(2052, IDirect3DDevice8_SetBackBufferScale(global_d3d_device, 1.f, 1.f));
		if (current_flicker_filter != rasterizer_globals.device_parameters.flicker_filter || current_soft_display_filter != rasterizer_globals.device_parameters.soft_display_filter)
		{
			IDirect3DDevice8_SetFlickerFilter(global_d3d_device, rasterizer_globals.device_parameters.flicker_filter);
			IDirect3DDevice8_SetSoftDisplayFilter(global_d3d_device, rasterizer_globals.device_parameters.soft_display_filter);
			current_flicker_filter= rasterizer_globals.device_parameters.flicker_filter;
			current_soft_display_filter= rasterizer_globals.device_parameters.soft_display_filter;
		}
	}
	rasterizer_globals.frame_index++;
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_present failed");
	}
}

static void rasterizer_display_dirty_message(void)
{
	bool success= true;

	match_assert(THIS_FILE, 1897, global_d3d_device);
	if (dirty_message && dirty_message_bounds.x0 >= 0 && dirty_message_bounds.y0 >= 0 && dirty_message_bounds.x1 <= RASTERIZER_TARGET_WIDTH && dirty_message_bounds.y1 <= RASTERIZER_TARGET_HEIGHT)
	{
		IDirect3DSurface8 *d3d_surface= NULL;
		D3DSURFACE_DESC d3d_surfacedesc;

		RASTERIZER_XBOX_CALL(1908, IDirect3DDevice8_GetBackBuffer(global_d3d_device, 0, D3DBACKBUFFER_TYPE_MONO, &d3d_surface));
		RASTERIZER_XBOX_CALL(1909, IDirect3DSurface8_GetDesc(d3d_surface, &d3d_surfacedesc));
		if (success && d3d_surfacedesc.Size == d3d_surfacedesc.Width * d3d_surfacedesc.Height * 4)
		{
			D3DLOCKED_RECT d3d_locked_rect;

			RASTERIZER_XBOX_CALL(1914, IDirect3DSurface8_LockRect(d3d_surface, &d3d_locked_rect, NULL, D3DLOCK_READONLY|D3DLOCK_TILED));
			if (success && d3d_locked_rect.pBits)
			{
				long width= dirty_message_bounds.x1 - dirty_message_bounds.x0;
				long height= dirty_message_bounds.y1 - dirty_message_bounds.y0;
				long y;
				long x;

				for (y= 0; y < height; y++)
				{
					for (x= 0; x < width; x++)
					{
						byte value= PIN(dirty_message[y * width + x] * dirty_message_pixel_intensity_scale, 0, 255);
						unsigned long color= (value << 24) | (value << 16) | (value << 8) | value;

						((unsigned long *)((byte *)d3d_locked_rect.pBits + (dirty_message_bounds.y0 + y) * d3d_locked_rect.Pitch))[dirty_message_bounds.x0 + x]= color;
					}
				}
				RASTERIZER_XBOX_CALL(1934, IDirect3DSurface8_UnlockRect(d3d_surface));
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
		if (d3d_surface)
		{
			IDirect3DSurface8_Release(d3d_surface);
			d3d_surface= NULL;
		}
	}
}

void rasterizer_dispose(void)
{
	bool success= true;

	rasterizer_screen_effect_stop();
	rasterizer_primary_targets_dispose();
	rasterizer_secondary_targets_dispose();
	rasterizer_default_bitmaps_dispose();
	rasterizer_transparent_geometry_dispose();
	rasterizer_vertex_shaders_dispose();
	rasterizer_debug_dispose();
	rasterizer_text_cache_dispose();
	rasterizer_profile_dispose();
	rasterizer_cinematics_dispose();
	rasterizer_progress_bar_dispose();
	texture_cache_delete();
	geometry_cache_delete();
	rasterizer_occlusion_dispose();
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

void rasterizer_wait_until_vblank(void)
{
	IDirect3DDevice8_BlockUntilVerticalBlank(global_d3d_device);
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

void rasterizer_crash_gpu(void)
{
	bool success= true;
	D3DPIXELSHADERDEF pixel_shader;

	csmemset(&pixel_shader, 0xCC, sizeof(pixel_shader));
	RASTERIZER_XBOX_CALL(2179, IDirect3DDevice8_SetPixelShaderProgram(global_d3d_device, &pixel_shader));
	RASTERIZER_XBOX_CALL(2182, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_POINTLIST));
	RASTERIZER_XBOX_CALL(2183, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, 0.0f, 0.0f, 0.0f, 0.0f));
	RASTERIZER_XBOX_CALL(2184, IDirect3DDevice8_End(global_d3d_device));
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

bool rasterizer_dump_target_to_bmp_file_safe(short rasterizer_target, char const *file_name)
{
	bool success= false;
	IDirect3DSurface8 *surface= NULL;

	if (file_name && rasterizer_globals.initialized && !rasterizer_globals.gpu_crashed)
	{
		switch (rasterizer_target)
		{
		case _rasterizer_target_render_primary:
			surface= global_d3d_surface_render_primary[0];
			break;
		case _rasterizer_target_display:
			surface= global_d3d_surface_render_primary[1];
			break;
		default:
			error(_error_silent, "unsupported target");
			break;
		}
		if (surface)
		{
			s_file_reference file;

			if (file_reference_create_from_path(&file, file_name, false) && file_exists(&file))
			{
				file_delete(&file);
			}
			success= rasterizer_dump_surface_to_bmp_file_safe(surface, file_name);
		}
	}

	return success;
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
		D3DBLEND_CONSTANTCOLOR,
		D3DBLEND_INVCONSTANTCOLOR,
		NONE,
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
		D3DBLEND_INVCONSTANTCOLOR,
		D3DBLEND_CONSTANTCOLOR,
		NONE,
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
		D3DBLENDOP_ADD,
		D3DBLENDOP_ADD,
		NONE,
		NONE
	};
	bool success= true;

	match_assert(THIS_FILE, 2331, framebuffer_blend_function>=0 && framebuffer_blend_function<NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS);
	match_assert(THIS_FILE, 2332, srcblend_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS]==NONE);
	match_assert(THIS_FILE, 2333, destblend_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS]==NONE);
	match_assert(THIS_FILE, 2334, blendop_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS]==NONE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, framebuffer_blend_function != _shader_framebuffer_blend_function_none);
	if (framebuffer_blend_function != _shader_framebuffer_blend_function_none)
	{
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, srcblend_table[framebuffer_blend_function]);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, destblend_table[framebuffer_blend_function]);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, blendop_table[framebuffer_blend_function]);
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_framebuffer_blend_function failed");
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture_bitmap_data failed");
	}
}

void rasterizer_get_texture_resolution(long stage_index, long *resolution_x, long *resolution_y)
{
	match_assert(THIS_FILE, 2362, stage_index>=0 && stage_index<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
	match_assert(THIS_FILE, 2363, resolution_x);
	match_assert(THIS_FILE, 2364, resolution_y);
	*resolution_x= rasterizer_globals.texture_widths[stage_index];
	*resolution_y= rasterizer_globals.texture_heights[stage_index];
}

void rasterizer_set_texture_resolution(long stage_index, long resolution_x, long resolution_y)
{
	match_assert(THIS_FILE, 2377, stage_index>=0 && stage_index<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
	rasterizer_globals.texture_widths[stage_index]= resolution_x;
	rasterizer_globals.texture_heights[stage_index]= resolution_y;
}

bool rasterizer_set_texture_bitmap_data(short stage, bitmap_data const *bitmap, real lod_bias)
{
	bool success= true;

	match_assert(THIS_FILE, 2392, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
	if (bitmap)
	{
		void *hardware_format= texture_cache_bitmap_load((bitmap_data *)bitmap, lod_bias);

		rasterizer_submit_texture(stage, (D3DBaseTexture *)hardware_format);
		rasterizer_set_texture_resolution(stage, bitmap->width, bitmap->height);
	}
	else
	{
		match_vwarn(THIS_FILE, 2404, false, "### YOU GOT FUCKED in rasterizer_set_texture_bitmap_data");
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}

	return success;
}

bool rasterizer_set_texture_direct(short stage, long bitmap_group_index, short bitmap_index, real lod_bias)
{
	bool success= true;
	bool texture_found= false;

	match_assert(THIS_FILE, 2420, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
	if (bitmap_group_index == NONE)
	{
		bitmap_index= 0;
		bitmap_group_index= global_rasterizer_data->default_textures[_bitmap_type_2d].index;
	}
	if (bitmap_group_index != NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

		_mm_prefetch((char const *)&((bitmap_data *)group->bitmaps.address)[bitmap_index], _MM_HINT_T0);
		_mm_prefetch((char const *)rasterizer_globals.texture_widths, _MM_HINT_T0);
		if (bitmap_index < 0 || bitmap_index >= group->bitmaps.count)
		{
			bitmap_index= 0;
			bitmap_group_index= global_rasterizer_data->default_textures[_bitmap_type_2d].index;
			group= bitmap_group_get(bitmap_group_index);
		}
		if (group && group->bitmaps.count > 0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(bitmap_group_index, bitmap_index);

			if (bitmap)
			{
				void *hardware_format= texture_cache_bitmap_load(bitmap, lod_bias);

				rasterizer_submit_texture(stage, (D3DBaseTexture *)hardware_format);
				match_assert(THIS_FILE, 2454, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
				rasterizer_globals.texture_widths[stage]= bitmap->width;
				rasterizer_globals.texture_heights[stage]= bitmap->height;
				texture_found= true;
			}
		}
	}
	if (!texture_found)
	{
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

	match_assert(THIS_FILE, 2492, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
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
		match_vwarn(THIS_FILE, 2524, false, "### YOU GOT FUCKED in rasterizer_set_texture_direct_non_blocking");
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture_direct failed");
	}

	return would_block;
}

void rasterizer_set_texture(short stage, e_bitmap_type type, e_bitmap_usage usage, long bitmap_group_index, short bitmap_index, real lod_bias)
{
	bool success= true;
	bool texture_found= false;

	match_assert(THIS_FILE, 2547, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
	match_assert(THIS_FILE, 2548, type>=0 && type<k_bitmap_type_count);
	match_assert(THIS_FILE, 2549, usage>=0 && usage<k_bitmap_usage_count);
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
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(default_bitmap_group_index, (short)usage);

			if (bitmap)
			{
				rasterizer_set_texture_bitmap_data(stage, bitmap, lod_bias);
				texture_found= true;
			}
		}
		if (!texture_found)
		{
			match_vwarn(THIS_FILE, 2600, false, "### YOU GOT FUCKED in rasterizer_set_texture");
			error(_error_silent, "### ERROR default texture not found (stage=%d, type=%d, usage=%d)", stage, type, usage);
		}
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture failed");
	}
}

bool rasterizer_set_texture_non_blocking(short stage, e_bitmap_type type, e_bitmap_usage usage, long bitmap_group_index, short bitmap_index)
{
	bool success= true;
	bool texture_found= false;
	bool would_block= false;

	match_assert(THIS_FILE, 2625, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
	match_assert(THIS_FILE, 2626, type>=0 && type<k_bitmap_type_count);
	match_assert(THIS_FILE, 2627, usage>=0 && usage<k_bitmap_usage_count);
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
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(default_bitmap_group_index, (short)usage);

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
			match_vwarn(THIS_FILE, 2693, false, "### YOU GOT FUCKED in rasterizer_set_texture_non_blocking");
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

	RASTERIZER_XBOX_CALL(2713, IDirect3DDevice8_GetBackBuffer(global_d3d_device, 0, D3DBACKBUFFER_TYPE_MONO, &global_d3d_surface_render_primary[0]));
	RASTERIZER_XBOX_CALL(2714, IDirect3DDevice8_GetBackBuffer(global_d3d_device, -1, D3DBACKBUFFER_TYPE_MONO, &global_d3d_surface_render_primary[1]));
	RASTERIZER_XBOX_CALL(2715, IDirect3DDevice8_GetDepthStencilSurface(global_d3d_device, &global_d3d_surface_render_primary_z));
	if (!global_d3d_surface_render_primary[0] || !global_d3d_surface_render_primary[1] || !global_d3d_surface_render_primary_z)
	{
		success= false;
	}
	if (success)
	{
		global_d3d_texture_render_primary[0]= (IDirect3DTexture8 *)debug_malloc(sizeof(IDirect3DTexture8), 0, THIS_FILE, 2728, "render primary", "back", "");
		global_d3d_texture_render_primary[1]= (IDirect3DTexture8 *)debug_malloc(sizeof(IDirect3DTexture8), 0, THIS_FILE, 2729, "render primary", "front", "");
		SYSTEM_DEBUG_MEMORY("after malloc() global_d3d_texture_render_...", 2731);
		if (global_d3d_texture_render_primary[0] && global_d3d_texture_render_primary[1])
		{
			for (short index= 0; index < 2; index++)
			{
				IDirect3DTexture8 *d3d_texture= global_d3d_texture_render_primary[index];
				DWORD reference_count= 1;

				match_assert(THIS_FILE, 2742, global_d3d_surface_render_primary[index]);
				d3d_texture->Common= reference_count | D3DCOMMON_TYPE_TEXTURE;
				d3d_texture->Data= global_d3d_surface_render_primary[index]->Data;
				d3d_texture->Lock= 0;
				d3d_texture->Size= 0x271DF27F;
				d3d_texture->Format= 0x00011229;
			}
		}
		else
		{
			success= false;
		}
	}
	global_d3d_surface_as_target= (IDirect3DSurface8 *)debug_malloc(sizeof(IDirect3DSurface8), 0, THIS_FILE, 2771, "d3d surface as target", "", "");
	if (global_d3d_surface_as_target)
	{
		*global_d3d_surface_as_target= *global_d3d_surface_render_primary[0];
		global_d3d_surface_as_target->Data= global_d3d_surface_render_primary_z->Data;
	}
	else
	{
		success= false;
	}
	global_d3d_texture_z_as_color_target= (IDirect3DTexture8 *)debug_malloc(sizeof(IDirect3DTexture8), 0, THIS_FILE, 2784, "d3d texture as target", "", "");
	SYSTEM_DEBUG_MEMORY("after malloc() global_d3d_texture_z_as_target", 2786);
	if (global_d3d_texture_z_as_color_target)
	{
		IDirect3DTexture8 *d3d_texture= global_d3d_texture_z_as_color_target;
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
	global_d3d_texture_z_as_target= (IDirect3DTexture8 *)debug_malloc(sizeof(IDirect3DTexture8), 0, THIS_FILE, 2816, "d3d texture as target", "", "");
	SYSTEM_DEBUG_MEMORY("after malloc() global_d3d_texture_z_as_target", 2818);
	if (global_d3d_texture_z_as_target)
	{
		IDirect3DTexture8 *d3d_texture= global_d3d_texture_z_as_target;
		DWORD reference_count= 1;

		d3d_texture->Common= reference_count | D3DCOMMON_TYPE_TEXTURE;
		d3d_texture->Data= global_d3d_surface_render_primary_z->Data;
		d3d_texture->Lock= 0;
		d3d_texture->Size= 0x271DF27F;
		d3d_texture->Format= 0x00013F29;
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

	if (rasterizer_allocate_texture(k_sun_glow_target_size, k_sun_glow_target_size, 0, _rasterizer_texture_usage_render_target, _bitmap_format_a8r8g8b8, false, (void **)&global_sun_glow_targets.primary_texture))
	{
	}
	RASTERIZER_XBOX_CALL_NAMED(3112, "GetSurfaceLevel", global_sun_glow_targets.primary_texture->GetSurfaceLevel(0, &global_sun_glow_targets.primary_surface));
	rasterizer_allocate_texture(k_sun_glow_target_size, k_sun_glow_target_size, 0, _rasterizer_texture_usage_render_target, _bitmap_format_a8r8g8b8, false, (void **)&global_sun_glow_targets.secondary_texture);
	RASTERIZER_XBOX_CALL_NAMED(3124, "GetSurfaceLevel", global_sun_glow_targets.secondary_texture->GetSurfaceLevel(0, &global_sun_glow_targets.secondary_surface));
	if (!global_sun_glow_targets.primary_texture || !global_sun_glow_targets.primary_surface || !global_sun_glow_targets.secondary_texture || !global_sun_glow_targets.secondary_surface)
	{
		success= false;
	}
	SYSTEM_DEBUG_MEMORY("after allocating sun-glow render targets", 3134);
	global_d3d_surface_null.Data= 0;
	global_d3d_surface_null.Lock= 0;
	global_d3d_surface_null.Common= 1 | D3DCOMMON_TYPE_SURFACE;
	global_d3d_surface_null.Format= 0x00011229;
	global_d3d_surface_null.Size= 0x1F1FF1FF;
	global_d3d_surface_null.Parent= NULL;
	global_d3d_surface_null_target= &global_d3d_surface_null;
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_secondary_targets_initialize() failed to create offscreen surface(s)");
	}

	return success;
}

static void rasterizer_primary_targets_dispose(void)
{
	if (global_d3d_surface_render_primary[0])
	{
		IDirect3DSurface8_Release(global_d3d_surface_render_primary[0]);
		global_d3d_surface_render_primary[0]= NULL;
	}
	if (global_d3d_surface_render_primary[1])
	{
		IDirect3DSurface8_Release(global_d3d_surface_render_primary[1]);
		global_d3d_surface_render_primary[1]= NULL;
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
			match_free(THIS_FILE, 3239, global_d3d_texture_render_primary[index]);
			global_d3d_texture_render_primary[index]= NULL;
		}
	}
	if (global_d3d_texture_z_as_color_target)
	{
		match_free(THIS_FILE, 3248, global_d3d_texture_z_as_color_target);
		global_d3d_texture_z_as_color_target= NULL;
	}
	if (global_d3d_texture_z_as_target)
	{
		match_free(THIS_FILE, 3253, global_d3d_texture_z_as_target);
		global_d3d_texture_z_as_target= NULL;
	}
	if (global_d3d_surface_as_target)
	{
		match_free(THIS_FILE, 3259, global_d3d_surface_as_target);
		global_d3d_surface_as_target= NULL;
	}
}

static void rasterizer_secondary_targets_dispose(void)
{
	if (global_sun_glow_targets.primary_surface)
	{
		IDirect3DSurface8_Release(global_sun_glow_targets.primary_surface);
		global_sun_glow_targets.primary_surface= NULL;
	}
	if (global_sun_glow_targets.secondary_surface)
	{
		IDirect3DSurface8_Release(global_sun_glow_targets.secondary_surface);
		global_sun_glow_targets.secondary_surface= NULL;
	}
	if (global_sun_glow_targets.primary_texture)
	{
		rasterizer_deallocate_texture(global_sun_glow_targets.primary_texture);
		global_sun_glow_targets.primary_texture= NULL;
	}
	if (global_sun_glow_targets.secondary_texture)
	{
		rasterizer_deallocate_texture(global_sun_glow_targets.secondary_texture);
		global_sun_glow_targets.secondary_texture= NULL;
	}
}

void *rasterizer_get_target(short rasterizer_target, short mipmap_index)
{
	IDirect3DSurface8 *surface= NULL;

	switch (rasterizer_target)
	{
	case _rasterizer_target_render_primary:
		match_assert(THIS_FILE, 3297, mipmap_index==0);
		surface= global_d3d_surface_render_primary[0];
		break;
	case _rasterizer_target_display:
		match_assert(THIS_FILE, 3301, mipmap_index==0);
		surface= global_d3d_surface_render_primary[1];
		break;
	case _rasterizer_target_sun_glow_primary:
	case _rasterizer_target_motion_sensor:
		match_assert(THIS_FILE, 3320, mipmap_index==0);
		surface= global_sun_glow_targets.primary_surface;
		break;
	case _rasterizer_target_sun_glow_secondary:
		match_assert(THIS_FILE, 3324, mipmap_index==0);
		surface= global_sun_glow_targets.secondary_surface;
		break;
	case _rasterizer_target_dynamic_environment_map_face0:
		match_assert(THIS_FILE, 3334, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[0];
		break;
	case _rasterizer_target_dynamic_environment_map_face1:
		match_assert(THIS_FILE, 3338, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[1];
		break;
	case _rasterizer_target_dynamic_environment_map_face2:
		match_assert(THIS_FILE, 3342, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[2];
		break;
	case _rasterizer_target_dynamic_environment_map_face3:
		match_assert(THIS_FILE, 3346, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[3];
		break;
	case _rasterizer_target_dynamic_environment_map_face4:
		match_assert(THIS_FILE, 3350, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[4];
		break;
	case _rasterizer_target_dynamic_environment_map_face5:
		match_assert(THIS_FILE, 3354, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[5];
		break;
	default:
		match_unreachable(THIS_FILE, 3358);
		break;
	}

	return surface;
}

void rasterizer_clear(long clear_flags, unsigned long color_clear, real depth_clear, byte stencil_clear)
{
	bool success= true;
	DWORD flags= 0;

	flags|= TEST_BIT(clear_flags, _rasterizer_clear_target_bit) ? D3DCLEAR_TARGET : 0;
	flags|= TEST_BIT(clear_flags, _rasterizer_clear_target_red_bit) ? D3DCLEAR_TARGET_R : 0;
	flags|= TEST_BIT(clear_flags, _rasterizer_clear_target_green_bit) ? D3DCLEAR_TARGET_G : 0;
	flags|= TEST_BIT(clear_flags, _rasterizer_clear_target_blue_bit) ? D3DCLEAR_TARGET_B : 0;
	flags|= TEST_BIT(clear_flags, _rasterizer_clear_target_alpha_bit) ? D3DCLEAR_TARGET_A : 0;
	flags|= TEST_BIT(clear_flags, _rasterizer_clear_z_bit) ? D3DCLEAR_ZBUFFER : 0;
	if (flags|= TEST_BIT(clear_flags, _rasterizer_clear_stencil_bit) ? D3DCLEAR_STENCIL : 0)
	{
		if (global_window_parameters.is_texture_camera && global_rasterizer_state.rasterizer_target == _rasterizer_target_render_primary)
		{
			rasterizer_clear_primary_target_all_the_way_to_black();
		}
		RASTERIZER_XBOX_CALL(3421, IDirect3DDevice8_Clear(global_d3d_device, 0, NULL, flags, color_clear, depth_clear, stencil_clear));
	}
}

static void rasterizer_clear_primary_target_all_the_way_to_black(void)
{
	bool success= true;
	D3DVIEWPORT8 d3d_viewport= { 0, 0, RASTERIZER_TARGET_WIDTH, RASTERIZER_TARGET_HEIGHT, 0.0f, 1.0f };
	D3DVIEWPORT8 d3d_viewport_saved;

	RASTERIZER_XBOX_CALL(3378, IDirect3DDevice8_GetViewport(global_d3d_device, &d3d_viewport_saved));
	RASTERIZER_XBOX_CALL(3379, IDirect3DDevice8_SetViewport(global_d3d_device, &d3d_viewport));
	RASTERIZER_XBOX_CALL(3385, IDirect3DDevice8_Clear(global_d3d_device, 0, NULL, D3DCLEAR_TARGET, 0, 0.0f, 0));
	RASTERIZER_XBOX_CALL(3386, IDirect3DDevice8_SetViewport(global_d3d_device, &d3d_viewport_saved));
}

void rasterizer_set_target(short rasterizer_target, short mipmap_index, bool use_z)
{
	bool success= true;
	D3DSurface *d3d_surface= NULL;
	D3DSurface const *d3d_surface_z= NULL;
	bool primary= false;

	switch (rasterizer_target)
	{
	case _rasterizer_target_render_primary:
		match_assert(THIS_FILE, 3439, mipmap_index==0);
		d3d_surface= global_d3d_surface_render_primary[0];
		d3d_surface_z= global_d3d_surface_render_primary_z;
		match_assert(THIS_FILE, 3442, d3d_surface);
		primary= true;
		break;
	case _rasterizer_target_display:
		match_assert(THIS_FILE, 3446, mipmap_index==0);
		d3d_surface= global_d3d_surface_render_primary[1];
		match_assert(THIS_FILE, 3448, d3d_surface);
		primary= true;
		break;
	case _rasterizer_target_sun_glow_primary:
	case _rasterizer_target_motion_sensor:
		match_assert(THIS_FILE, 3462, mipmap_index==0);
		d3d_surface= global_sun_glow_targets.primary_surface;
		match_assert(THIS_FILE, 3464, d3d_surface);
		break;
	case _rasterizer_target_sun_glow_secondary:
		match_assert(THIS_FILE, 3467, mipmap_index==0);
		d3d_surface= global_sun_glow_targets.secondary_surface;
		match_assert(THIS_FILE, 3469, d3d_surface);
		break;
	case _rasterizer_target_z:
		match_assert(THIS_FILE, 3479, mipmap_index==0);
		d3d_surface= global_d3d_surface_as_target;
		d3d_surface_z= global_d3d_surface_render_primary_z;
		match_assert(THIS_FILE, 3482, d3d_surface);
		primary= true;
		break;
	case _rasterizer_target_texture_accumulate:
		match_assert(THIS_FILE, 3496, mipmap_index==0);
		d3d_surface= (D3DSurface *)rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= global_d3d_surface_render_primary_z;
		match_assert(THIS_FILE, 3501, d3d_surface);
		break;
	case _rasterizer_target_render_secondary:
		match_assert(THIS_FILE, 3505, mipmap_index==0);
		d3d_surface= (D3DSurface *)rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= global_d3d_surface_render_primary_z;
		match_assert(THIS_FILE, 3508, d3d_surface);
		break;
	case _rasterizer_target_shadow_buffer:
		match_assert(THIS_FILE, 3513, mipmap_index==0);
		d3d_surface= global_d3d_surface_null_target;
		d3d_surface_z= rasterizer_target_get_d3d_surface(rasterizer_target);
		global_d3d_surface_null_target->Size= d3d_surface_z->Size;
		global_d3d_surface_null_target->Data= rasterizer_target_get_d3d_surface(_rasterizer_target_shadow_buffer)->Data;
		break;
	case _rasterizer_target_shadow_primary:
	case _rasterizer_target_shadow_secondary:
	case _rasterizer_target_shadow_tertiary:
	case _rasterizer_target_convolution0:
	case _rasterizer_target_convolution1:
	case _rasterizer_target_convolution2:
		match_assert(THIS_FILE, 3528, mipmap_index==0);
		d3d_surface= (D3DSurface *)rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= NULL;
		break;
	case _rasterizer_target_auxiliary1:
		d3d_surface= (D3DSurface *)rasterizer_target_get_d3d_surface_mipmap(rasterizer_target, mipmap_index);
		d3d_surface_z= NULL;
		match_assert(THIS_FILE, 3539, d3d_surface);
		break;
	case _rasterizer_target_active_camo:
		match_assert(THIS_FILE, 3542, mipmap_index==0);
		d3d_surface= (D3DSurface *)rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= NULL;
		match_assert(THIS_FILE, 3547, d3d_surface);
		break;
	case _rasterizer_target_texture_camera:
		match_assert(THIS_FILE, 3550, mipmap_index==0);
		d3d_surface= (D3DSurface *)rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= NULL;
		match_assert(THIS_FILE, 3555, d3d_surface);
		break;
	case _rasterizer_target_particle_distortion:
		match_assert(THIS_FILE, 3558, mipmap_index==0);
		match_assert(THIS_FILE, 3559, 0);
		d3d_surface_z= NULL;
		match_assert(THIS_FILE, 3564, d3d_surface);
		break;
	case _rasterizer_target_depth_of_field_primary:
	case _rasterizer_target_depth_of_field_secondary:
	case _rasterizer_target_bloom_primary:
	case _rasterizer_target_bloom_secondary:
	case _rasterizer_target_autoexposure_gamma_lut:
		match_assert(THIS_FILE, 3573, mipmap_index==0);
		d3d_surface= (D3DSurface *)rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= global_d3d_surface_render_primary_z;
		match_assert(THIS_FILE, 3576, d3d_surface);
		break;
	case _rasterizer_target_dynamic_gamma:
		match_vassert(THIS_FILE, 3580, false, "_rasterizer_target_dynamic_gamma is no longer available");
		break;
	case _rasterizer_target_dynamic_environment_map_face0:
		match_assert(THIS_FILE, 3598, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[0];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face1:
		match_assert(THIS_FILE, 3603, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[1];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face2:
		match_assert(THIS_FILE, 3608, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[2];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face3:
		match_assert(THIS_FILE, 3613, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[3];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face4:
		match_assert(THIS_FILE, 3618, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[4];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face5:
		match_assert(THIS_FILE, 3623, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[5];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_water_refraction:
		match_assert(THIS_FILE, 3628, mipmap_index==0);
		d3d_surface= (D3DSurface *)rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= NULL;
		break;
	case _rasterizer_target_water_reflection:
		match_assert(THIS_FILE, 3633, mipmap_index==0);
		d3d_surface= (D3DSurface *)rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= NULL;
		break;
	default:
		match_unreachable(THIS_FILE, 3639);
		break;
	}
	rasterizer_submit_render_target(d3d_surface, use_z ? d3d_surface_z : NULL, primary);
	if (true)
	{
		D3DVIEWPORT8 d3d_viewport;

		if (global_window_parameters.rasterizer_target == _rasterizer_target_dynamic_environment_map)
		{
			d3d_viewport.X= 0;
			d3d_viewport.Y= 0;
			d3d_viewport.Width= 128;
			d3d_viewport.Height= 128;
			d3d_viewport.MinZ= 0.0f;
			d3d_viewport.MaxZ= 1.0f;
		}
		else if (rasterizer_target == _rasterizer_target_render_primary || rasterizer_target == _rasterizer_target_dynamic_environment_map || rasterizer_target == _rasterizer_target_texture_accumulate || rasterizer_target == _rasterizer_target_render_secondary || rasterizer_target == render_texture_camera_get_target())
		{
			if (rasterizer_target == render_texture_camera_get_target() && global_window_parameters.is_texture_camera)
			{
				d3d_viewport.X= 0;
				d3d_viewport.Y= 0;
				d3d_viewport.Width= RASTERIZER_TARGET_WIDTH;
				d3d_viewport.Height= RASTERIZER_TARGET_HEIGHT;
				d3d_viewport.MinZ= 0.0f;
				d3d_viewport.MaxZ= 1.0f;
			}
			else
			{
				real viewport_scale= global_window_parameters.is_texture_camera && !g_render_texture_camera_view ? PIN(g_render_texture_camera_scale, 0.0625f, 1.0f) : stencilshadow_control.viewport_scale;

				d3d_viewport.X= (DWORD)(global_window_parameters.camera.viewport_bounds.x0 * viewport_scale);
				d3d_viewport.Y= (DWORD)(global_window_parameters.camera.viewport_bounds.y0 * viewport_scale);
				d3d_viewport.Width= (DWORD)((global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0) * viewport_scale);
				d3d_viewport.Height= (DWORD)((global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0) * viewport_scale);
				d3d_viewport.MinZ= 0.0f;
				d3d_viewport.MaxZ= 1.0f;
			}
		}
		else
		{
			D3DSURFACE_DESC d3d_surface_desc;

			RASTERIZER_XBOX_CALL(3697, IDirect3DSurface8_GetDesc(d3d_surface, &d3d_surface_desc));
			d3d_viewport.X= 0;
			d3d_viewport.Y= 0;
			d3d_viewport.Width= d3d_surface_desc.Width;
			d3d_viewport.Height= d3d_surface_desc.Height;
			d3d_viewport.MinZ= 0.0f;
			d3d_viewport.MaxZ= 1.0f;
		}
		RASTERIZER_XBOX_CALL(3707, IDirect3DDevice8_SetViewport(global_d3d_device, &d3d_viewport));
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
	long resolution_x= 0;
	long resolution_y= 0;

	match_assert(THIS_FILE, 3728, stage>=0 && stage<4);
	rasterizer_target_get_resolution(rasterizer_target, &resolution_x, &resolution_y);
	rasterizer_set_texture_resolution(stage, resolution_x, resolution_y);
	switch (rasterizer_target)
	{
	case _rasterizer_target_render_primary:
		match_assert(THIS_FILE, 3747, max_mipmap==0);
		d3d_texture= global_d3d_texture_render_primary[(rasterizer_globals.frame_index - 1) % 2];
		break;
	case _rasterizer_target_display:
		match_assert(THIS_FILE, 3752, max_mipmap==0);
		d3d_texture= global_d3d_texture_render_primary[rasterizer_globals.frame_index % 2];
		break;
	case _rasterizer_target_sun_glow_primary:
	case _rasterizer_target_motion_sensor:
		match_assert(THIS_FILE, 3763, max_mipmap==0);
		d3d_texture= global_sun_glow_targets.primary_texture;
		break;
	case _rasterizer_target_sun_glow_secondary:
		match_assert(THIS_FILE, 3767, max_mipmap==0);
		d3d_texture= global_sun_glow_targets.secondary_texture;
		break;
	case _rasterizer_target_z:
		match_assert(THIS_FILE, 3777, max_mipmap==0);
		d3d_texture= global_d3d_texture_z_as_color_target;
		break;
	case _rasterizer_target_z_texture:
		match_assert(THIS_FILE, 3781, max_mipmap==0);
		d3d_texture= global_d3d_texture_z_as_target;
		break;
	case _rasterizer_target_texture_accumulate:
		match_assert(THIS_FILE, 3791, max_mipmap==0);
		d3d_texture= (D3DBaseTexture *)rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_render_secondary:
		match_assert(THIS_FILE, 3796, max_mipmap==0);
		d3d_texture= (D3DBaseTexture *)rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_active_camo:
		match_assert(THIS_FILE, 3800, max_mipmap==0);
		d3d_texture= (D3DBaseTexture *)rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_particle_distortion:
		match_assert(THIS_FILE, 3805, max_mipmap==0);
		d3d_texture= global_d3d_texture_render_primary[(rasterizer_globals.frame_index - 1) % 2];
		break;
	case _rasterizer_target_auxiliary1:
		match_assert(THIS_FILE, 3810, max_mipmap==0);
		d3d_texture= (D3DBaseTexture *)rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_texture_camera:
		match_assert(THIS_FILE, 3815, max_mipmap==0);
		d3d_texture= (D3DBaseTexture *)rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_depth_of_field_primary:
	case _rasterizer_target_depth_of_field_secondary:
	case _rasterizer_target_bloom_primary:
	case _rasterizer_target_bloom_secondary:
	case _rasterizer_target_autoexposure_gamma_lut:
		match_assert(THIS_FILE, 3824, max_mipmap==0);
		d3d_texture= (D3DBaseTexture *)rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_dynamic_gamma:
		match_vassert(THIS_FILE, 3829, false, "rasterizer_target_dynamic_gamma is no longer available");
		break;
	case _rasterizer_target_dynamic_environment_map_face0:
	case _rasterizer_target_dynamic_environment_map_face1:
	case _rasterizer_target_dynamic_environment_map_face2:
	case _rasterizer_target_dynamic_environment_map_face3:
	case _rasterizer_target_dynamic_environment_map_face4:
	case _rasterizer_target_dynamic_environment_map_face5:
		d3d_texture= global_d3d_texture_dynamic_cubemap;
		break;
	case _rasterizer_target_shadow_buffer:
	case _rasterizer_target_shadow_primary:
	case _rasterizer_target_shadow_secondary:
	case _rasterizer_target_shadow_tertiary:
	case _rasterizer_target_water_reflection:
	case _rasterizer_target_water_refraction:
	case _rasterizer_target_convolution0:
	case _rasterizer_target_convolution1:
	case _rasterizer_target_convolution2:
		match_assert(THIS_FILE, 3858, max_mipmap==0);
		d3d_texture= (D3DBaseTexture *)rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	default:
		match_unreachable(THIS_FILE, 3862);
		break;
	}
	match_assert(THIS_FILE, 3865, d3d_texture);
	rasterizer_submit_texture(stage, d3d_texture);
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_target_as_texture failed");
	}
}

void rasterizer_set_vertex_shader(short vertex_shader_index)
{
	error(_error_silent, "### ERROR rasterizer_set_vertex_shader failed");
}

void rasterizer_set_pixel_shader(struct pixel_shader const *pixel_shader)
{
	bool success= true;

	match_assert(THIS_FILE, 3902, pixel_shader);
	match_assert(THIS_FILE, 3903, sizeof(struct pixel_shader)==sizeof(D3DPIXELSHADERDEF));
	RASTERIZER_XBOX_CALL(3905, IDirect3DDevice8_SetPixelShaderProgram(global_d3d_device, (D3DPIXELSHADERDEF*)pixel_shader));
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_pixel_shader failed");
	}
}

void rasterizer_set_rigid_node_matrix(s_model_skinning_matrix const *matrix)
{
	rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, matrix, 3);
	current_model_skinning_region_index= 0;
}

void rasterizer_set_model_skinning(long region_index)
{
	long count= 0;

	if (region_index != NONE)
	{
		s_model_skinning_matrix const *matrices= model_skinning_get_region_matrices(global_rasterizer_state.model_skinning, region_index, &count);

		match_assert(THIS_FILE, 3947, count>0 && count<=MAXIMUM_NODES_PER_RENDER_MODEL_SECTION);
		rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, matrices, count * 3);
		rasterizer_globals.particle_constants_dirty= true;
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

void rasterizer_set_model_skinning_new(long model_skinning_memory_index, long region_index)
{
	long count= 0;

	if (region_index != NONE)
	{
		s_model_skinning_matrix const *matrices= model_skinning_get_region_matrices((s_model_skinning const *)rasterizer_memory_get(model_skinning_memory_index), region_index, &count);

		match_assert(THIS_FILE, 3985, count>0 && count<=MAXIMUM_NODES_PER_RENDER_MODEL_SECTION);
		rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, matrices, count * 3);
		rasterizer_globals.particle_constants_dirty= true;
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

void rasterizer_set_frustum_z(real z_near, real z_far)
{
	bool success= true;

	match_assert(THIS_FILE, 4036, global_d3d_device);
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_frustum_z failed");
	}
}

void rasterizer_set_stencil_mode(short stencil_mode)
{
	bool success= true;

	match_assert(THIS_FILE, 4060, global_d3d_device);
	if (!rasterizer_debug_options.stencil_mask)
	{
		stencil_mode= _rasterizer_stencil_mode_none;
	}
	switch (stencil_mode)
	{
	case _rasterizer_stencil_mode_none:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		break;
	case _rasterizer_stencil_mode_world:
	case _rasterizer_stencil_mode_sky:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, stencil_mode == _rasterizer_stencil_mode_world ? 0 : 0xFF);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 0xFF);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0xFF);
		break;
	case _rasterizer_stencil_mode_reject:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, 0);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 1);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0);
		break;
	case _rasterizer_stencil_mode_reject_invert:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_NOTEQUAL);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, 0);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 1);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0);
		break;
	case _rasterizer_stencil_mode_write_alpha_tested_decal:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, 2);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 1);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 2);
		break;
	case _rasterizer_stencil_mode_reject_alpha_tested_decal:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, 0);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 3);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0);
		break;
	default:
		match_vassert(THIS_FILE, 4128, false, "### ERROR unsupported stencil mode");
		break;
	}
	current_stencil_mode= stencil_mode;
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_stencil_mode failed");
	}
}

void rasterizer_set_stipple_mode(short stipple_mode)
{
	bool success= true;

	match_assert(THIS_FILE, 4147, global_d3d_device);
	switch (stipple_mode)
	{
	case _rasterizer_stipple_mode_disabled:
		rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_SAMPLEALPHA, 0);
		break;
	case _rasterizer_stipple_mode_enabled:
		rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SAMPLEALPHA, 0);
		break;
	case _rasterizer_stipple_mode_multisample:
		rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_SAMPLEALPHA, D3DSAMPLEALPHA_TOCOVERAGE | D3DSAMPLEALPHA_TOONE);
		break;
	default:
		match_vassert(THIS_FILE, 4167, false, "### ERROR unsupported stipple mode");
		break;
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_stipple_mode failed");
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

		match_assert(THIS_FILE, 4193, distance!=0.0f);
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

void rasterizer_set_texture_stage_usage(long stage, long usage)
{
	rasterizer_submit_texture_stage_state(stage, D3DTSS_MAXANISOTROPY, 0);
	rasterizer_submit_texture_stage_state(stage, D3DTSS_MIPMAPLODBIAS, 0);
	rasterizer_submit_texture_stage_state(stage, D3DTSS_MAXMIPLEVEL, 0);
	rasterizer_submit_texture_stage_state(stage, D3DTSS_COLORSIGN, 0);
	rasterizer_submit_texture_stage_state(stage, D3DTSS_ALPHAKILL, 0);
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
		match_unreachable(THIS_FILE, 4318);
		break;
	}
}

bool rasterizer_surface_lock(void const *surface, long *width, long *height, long *pitch, void **data)
{
	IDirect3DSurface8 *d3d_surface= (IDirect3DSurface8 *)surface;
	bool success= true;
	bool locked= false;

	match_assert(THIS_FILE, 4335, width);
	match_assert(THIS_FILE, 4336, height);
	match_assert(THIS_FILE, 4337, pitch);
	match_assert(THIS_FILE, 4338, data);
	if (d3d_surface)
	{
		if (rasterizer_globals.gpu_crashed)
		{
			D3DSurface const *surface_header= d3d_surface;

			*width= (surface_header->Size & D3DSIZE_WIDTH_MASK) + 1;
			*height= ((surface_header->Size & D3DSIZE_HEIGHT_MASK) >> D3DSIZE_HEIGHT_SHIFT) + 1;
			*pitch= (((surface_header->Size & D3DSIZE_PITCH_MASK) >> D3DSIZE_PITCH_SHIFT) + 1) * D3DTEXTURE_PITCH_ALIGNMENT;
			*data= (void *)(surface_header->Data | 0xF0000000);
			locked= true;
		}
		else
		{
			D3DSURFACE_DESC d3d_surfacedesc;

			RASTERIZER_XBOX_CALL(4360, IDirect3DSurface8_GetDesc(d3d_surface, &d3d_surfacedesc));
			if (success && d3d_surfacedesc.Size == d3d_surfacedesc.Width * d3d_surfacedesc.Height * 4)
			{
				D3DLOCKED_RECT d3d_locked_rect;

				RASTERIZER_XBOX_CALL(4367, IDirect3DSurface8_LockRect(d3d_surface, &d3d_locked_rect, NULL, D3DLOCK_TILED));
				if (success && d3d_locked_rect.pBits)
				{
					*width= d3d_surfacedesc.Width;
					*height= d3d_surfacedesc.Height;
					*pitch= d3d_locked_rect.Pitch;
					*data= d3d_locked_rect.pBits;
					locked= true;
				}
			}
		}
	}

	return locked;
}

void rasterizer_surface_clear(void const *surface, unsigned long color)
{
	long width;
	long height;
	long pitch;
	void *data;

	if (rasterizer_surface_lock(surface, &width, &height, &pitch, &data))
	{
		for (long row= height - 1; row >= 0; row--)
		{
			unsigned long *pixel= (unsigned long *)((byte *)data + pitch * row);
			long column= width;

			do
			{
				*pixel++= color;
			}
			while (--column);
		}
		rasterizer_surface_unlock(surface);
	}
}

void rasterizer_surface_set_pixel(void const *surface, long width, long height, long pitch, void *data, long x, long y, unsigned long color)
{
	if (surface && x >= 0 && x < width && y >= 0 && y < height)
	{
		unsigned long *pixel= &((unsigned long *)((byte *)data + pitch * y))[x];

		*pixel= color;
	}
}

void rasterizer_surface_unlock(void const *surface)
{
	bool success= true;

	if (!rasterizer_globals.gpu_crashed)
	{
		RASTERIZER_XBOX_CALL(4448, IDirect3DSurface8_UnlockRect((IDirect3DSurface8 *) surface));
	}
}

void rasterizer_dump_target_to_file(short rasterizer_target, char *file_name, rectangle2d *bounds)
{
	IDirect3DSurface8 *d3d_surface= NULL;

	switch (rasterizer_target)
	{
	case _rasterizer_target_render_primary:
		d3d_surface= global_d3d_surface_render_primary[0];
		break;
	case _rasterizer_target_display:
		d3d_surface= global_d3d_surface_render_primary[1];
		break;
	case _rasterizer_target_sun_glow_primary:
	case _rasterizer_target_motion_sensor:
		d3d_surface= global_sun_glow_targets.primary_surface;
		break;
	case _rasterizer_target_sun_glow_secondary:
		d3d_surface= global_sun_glow_targets.secondary_surface;
		break;
	case _rasterizer_target_z:
		d3d_surface= global_d3d_surface_as_target;
		match_assert(THIS_FILE, 4478, d3d_surface);
		break;
	}
	if (d3d_surface)
	{
		rasterizer_dump_surface_to_file(d3d_surface, file_name, bounds);
	}
}

void rasterizer_dump_surface_to_file(void const *surface, char *file_name, rectangle2d *bounds)
{
}

static bool rasterizer_dump_surface_to_bmp_file_safe(void *surface, char const *file_name)
{
	bool success= false;

	if (surface && file_name && rasterizer_globals.initialized && !rasterizer_globals.gpu_crashed)
	{
		success= SUCCEEDED(XGWriteSurfaceToFile((IDirect3DSurface8 *)surface, file_name));
	}

	return success;
}

bool rasterizer_allocate_texture(long width, long height, long mipmap_count, long usage, short format, bool linear, void **out_hardware_format)
{
	IDirect3DTexture8 *texture= NULL;
	bool success= true;

	match_assert(THIS_FILE, 4650, out_hardware_format);
	match_assert(THIS_FILE, 4651, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_TEXTURE_USAGES));
	RASTERIZER_XBOX_CREATE(4661, "CreateTexture", global_d3d_device->CreateTexture(width, height, mipmap_count + 1, texture_usage_flags[usage], (D3DFORMAT)rasterizer_bitmap_format_to_hardware_format(format, 0, linear), texture_usage_pools[usage], &texture));
	success= success && texture != NULL;
	*out_hardware_format= texture;

	return success;
}

bool rasterizer_allocate_cube_texture(long width, long mipmap_count, long usage, short format, void **out_hardware_format)
{
	IDirect3DCubeTexture8 *texture= NULL;
	bool success= true;

	match_assert(THIS_FILE, 4678, out_hardware_format);
	match_assert(THIS_FILE, 4679, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_TEXTURE_USAGES));
	RASTERIZER_XBOX_CREATE(4687, "CreateCubeTexture", global_d3d_device->CreateCubeTexture(width, mipmap_count + 1, texture_usage_flags[usage], (D3DFORMAT)rasterizer_bitmap_format_to_hardware_format(format, 0, false), texture_usage_pools[usage], &texture));
	success= success && texture != NULL;
	*out_hardware_format= texture;

	return success;
}

bool rasterizer_allocate_volume_texture(long width, long height, long depth, long mipmap_count, long usage, short format, void **out_hardware_format)
{
	IDirect3DVolumeTexture8 *texture= NULL;
	bool success= true;

	match_assert(THIS_FILE, 4706, out_hardware_format);
	match_assert(THIS_FILE, 4707, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_TEXTURE_USAGES));
	RASTERIZER_XBOX_CREATE(4717, "CreateVolumeTexture", global_d3d_device->CreateVolumeTexture(width, height, depth, mipmap_count + 1, texture_usage_flags[usage], (D3DFORMAT)rasterizer_bitmap_format_to_hardware_format(format, 0, false), texture_usage_pools[usage], &texture));
	success= success && texture != NULL;
	*out_hardware_format= texture;

	return success;
}

bool rasterizer_allocate_palette(long palette_type, void **out_hardware_format)
{
	IDirect3DPalette8 *palette= NULL;
	bool success= true;

	match_assert(THIS_FILE, 4731, out_hardware_format);
	match_assert(THIS_FILE, 4732, (palette_type >= 0) && (palette_type < NUMBER_OF_RASTERIZER_PALETTE_TYPES));
	RASTERIZER_XBOX_CREATE(4736, "CreatePalette", global_d3d_device->CreatePalette(palette_type_sizes[palette_type], &palette));
	success= success && palette != NULL;
	*out_hardware_format= palette;

	return success;
}

bool rasterizer_allocate_index_buffer(long index_count, long usage, void **out_hardware_format)
{
	IDirect3DIndexBuffer8 *index_buffer= NULL;
	bool success= true;
	long size= index_count * 2;

	match_assert(THIS_FILE, 4752, out_hardware_format);
	match_assert(THIS_FILE, 4753, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_BUFFER_USAGES));
	RASTERIZER_XBOX_CREATE(4760, "CreateIndexBuffer", global_d3d_device->CreateIndexBuffer(size, buffer_usage_flags[usage], D3DFMT_INDEX16, buffer_usage_pools[usage], &index_buffer));
	success= success && index_buffer != NULL;
	*out_hardware_format= index_buffer;

	return success;
}

bool rasterizer_allocate_vertex_buffer(long vertex_count, long vertex_size, long extra_size, long usage, void **out_hardware_format)
{
	IDirect3DVertexBuffer8 *d3d_vertex_buffer= NULL;
	bool success= true;
	long buffer_size= vertex_count * vertex_size + extra_size;

	match_assert(THIS_FILE, 4778, global_d3d_device);
	match_assert(THIS_FILE, 4779, out_hardware_format);
	match_assert(THIS_FILE, 4780, usage>=0 && usage<NUMBER_OF_RASTERIZER_BUFFER_USAGES);
	RASTERIZER_XBOX_CREATE(4788, "CreateVertexBuffer", global_d3d_device->CreateVertexBuffer(buffer_size, buffer_usage_flags[usage], 0, buffer_usage_pools[usage], &d3d_vertex_buffer));
	success= success && d3d_vertex_buffer != NULL;
	*out_hardware_format= d3d_vertex_buffer;

	return success;
}

void rasterizer_deallocate_texture(void *hardware_format)
{
	match_assert(THIS_FILE, 4800, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 4801);
	if (hardware_format)
	{
		IDirect3DBaseTexture8_Release((IDirect3DBaseTexture8 *)hardware_format);
		hardware_format= NULL;
	}
}

void rasterizer_deallocate_palette(void *hardware_format)
{
	match_assert(THIS_FILE, 4810, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 4811);
	if (hardware_format)
	{
		IDirect3DPalette8_Release((IDirect3DPalette8 *)hardware_format);
		hardware_format= NULL;
	}
}

void rasterizer_deallocate_index_buffer(void *hardware_format)
{
	match_assert(THIS_FILE, 4820, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 4821);
	if (hardware_format)
	{
		IDirect3DIndexBuffer8_Release((IDirect3DIndexBuffer8 *)hardware_format);
		hardware_format= NULL;
	}
}

void rasterizer_deallocate_vertex_buffer(void *hardware_format)
{
	match_assert(THIS_FILE, 4830, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 4831);
	if (hardware_format)
	{
		IDirect3DVertexBuffer8_Release((IDirect3DVertexBuffer8 *)hardware_format);
		hardware_format= NULL;
	}
}

long rasterizer_palette_type_get_data_size(long palette_type)
{
	match_assert(THIS_FILE, 4840, (palette_type >= 0) && (palette_type < NUMBER_OF_RASTERIZER_PALETTE_TYPES));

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

bool rasterizer_fence_is_pending(long fence)
{
	BOOL pending= global_d3d_device->IsFencePending(fence);

	return pending != 0;
}

void rasterizer_begin_visibility_test(void)
{
	match_vassert(THIS_FILE, 4870, false, "BAD PROGRAMMER!!");
}

void rasterizer_end_visibility_test(long visibility_test_index)
{
	match_vassert(THIS_FILE, 4879, false, "BAD PROGRAMMER!!");
}

long rasterizer_get_visibility_test_result(long visibility_test_index, bool wait, unsigned __int64 *result)
{
	long visibility_test_result;

	match_vassert(THIS_FILE, 4891, false, "BAD PROGRAMMER!!");
	visibility_test_result= NONE;

	return visibility_test_result;
}

void rasterizer_flush_palettes_for_bsp_load(void)
{
	global_e3_hack_palette_last_set_index= NONE;
}

void rasterizer_flush_palettes_for_new_bsp(void)
{
	for (long stage_index= 0; stage_index < RASTERIZER_MAXIMUM_TEXTURE_STAGES; stage_index++)
	{
		rasterizer_unset_hack_palette(stage_index);
	}
	global_e3_hack_palette_last_set_index= NONE;
	global_e3_hack_palette_allocation_count= 0;

	{
		long lightmap_index= HACK_get_the_current_lightmap_index();

		if (lightmap_index != NONE)
		{
			structure_lightmap const *lightmap= (structure_lightmap const *)tag_get(STRUCTURE_LIGHTMAP_TAG, lightmap_index);

			for (long group_index= 0; group_index < lightmap->groups.count; group_index++)
			{
				long palette_index;
				structure_lightmap_group const *group= TAG_BLOCK_GET_ELEMENT(&lightmap->groups, group_index, structure_lightmap_group const);

				for (palette_index= 0; palette_index < group->section_palettes.count; palette_index++)
				{
					long allocation_index= NONE;

					if (global_e3_hack_palette_allocation_count >= 0 && global_e3_hack_palette_allocation_count < k_rasterizer_e3_hack_palette_count)
					{
						D3DPalette *palette= &global_e3_hack_palettes[global_e3_hack_palette_allocation_count];
						unsigned long *palette_data= &((unsigned long *)group->section_palettes.address)[palette_index * 256];

						palette->Common= 1 | D3DCOMMON_TYPE_PALETTE;
						palette->Data= (DWORD)palette_data & 0x7FFFFFFF;
						palette->D3DResource::Lock= 0;
						allocation_index= global_e3_hack_palette_allocation_count;
						global_e3_hack_palette_allocation_count++;
						match_vwarn(THIS_FILE, 4999, palette_index == allocation_index, "lightmaps will have some problems");
					}
					else
					{
						match_vassert(THIS_FILE, 5003, false, "blew k_rasterizer_e3_hack_palette_count");
					}
				}
			}
		}
	}
}

static long HACK_get_the_current_lightmap_index(void)
{
	scenario_structure_bsp_reference const *structure_bsp_reference;

	match_assert(THIS_FILE, 4945, global_structure_bsp_index!=NONE);
	structure_bsp_reference= TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->structure_bsp_references, global_structure_bsp_index, scenario_structure_bsp_reference const);

	return structure_bsp_reference->structure_lightmap.index;
}

long rasterizer_build_hack_palette(unsigned long *palette_data)
{
	long palette_index= NONE;

	return palette_index;
}

void rasterizer_set_hack_palette(long stage_index, long palette_index)
{
	if (palette_index != global_e3_hack_palette_last_set_index)
	{
		if (palette_index >= 0 && palette_index < global_e3_hack_palette_allocation_count)
		{
			match_assert(THIS_FILE, 5053, stage_index>=0 && stage_index<4);
			if (palette_index != global_e3_hack_palette_submitted_indices[stage_index])
			{
				D3DPalette *palette= &global_e3_hack_palettes[palette_index];

				global_d3d_device->SetPalette(stage_index, palette);
				global_e3_hack_palette_submitted_indices[stage_index]= palette_index;
				global_e3_hack_palette_last_set_index= palette_index;
			}
		}
		else
		{
			match_vwarn(THIS_FILE, 5072, false, "rasterizer_set_hack_palette: invalid palette index");
		}
	}
}

void rasterizer_unset_hack_palette(long stage_index)
{
	match_assert(THIS_FILE, 5086, stage_index>=0 && stage_index<4);
	global_d3d_device->SetPalette(stage_index, global_bump_map_palette);
	global_e3_hack_palette_submitted_indices[stage_index]= NONE;
}

unsigned long rasterizer_sample_hack_palette(long palette_index, long color_index)
{
	bool success= true;
	unsigned long color= 0x00FF4060;

	if (palette_index >= 0 && palette_index < global_e3_hack_palette_allocation_count)
	{
		unsigned long *palette_data_pointer= NULL;
		D3DPalette *palette= &global_e3_hack_palettes[palette_index];

		RASTERIZER_XBOX_CALL(5111, IDirect3DPalette8_Lock(palette, &palette_data_pointer, D3DLOCK_READONLY));
		if (palette_data_pointer)
		{
			long index= color_index & 0xFF;

			color= palette_data_pointer[index];
		}
		RASTERIZER_XBOX_CALL(5119, IDirect3DPalette8_Unlock(palette));
	}
	else if (palette_index != NONE)
	{
		match_vwarn(THIS_FILE, 5123, false, "rasterizer_sample_hack_palette: invalid palette index");
	}

	return color;
}

bool rasterizer_acquire_pushbuffer_handle(s_pushbuffer_handle *handle, long size_request_in_dwords)
{
	bool success= true;

	if (size_request_in_dwords < k_maximum_pushbuffer_dword_count)
	{
		RASTERIZER_XBOX_CALL(5137, IDirect3DDevice8_BeginPush(global_d3d_device, size_request_in_dwords, &handle->data_pointer));
	}
	else
	{
		handle->data_pointer= NULL;
		success= false;
	}

	return success;
}

void rasterizer_release_pushbuffer_handle(s_pushbuffer_handle *handle)
{
	match_assert(THIS_FILE, 5152, handle && handle->data_pointer);

	{
		bool success= true;

		RASTERIZER_XBOX_CALL(5155, IDirect3DDevice8_EndPush(global_d3d_device, handle->data_pointer));
	}
}

void rasterizer_solid_color_conspiracy(void)
{
}

long rasterizer_xbox_get_default_shader_implementation_index(long shader_index, long level_of_detail, long pass_index, long render_layer, bool skinned, bool first_person)
{
	long default_implementation_index= 0;
	s_shader_definition const *shader= (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	long pass_count= shader_get_pass_count(shader_index, level_of_detail, render_layer);

	if (pass_count > 0)
	{
		switch (render_layer)
		{
		case _render_layer_shadow_buffer_generate:
			default_implementation_index= render_light_get_implementation_shadow_buffer_generate(skinned, first_person);
			break;
		case _render_layer_shadow_buffer_apply:
			default_implementation_index= render_light_get_implementation_shadow_buffer_apply(shader->specular_type != 0, true, first_person);
			break;
		case _render_layer_lightaccum_diffuse:
			default_implementation_index= render_light_get_implementation_lightaccum(shader->specular_type != 0, true, first_person);
			break;
		case _render_layer_lightaccum_specular:
			default_implementation_index= render_light_get_implementation_lightaccum_specular(shader->specular_type != 0, true);
			break;
		case _render_layer_lightmap_indirect:
			default_implementation_index= rasterizer_lightmaps_available() ? NONE : 3;
			break;
		}
	}
	else
	{
		default_implementation_index= NONE;
	}

	return default_implementation_index;
}

bool rasterizer_xbox_load_lightmap_geometry(long cluster_index)
{
	bool loaded= false;

	if (rasterizer_lightmaps_available())
	{
		structure_lightmap *lightmap= global_structure_lightmap_get();
		structure_lightmap_group const *group= TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group const);

		runtime_lightmap_cluster_is_valid(group, cluster_index);
	}

	return loaded;
}

bool rasterizer_xbox_should_use_lightmaps(long render_layer, long implementation_index)
{
	bool use_lightmaps= render_layer == _render_layer_lightmap_indirect && implementation_index != 3 && rasterizer_lightmaps_available();

	use_lightmaps= use_lightmaps & !render_default_lighting;

	return use_lightmaps;
}

bool rasterizer_shader_submit_and_render_to_target(long shader_index, long layer_index, long layer_pass_index, long implementation_index, long rasterizer_target, bool draw_default_mesh_on_all_mipmaps)
{
	bool rendered= false;

	match_assert(THIS_FILE, 5471, layer_pass_index!=NONE || draw_default_mesh_on_all_mipmaps);
	if (shader_index != NONE)
	{
		long const level_of_detail_index= 0;
		s_shader_definition const *shader= (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
		s_shader_template const *template_definition= (s_shader_template const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader->shader_template.index);
		s_shader_template_postprocess_definition_new const *template_postprocess= TAG_BLOCK_GET_ELEMENT(&template_definition->postprocess_definition, 0, s_shader_template_postprocess_definition_new const);

		if (PIN(level_of_detail_index, 0, template_postprocess->levels_of_detail.count - 1) == level_of_detail_index)
		{
			s_shader_template_postprocess_level_of_detail_new const *template_lod= template_postprocess->get_level_of_detail(level_of_detail_index);

			if (FLAG(layer_index) & template_lod->available_layer_flags)
			{
				s_tag_block_index const *layer= template_postprocess->get_layer(template_lod->layers.start_index + layer_index);

				for (long pass_index= 0; pass_index < layer->count; pass_index++)
				{
					if (layer_pass_index == NONE || layer_pass_index == pass_index)
					{
						s_shader_template_postprocess_pass_new const *template_pass_reference= template_postprocess->get_pass(layer->start_index + pass_index);
						s_shader_pass const *shader_pass= (s_shader_pass const *)tag_get(SHADER_PASS_DEFINITION_TAG, template_pass_reference->pass.index);
						s_shader_pass_postprocess_definition_new const *pass_postprocess= TAG_BLOCK_GET_ELEMENT(&shader_pass->postprocess_definition, 0, s_shader_pass_postprocess_definition_new const);
						s_shader_pass_postprocess_implementation_new const *implementation= pass_postprocess->get_implementation(implementation_index);

						if (implementation->vertex_shader_index != NONE)
						{
							rasterizer_shader_submit_initialize();
							rasterizer_shader_submit(shader_index, 0, layer_index, pass_index, implementation_index, 0.0f);
							rasterizer_submit_geometry_vertex_shader(implementation->vertex_shader_index, 0, 0);
							rasterizer_submit_stream_and_declaration_flush();
							rasterizer_synchronize_textures();
							rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
							if (draw_default_mesh_on_all_mipmaps)
							{
								rasterizer_shader_submit_and_render_to_target_draw_all_mipmaps(rasterizer_target);
							}
							else
							{
								rasterizer_set_target((short)rasterizer_target, 0, false);
							}
							rendered= true;
						}
					}
				}
			}
		}
	}

	return rendered;
}

static void rasterizer_shader_submit_and_render_to_target_draw_all_mipmaps(long rasterizer_target)
{
	long level;
	long mipmap_count;
	long resolution_x= 0;
	long resolution_y= 0;

	mipmap_count= rasterizer_target_get_mipmap_count(rasterizer_target);
	rasterizer_target_get_resolution(rasterizer_target, &resolution_x, &resolution_y);
	for (level= 0; level < mipmap_count; level++)
	{
		long const vs_texcoord0_index= 1;
		long const vs_texcoord1_index= 2;
		long const vs_texcoord2_index= 3;
		long const vs_texcoord3_index= 4;
		long const vs_mipmap_fraction_index= 5;
		long const vs_vertex_color_index= 6;
		real x0= 0.0f;
		real y0= 0.0f;
		real x1= (real)resolution_x;
		real y1= (real)resolution_y;
		real z= rasterizer_distance_to_z_value(1.0f, _rasterizer_z_value_z_buffer);
		real w= FALSE ? 1.0f : rasterizer_distance_to_z_value(1.0f, _rasterizer_z_value_w_buffer);

		rasterizer_set_target((short)rasterizer_target, (short)level, false);
		global_d3d_device->Begin(D3DPT_TRIANGLESTRIP);
		global_d3d_device->SetVertexData4f(vs_mipmap_fraction_index, 0.0f, 0.0f, 0.0f, mipmap_count > 1 ? (real)level / (real)(mipmap_count - 1) : 0.0f);
		global_d3d_device->SetVertexData4f(vs_vertex_color_index, 0.0f, 0.0f, 0.0f, 0.0f);
		global_d3d_device->SetVertexData2f(vs_texcoord0_index, 0.0f, 0.0f);
		global_d3d_device->SetVertexData2f(vs_texcoord1_index, 0.0f, 0.0f);
		global_d3d_device->SetVertexData2f(vs_texcoord2_index, 0.0f, 0.0f);
		global_d3d_device->SetVertexData2f(vs_texcoord3_index, 0.0f, 0.0f);
		global_d3d_device->SetVertexData4f(VSDE_VERTEX, x0, y0, z, w);
		global_d3d_device->SetVertexData2f(vs_texcoord0_index, 1.0f, 0.0f);
		global_d3d_device->SetVertexData2f(vs_texcoord1_index, 1.0f, 0.0f);
		global_d3d_device->SetVertexData2f(vs_texcoord2_index, 1.0f, 0.0f);
		global_d3d_device->SetVertexData2f(vs_texcoord3_index, 1.0f, 0.0f);
		global_d3d_device->SetVertexData4f(VSDE_VERTEX, x1, y0, z, w);
		global_d3d_device->SetVertexData2f(vs_texcoord0_index, 0.0f, 1.0f);
		global_d3d_device->SetVertexData2f(vs_texcoord1_index, 0.0f, 1.0f);
		global_d3d_device->SetVertexData2f(vs_texcoord2_index, 0.0f, 1.0f);
		global_d3d_device->SetVertexData2f(vs_texcoord3_index, 0.0f, 1.0f);
		global_d3d_device->SetVertexData4f(VSDE_VERTEX, x0, y1, z, w);
		global_d3d_device->SetVertexData2f(vs_texcoord0_index, 1.0f, 1.0f);
		global_d3d_device->SetVertexData2f(vs_texcoord1_index, 1.0f, 1.0f);
		global_d3d_device->SetVertexData2f(vs_texcoord2_index, 1.0f, 1.0f);
		global_d3d_device->SetVertexData2f(vs_texcoord3_index, 1.0f, 1.0f);
		global_d3d_device->SetVertexData4f(VSDE_VERTEX, x1, y1, z, w);
		global_d3d_device->End();
		resolution_x/= 2;
		resolution_y/= 2;
	}
}

#ifdef DEBUG
void xbox_memory_consumer_end(void)
{
	debug_xbox_memory_consumer("", "", 0);
}
#endif
