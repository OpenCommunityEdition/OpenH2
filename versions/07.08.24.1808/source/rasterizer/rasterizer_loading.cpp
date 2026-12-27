/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cutscene/cinematics.h"
#include "input/input_xbox.h"
#include "main/main_time.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/dx9/d3dx9_interfaces.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_main.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_loading.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "render/render.h"
#include "tag_files/files.h"

#include <math.h>
#include <mmsystem.h>

/* The names of this file are not in the program, but for assertions and the names of arrays; the other ones are after what the code does. */

/* ---------- constants */

#ifndef D3DX_DEFAULT
#define D3DX_DEFAULT ((UINT)-1)
#endif

#define THIS_FILE "..\\rasterizer\\rasterizer_loading.cpp"

enum
{
	VSH_CONSTANTS__SCREENPROJ_OFFSET = 177,
	VSH_CONSTANTS__SCREENPROJ_COUNT = 5
};

enum
{
	k_loading_frame_milliseconds = 33,
	k_loading_spinner_count = 3
};

/* the pictures in loading.bin; what the ones without a name show is not known, they are not used */
enum
{
	_loading_texture_background = 0,
	_loading_texture_logo,
	_loading_texture_unused,
	_loading_texture_spinner0,
	_loading_texture_spinner1,
	_loading_texture_sweep,
	_loading_texture_overlay = 11,
	k_loading_texture_count
};

enum
{
	_loading_shader_texture = 0,
	_loading_shader_spinner,
	_loading_shader_sweep,
	_loading_shader_color,
	k_loading_shader_count
};

enum
{
	_loading_blend_mode_add = 0,
	_loading_blend_mode_alpha_blend,
	_loading_blend_mode_multiply
};

/* where each picture begins in loading.bin */
static unsigned long const loading_texture_offsets[k_loading_texture_count] =
{
	0x000000, 0x3c0038, 0x440070, 0x4600a8, 0x5200e0, 0x5e0118, 0x5e8150, 0x6348f8, 0x659470, 0x6a0a88, 0x6c0470, 0x6f54e8
};

/* ---------- types */

/* of the header of D3DX 9, see rasterizer/dx9/d3dx9_interfaces.h */
struct D3DXIMAGE_INFO
{
	UINT Width;
	UINT Height;
	UINT Depth;
	UINT MipLevels;
	D3DFORMAT Format;
	D3DRESOURCETYPE ResourceType;
	long ImageFileFormat;
};

struct s_loading_vertex
{
	real_point2d position;
	real_point2d texture_coordinates[2];
	unsigned long color;
};

/* ---------- prototypes */

extern "C" HRESULT WINAPI D3DXCreateTextureFromFileInMemoryEx(IDirect3DDevice9 *device, void const *source, UINT source_size, UINT width, UINT height, UINT mip_levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, DWORD filter, DWORD mip_filter, D3DCOLOR color_key, D3DXIMAGE_INFO *source_info, PALETTEENTRY *palette, IDirect3DTexture9 **texture);

#ifndef TAG_BUILD
/* xlive.dll, ordinal 5002 */
extern "C" HRESULT WINAPI XLiveRender(void);

extern bool global_panorama_initialized; /* networking/transport/transport.h */
#endif

void get_cinematic_bounds(rectangle2d *bounds, rectangle2d *upper_bound, rectangle2d *lower_bound);
void rasterizer_preload_created_textures(void);
void monks_start(void);
void monks_stop(void);
void monks_set_volume(real volume);

static bool rasterizer_loading_draw_frame(bool fade_to_white);
static void rasterizer_loading_draw_quad(long texture_index, long shader_index, real_rectangle2d const *screen_bounds, real_rectangle2d const *texture_bounds, long blend_mode, real_argb_color const *color);
unsigned long rasterizer_loading_get_vertex_color(real_argb_color const *color);
static void rasterizer_loading_draw_spinner(long texture_index, long texture0, real alpha0, real angle0, real size, long texture1, real alpha1, real angle1, real aspect_ratio);
static DWORD WINAPI rasterizer_loading_thread_proc(void *parameter);

/* ---------- globals */

/* the compiled shaders are not in the source */
extern DWORD const *rasterizer_loading_pixel_shaders[k_loading_shader_count];

static real loading_unused_constant = 0.2f;
static real loading_fade_delay_seconds = 0.25f;
static real loading_fade_step = 0.05f;
static real loading_volume = 1.0f;
static real loading_sweep_offset = -0.25f;
static real loading_sweep_scale = 1.0f;
static real loading_sweep_brightness = 0.66f;
static real_rgb_color loading_sweep_color = { 0.125f, 0.145f, 0.55f };
static real loading_sweep_glow = 1.75f;
static real loading_sweep_texture_width = 2048.0f;
static unsigned long loading_sweep_milliseconds = 15000;
static real loading_spinner_minimum_scale = 1.0f;
static real loading_spinner_maximum_scale = 1.6f;
static real loading_spinner_scale_period = 15.0f;
static real loading_spinner_speed = 1.3f;
static real loading_spinner_start_exponent = 2.0f;
static real loading_finish_seconds = 1.5f;
static real_rgb_color loading_spinner_color = { 0.125f, 0.145f, 0.55f };

static bool loading_fade_to_white;
static unsigned long loading_next_frame_time;
static unsigned long loading_start_time;
static real_vector2d loading_texture_sizes[k_loading_texture_count];
static IDirect3DTexture9 *loading_textures[k_loading_texture_count];
static IDirect3DPixelShader9 *loading_pixel_shaders[k_loading_shader_count];
static DWORD loading_thread_id;
static bool loading_finish_requested;
static bool loading_screen_active;
static real loading_finish_time;
void *g_rasterizer_loading_thread;
static real loading_sweep_unknown; /* never set */

/* ---------- public code */

bool rasterizer_loading_screen_active(void)
{
	return loading_screen_active;
}

bool rasterizer_loading_in_loading_thread(void)
{
	return rasterizer_loading_screen_active() && loading_thread_id == GetCurrentThreadId();
}

void rasterizer_loading_initialize(bool fade_to_white)
{
	long i;
	HRESULT hr;

	loading_screen_active = true;
	loading_fade_to_white = fade_to_white;

	for (i = 0; i < k_loading_shader_count; i++)
	{
		if (!loading_pixel_shaders[i])
		{
			hr = global_d3d_device->CreatePixelShader(rasterizer_loading_pixel_shaders[i], &loading_pixel_shaders[i]);
			match_assert(THIS_FILE, 131, SUCCEEDED(hr));
		}
	}

	if (!fade_to_white)
	{
		s_file_reference file;
		unsigned long size;
		byte *data;

		file_reference_create_from_path(&file, "loading.bin", false);
		data = (byte *)file_read_into_memory(&file, &size);
		if (data)
		{
			for (i = 0; i < k_loading_texture_count; i++)
			{
				if (loading_textures[i])
				{
					continue;
				}

				byte *texture_data = data + loading_texture_offsets[i];
				unsigned long texture_size;
				D3DXIMAGE_INFO info;

				match_assert(THIS_FILE, 153, loading_texture_offsets[i] < size);
				if (i < k_loading_texture_count - 1)
				{
					texture_size = loading_texture_offsets[i + 1] - loading_texture_offsets[i];
				}
				else
				{
					texture_size = size - loading_texture_offsets[i];
				}

				if (rasterizer_globals.use_d3d9_ex)
				{
					hr = D3DXCreateTextureFromFileInMemoryEx(global_d3d_device, texture_data, texture_size, D3DX_DEFAULT, D3DX_DEFAULT, 1, 0, D3DFMT_UNKNOWN, D3DPOOL_DEFAULT, D3DX_DEFAULT, D3DX_DEFAULT, 0, &info, NULL, &loading_textures[i]);
				}
				else
				{
					hr = D3DXCreateTextureFromFileInMemoryEx(global_d3d_device, texture_data, texture_size, D3DX_DEFAULT, D3DX_DEFAULT, 1, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, &info, NULL, &loading_textures[i]);
				}
				match_assert(THIS_FILE, 202, SUCCEEDED(hr));

				loading_texture_sizes[i].i = (real)info.Width;
				loading_texture_sizes[i].j = (real)info.Height;
			}
		}
		match_free(THIS_FILE, 209, data);
	}

	loading_next_frame_time = GetTickCount();
	if (!fade_to_white)
	{
		rasterizer_submit_render_target(global_d3d_surface_render_resolved, NULL, true);
		rasterizer_submit_clear_render_target();
	}
	else
	{
		IDirect3DSurface9 *backbuffer_surface = NULL;

		global_d3d_device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backbuffer_surface);
		global_d3d_device->StretchRect(backbuffer_surface, NULL, global_d3d_surface_render_resolved, NULL, D3DTEXF_LINEAR);
		if (backbuffer_surface)
		{
			backbuffer_surface->Release();
			backbuffer_surface = NULL;
		}
		loading_next_frame_time += loading_fade_delay_seconds * 1000.0f;
	}

	timeBeginPeriod(1);
	loading_start_time = GetTickCount();
	loading_finish_requested = false;
	loading_volume = 1.0f;
	if (!fade_to_white)
	{
		monks_start();
	}

	g_rasterizer_loading_thread = CreateThread(NULL, 0, rasterizer_loading_thread_proc, NULL, 0, &loading_thread_id);
	if (g_rasterizer_loading_thread)
	{
		SetThreadPriority(g_rasterizer_loading_thread, THREAD_PRIORITY_ABOVE_NORMAL);
	}

	if (rasterizer_globals.display_mode != _rasterizer_display_mode_windowed)
	{
		input_show_cursor(false);
	}
	else
	{
		input_show_cursor(true);
	}
}

void rasterizer_loading_dispose(void)
{
	if (g_rasterizer_loading_thread)
	{
		WaitForSingleObject(g_rasterizer_loading_thread, INFINITE);
		CloseHandle(g_rasterizer_loading_thread);
		loading_thread_id = 0;
		g_rasterizer_loading_thread = NULL;
	}

	timeEndPeriod(1);
	loading_screen_active = false;
	rasterizer_shader_submit_initialize();
	rasterizer_preload_created_textures();
	monks_stop();
}

/* false when there is nothing more to draw */
static bool rasterizer_loading_draw_frame(bool fade_to_white)
{
	bool success = true;
	real_rectangle2d screen_bounds;
	real_rectangle2d texture_bounds;
	unsigned long time = GetTickCount();

	if (time < loading_next_frame_time)
	{
		return true;
	}
	loading_next_frame_time = time + k_loading_frame_milliseconds;

	if (main_time_is_throttled() || rasterizer_globals.device_lost || rasterizer_globals.unknownE0)
	{
		return false;
	}

	real seconds = (real)(time - loading_start_time) / 1000.0f;
	bool finished = false;

	global_d3d_device->BeginScene();
	rasterizer_shader_submit_refresh();
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_FOGENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_hardcoded_vertex_shader(0);
	rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen_2_texcoords);
	rasterizer_submit_render_target(global_d3d_surface_render_resolved, NULL, true);

	short width = rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
	short height = rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;
	D3DVIEWPORT8 vp;

	vp.X = 0;
	vp.Y = 0;
	vp.Width = width;
	vp.Height = height;
	vp.MinZ = 0.0f;
	vp.MaxZ = 1.0f;
	rasterizer_submit_viewport(&vp);

	real aspect_ratio = ((real)width) / ((real)height);
	real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
	{
		{ 2.0f, 0.0f, 0.0f, -1.0f },
		{ 0.0f, -2.0f, 0.0f, 1.0f },
		{ 0.0f, 0.0f, 0.0f, 0.5f },
		{ 0.0f, 0.0f, 0.0f, 1.0f },
		{ 1.0f, 1.0f, 0.0f, 1.0f }
	};

	rasterizer_submit_vertex_shader_constants(VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT, true);

	if (fade_to_white)
	{
		rectangle2d bounds;
		rectangle2d upper_bound;
		rectangle2d lower_bound;
		real_argb_color color;

		get_cinematic_bounds(&bounds, &upper_bound, &lower_bound);
		screen_bounds.x0 = 0.0f;
		screen_bounds.y0 = (real)bounds.y0 / height;
		screen_bounds.x1 = 1.0f;
		screen_bounds.y1 = (real)bounds.y1 / height;
		texture_bounds.x0 = 0.0f;
		texture_bounds.y0 = 0.0f;
		texture_bounds.x1 = 1.0f;
		texture_bounds.y1 = 1.0f;
		color.red = color.green = color.blue = loading_fade_step;
		color.alpha = 1.0f;
		rasterizer_loading_draw_quad(NONE, _loading_shader_color, &screen_bounds, &texture_bounds, _loading_blend_mode_add, &color);
		finished = true;
	}
	else
	{
		if (loading_finish_requested)
		{
			if (seconds > loading_finish_time + loading_finish_seconds)
			{
				finished = true;
				loading_volume = 0.0f;
			}
			else
			{
				loading_volume = PIN(1.0f - (seconds - loading_finish_time) / loading_finish_seconds, 0.0f, 1.0f);
			}
			monks_set_volume(loading_volume);
		}

		screen_bounds.x0 = 0.0f;
		screen_bounds.y0 = 0.0f;
		screen_bounds.x1 = 1.0f;
		screen_bounds.y1 = 1.0f;
		texture_bounds.x0 = 0.0f;
		texture_bounds.y0 = 0.0f;
		texture_bounds.x1 = 1.0f;
		texture_bounds.y1 = 1.0f;
		rasterizer_loading_draw_quad(_loading_texture_background, _loading_shader_texture, &screen_bounds, &texture_bounds, _loading_blend_mode_add, global_real_argb_white);

		real base_alpha0 = 52.0f / 255.0f;
		real period0 = 50.0f;
		real base_size = 0.9f;
		real base_alpha1 = 68.0f / 255.0f;
		real period1 = 30.0f;

		for (long spinner_index = 0; spinner_index < k_loading_spinner_count; spinner_index++)
		{
			real start_seconds = 0.0f;
			real spinner_seconds = 0.0f;

			start_seconds = 1.0f + (spinner_index + 1) * 0.5f;
			if (seconds < start_seconds)
			{
				spinner_seconds = power(seconds / start_seconds, loading_spinner_start_exponent) * start_seconds * loading_spinner_speed;
			}
			else
			{
				spinner_seconds = seconds * loading_spinner_speed;
			}

			real alpha0 = base_alpha0;
			real alpha1 = base_alpha1;
			real angle0 = k_2pi * spinner_seconds / period0;
			real angle1 = -k_2pi * spinner_seconds / period1;
			real size = base_size * 0.8f;

			size *= (1.0f + sin(seconds / loading_spinner_scale_period * k_2pi)) / 2.0f * (loading_spinner_maximum_scale - loading_spinner_minimum_scale) + loading_spinner_minimum_scale;
			size /= spinner_index + 1;
			angle0 *= (spinner_index + 1.0f) * 1.1f;
			angle1 *= (spinner_index + 1.0f) * 1.1f;
			rasterizer_loading_draw_spinner(_loading_texture_spinner0, 0, alpha0, angle0, size, 1, alpha1, angle1, aspect_ratio);
		}

		unsigned long sweep_time = (unsigned long)(seconds * 1000.0f) % (loading_sweep_milliseconds * 2);
		real sweep = 0.0f;

		if (sweep_time < loading_sweep_milliseconds)
		{
			sweep = (real)sweep_time / (real)loading_sweep_milliseconds;
		}
		else
		{
			sweep = 1.0f - (real)(sweep_time - loading_sweep_milliseconds) / (real)loading_sweep_milliseconds;
		}

		real virtual_width = 640.0f;
		real virtual_height = 480.0f;
		real sweep_width = virtual_width + 32.0f;
		real sweep_position = 1.0f - sweep;

		texture_bounds.x0 = sweep_width * sweep_position / loading_sweep_texture_width;
		texture_bounds.y0 = 0.0f;
		texture_bounds.x1 = (sweep_width * sweep_position + sweep_width) / loading_sweep_texture_width;
		texture_bounds.y1 = 1.0f;

		real_vector4d sweep_constants;
		real_argb_color color_sweep;

		sweep_constants.i = loading_sweep_glow;
		sweep_constants.j = loading_sweep_unknown;
		sweep_constants.k = 0.0f;
		sweep_constants.l = 0.0f;
		rasterizer_submit_pixel_shader_constants(0, &sweep_constants, 1, true);
		/* set, but not used: the picture is drawn white */
		color_sweep.red = loading_sweep_color.red;
		color_sweep.green = loading_sweep_color.green;
		color_sweep.blue = loading_sweep_color.blue;
		color_sweep.alpha = 1.0f;
		rasterizer_loading_draw_quad(_loading_texture_sweep, _loading_shader_sweep, &screen_bounds, &texture_bounds, _loading_blend_mode_add, global_real_argb_white);

		sweep_constants.i = 1.0f - (1.0f - (2.0f * sweep - 1.0f) * (2.0f * sweep - 1.0f)) * (1.0f - (2.0f * sweep - 1.0f) * (2.0f * sweep - 1.0f)) * loading_sweep_brightness;
		sweep_constants.j = (1.0f - sin(sweep * k_pi)) * loading_sweep_scale + loading_sweep_offset;
		sweep_constants.k = 0.0f;
		sweep_constants.l = 0.0f;
		rasterizer_submit_pixel_shader_constants(0, &sweep_constants, 1, true);
		rasterizer_loading_draw_quad(_loading_texture_sweep, _loading_shader_sweep, &screen_bounds, &texture_bounds, _loading_blend_mode_multiply, global_real_argb_white);

		texture_bounds.x0 = 0.0f;
		texture_bounds.y0 = 0.0f;
		texture_bounds.x1 = 1.0f;
		texture_bounds.y1 = 1.0f;
		screen_bounds.x0 = 0.0f;
		screen_bounds.y0 = 0.0f;
		screen_bounds.x1 = 1.0f;
		screen_bounds.y1 = 1.0f;
		rasterizer_loading_draw_quad(_loading_texture_overlay, _loading_shader_texture, &screen_bounds, &texture_bounds, _loading_blend_mode_multiply, global_real_argb_white);

		real logo_width = 512.0f;
		real logo_height = 64.0f;

		screen_bounds.x0 = 0.5f - logo_width / virtual_width / 2.0f;
		screen_bounds.y0 = 0.5f - logo_height / virtual_height / 2.0f;
		screen_bounds.x1 = logo_width / virtual_width / 2.0f + 0.5f;
		screen_bounds.y1 = logo_height / virtual_height / 2.0f + 0.5f;
		texture_bounds.x0 = 0.0f;
		texture_bounds.y0 = 0.0f;
		texture_bounds.x1 = 1.0f;
		texture_bounds.y1 = 1.0f;
		rasterizer_loading_draw_quad(_loading_texture_logo, _loading_shader_texture, &screen_bounds, &texture_bounds, _loading_blend_mode_alpha_blend, global_real_argb_white);

		if (loading_finish_requested)
		{
			real_argb_color color;

			screen_bounds.x0 = 0.0f;
			screen_bounds.y0 = 0.0f;
			screen_bounds.x1 = 1.0f;
			screen_bounds.y1 = 1.0f;
			color.red = color.green = color.blue = loading_volume;
			color.alpha = 1.0f;
			rasterizer_loading_draw_quad(NONE, _loading_shader_color, &screen_bounds, &screen_bounds, _loading_blend_mode_multiply, &color);
		}
	}

	global_d3d_device->EndScene();

	IDirect3DSurface9 *backbuffer_surface = NULL;

	global_d3d_device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backbuffer_surface);
	RASTERIZER_DX9_CALL(global_d3d_device->StretchRect(global_d3d_surface_render_resolved, 0, backbuffer_surface, 0, D3DTEXF_LINEAR));
	rasterizer_submit_render_target(backbuffer_surface, NULL, true);
	if (backbuffer_surface)
	{
		backbuffer_surface->Release();
		backbuffer_surface = NULL;
	}

	global_d3d_device->BeginScene();
#ifndef TAG_BUILD
	if (global_panorama_initialized)
	{
		RASTERIZER_DX9_CALL(XLiveRender());
	}
#endif
	global_d3d_device->EndScene();
	render_frame_present(NULL);

	return !finished && !rasterizer_globals.device_lost;
}

static void rasterizer_loading_draw_quad(long texture_index, long shader_index, real_rectangle2d const *screen_bounds, real_rectangle2d const *texture_bounds, long blend_mode, real_argb_color const *color)
{
	switch (blend_mode)
	{
	case _loading_blend_mode_add:
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
		break;
	case _loading_blend_mode_alpha_blend:
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		break;
	case _loading_blend_mode_multiply:
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ZERO);
		break;
	}
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);
	global_d3d_device->SetPixelShader(loading_pixel_shaders[shader_index]);

	s_loading_vertex quad[4];

	csmemset(quad, 0, sizeof(quad));

	unsigned long vertex_color = rasterizer_loading_get_vertex_color(color);

	for (long i = 0; i < 4; i++)
	{
		quad[i].position.x = i < 2 ? screen_bounds->x0 : screen_bounds->x1;
		quad[i].position.y = (i & 1) ? screen_bounds->y1 : screen_bounds->y0;
		quad[i].texture_coordinates[0].x = i < 2 ? texture_bounds->x0 : texture_bounds->x1;
		quad[i].texture_coordinates[0].y = (i & 1) ? texture_bounds->y1 : texture_bounds->y0;
		quad[i].color = vertex_color;
	}

	if (texture_index != NONE)
	{
		rasterizer_submit_texture(0, loading_textures[texture_index]);
	}
	else
	{
		rasterizer_submit_texture(0, NULL);
	}
	rasterizer_submit_primitive_up(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(s_loading_vertex));
}

unsigned long rasterizer_loading_get_vertex_color(real_argb_color const *color)
{
	return real_argb_color_to_pixel32(color);
}

/* two pictures over each other that turn in opposite directions */
static void rasterizer_loading_draw_spinner(long texture_index, long texture0, real alpha0, real angle0, real size, long texture1, real alpha1, real angle1, real aspect_ratio)
{
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);
	global_d3d_device->SetPixelShader(loading_pixel_shaders[_loading_shader_spinner]);

	long pass;
	real_rectangle2d dst_bounds_default;

	dst_bounds_default.x0 = 0.5f - size * 0.5f / aspect_ratio;
	dst_bounds_default.y0 = 0.5f - size * 0.5f;
	dst_bounds_default.x1 = size * 0.5f / aspect_ratio + 0.5f;
	dst_bounds_default.y1 = size * 0.5f + 0.5f;

	real_point2d spinner0_coords[4];
	real_point2d spinner1_coords[4];
	real cosine0 = cosine(angle0);
	real sine0 = sine(angle0);

	spinner0_coords[0].x = (cosine0 * -1.0f - sine0 * -1.0f) * 0.5f + 0.5f;
	spinner0_coords[0].y = (sine0 * -1.0f + cosine0 * -1.0f) * 0.5f + 0.5f;
	spinner0_coords[1].x = (cosine0 * 1.0f - sine0 * -1.0f) * 0.5f + 0.5f;
	spinner0_coords[1].y = (sine0 * 1.0f + cosine0 * -1.0f) * 0.5f + 0.5f;
	spinner0_coords[2].x = (cosine0 * 1.0f - sine0 * 1.0f) * 0.5f + 0.5f;
	spinner0_coords[2].y = (sine0 * 1.0f + cosine0 * 1.0f) * 0.5f + 0.5f;
	spinner0_coords[3].x = (cosine0 * -1.0f - sine0 * 1.0f) * 0.5f + 0.5f;
	spinner0_coords[3].y = (sine0 * -1.0f + cosine0 * 1.0f) * 0.5f + 0.5f;
	real cosine1 = cosine(angle1);
	real sine1 = sine(angle1);

	spinner1_coords[0].x = (cosine1 * -1.0f - sine1 * -1.0f) * 0.5f + 0.5f;
	spinner1_coords[0].y = (sine1 * -1.0f + cosine1 * -1.0f) * 0.5f + 0.5f;
	spinner1_coords[1].x = (cosine1 * 1.0f - sine1 * -1.0f) * 0.5f + 0.5f;
	spinner1_coords[1].y = (sine1 * 1.0f + cosine1 * -1.0f) * 0.5f + 0.5f;
	spinner1_coords[2].x = (cosine1 * 1.0f - sine1 * 1.0f) * 0.5f + 0.5f;
	spinner1_coords[2].y = (sine1 * 1.0f + cosine1 * 1.0f) * 0.5f + 0.5f;
	spinner1_coords[3].x = (cosine1 * -1.0f - sine1 * 1.0f) * 0.5f + 0.5f;
	spinner1_coords[3].y = (sine1 * -1.0f + cosine1 * 1.0f) * 0.5f + 0.5f;
	real_argb_color color;

	color.red = loading_spinner_color.red;
	color.green = loading_spinner_color.green;
	color.blue = loading_spinner_color.blue;
	color.alpha = 1.0f;

	unsigned long vertex_color = rasterizer_loading_get_vertex_color(&color);

	for (pass = 0; pass < 2; pass++)
	{
		rasterizer_submit_texture(0, loading_textures[texture_index + (pass == 0 ? texture0 : texture1)]);

		real_point2d const *coords = pass == 0 ? spinner0_coords : spinner1_coords;
		real_vector4d consts;

		consts.i = pass == 0 ? alpha0 : alpha1;
		consts.j = 0.0f;
		consts.k = 0.0f;
		consts.l = 0.0f;
		rasterizer_submit_pixel_shader_constants(0, &consts, 1, true);

		s_loading_vertex quad[4];

		csmemset(quad, 0, sizeof(quad));
		for (long i = 0; i < 4; i++)
		{
			quad[i].position.x = (i & 2) ? dst_bounds_default.x1 : dst_bounds_default.x0;
			quad[i].position.y = ((i + 1) & 2) ? dst_bounds_default.y1 : dst_bounds_default.y0;
			quad[i].texture_coordinates[0].x = coords[i].x;
			quad[i].texture_coordinates[0].y = coords[i].y;
			quad[i].color = vertex_color;
		}
		rasterizer_submit_primitive_up(D3DPT_TRIANGLEFAN, 2, quad, sizeof(s_loading_vertex));
	}
}

void rasterizer_loading_finish(void)
{
	loading_finish_requested = true;
	loading_finish_time = (real)(GetTickCount() - loading_start_time) / 1000.0f;
}

static DWORD WINAPI rasterizer_loading_thread_proc(void *parameter)
{
	unsigned long frame_milliseconds = k_loading_frame_milliseconds;

	for (;;)
	{
		Sleep(k_loading_frame_milliseconds);
		rasterizer_loading_draw_frame(loading_fade_to_white);
		if (loading_finish_requested)
		{
			while (rasterizer_loading_draw_frame(loading_fade_to_white))
			{
				Sleep(k_loading_frame_milliseconds);
			}
			break;
		}
	}

	return 0;
}
