/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "game/game_globals.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/dx8/rasterizer_dx8_errors.h"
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
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders_initialize.h"
#include "rasterizer/xbox/rasterizer_xbox_water.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "scenario/scenario_fog.h"
#include "shaders/shader_definitions.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\dx8\\rasterizer_dx8_main.cpp"

#define RASTERIZER_DEVICE_CREATION_FLAGS D3DCREATE_SOFTWARE_VERTEXPROCESSING

enum
{
	RASTERIZER_MAXIMUM_STREAMS = 1,
	NUMBER_OF_RASTERIZER_BUFFER_USAGES = 3,
	MAXIMUM_RENDERED_POINT_LIGHTS = 2,
	MAXIMUM_RENDERED_DISTANT_LIGHTS = 2
};

/* ---------- types */

struct rasterizer_point_light_constants
{
	real_point3d position;
	real inverse_radius_squared;
	real_vector3d forward;
	real spot_falloff_coefficient_A;
	real_rgb_color color;
	real spot_falloff_coefficient_B;
};

struct rasterizer_distant_light_constants
{
	real_vector3d forward;
	real pad0;
	real_rgb_color color;
	real pad1;
};

struct rasterizer_model_lighting_constants
{
	rasterizer_point_light_constants point_lights[MAXIMUM_RENDERED_POINT_LIGHTS];
	rasterizer_distant_light_constants distant_lights[MAXIMUM_RENDERED_DISTANT_LIGHTS];
	real_rgb_color ambient;
	real pad;
};

/* ---------- prototypes */

static HWND rasterizer_window_initialize(void);

/* ---------- globals */

static DWORD const d3d_texture_usage[NUMBER_OF_RASTERIZER_TEXTURE_USAGES]= { 0, D3DUSAGE_RENDERTARGET, D3DUSAGE_DEPTHSTENCIL };
static D3DPOOL const d3d_texture_pool[NUMBER_OF_RASTERIZER_TEXTURE_USAGES]= { D3DPOOL_MANAGED, D3DPOOL_MANAGED, D3DPOOL_MANAGED };
static DWORD const d3d_buffer_usage[NUMBER_OF_RASTERIZER_BUFFER_USAGES]= { D3DUSAGE_WRITEONLY | D3DUSAGE_SOFTWAREPROCESSING, D3DUSAGE_WRITEONLY | D3DUSAGE_SOFTWAREPROCESSING | D3DUSAGE_DYNAMIC, D3DUSAGE_WRITEONLY | D3DUSAGE_SOFTWAREPROCESSING };
static D3DPOOL const d3d_buffer_pool[NUMBER_OF_RASTERIZER_BUFFER_USAGES]= { D3DPOOL_MANAGED, D3DPOOL_DEFAULT, D3DPOOL_MANAGED };

D3DCAPS8 global_d3d_caps;
static IDirect3D8 *d3d;
IDirect3DDevice8 *global_d3d_device;

/* ---------- code */

void rasterizer_flush_palettes_for_bsp_load(void)
{
}

void rasterizer_flush_palettes_for_new_bsp(void)
{
}

void rasterizer_reset_state(void)
{
}

static HWND rasterizer_window_initialize(void)
{
	bool success;
	HWND hwnd;
	WNDCLASSEX window_class;
	short width= rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
	short height= rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;

	csmemset(&window_class, 0, sizeof(window_class));
	window_class.cbSize= sizeof(window_class);
	window_class.style= CS_CLASSDC;
	window_class.lpfnWndProc= (WNDPROC)window_globals.MainWndProc;
	window_class.cbClsExtra= 0;
	window_class.cbWndExtra= 0;
	window_class.hInstance= window_globals.hInstance;
	window_class.hIcon= NULL;
	window_class.hCursor= NULL;
	window_class.hbrBackground= NULL;
	window_class.lpszMenuName= NULL;
	window_class.lpszClassName= window_globals.class_name;
	window_class.hIconSm= NULL;
	success= RegisterClassEx(&window_class)>0;

	if (success)
	{
		hwnd= CreateWindowEx(0, window_globals.class_name, window_globals.window_title, WS_OVERLAPPEDWINDOW, 50, 50, width, height, GetDesktopWindow(), NULL, window_class.hInstance, NULL);
		if (!hwnd)
		{
			success= false;
		}
		window_globals.hWnd= hwnd;
	}

	if (success)
	{
		RECT window_rect;
		RECT client_rect;
		long client_width;
		long client_height;
		long window_width;
		long window_height;

		GetClientRect(hwnd, &client_rect);
		GetWindowRect(hwnd, &window_rect);
		client_width= client_rect.right - client_rect.left;
		client_height= client_rect.bottom - client_rect.top;
		window_width= window_rect.right - window_rect.left;
		window_height= window_rect.bottom - window_rect.top;
		success= SetWindowPos(hwnd, HWND_NOTOPMOST, 50, 50, width - client_width + window_width, height - client_height + window_height, SWP_NOOWNERZORDER | SWP_NOACTIVATE | SWP_NOREDRAW | SWP_NOMOVE)>0;
	}

	if (success)
	{
		ShowWindow(hwnd, window_globals.nCmdShow);
	}
	else
	{
		char *message;

		FormatMessage(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, GetLastError(), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPTSTR)&message, 0, NULL);
		MessageBox(NULL, message, "ERROR - failed to create window", MB_OK | MB_ICONINFORMATION);
		LocalFree(message);
		error(_error_silent, "### ERROR failed to create a window");
	}

	return success ? hwnd : NULL;
}

bool rasterizer_is_initialized(void)
{
	return rasterizer_globals.initialized && global_d3d_device;
}

bool rasterizer_preinitialize(void)
{
	return true;
}

void rasterizer_initialize(void)
{
	bool success= true;

	if (!rasterizer_globals.initialized && shell_application_type())
	{
		short const safe_frame_x= 8;
		short const safe_frame_y= 8;

		d3d= Direct3DCreate8(D3D_SDK_VERSION);
		if (!d3d)
		{
			error(_error_delayed, "### ERROR failed to create D3D object");
			error(_error_delayed, "===> you need to restart your machine <===");
			success= false;
		}

		rasterizer_globals.frame_index= 1;
		rasterizer_globals.clip_planes.z_near= rasterizer_clip_defaults.z_near;
		rasterizer_globals.clip_planes.z_far= rasterizer_clip_defaults.z_far;
		rasterizer_globals.screen_bounds.x0= 0;
		rasterizer_globals.screen_bounds.y0= 0;
		rasterizer_globals.screen_bounds.x1= RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH;
		rasterizer_globals.screen_bounds.y1= RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT;
		rasterizer_globals.frame_bounds.x0= rasterizer_globals.screen_bounds.x0 + safe_frame_x;
		rasterizer_globals.frame_bounds.x1= rasterizer_globals.screen_bounds.x1 - safe_frame_x;
		rasterizer_globals.frame_bounds.y0= rasterizer_globals.screen_bounds.y0 + safe_frame_y;
		rasterizer_globals.frame_bounds.y1= rasterizer_globals.screen_bounds.y1 - safe_frame_y;

		if (success)
		{
			HWND hwnd= rasterizer_window_initialize();

			if (!hwnd)
			{
				success= false;
			}
			else
			{
				UINT adapter_count= IDirect3D8_GetAdapterCount(d3d);
				UINT adapter_index;

				if (adapter_count>1)
				{
					error(_error_silent, "*found %d adapters...", adapter_count);
				}
				else if (adapter_count<1)
				{
					error(_error_silent, "### ERROR no display adapters found");
					success= false;
				}

				global_d3d_device= NULL;
				for (adapter_index= 0; success && adapter_index<adapter_count; adapter_index++)
				{
					D3DDISPLAYMODE d3d_display_mode;
					bool invalid_display_mode= false;

					RASTERIZER_DX8_CALL(IDirect3D8_GetAdapterDisplayMode(d3d, adapter_index, &d3d_display_mode));
					if (success)
					{
						D3DPRESENT_PARAMETERS d3d_present_parameters;

						csmemset(&d3d_present_parameters, 0, sizeof(d3d_present_parameters));
						d3d_present_parameters.Flags= 0;
						d3d_present_parameters.Windowed= true;
						d3d_present_parameters.BackBufferFormat= d3d_display_mode.Format;
						d3d_present_parameters.SwapEffect= D3DSWAPEFFECT_DISCARD;
						d3d_present_parameters.EnableAutoDepthStencil= true;
						switch (d3d_display_mode.Format)
						{
						case D3DFMT_A8R8G8B8:
						case D3DFMT_X8R8G8B8:
							d3d_present_parameters.AutoDepthStencilFormat= D3DFMT_D24S8;
							break;
						case D3DFMT_R5G6B5:
						case D3DFMT_X1R5G5B5:
						case D3DFMT_A1R5G5B5:
							d3d_present_parameters.AutoDepthStencilFormat= D3DFMT_D16;
							break;
						default:
							if (adapter_count==1)
							{
								error(_error_silent, "### ERROR can't initialize D3D: unknown display mode");
							}
							invalid_display_mode= true;
							success= false;
							break;
						}
						if (success)
						{
							RASTERIZER_DX8_CALL(IDirect3D8_CreateDevice(d3d, adapter_index, D3DDEVTYPE_HAL, hwnd, RASTERIZER_DEVICE_CREATION_FLAGS, &d3d_present_parameters, &global_d3d_device));
						}
						if (success && global_d3d_device)
						{
							break;
						}
						if (adapter_count<=1)
						{
							break;
						}
						if (invalid_display_mode)
						{
							error(_error_silent, "\trejecting adapter #%d...(invalid display mode)", adapter_index);
						}
						else
						{
							error(_error_silent, "\trejecting adapter #%d...", adapter_index);
						}
						success= true;
					}
					else
					{
						error(_error_silent, "### ERROR failed to query adapter display mode");
						break;
					}
				}
				if (!global_d3d_device)
				{
					success= false;
				}
				if (!success)
				{
					global_d3d_device= NULL;
					error(_error_delayed, "### ERROR failed to create D3D device");
					error(_error_delayed, "===> you need to restart your machine <===");
				}
				else if (global_d3d_device)
				{
					RASTERIZER_DX8_CALL(IDirect3DDevice8_GetDeviceCaps(global_d3d_device, &global_d3d_caps));
				}
			}
		}
		if (success)
		{
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, true));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILENABLE, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILPASS, D3DSTENCILOP_KEEP));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILFUNC, D3DCMP_ALWAYS));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILREF, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILMASK, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILWRITEMASK, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAFUNC, D3DCMP_ALWAYS));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_ONE));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ZERO));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_FOGENABLE, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_RANGEFOGENABLE, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_FOGCOLOR, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_FOGTABLEMODE, D3DFOG_NONE));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_FOGVERTEXMODE, D3DFOG_NONE));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_FOGSTART, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_FOGEND, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_FOGDENSITY, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_POINTSPRITEENABLE, true));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_POINTSCALEENABLE, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_POINTSIZE, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_POINTSIZE_MIN, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_POINTSIZE_MAX, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_POINTSCALE_A, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_POINTSCALE_B, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_POINTSCALE_C, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, 0x000F));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SOFTWAREVERTEXPROCESSING, true));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SHADEMODE, D3DSHADE_GOURAUD));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_FILLMODE, D3DFILL_SOLID));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_LASTPIXEL, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DITHERENABLE, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_MULTISAMPLEANTIALIAS, true));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_MULTISAMPLEMASK, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_PATCHEDGESTYLE, D3DPATCHEDGE_DISCRETE));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_PATCHSEGMENTS, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DEBUGMONITORTOKEN, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_LINEPATTERN, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZVISIBLE, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_EDGEANTIALIAS, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CLIPPING, true));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CLIPPLANEENABLE, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_WRAP0 , 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_TEXTUREFACTOR, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_VERTEXBLEND, D3DVBF_DISABLE));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_INDEXEDVERTEXBLENDENABLE, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_TWEENFACTOR, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_LIGHTING, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_AMBIENT, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SPECULARENABLE, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORVERTEX, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_LOCALVIEWER, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_NORMALIZENORMALS, false));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_MATERIAL));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_MATERIAL));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SPECULARMATERIALSOURCE, D3DMCS_MATERIAL));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_MATERIAL));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_TEXCOORDINDEX, 0));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_TEXCOORDINDEX, 1));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_TEXCOORDINDEX, 2));
			RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_TEXCOORDINDEX, 3));
		}
		rasterizer_memory_initialize();
		success= success && rasterizer_default_bitmaps_initialize();
		success= success && rasterizer_transparent_geometry_initialize();
		success= success && rasterizer_vertex_shaders_initialize();
		success= success && rasterizer_debug_initialize();
		success= success && rasterizer_text_cache_initialize();
		success= success && rasterizer_detail_objects_initialize();
		success= success && rasterizer_profile_initialize();
		success= success && rasterizer_dynamic_reflect_initialize();
		c_rasterizer_primitive_list::initialize_for_game();
		rasterizer_cinematics_initialize();
		rasterizer_debug_begin();
		rasterizer_dynamic_geometry_initialize();
		rasterizer_stipple_initialize();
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

bool rasterizer_recreate_device(void)
{
	return true;
}

void rasterizer_frame_begin(rasterizer_frame_begin_parameters const *parameters)
{
	bool success= true;

	match_assert(THIS_FILE, 497, global_d3d_device);
	match_assert(THIS_FILE, 499, parameters);
	match_assert(THIS_FILE, 500, parameters->frame_type>_render_frame_none && parameters->frame_type<NUMBER_OF_RENDER_FRAME_TYPES);
	match_assert(THIS_FILE, 501, parameters->time>=0.0f);
	match_assert(THIS_FILE, 502, parameters->dt>=0.0f);
	global_frame_parameters= *parameters;
	if (rasterizer_globals.clip_planes.z_near==0.0f)
	{
		rasterizer_globals.clip_planes.z_near= rasterizer_clip_defaults.z_near;
	}
	if (rasterizer_globals.clip_planes.z_far==0.0f)
	{
		rasterizer_globals.clip_planes.z_far= rasterizer_clip_defaults.z_far;
	}
	rasterizer_globals.clip_planes.z_near= rasterizer_get_near_clip_distance();
	rasterizer_globals.clip_planes.z_far= rasterizer_get_far_clip_distance();
	rasterizer_profile_frame_begin();
	rasterizer_water_set_visibility_for_frame(false);
	rasterizer_lens_flares_begin_for_new_frame();
	rasterizer_dynamic_geometry_frame_begin();
	geometry_cache_idle();
	texture_cache_idle();
	RASTERIZER_DX8_CALL(IDirect3DDevice8_BeginScene(global_d3d_device));
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_frame_begin failed");
	}
}

bool rasterizer_window_begin(rasterizer_window_begin_parameters const *parameters)
{
	bool success= true;
	render_fog *fog= &global_window_parameters.fog;

	match_assert(THIS_FILE, 541, parameters);
	match_assert(THIS_FILE, 542, global_d3d_device);
	if (parameters->rasterizer_target!=_rasterizer_window_target_render_primary)
	{
		return false;
	}
	global_window_parameters= *parameters;
	rasterizer_transparent_geometry_begin();
	rasterizer_lights_begin();
	rasterizer_water_set_visibility_for_window(false);
	rasterizer_active_camouflage_set_visibility(false);

	{
		render_camera const *camera= &parameters->camera;
		D3DVIEWPORT8 d3d_viewport;

		d3d_viewport.X= camera->viewport_bounds.x0;
		d3d_viewport.Y= camera->viewport_bounds.y0;
		d3d_viewport.Width= camera->viewport_bounds.x1 - camera->viewport_bounds.x0;
		d3d_viewport.Height= camera->viewport_bounds.y1 - camera->viewport_bounds.y0;
		d3d_viewport.MinZ= 0.0f;
		d3d_viewport.MaxZ= 1.0f;
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetViewport(global_d3d_device, &d3d_viewport));
		match_assert(THIS_FILE, 575, d3d_viewport.Height!=0);
	}

	rasterizer_profile_begin(_rasterizer_profile_old_clear);

	{
		bool clear;
		pixel32 background_color;

		switch (global_window_parameters.clear_mode)
		{
		case _rasterizer_window_clear_none:
			clear= false;
			break;
		case _rasterizer_window_clear_color:
			clear= true;
			background_color= real_rgb_color_to_pixel32(&global_window_parameters.clear_color);
			break;
		case _rasterizer_window_clear_accumulate:
			clear= true;
			background_color= 0x00004060;
			break;
		default:
			match_unreachable(THIS_FILE, 603);
			break;
		}

		if (clear)
		{
			RASTERIZER_DX8_CALL(IDirect3DDevice8_Clear(global_d3d_device, 0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, background_color, 1.0f, 0));
		}
	}

	rasterizer_profile_end(_rasterizer_profile_old_clear);

	if (fog->atmospheric_maximum_distance==0.0f)
	{
		fog->atmospheric_minimum_distance= parameters->camera.z_far;
		fog->atmospheric_maximum_distance= parameters->camera.z_far*2.0f;
	}
	if (fog->planar_mode==_render_fog_planar_mode_none)
	{
		fog->planar_maximum_distance= 1.0f;
		fog->planar_maximum_depth= 1.0f;
		fog->planar_color= *global_real_rgb_white;
		plane3d_from_point_and_normal(&fog->plane, &parameters->camera.position, &parameters->camera.forward);
	}
	else if (fog->planar_mode==_render_fog_planar_mode_immersed)
	{
		match_assert(THIS_FILE, 643, fog->planar_maximum_distance!=0.0f);
		fog->planar_maximum_depth= 1.0f;
		plane3d_from_point_and_normal(&fog->plane, &parameters->camera.position, &parameters->camera.forward);
		fog->plane.d+= parameters->camera.z_far;
	}

	{
		real vsh_constants__viewproj[4*VSH_CONSTANTS__VIEWPROJ_COUNT];
		real const *world_to_view_matrix= parameters->projection.world_to_view.n[0];
		real const (*projection_matrix)[4]= parameters->projection.projection_matrix;
		short i;
		short j;

		for (j= 0; j<4; j++)
		{
			for (i= 0; i<4; i++)
			{
				vsh_constants__viewproj[j*4 + i]= projection_matrix[0][j]*world_to_view_matrix[i*3 + 0] + projection_matrix[1][j]*world_to_view_matrix[i*3 + 1] + projection_matrix[2][j]*world_to_view_matrix[i*3 + 2];
			}
			vsh_constants__viewproj[j*4 + 3]+= projection_matrix[3][j];
		}
		vsh_constants__viewproj[16]= parameters->camera.position.x;
		vsh_constants__viewproj[17]= parameters->camera.position.y;
		vsh_constants__viewproj[18]= parameters->camera.position.z;
		vsh_constants__viewproj[19]= 2.0f;
		vsh_constants__viewproj[20]= parameters->camera.forward.i;
		vsh_constants__viewproj[21]= parameters->camera.forward.j;
		vsh_constants__viewproj[22]= parameters->camera.forward.k;
		vsh_constants__viewproj[23]= 0.5f;
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__VIEWPROJ_OFFSET, vsh_constants__viewproj, VSH_CONSTANTS__VIEWPROJ_COUNT));
	}

	match_assert(THIS_FILE, 691, global_window_parameters.fog.atmospheric_maximum_distance>=global_window_parameters.fog.atmospheric_minimum_distance);

	{
		real vsh_constants__fog[4*VSH_CONSTANTS__FOG_COUNT];
		real scale= 1.0f/(global_window_parameters.fog.atmospheric_maximum_distance - global_window_parameters.fog.atmospheric_minimum_distance);

		vsh_constants__fog[0]= global_window_parameters.camera.forward.i*scale;
		vsh_constants__fog[1]= global_window_parameters.camera.forward.j*scale;
		vsh_constants__fog[2]= global_window_parameters.camera.forward.k*scale;
		vsh_constants__fog[3]= -(dot_product3d((real_vector3d const *)&global_window_parameters.camera.position, &global_window_parameters.camera.forward) + global_window_parameters.fog.atmospheric_minimum_distance)*scale;
		vsh_constants__fog[4]= global_window_parameters.fog.atmospheric_color.red;
		vsh_constants__fog[5]= global_window_parameters.fog.atmospheric_color.green;
		vsh_constants__fog[6]= global_window_parameters.fog.atmospheric_color.blue;
		vsh_constants__fog[7]= 767.8125f;
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__FOG_OFFSET, vsh_constants__fog, VSH_CONSTANTS__FOG_COUNT));
	}

	{
		real vsh_constants__fakelight[4*VSH_CONSTANTS__FAKELIGHT_COUNT]=
		{
			0.5f, 0.6f, 0.6f, 1.0f,
			0.0f, 0.0f, 1.0f, 0.1f,
			0.4f, 0.4f, 0.4f, 0.0f,
			0.4f, 0.4f, 0.4f, 0.0f
		};

		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__FAKELIGHT_OFFSET, vsh_constants__fakelight, VSH_CONSTANTS__FAKELIGHT_COUNT));
	}

	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_FILLMODE, rasterizer_debug_options.wireframe_enabled ? D3DFILL_WIREFRAME:D3DFILL_SOLID));
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_window_begin failed");
	}

	return true;
}

void rasterizer_window_get_fog(render_fog *fog)
{
	match_assert(THIS_FILE, 750, fog);
	*fog= global_window_parameters.fog;
}

void rasterizer_window_set_fog(render_fog const *fog)
{
}

bool rasterizer_scene_begin(rasterizer_scene_begin_parameters const *parameters)
{
	match_assert(THIS_FILE, 766, parameters);
	global_scene_parameters= *parameters;

	return true;
}

bool rasterizer_scene_end(void)
{
	return true;
}

void rasterizer_render_scene(void)
{
	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_rasterizer);
	render_scene(_render_scene_type_untextured, true, true, false, _render_scene_depth_range_all, 0.0f);
	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_rasterizer);
}

void rasterizer_postprocess_scene(long user_index, bool draw_lens_flares, bool draw_bloom)
{
	if (draw_lens_flares)
	{
		rasterizer_lens_flares_draw();
	}
}

void rasterizer_window_end(void)
{
	match_assert(THIS_FILE, 830, global_d3d_device);
	rasterizer_transparent_geometry_end();
	rasterizer_lights_end();
	rasterizer_debug_end();
	rasterizer_debug_begin();
}

void rasterizer_frame_end(void)
{
	bool success= true;
	short index;

	match_assert(THIS_FILE, 858, global_d3d_device);
	RASTERIZER_DX8_CALL(IDirect3DDevice8_EndScene(global_d3d_device));
	for (index= 0; index<RASTERIZER_MAXIMUM_TEXTURE_STAGES; index++)
	{
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTexture(global_d3d_device, index, NULL));
	}
	for (index= 0; index<RASTERIZER_MAXIMUM_STREAMS; index++)
	{
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, index, NULL, 0));
	}
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetIndices(global_d3d_device, NULL, 0));
	rasterizer_profile_frame_end();
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_frame_end failed");
	}
}

void rasterizer_present(bitmap_data *screenshot_bitmap)
{
	bool success= true;

	match_assert(THIS_FILE, 900, global_d3d_device);
	if (screenshot_bitmap && screenshot_bitmap->base_address)
	{
		rectangle2d bounds= rasterizer_globals.screen_bounds;

		if ((screenshot_bitmap->format==_bitmap_format_a8r8g8b8 || screenshot_bitmap->format==_bitmap_format_x8r8g8b8)
			&& screenshot_bitmap->mipmap_count==0
			&& bounds.x0>=0
			&& bounds.y0>=0
			&& bounds.x1<=screenshot_bitmap->width
			&& bounds.y1<=screenshot_bitmap->height)
		{
			IDirect3DSurface8 *d3d_surface= NULL;
			D3DSURFACE_DESC d3d_surfacedesc;

			RASTERIZER_DX8_CALL(IDirect3DDevice8_GetBackBuffer(global_d3d_device, 0, D3DBACKBUFFER_TYPE_MONO, &d3d_surface));
			RASTERIZER_DX8_CALL(IDirect3DSurface8_GetDesc(d3d_surface, &d3d_surfacedesc));
			if (success && d3d_surfacedesc.Size==d3d_surfacedesc.Width*d3d_surfacedesc.Height*4)
			{
				D3DLOCKED_RECT d3d_locked_rect;

				RASTERIZER_DX8_CALL(IDirect3DSurface8_LockRect(d3d_surface, &d3d_locked_rect, NULL, D3DLOCK_READONLY));
				if (success && d3d_locked_rect.pBits)
				{
					short screen_width= rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
					short screen_height= rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;
					short row;

					match_assert(THIS_FILE, 932, d3d_locked_rect.Pitch==bitmap_format_get_bits_per_pixel(screenshot_bitmap->format)*screen_width/CHAR_BITS);
					for (row= 0; row<screen_height; row++)
					{
						void *destination_pixels= bitmap_2d_address(screenshot_bitmap, bounds.x0, (short)(bounds.y0 + row), 0);
						void const *source_pixels= (byte *)d3d_locked_rect.pBits + d3d_locked_rect.Pitch*row;

						csmemcpy(destination_pixels, source_pixels, d3d_locked_rect.Pitch);
					}
					RASTERIZER_DX8_CALL(IDirect3DSurface8_UnlockRect(d3d_surface));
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
	RASTERIZER_DX8_CALL(IDirect3DDevice8_Present(global_d3d_device, NULL, NULL, window_globals.hWndPresentTarget, NULL));
	rasterizer_globals.frame_index++;
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_present failed");
	}
}

void rasterizer_dispose(void)
{
	if (rasterizer_globals.initialized)
	{
		c_rasterizer_primitive_list::dispose_from_game();
		rasterizer_default_bitmaps_dispose();
		rasterizer_transparent_geometry_dispose();
		rasterizer_vertex_shaders_dispose();
		rasterizer_debug_dispose();
		rasterizer_text_cache_dispose();
		rasterizer_detail_objects_dispose();
		rasterizer_profile_dispose();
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
		rasterizer_globals.initialized= false;
	}
}

void rasterizer_set_vblank_callback(void (*callback)(void const *))
{
	match_vassert(THIS_FILE, 1012, false, "vertical blank callback not supported in DX8");
}

void rasterizer_set_wait_callback(void (*wait_proc)(unsigned long))
{
	match_vassert(THIS_FILE, 1019, false, "wait callback not supported in DX8");
}

bool rasterizer_wait_complete(void)
{
	return true;
}

long rasterizer_vblank_callback(void const *data)
{
	return 1;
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

real rasterizer_distance_to_z_value(real distance, long z_value_type)
{
	return 0.0f;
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

	match_assert(THIS_FILE, 1124, framebuffer_blend_function>=0 && framebuffer_blend_function<NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS);
	match_assert(THIS_FILE, 1125, srcblend_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS]==NONE);
	match_assert(THIS_FILE, 1126, destblend_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS]==NONE);
	match_assert(THIS_FILE, 1127, blendop_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS]==NONE);
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, srcblend_table[framebuffer_blend_function]));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, destblend_table[framebuffer_blend_function]));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, blendop_table[framebuffer_blend_function]));
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_framebuffer_blend_function failed");
	}
}

bool rasterizer_set_texture_bitmap_data(short stage, bitmap_data const *bitmap, real lod_bias)
{
	bool success= true;

	match_assert(THIS_FILE, 1148, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
	if (bitmap && bitmap->base_address)
	{
		void *hardware_format= bitmap->hardware_format;

		if (!hardware_format)
		{
			hardware_format= rasterizer_get_default_bitmap_hardware_format(bitmap);
		}
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetTexture(global_d3d_device, stage, (IDirect3DBaseTexture8*)hardware_format));
	}
	else
	{
		error(_error_silent, "### ERROR rasterizer_set_texture_bitmap_data: invalid bitmap set (stage=%d)", stage);
		success= false;
	}

	return success;
}

bool rasterizer_set_texture_direct(short stage, long bitmap_group_index, short bitmap_index, real lod_bias)
{
	bool success= false;

	match_assert(THIS_FILE, 1182, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
	if (bitmap_group_index!=NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count>0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index%group->bitmaps.count));

			if (bitmap)
			{
				success= rasterizer_set_texture_bitmap_data(stage, bitmap, 0.0f);
			}
		}
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture_direct failed (bitmap %s, index %d, stage %d)", tag_get_name(bitmap_group_index), bitmap_index, stage);
	}

	return success;
}

bool rasterizer_set_texture_direct_non_blocking(short stage, long bitmap_group_index, short bitmap_index, real lod_bias)
{
	return !rasterizer_set_texture_direct(stage, bitmap_group_index, bitmap_index, lod_bias);
}

void rasterizer_set_texture(short stage, short type, short usage, long bitmap_group_index, short bitmap_index, real lod_bias)
{
	bool success= false;

	match_assert(THIS_FILE, 1229, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
	match_assert(THIS_FILE, 1230, type>=0 && type<NUMBER_OF_BITMAP_TYPES);
	match_assert(THIS_FILE, 1231, usage>=0 && usage<NUMBER_OF_BITMAP_USAGES);
	if ((rasterizer_debug_options.bump_mapping || usage!=_bitmap_usage_vector) && bitmap_group_index!=NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count>0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index%group->bitmaps.count));

			if (bitmap->type==type)
			{
				rasterizer_set_texture_bitmap_data(stage, bitmap, 0.0f);
				success= true;
			}
			else
			{
				error(_error_silent, "### ERROR incompatible bitmap type in shader");
			}
		}
	}
	if (!success)
	{
		long default_bitmap_group_index= global_rasterizer_data->default_textures[type].index;

		if (default_bitmap_group_index!=NONE)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(default_bitmap_group_index, usage);

			if (bitmap)
			{
				rasterizer_set_texture_bitmap_data(stage, bitmap, 0.0f);
				success= true;
			}
		}
		if (!success)
		{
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
	rasterizer_set_texture(stage, type, usage, bitmap_group_index, bitmap_index, 0.0f);

	return false;
}

void rasterizer_set_vertex_shader(short vertex_shader_index)
{
	bool success= true;
	unsigned long vertex_shader_handle;

	match_assert(THIS_FILE, 1313, vertex_shader_index>=0);
	match_assert(THIS_FILE, 1314, vertex_shader_index<NUMBER_OF_VERTEX_SHADERS);
	vertex_shader_handle= vertex_shader_table[vertex_shader_index].handle;
	if (vertex_shader_handle!=NONE)
	{
		RASTERIZER_DX8_CALL(IDirect3DDevice8_SetVertexShader(global_d3d_device, (DWORD)vertex_shader_handle));
	}
	else
	{
		error(_error_silent, "### ERROR vertex shader not valid (#%d)", vertex_shader_index);
		success= false;
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_vertex_shader failed");
	}
}

void rasterizer_set_model_skinning(long region_index)
{
	bool success= true;
	long count;
	s_model_skinning_matrix const *matrices= model_skinning_get_region_matrices(global_rasterizer_state.model_skinning, region_index, &count);

	RASTERIZER_DX8_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__NODEMATRIX_OFFSET, matrices, count*3));
}

void rasterizer_set_model_lighting_point_light(long light_index, short point_light_index, rasterizer_model_lighting_constants *lighting_constants)
{
}

void rasterizer_set_model_lighting_distant_light(render_distant_light const *light, short distant_light_index, rasterizer_model_lighting_constants *lighting_constants)
{
	match_assert(THIS_FILE, 1468, lighting_constants);
	if (light)
	{
		lighting_constants->distant_lights[distant_light_index].forward= light->direction;
		lighting_constants->distant_lights[distant_light_index].color= light->color;
	}
	else
	{
		csmemset(&lighting_constants->distant_lights[distant_light_index], 0, sizeof(lighting_constants->distant_lights[distant_light_index]));
	}
}

void rasterizer_set_model_lighting(render_lighting const *lighting)
{
}

void rasterizer_set_frustum_z(real z_near, real z_far)
{
}

void rasterizer_set_stencil_mode(short stencil_mode)
{
}

void rasterizer_set_z_clipping(bool enable, real z_near, real z_far)
{
}

bool rasterizer_allocate_texture(long width, long height, long mipmap_count, long usage, short format, bool linear, void **out_hardware_format)
{
	IDirect3DTexture8 *pTexture= NULL;
	bool success= true;

	match_assert(THIS_FILE, 1615, out_hardware_format);
	match_assert(THIS_FILE, 1616, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_TEXTURE_USAGES));
	if (rasterizer_bitmap_format_to_hardware_format(format, 0, linear)!=NONE)
	{
		RASTERIZER_DX8_CALL(IDirect3DDevice8_CreateTexture(
			global_d3d_device,
			width,
			height,
			mipmap_count+1,
			d3d_texture_usage[usage],
			(D3DFORMAT)rasterizer_bitmap_format_to_hardware_format(format, 0, linear),
			(D3DPOOL)d3d_texture_pool[usage],
			&pTexture));
	}
	success= success && pTexture!=NULL;
	if (success)
	{
		debug_track_nonheap_alloc(pTexture, rasterizer_xbox_bitmap_size_get_pixel_data_size((short)width, (short)height, 1, _bitmap_type_2d, format, linear, (short)mipmap_count), _debug_memory_type_normal, THIS_FILE, 1646, "texture", "2d", NULL);
	}
	*out_hardware_format= pTexture;

	return success;
}

bool rasterizer_allocate_cube_texture(long width, long mipmap_count, long usage, short format, void **out_hardware_format)
{
	IDirect3DCubeTexture8 *pTexture= NULL;
	bool success= true;

	match_assert(THIS_FILE, 1664, out_hardware_format);
	match_assert(THIS_FILE, 1665, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_TEXTURE_USAGES));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_CreateCubeTexture(
		global_d3d_device,
		width,
		mipmap_count+1,
		d3d_texture_usage[usage],
		(D3DFORMAT)rasterizer_bitmap_format_to_hardware_format(format, 0, false),
		(D3DPOOL)d3d_texture_pool[usage],
		&pTexture));
	success= success && pTexture!=NULL;
	if (success)
	{
		debug_track_nonheap_alloc(pTexture, rasterizer_xbox_bitmap_size_get_pixel_data_size((short)width, (short)width, 1, _bitmap_type_cube_map, format, false, (short)mipmap_count), _debug_memory_type_normal, THIS_FILE, 1691, "texture", "cubemap", NULL);
	}
	*out_hardware_format= pTexture;

	return success;
}

bool rasterizer_allocate_volume_texture(long width, long height, long depth, long mipmap_count, long usage, short format, void **out_hardware_format)
{
	IDirect3DVolumeTexture8 *pTexture= NULL;
	bool success= true;

	match_assert(THIS_FILE, 1710, out_hardware_format);
	match_assert(THIS_FILE, 1711, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_TEXTURE_USAGES));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_CreateVolumeTexture(
		global_d3d_device,
		width,
		height,
		depth,
		mipmap_count+1,
		d3d_texture_usage[usage],
		(D3DFORMAT)rasterizer_bitmap_format_to_hardware_format(format, 0, false),
		(D3DPOOL)d3d_texture_pool[usage],
		&pTexture));
	success= success && pTexture!=NULL;
	if (success)
	{
		debug_track_nonheap_alloc(pTexture, rasterizer_xbox_bitmap_size_get_pixel_data_size((short)width, (short)height, (short)depth, _bitmap_type_3d, format, false, (short)mipmap_count), _debug_memory_type_normal, THIS_FILE, 1739, "texture", "volume", NULL);
	}
	*out_hardware_format= pTexture;

	return success;
}

bool rasterizer_allocate_palette(long palette_type, void **out_hardware_format)
{
	match_vassert(THIS_FILE, 1750, false, "### palettes are not supported under dx8");

	return false;
}

bool rasterizer_allocate_index_buffer(long index_count, long usage, void **out_hardware_format)
{
	IDirect3DIndexBuffer8 *pIndexBuffer= NULL;
	bool success= true;
	long buffer_size= index_count*sizeof(word);

	match_assert(THIS_FILE, 1764, out_hardware_format);
	match_assert(THIS_FILE, 1765, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_BUFFER_USAGES));
	RASTERIZER_DX8_CALL(IDirect3DDevice8_CreateIndexBuffer(
		global_d3d_device,
		buffer_size,
		d3d_buffer_usage[usage],
		D3DFMT_INDEX16,
		(D3DPOOL)d3d_buffer_pool[usage],
		&pIndexBuffer));
	success= success && pIndexBuffer!=NULL;
	if (success)
	{
		debug_track_nonheap_alloc(pIndexBuffer, buffer_size, _debug_memory_type_normal, THIS_FILE, 1783, "indexbuffer", NULL, NULL);
	}
	*out_hardware_format= pIndexBuffer;

	return success;
}

bool rasterizer_allocate_vertex_buffer(long vertex_count, long vertex_size, long extra_size, long usage, void **out_hardware_format)
{
	IDirect3DVertexBuffer8 *pVertexBuffer= NULL;
	bool success= true;
	long buffer_size= vertex_count*vertex_size + extra_size;

	match_assert(THIS_FILE, 1804, global_d3d_device);
	match_assert(THIS_FILE, 1805, out_hardware_format);
	match_assert(THIS_FILE, 1806, usage>=0 && usage<NUMBER_OF_RASTERIZER_BUFFER_USAGES);
	RASTERIZER_DX8_CALL(IDirect3DDevice8_CreateVertexBuffer(
		global_d3d_device,
		buffer_size,
		d3d_buffer_usage[usage],
		0,
		(D3DPOOL)d3d_buffer_pool[usage],
		&pVertexBuffer));
	success= success && pVertexBuffer!=NULL;
	if (success)
	{
		debug_track_nonheap_alloc(pVertexBuffer, buffer_size, _debug_memory_type_normal, THIS_FILE, 1824, "vertex buffer", "", NULL);
	}
	*out_hardware_format= pVertexBuffer;

	return success;
}

void rasterizer_deallocate_texture(void *hardware_format)
{
	match_assert(THIS_FILE, 1836, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 1837);
	if (hardware_format)
	{
		IDirect3DBaseTexture8_Release((IDirect3DBaseTexture8 *)hardware_format);
		hardware_format= NULL;
	}
}

void rasterizer_deallocate_palette(void *hardware_format)
{
	match_vassert(THIS_FILE, 1846, false, "### palettes are not supported under dx8");
}

void rasterizer_deallocate_index_buffer(void *hardware_format)
{
	match_assert(THIS_FILE, 1854, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 1855);
	if (hardware_format)
	{
		IDirect3DIndexBuffer8_Release((IDirect3DIndexBuffer8 *)hardware_format);
		hardware_format= NULL;
	}
}

void rasterizer_deallocate_vertex_buffer(void *hardware_format)
{
	match_assert(THIS_FILE, 1864, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 1865);
	if (hardware_format)
	{
		IDirect3DVertexBuffer8_Release((IDirect3DVertexBuffer8 *)hardware_format);
		hardware_format= NULL;
	}
}

long rasterizer_palette_type_get_data_size(long palette_type)
{
	match_vassert(THIS_FILE, 1874, false, "### palettes are not supported under dx8");

	return 0;
}

void rasterizer_set_target(short rasterizer_target, short mipmap_index, bool use_z)
{
	match_vassert(THIS_FILE, 1886, false, "### multiple render targets are not supported under dx8");
}

void *rasterizer_get_target(short rasterizer_target, short mipmap_index)
{
	match_vassert(THIS_FILE, 1895, false, "### multiple render targets are not supported under dx8");

	return NULL;
}

void rasterizer_set_target_as_texture(short stage, short rasterizer_target, short max_mipmap)
{
	match_vassert(THIS_FILE, 1905, false, "### multiple render targets are not supported under dx8");
}

void rasterizer_secondary_render_target_debug(rectangle2d const *bounds)
{
	match_vassert(THIS_FILE, 1913, false, "### multiple render targets are not supported under dx8");
}

unsigned long rasterizer_insert_fence(void)
{
	return 0;
}

void rasterizer_block_on_fence(unsigned long fence)
{
}

unsigned long rasterizer_sample_hack_palette(long palette_index, long entry)
{
	match_vassert(THIS_FILE, 1964, false, "palette hack invalid");

	return 0;
}

long rasterizer_build_hack_palette(unsigned long *palette_data)
{
	return NONE;
}

void rasterizer_set_hack_palette(long stage_index, long palette_index)
{
	match_vassert(THIS_FILE, 1951, false, "palette hack invalid");
}

void rasterizer_unset_hack_palette(long stage_index)
{
	match_vassert(THIS_FILE, 1957, false, "palette hack invalid");
}
