/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include <stdio.h> /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_system_memory.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "editor/editor_stubs.h"
#include "game/game_globals.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_fullscreen_passes.h"
#include "rasterizer/dx9/rasterizer_dx9_lens_flares.h"
#include "rasterizer/dx9/rasterizer_dx9_main.h"
#include "rasterizer/dx9/rasterizer_dx9_particles.h"
#include "rasterizer/dx9/rasterizer_dx9_porn_dof.h"
#include "rasterizer/dx9/rasterizer_dx9_screen_effect.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_dynamic_reflect.h"
#include "rasterizer/rasterizer_fog.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/rasterizer_occlusion.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_screen_effects.h"
#include "rasterizer/rasterizer_settings.h"
#include "rasterizer/rasterizer_stipple.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "rasterizer/xbox/rasterizer_xbox_fog.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "rasterizer/xbox/rasterizer_xbox_screen_effect.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry_old.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders_initialize.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_prt.h"
#include "render/render_texture_camera.h"
#include "render/render_weather.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "scenario/scenario_fog.h"
#include "scenario/scenario_interpolators.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/files.h"

#include <math.h>
#include <oleauto.h>
#include <string.h>

#include "architect/h2alang/h2alang.h"
#include "rasterizer/dx9/d3dx9_interfaces.h"
#ifndef TAG_BUILD
#include "bink/bink_playback.h"
#include "networking/network_configuration.h"
#include "networking/transport/winsockx.h"
#endif

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_main.cpp"

enum
{
	k_rasterizer_e3_hack_palette_count = 32,
	RASTERIZER_MAX_NESTED_WINDOW_DEPTH = 2,
	k_max_texture_stages = 8,
	RASTERIZER_MAXIMUM_TEXTURE_STAGES = 4,
	k_index_buffer_index_count = 0x40000,
	k_maximum_d3d_buffer_count = 100000,
	MAXIMUM_NODES_PER_RENDER_MODEL_SECTION = 40,
	NUMBER_OF_RASTERIZER_BUFFER_USAGES = 3
};

enum
{
	VSH_CONSTANTS__WINDOW_COUNT = 12,
	VSH_CONSTANTS__NODE_MATRICES_START_INDEX = 50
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

/* Two flags of the command line that shell.h does not have. What they are called is not in the program; these names are after their effect. */
enum
{
	_shell_command_line_flag_d3d9_ex = 3,
	_shell_command_line_flag_software_vertex_processing = 4
};

/* ---------- macros */

#define RASTERIZER_DX9_CALL_NAMED(name, call) \
	do \
	{ \
		RASTERIZER_DX9_CALL_STRING(call, name); \
	} while (0)

#define RASTERIZER_DX9_CREATE(name, call) \
	do \
	{ \
		RASTERIZER_DX9_CALL_NAMED(name, call); \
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

#ifdef TAG_BUILD
#define SAVED_DISPLAY_SETTINGS (*(DEVMODEW *)rasterizer_globals.saved_display_settings)
#else
#define SAVED_DISPLAY_SETTINGS (*(DEVMODEA *)rasterizer_globals.saved_display_settings)
#endif

#define IS_POWER_OF_2(value) (!((value) & ((value) - 1)) && (value))

/* that of animations/codecs/compression_tools.h */
inline void sse_prefetch(void const *address)
{
}

/* ---------- types */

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

struct s_rasterizer_unlit_vertex
{
	real_point3d position;
	real_point2d texcoord;
	D3DCOLOR color;
};

/* 0x400 bytes that nothing uses. What it was, and so its name and that of its member, are guesses. */
class c_unused_shader_constant_cache
{
public:
	c_unused_shader_constant_cache()
	{
	}

private:
	unsigned long m_values[256];
};

/* What the file needs of the interfaces of Windows Management Instrumentation, which no header that is set up declares. */
struct IWbemClassObject : public IUnknown
{
	STDMETHOD(GetQualifierSet)(void **qualifier_set)= 0;
	STDMETHOD(Get)(LPCWSTR name, long flags, VARIANT *value, long *type, long *flavor)= 0;
};

struct IEnumWbemClassObject : public IUnknown
{
	STDMETHOD(Reset)(void)= 0;
	STDMETHOD(Next)(long timeout, ULONG count, IWbemClassObject **objects, ULONG *returned)= 0;
};

struct IWbemServices : public IUnknown
{
	STDMETHOD(unused3)(void)= 0;
	STDMETHOD(unused4)(void)= 0;
	STDMETHOD(unused5)(void)= 0;
	STDMETHOD(unused6)(void)= 0;
	STDMETHOD(unused7)(void)= 0;
	STDMETHOD(unused8)(void)= 0;
	STDMETHOD(unused9)(void)= 0;
	STDMETHOD(unused10)(void)= 0;
	STDMETHOD(unused11)(void)= 0;
	STDMETHOD(unused12)(void)= 0;
	STDMETHOD(unused13)(void)= 0;
	STDMETHOD(unused14)(void)= 0;
	STDMETHOD(unused15)(void)= 0;
	STDMETHOD(unused16)(void)= 0;
	STDMETHOD(unused17)(void)= 0;
	STDMETHOD(CreateInstanceEnum)(BSTR filter, long flags, void *context, IEnumWbemClassObject **enumerator)= 0;
};

struct IWbemLocator : public IUnknown
{
	STDMETHOD(ConnectServer)(BSTR network_resource, BSTR user, BSTR password, BSTR locale, long security_flags, BSTR authority, void *context, IWbemServices **services)= 0;
};

typedef HRESULT (WINAPI *co_set_proxy_blanket_proc)(IUnknown *proxy, DWORD authentication_service, DWORD authorization_service, OLECHAR *server_principal_name, DWORD authentication_level, DWORD impersonation_level, void *authentication_information, DWORD capabilities);

/* ---------- prototypes */

/* functions of files that have no header for them yet; the names are ours */
extern "C" extern GUID const CLSID_WbemLocator;
extern "C" extern GUID const IID_IWbemLocator;
void rasterizer_vertex_shaders_reset(void);
void rasterizer_widgets_initialize(void);
void rasterizer_text_initialize(void);
void rasterizer_dynavobgeom_initialize(void);
void texture_cache_get_created_textures(bitmap_data ***textures, unsigned long *count);
void rasterizer_loading_finish(void);
bool rasterizer_loading_screen_active(void);
bool rasterizer_loading_in_loading_thread(void);
void rasterizer_dynavobgeom_dispose(void);
void rasterizer_vertex_shaders_unused_dispose(void);
void rasterizer_widgets_dispose(void);
void rasterizer_text_dispose(void);

bool rasterizer_get_video_support(void);
static HWND rasterizer_window_initialize(void);
static bool rasterizer_device_initialize(rasterizer_device_parameters const *parameters, bool reset);
static int __cdecl compare_textures_by_last_use(void const *a, void const *b);
long d3d_format_get_bits_per_pixel(D3DFORMAT format);
void rasterizer_debug_frame_usage(bool enable);
static void rasterizer_report_texture_usage(void);
static void rasterizer_preload_shaders_initialize(void);
static void rasterizer_preload_shaders_dispose(void);
static void rasterizer_preload_textures_end(void);
void rasterizer_preload_created_textures(void);
static unsigned long rasterizer_preload_textures(bitmap_data *const *textures, unsigned long texture_count, long maximum_bytes, long *running_byte_total);
void rasterizer_preload_texture_later(bitmap_data *bitmap);
static void rasterizer_preload_queued_textures(void);
void rasterizer_preload_textures_for_time(unsigned long milliseconds);
static void rasterizer_setup_window(rasterizer_window_begin_parameters const *parameters);
void rasterizer_window_get_fog(s_render_fog *fog);
void rasterizer_window_set_fog(s_render_fog const *fog);
static void rasterizer_get_bloom_values(real *brightness, real *overbright);
static void rasterizer_display_dirty_message(void);
bool rasterizer_restore_display_settings(DWORD flags);
static bool rasterizer_dump_surface_to_bmp_file_safe(IDirect3DSurface9 *surface, char const *file_name);
static bool rasterizer_primary_targets_initialize(void);
static bool rasterizer_secondary_targets_initialize(void);
static void rasterizer_primary_targets_dispose(void);
static void rasterizer_secondary_targets_dispose(void);
void rasterizer_restore_windows_vertex_shader_constants(void);
void rasterizer_set_frustum_z(real z_near, real z_far);
void rasterizer_surface_clear(void const *surface, unsigned long color);
void rasterizer_surface_set_pixel(void const *surface, long width, long height, long pitch, void *data, long x, long y, unsigned long color);
void rasterizer_surface_unlock(void const *surface);
void rasterizer_dump_surface_to_file(void const *surface, char *file_name, rectangle2d *bounds);
static void rasterizer_shader_submit_and_render_to_target_draw_all_mipmaps(long rasterizer_target);
static bool draw_all_mipmaps_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);

#ifndef TAG_BUILD
extern "C"
{
	/* PCCompat.dll, which measures the machine; the types of the parameters are after what is passed */
	__declspec(dllimport) HRESULT WINAPI PCC_SetVinceOptions(void *unused0, void *unused1, WCHAR const *application_name);
	__declspec(dllimport) HRESULT WINAPI PCC_Initialize(IUnknown *d3d, WCHAR const *application_name, WCHAR const *resource_file_name, DWORD unused3, DWORD language, DWORD unused5);
	__declspec(dllimport) HRESULT WINAPI PCC_Evaluate(void);
	__declspec(dllimport) HRESULT WINAPI PCC_GetBooleanProperty(WCHAR const *name, long *value);
	__declspec(dllimport) HRESULT WINAPI PCC_GetIntegerProperty(WCHAR const *name, long *value);
	__declspec(dllimport) HRESULT WINAPI PCC_GetFloatProperty(WCHAR const *name, double *value);
	__declspec(dllimport) HRESULT WINAPI PCC_ShowMessages(HWND window, long *can_run);
	__declspec(dllimport) HRESULT WINAPI PCC_Uninitialize(void);

	__declspec(dllimport) HRESULT WINAPI DwmEnableComposition(UINT composition_action);
	BOOL WINAPI WTSRegisterSessionNotification(HWND window, DWORD flags);

	HRESULT WINAPI XLiveRender(void);
	HRESULT WINAPI XLiveOnResetDevice(void *presentation_parameters);
}

extern bool global_panorama_enabled; /* networking/transport/transport.h */
extern bool global_panorama_initialized;
extern long shell_exit_code; /* shell/shell_windows.cpp */

void position_window(void);
static LRESULT CALLBACK blackness_window_proc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
static void rasterizer_blackness_window_initialize(void);
#endif

/* ---------- globals */

static DWORD const d3d_texture_usage[NUMBER_OF_RASTERIZER_TEXTURE_USAGES]= { 0, D3DUSAGE_RENDERTARGET, D3DUSAGE_DEPTHSTENCIL, 0 };
static D3DPOOL const d3d_texture_pool[NUMBER_OF_RASTERIZER_TEXTURE_USAGES]= { D3DPOOL_MANAGED, D3DPOOL_DEFAULT, D3DPOOL_DEFAULT, D3DPOOL_MANAGED };
static DWORD const d3d_buffer_usage[NUMBER_OF_RASTERIZER_BUFFER_USAGES]= { D3DUSAGE_WRITEONLY, D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC, D3DUSAGE_WRITEONLY };
static D3DPOOL const d3d_buffer_pool[NUMBER_OF_RASTERIZER_BUFFER_USAGES]= { D3DPOOL_MANAGED, D3DPOOL_MANAGED, D3DPOOL_MANAGED };

/* The extended device of Vista has no managed resources. */
static DWORD const d3d_ex_texture_usage[NUMBER_OF_RASTERIZER_TEXTURE_USAGES]= { 0, D3DUSAGE_RENDERTARGET, D3DUSAGE_DEPTHSTENCIL, 0 };
static D3DPOOL const d3d_ex_texture_pool[NUMBER_OF_RASTERIZER_TEXTURE_USAGES]= { D3DPOOL_DEFAULT, D3DPOOL_DEFAULT, D3DPOOL_DEFAULT, D3DPOOL_DEFAULT };
static DWORD const d3d_ex_buffer_usage[NUMBER_OF_RASTERIZER_BUFFER_USAGES]= { D3DUSAGE_WRITEONLY, D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC, D3DUSAGE_WRITEONLY };
static D3DPOOL const d3d_ex_buffer_pool[NUMBER_OF_RASTERIZER_BUFFER_USAGES]= { D3DPOOL_DEFAULT, D3DPOOL_DEFAULT, D3DPOOL_DEFAULT };

static D3DVERTEXELEMENT9 const global_d3d_vd_source[]=
{
	{ 0, 0, D3DDECLTYPE_SHORT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
	D3DDECL_END()
};
static char const global_d3d_vs_prime_source[]= "float4 main(float4 pos : POSITION) : POSITION { return pos; }";

extern HANDLE g_rasterizer_loading_thread;

static DWORD const *texture_usage_flags;
static D3DPOOL const *texture_usage_pools;
DWORD const *buffer_usage_flags;
D3DPOOL const *buffer_usage_pools;
bool g_rasterizer_report_shader_code;
static bool g_report_texture_usage;
bool g_rasterizer_stencil_in_use;
s_rasterizer_bloom_globals *rasterizer_bloom_globals;
IDirect3D9Ex *global_d3d_object;
IDirect3DDevice9 *global_d3d_device;
D3DCAPS9 global_d3d_caps;
long current_vertex_shader_index= NONE;
static rectangle2d dirty_message_bounds;
static byte const *dirty_message;
static long dirty_message_pixel_intensity_scale;
#ifndef TAG_BUILD
static HWND blackness_hwnd;
#endif
static short last_texture_width;
static short last_texture_height;
IDirect3DSurface9 *global_d3d_surface_screenshot;
long _cull_front;
long _cull_back;
static long current_model_skinning_region_index;
static short current_stencil_mode= NONE;
static long global_e3_hack_palette_last_set_index= NONE;
static long g_rasterizer_e3_hack_palette_count;
D3DMULTISAMPLE_TYPE g_rasterizer_multisample_type;
DWORD g_rasterizer_multisample_quality;
IDirect3DSurface9 *global_d3d_surface_render_primary;
IDirect3DSurface9 *global_d3d_surface_render_z;
IDirect3DSurface9 *global_d3d_surface_render_z_as_target_z;
IDirect3DTexture9 *global_d3d_texture_render_resolved;
IDirect3DSurface9 *global_d3d_surface_render_resolved;
static IDirect3DTexture9 *global_d3d_backbuffer_snapshot;
IDirect3DTexture9 *global_d3d_texture_z_as_target;
IDirect3DSurface9 *global_d3d_surface_z_as_target;
long g_sun_glow_target_height;
long g_sun_glow_target_width;
IDirect3DTexture9 *global_d3d_texture_sun_glow_primary;
IDirect3DSurface9 *global_d3d_surface_sun_glow_primary;
IDirect3DTexture9 *global_d3d_texture_sun_glow_secondary;
IDirect3DSurface9 *global_d3d_surface_sun_glow_secondary;
IDirect3DTexture9 *global_d3d_texture_motion_sensor;
IDirect3DSurface9 *global_d3d_surface_motion_sensor;

/* Nothing creates these anymore. */
static IDirect3DCubeTexture9 *global_d3d_texture_dynamic_cubemap;
static IDirect3DSurface9 *global_d3d_surface_dynamic_cubemap[6];
static IDirect3DSurface9 *global_d3d_surface_dynamic_cubemap_z;

static long const palette_type_entry_counts[NUMBER_OF_RASTERIZER_PALETTE_TYPES]= { 32, 64, 128, 256 };

struct pixel_shader pixel_shader;

/* The buffers of the geometry, which pc_texture_cache.cpp preloads. The names are made up. */
IDirect3DVertexBuffer9 *global_d3d_vertex_buffers[k_maximum_d3d_buffer_count];
IDirect3DIndexBuffer9 *global_d3d_index_buffers[k_maximum_d3d_buffer_count];
long global_d3d_vertex_buffer_count;
long global_d3d_index_buffer_count;
long g_index_buffer_next_index;

/* Nothing uses it; only its constructor is in the program. */
static c_unused_shader_constant_cache unused_shader_constant_cache;
c_shader_constant_cache<k_rasterizer_vertex_shader_constant_count> global_vertex_shader_constant_cache;
c_shader_constant_cache<k_rasterizer_pixel_shader_constant_count> global_pixel_shader_constant_cache;
static real window_vertex_shader_constants[4*VSH_CONSTANTS__WINDOW_COUNT];
static IDirect3DVertexDeclaration9 *global_d3d_vd_prime;
static IDirect3DVertexShader9 *global_d3d_vs_prime;
IDirect3DPixelShader9 *global_d3d_ps_white;
static unsigned long *global_e3_hack_palettes[k_rasterizer_e3_hack_palette_count];

/* ---------- code */

#ifdef TAG_BUILD
/* Nothing calls this; what it asks is not known. */
bool rasterizer_get_video_support(void)
{
	bool supported= true;

	return supported;
}
#else
/* Asks PCCompat.dll about the machine. False if the game cannot run on it, or if the user does not want to after its messages. */
bool rasterizer_get_video_support(void)
{
	long can_run= 0;
	HRESULT hr= PCC_SetVinceOptions(NULL, NULL, L"Halo2");
	bool success= SUCCEEDED(hr);

	if (success)
	{
		hr= PCC_Initialize(global_d3d_object, L"Halo2", L"Resource.dll", 0, MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US), 0);
		success= SUCCEEDED(hr);
	}
	if (success)
	{
		hr= PCC_Evaluate();
		success= SUCCEEDED(hr);
	}
	if (success)
	{
		hr= PCC_GetBooleanProperty(L"VideoDeviceSupportsHardwareTnL", &g_system_capabilities.hardware_vertex_processing);
		success= SUCCEEDED(hr);
	}
	if (success)
	{
		hr= PCC_GetIntegerProperty(L"VideoDeviceSupportedPixelShaderVersion", &g_system_capabilities.pixel_shader_version);
		success= SUCCEEDED(hr);
	}
	if (success)
	{
		hr= PCC_GetIntegerProperty(L"SystemMemory", &g_system_capabilities.system_memory);
		success= SUCCEEDED(hr);
	}
	if (success)
	{
		hr= PCC_GetIntegerProperty(L"CpuMaxSpeed", &g_system_capabilities.cpu_speed);
		success= SUCCEEDED(hr);
	}
	if (success)
	{
		long logical_core_count;

		hr= PCC_GetIntegerProperty(L"CpuLogicalCores", &logical_core_count);
		g_system_capabilities.cpu_speed*= logical_core_count;
		success= SUCCEEDED(hr);
	}
	if (success)
	{
		hr= PCC_GetBooleanProperty(L"CinematicShadow", &g_system_capabilities.cinematic_shadow);
		success= SUCCEEDED(hr);
	}
	if (success)
	{
		hr= PCC_GetBooleanProperty(L"AllowVsync", &g_system_capabilities.allow_vsync);
		success= SUCCEEDED(hr);
	}
	if (success)
	{
		hr= PCC_GetFloatProperty(L"CPUScore", &g_system_capabilities.performance_rating);
		success= SUCCEEDED(hr);
	}
	if (success)
	{
		hr= PCC_GetFloatProperty(L"D3DScore", &g_system_capabilities.d3d_score);
		success= SUCCEEDED(hr);
	}
	if (success)
	{
		hr= PCC_GetFloatProperty(L"DiskScore", &g_system_capabilities.disk_score);
		success= SUCCEEDED(hr);
	}
	if (success)
	{
		hr= PCC_GetFloatProperty(L"GraphicsScore", &g_system_capabilities.graphics_score);
		success= SUCCEEDED(hr);
	}
	if (success)
	{
		hr= PCC_GetFloatProperty(L"MemoryScore", &g_system_capabilities.memory_score);
		success= SUCCEEDED(hr);
	}
	if (success)
	{
		hr= PCC_GetFloatProperty(L"SystemScore", &g_system_capabilities.system_score);
		success= SUCCEEDED(hr);
	}
	if (success)
	{
		rasterizer_get_adapter_memory_size((long *)&g_system_capabilities.video_memory_size);
		/* The original checks the previous HRESULT again, ignoring the memory query result. */
		success= SUCCEEDED(hr);
		if (g_system_capabilities.video_memory_size < 0x20000000)
		{
			g_system_capabilities.video_memory_size= 0x20000000;
		}
	}
	if (success)
	{
		PCC_ShowMessages(NULL, &can_run);
	}
	PCC_Uninitialize();

	if (FAILED(hr) || g_system_capabilities.pixel_shader_version < 2 || !can_run)
	{
		success= false;
	}

	return success;
}
#endif

bool rasterizer_is_windowed(void)
{
	return rasterizer_globals.display_mode == _rasterizer_display_mode_windowed;
}

DWORD rasterizer_get_window_style(long display_mode, DWORD *extended_style)
{
	if (extended_style)
	{
		*extended_style= 0;
	}

	if (display_mode == _rasterizer_display_mode_windowed)
	{
		if (shell_application_type() == _shell_application_editor)
		{
			return WS_OVERLAPPEDWINDOW;
		}
		else
		{
			return WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
		}
	}
	else if (display_mode == _rasterizer_display_mode_borderless)
	{
		if (extended_style)
		{
			*extended_style= WS_EX_TOPMOST;
		}

		return WS_POPUP;
	}
	else
	{
		return 0;
	}
}

bool rasterizer_is_initialized(void)
{
	return global_d3d_device != NULL;
}

bool rasterizer_preinitialize(void)
{
	return true;
}

/* Fits the interface, which is made for 1920 x 1200, into the size of the window. */
void rasterizer_set_resolution(long width, long height)
{
	short offset_x= 0;
	short offset_y= 0;
	short border_x= 8;
	short border_y= 8;
	real aspect_scale= 1.0f;
	real scale= 1.0f;

	offset_y= 0;
	aspect_scale= height / 1200.0f;
	offset_x= (short)((aspect_scale * 1920.0f - width) * 0.5f);
	rasterizer_globals_set_bounds(width, height, border_x, border_y, offset_x, offset_y, aspect_scale, scale);
	rasterizer_globals.display_width= (short)width;
	rasterizer_globals.display_height= (short)height;
	rasterizer_globals_unused(NONE, NONE);
	render_set_quality(rasterizer_settings_get_level_of_detail());

	long aspect_ratio= rasterizer_settings_get_screen_aspect_ratio();

	rasterizer_globals.widescreen= aspect_ratio == 1 || aspect_ratio == 2;
}

/* The memory of the video controller. Nothing calls this. */
HRESULT rasterizer_get_adapter_memory_size(long *megabytes)
{
	*megabytes= 64;

	HRESULT hr= S_OK;
	IWbemLocator *pIWbemLocator= NULL;
	IWbemServices *pIWbemServices= NULL;
	BSTR namespace_name= NULL;

	CoInitialize(NULL);
	hr= CoCreateInstance(CLSID_WbemLocator, NULL, CLSCTX_INPROC_SERVER, IID_IWbemLocator, (void **)&pIWbemLocator);

	if (SUCCEEDED(hr) && pIWbemLocator)
	{
		namespace_name= SysAllocString(L"\\\\.\\root\\cimv2");
		hr= pIWbemLocator->ConnectServer(namespace_name, NULL, NULL, NULL, 0, NULL, NULL, &pIWbemServices);

		if (SUCCEEDED(hr) && pIWbemServices)
		{
			HMODULE ole32= NULL;

			ole32= LoadLibraryW(L"ole32.dll");
			if (ole32)
			{
				co_set_proxy_blanket_proc set_proxy_blanket= NULL;

				set_proxy_blanket= (co_set_proxy_blanket_proc)GetProcAddress(ole32, "CoSetProxyBlanket");
				if (set_proxy_blanket)
				{
					set_proxy_blanket(pIWbemServices, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, NULL, RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, NULL, 0);
				}
				FreeLibrary(ole32);
			}

			IEnumWbemClassObject *pEnumProcessorDevs= NULL;
			BSTR class_name= NULL;

			class_name= SysAllocString(L"Win32_VideoController");
			hr= pIWbemServices->CreateInstanceEnum(class_name, 0, NULL, &pEnumProcessorDevs);

			if (SUCCEEDED(hr) && pEnumProcessorDevs)
			{
				IWbemClassObject *pProcessorDev= NULL;
				DWORD uReturned= 0;
				BSTR property_name= NULL;

				pEnumProcessorDevs->Reset();
				hr= pEnumProcessorDevs->Next(5000, 1, &pProcessorDev, &uReturned);

				if (SUCCEEDED(hr) && uReturned != 0 && pProcessorDev)
				{
					VARIANT var;

					property_name= SysAllocString(L"AdapterRAM");
					hr= pProcessorDev->Get(property_name, 0, &var, NULL, NULL);
					if (SUCCEEDED(hr))
					{
						*megabytes= var.lVal;
					}
					if (property_name)
					{
						SysFreeString(property_name);
					}
				}

				if (pProcessorDev)
				{
					pProcessorDev->Release();
					pProcessorDev= NULL;
				}
			}

			if (class_name)
			{
				SysFreeString(class_name);
			}

			if (pEnumProcessorDevs)
			{
				pEnumProcessorDevs->Release();
				pEnumProcessorDevs= NULL;
			}
		}

		if (namespace_name)
		{
			SysFreeString(namespace_name);
		}

		if (pIWbemServices)
		{
			pIWbemServices->Release();
			pIWbemServices= NULL;
		}
	}

	if (pIWbemLocator)
	{
		pIWbemLocator->Release();
		pIWbemLocator= NULL;
	}

	CoUninitialize();

	return hr;
}

/* the entry of the table in game.cpp; the name is a guess */
void rasterizer_initialize_subsystem(void)
{
	rasterizer_initialize();
}

bool rasterizer_initialize(void)
{
	bool success= true;
	HWND hwnd= NULL;

	if (!rasterizer_globals.initialized && shell_application_type())
	{
		{
#ifdef TAG_BUILD
			OSVERSIONINFOW os_version;

			os_version.dwOSVersionInfoSize= sizeof(os_version);
			if (GetVersionExW(&os_version))
#else
			OSVERSIONINFOA os_version;

			os_version.dwOSVersionInfoSize= sizeof(os_version);
			if (GetVersionExA(&os_version))
#endif
			{
				if (os_version.dwMajorVersion >= 6)
				{
					rasterizer_globals.use_d3d9_ex= true;
				}
				else
				{
					error(_error_silent, "### ERROR this machine isn't vista!");
					main_exit_game();
					success= false;
				}
			}
		}

		if (success)
		{
			HMODULE d3d9= LoadLibraryW(L"d3d9");

			if (d3d9)
			{
				*(FARPROC *)&rasterizer_globals.Direct3DCreate9Ex= GetProcAddress(d3d9, "Direct3DCreate9Ex");
				if (rasterizer_globals.Direct3DCreate9Ex)
				{
				}
				else
				{
					error(_error_silent, "### ERROR failed to obtain Direct3DCreate9Ex function pointer");
					main_exit_game();
					success= false;
				}
			}
			else
			{
				error(_error_silent, "### ERROR failed to dynamically load d3d9.dll");
				main_exit_game();
				success= false;
			}
		}

		if (!shell_command_line_flag_is_set((e_shell_command_line_flag)_shell_command_line_flag_d3d9_ex))
		{
			rasterizer_globals.use_d3d9_ex= false;
		}

		if (success)
		{
			if (rasterizer_globals.use_d3d9_ex)
			{
				match_assert(THIS_FILE, 964, rasterizer_globals.Direct3DCreate9Ex);
				if (FAILED(rasterizer_globals.Direct3DCreate9Ex(D3D9_SDK_VERSION, &global_d3d_object)))
				{
					error(_error_silent, "### ERROR failed to create D3D object with the Ex version of D3D");
					main_exit_game();
					success= false;
				}
			}
			else
			{
				global_d3d_object= (IDirect3D9Ex *)Direct3DCreate9(D3D9_SDK_VERSION);
			}

			if (!global_d3d_object)
			{
				error(_error_log, "### ERROR failed to create D3D object");
				success= false;
			}
		}

		if (success)
		{
			if (rasterizer_globals.use_d3d9_ex)
			{
				texture_usage_flags= d3d_ex_texture_usage;
				texture_usage_pools= d3d_ex_texture_pool;
				buffer_usage_flags= d3d_ex_buffer_usage;
				buffer_usage_pools= d3d_ex_buffer_pool;
			}
			else
			{
				texture_usage_flags= d3d_texture_usage;
				texture_usage_pools= d3d_texture_pool;
				buffer_usage_flags= d3d_buffer_usage;
				buffer_usage_pools= d3d_buffer_pool;
			}

			if (shell_command_line_flag_is_set((e_shell_command_line_flag)_shell_command_line_flag_software_vertex_processing))
			{
				g_system_capabilities.hardware_vertex_processing= false;
			}
		}

		if (success)
		{
			rasterizer_globals_initialize();
#ifdef TAG_BUILD
			rasterizer_settings_initialize(false);
#else
			rasterizer_settings_initialize(true);
#endif

			if (game_in_editor())
			{
				rasterizer_globals.display_mode= _rasterizer_display_mode_windowed;
			}
			if (shell_command_line_flag_is_set((e_shell_command_line_flag)_shell_command_line_flag_windowed))
			{
				rasterizer_globals.display_mode= _rasterizer_display_mode_windowed;

				long mode= _rasterizer_display_mode_windowed;

				rasterizer_settings_set_display_mode(&mode);
			}
			if (rasterizer_globals.display_mode == _rasterizer_display_mode_fullscreen)
			{
				rasterizer_globals.display_mode= _rasterizer_display_mode_borderless;
			}

			hwnd= rasterizer_window_initialize();
			success= hwnd != NULL;
		}

		success= success && rasterizer_device_initialize((rasterizer_device_parameters const *)&rasterizer_debug_options, false);
		if (success)
		{
			rasterizer_shader_submit_initialize();
			rasterizer_shader_submit_reset();
			rasterizer_stipple_initialize();
			rasterizer_submit_initialize();
			rasterizer_dynavobgeom_initialize();
			rasterizer_screen_effect_initialize();
			rasterizer_text_initialize();
			rasterizer_widgets_initialize();
			rasterizer_porn_dof_initialize();
			rasterizer_vertex_shaders_reset();
			render_weather_create_pixel_shaders();
			csmemset(global_e3_hack_palettes, 0, sizeof(global_e3_hack_palettes));
			rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
			rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
			rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
			rasterizer_submit_renderstate(D3DRS_ALPHAREF, 0);
			rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ZERO);
			rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			rasterizer_submit_renderstate(D3DRS_FOGENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_LIGHTING, FALSE);
			rasterizer_submit_renderstate(D3DRS_SPECULARENABLE, TRUE);
		}

		if (success)
		{
			rasterizer_memory_initialize();
			SYSTEM_DEBUG_MEMORY("after rasterizer_memory_initialize()", 1119);
		}

		success= success && rasterizer_primary_targets_initialize();
		success= success && rasterizer_particles_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_primary_targets_initialize()", 1125);
		success= success && rasterizer_secondary_targets_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_secondary_targets_initialize()", 1129);
		success= success && rasterizer_targets_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_targets_initialize()", 1133);
		success= success && rasterizer_default_bitmaps_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_default_bitmaps_initialize()", 1137);
		success= success && rasterizer_transparent_geometry_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_transparent_geometry_initialize()", 1141);
		success= success && rasterizer_vertex_shaders_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_vertex_shaders_initialize()", 1145);
		success= success && rasterizer_debug_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_debug_initialize()", 1149);
		success= success && rasterizer_text_cache_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_text_cache_initialize()", 1156);
		success= success && rasterizer_profile_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_profile_initialize()", 1163);
		success= success && rasterizer_dynamic_reflect_initialize();
		SYSTEM_DEBUG_MEMORY("after rasterizer_dynamic_reflect_initialize()", 1167);

		if (success)
		{
			rasterizer_preload_shaders_initialize();
		}

		if (success)
		{
			rasterizer_cinematics_initialize();
			SYSTEM_DEBUG_MEMORY("after rasterizer_cinematics_initialize()", 1182);
			geometry_cache_new();
			SYSTEM_DEBUG_MEMORY("after geometry_cache_new()", 1185);
			texture_cache_new();
			SYSTEM_DEBUG_MEMORY("after texture_cache_new()", 1188);
			rasterizer_occlusion_initialize();
			SYSTEM_DEBUG_MEMORY("after rasterizer_occlusion_initialize()", 1191);
			rasterizer_bloom_globals= (s_rasterizer_bloom_globals *)game_state_malloc("rasterizer bloom globals", NULL, sizeof(s_rasterizer_bloom_globals));
			rasterizer_bloom_override_globals_initialize();
		}

		rasterizer_globals.texture_preload_queue.first_index= 0;
		rasterizer_globals.texture_preload_queue.count= 0;

		if (success)
		{
			rasterizer_globals.initialized= true;
		}
		else
		{
			error(_error_log, "### ERROR failed to initialize rasterizer");
		}
	}

	return success;
}

static HWND rasterizer_window_initialize(void)
{
	bool success= true;

	if (!window_globals.hWnd)
	{
		short width= rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
		short height= rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;
		HWND hwnd;
		WNDCLASSEXW window_class;
#ifdef TAG_BUILD
		HICON icon= LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(101));

		if (!icon)
		{
			icon= LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION);
		}
#else
		HICON icon= LoadIconA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(101));

		if (!icon)
		{
			icon= LoadIconA(NULL, (LPCSTR)IDI_APPLICATION);
		}
#endif

		csmemset(&window_class, 0, sizeof(window_class));
		window_class.cbSize= sizeof(window_class);
#ifdef TAG_BUILD
		window_class.style= CS_CLASSDC | CS_HREDRAW | CS_VREDRAW;
#else
		window_class.style= CS_CLASSDC | CS_HREDRAW | CS_VREDRAW;
#endif
		window_class.lpfnWndProc= (WNDPROC)window_globals.MainWndProc;
		window_class.cbClsExtra= 0;
		window_class.cbWndExtra= 0;
		window_class.hInstance= window_globals.hInstance;
		window_class.hIcon= icon;
#ifdef TAG_BUILD
		window_class.hCursor= LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
#else
		window_class.hCursor= LoadCursorA(NULL, (LPCSTR)IDC_ARROW);
#endif
		window_class.hbrBackground= NULL;
		window_class.lpszMenuName= NULL;
#ifdef TAG_BUILD
		window_class.lpszClassName= c_string_converter(window_globals.class_name).get_wide();
#else
		window_class.lpszClassName= window_globals.class_name;
#endif
		window_class.hIconSm= NULL;

		if (success)
		{
			success= RegisterClassExW(&window_class)>0;
		}

		if (success)
		{
			rasterizer_globals.display_settings_changed= false;
			csmemset(&SAVED_DISPLAY_SETTINGS, 0, sizeof(SAVED_DISPLAY_SETTINGS));
			SAVED_DISPLAY_SETTINGS.dmSize= sizeof(SAVED_DISPLAY_SETTINGS);
			SAVED_DISPLAY_SETTINGS.dmDriverExtra= 0;
			SAVED_DISPLAY_SETTINGS.dmFields= DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY;
#ifdef TAG_BUILD
			rasterizer_globals.saved_display_settings_valid= EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &SAVED_DISPLAY_SETTINGS) != 0;
#else
			rasterizer_globals.saved_display_settings_valid= EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &SAVED_DISPLAY_SETTINGS) != 0;
#endif

			if (rasterizer_globals.display_mode == _rasterizer_display_mode_borderless)
			{
#ifdef TAG_BUILD
				DEVMODEW dev_mode;
#else
				DEVMODEA dev_mode;
#endif
				LONG result;

				rasterizer_globals.display_settings_changed= true;
				csmemset(&dev_mode, 0, sizeof(dev_mode));
				dev_mode.dmSize= sizeof(dev_mode);
				dev_mode.dmDriverExtra= 0;
				dev_mode.dmBitsPerPel= 32;
				dev_mode.dmPelsWidth= width;
				dev_mode.dmPelsHeight= height;
				dev_mode.dmDisplayFrequency= rasterizer_settings_get_refresh_rate();
				dev_mode.dmFields= DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY;
#ifdef TAG_BUILD
				result= ChangeDisplaySettingsW(&dev_mode, 0);
#else
				result= ChangeDisplaySettingsA(&dev_mode, 0);
#endif
				if (result != DISP_CHANGE_SUCCESSFUL)
				{
					error(_error_silent, "ChangeDisplaySettings failed: 0x%8x", result);
					rasterizer_globals.display_mode= _rasterizer_display_mode_windowed;
				}
			}
			else
			{
				rasterizer_restore_display_settings(0);
			}

			DWORD extended_style= 0;
			DWORD style= rasterizer_get_window_style(rasterizer_globals.display_mode, &extended_style);

#ifdef TAG_BUILD
			hwnd= CreateWindowExW(0, c_string_converter(window_globals.class_name).get_wide(), c_string_converter(window_globals.window_title).get_wide(), style, 0, 0, width, height, GetDesktopWindow(), NULL, window_class.hInstance, NULL);
#else
			hwnd= CreateWindowExW(extended_style, window_globals.class_name, window_globals.window_title, style, 0, 0, width, height, GetDesktopWindow(), NULL, window_class.hInstance, NULL);
#endif
			if (!hwnd)
			{
				success= false;
			}
			window_globals.hWnd= hwnd;
		}

		if (success)
		{
			RECT client_rect;
			RECT window_rect;
			long client_width;
			long client_height;
			long window_width;
			long window_height;

#ifdef TAG_BUILD
			shell_application_type();
#else
			if (shell_application_type() == _shell_application_game)
			{
				WTSRegisterSessionNotification(window_globals.hWnd, 0);
			}
#endif
			GetClientRect(hwnd, &client_rect);
			GetWindowRect(hwnd, &window_rect);
			client_width= client_rect.right - client_rect.left;
			client_height= client_rect.bottom - client_rect.top;
			window_width= window_rect.right - window_rect.left;
			window_height= window_rect.bottom - window_rect.top;
			success= SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, width + window_width - client_width, height + window_height - client_height, SWP_NOOWNERZORDER | SWP_NOACTIVATE | SWP_NOREDRAW | SWP_NOMOVE)>0;
		}

		if (success)
		{
			ShowWindow(hwnd, window_globals.nCmdShow);
			SetForegroundWindow(window_globals.hWnd);
			SetFocus(window_globals.hWnd);
		}
		else
		{
#ifdef TAG_BUILD
			LPWSTR lpMsgBuf;

			FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, GetLastError(), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPWSTR)&lpMsgBuf, 0, NULL);
			MessageBoxW(NULL, lpMsgBuf, c_string_resource(0x13BA).c_str(), MB_OK | MB_ICONINFORMATION);
			LocalFree(lpMsgBuf);
			error(_error_silent, c_string_resource(0x13BA).c_str());
#else
			LPSTR lpMsgBuf;

			FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, GetLastError(), MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPSTR)&lpMsgBuf, 0, NULL);
			MessageBoxA(NULL, lpMsgBuf, "ERROR - failed to create window", MB_OK | MB_ICONINFORMATION);
			LocalFree(lpMsgBuf);
			error(_error_silent, "### ERROR failed to create a window");
#endif
		}
	}

	return success ? window_globals.hWnd : NULL;
}

#ifndef TAG_BUILD
static LRESULT CALLBACK blackness_window_proc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message)
	{
	case WM_ERASEBKGND:
		return TRUE;
	case WM_PAINT:
	{
		PAINTSTRUCT paint;
		RECT client_rect;
		HDC hdc= BeginPaint(hwnd, &paint);

		GetClientRect(hwnd, &client_rect);
		PatBlt(hdc, client_rect.left, client_rect.top, client_rect.right - client_rect.left, client_rect.bottom - client_rect.top, BLACKNESS);
		EndPaint(hwnd, &paint);
		return 0;
	}
	case WM_CREATE:
		SetWindowLongW(hwnd, GWL_STYLE, GetWindowLongW(hwnd, GWL_STYLE) & ~WS_CAPTION);
		return TRUE;
	case WM_DESTROY:
		match_assert(THIS_FILE, 1276, blackness_hwnd);
		if (blackness_hwnd)
		{
			DestroyWindow(blackness_hwnd);
			blackness_hwnd= NULL;
		}
		return 0;
	}

	return DefWindowProcW(hwnd, message, wParam, lParam);
}

/* A black window over the whole screen while the device changes the display mode. The name is a guess after the texts. */
static void rasterizer_blackness_window_initialize(void)
{
	static WNDCLASSEXW window_class;
	static bool registered;
	short width= rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
	short height= rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;

	match_assert(THIS_FILE, 1298, !blackness_hwnd);
	if (!blackness_hwnd)
	{
		if (!registered)
		{
			HICON icon= LoadIconA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(101));

			if (!icon)
			{
				icon= LoadIconA(NULL, (LPCSTR)IDI_APPLICATION);
			}

			csmemset(&window_class, 0, sizeof(window_class));
			window_class.cbSize= sizeof(window_class);
			window_class.style= 0;
			window_class.lpfnWndProc= blackness_window_proc;
			window_class.cbClsExtra= 0;
			window_class.cbWndExtra= 0;
			window_class.hInstance= window_globals.hInstance;
			window_class.hIcon= icon;
			window_class.hCursor= LoadCursorA(NULL, (LPCSTR)IDC_ARROW);
			window_class.hbrBackground= NULL;
			window_class.lpszMenuName= NULL;
			window_class.lpszClassName= L"blackness window";
			window_class.hIconSm= NULL;
			registered= RegisterClassExW(&window_class)>0;
		}

		long screen_width;
		long screen_height;

		if (registered)
		{
			blackness_hwnd= CreateWindowExW(WS_EX_TOPMOST, L"blackness window", window_globals.window_title, WS_POPUP, 0, 0, width, height, GetDesktopWindow(), NULL, window_class.hInstance, NULL);
		}
		screen_width= GetSystemMetrics(SM_CXSCREEN);
		screen_height= GetSystemMetrics(SM_CYSCREEN);
		SetWindowPos(window_globals.hWnd, NULL, 0, 0, screen_width, screen_height, SWP_SHOWWINDOW);
		if (blackness_hwnd)
		{
			RECT client_rect;
			HDC hdc;

			ShowWindow(blackness_hwnd, SW_RESTORE);
			SetWindowPos(blackness_hwnd, NULL, 0, 0, screen_width, screen_height, SWP_SHOWWINDOW);
			hdc= GetDC(blackness_hwnd);
			GetClientRect(blackness_hwnd, &client_rect);
			PatBlt(hdc, client_rect.left, client_rect.top, client_rect.right - client_rect.left, client_rect.bottom - client_rect.top, BLACKNESS);
			ReleaseDC(blackness_hwnd, hdc);
			SendMessageA(blackness_hwnd, WM_PAINT, 0, 0);
			PostMessageA(blackness_hwnd, WM_DESTROY, 0, 0);
		}
	}
}
#endif

UINT rasterizer_get_adapter(void)
{
	UINT adapter_index= D3DADAPTER_DEFAULT;

	if (shell_command_line_flag_is_set((e_shell_command_line_flag)_shell_command_line_flag_monitor))
	{
		UINT requested_adapter_index= shell_command_line_flag_get((e_shell_command_line_flag)_shell_command_line_flag_monitor);
		UINT adapter_count= global_d3d_object->GetAdapterCount();

		if (requested_adapter_index < adapter_count)
		{
			adapter_index= requested_adapter_index;
		}
	}

	return adapter_index;
}

static bool rasterizer_device_initialize(rasterizer_device_parameters const *parameters, bool reset)
{
	D3DPRESENT_PARAMETERS9 d3d_present_parameters;
	UINT adapter_index= rasterizer_get_adapter();
	bool success= true;

	match_assert(THIS_FILE, 1393, parameters);

	csmemmove(&rasterizer_globals.device_parameters, parameters, sizeof(rasterizer_globals.device_parameters));
	csmemset(&d3d_present_parameters, 0, sizeof(d3d_present_parameters));
	d3d_present_parameters.Flags= 0;
	d3d_present_parameters.hDeviceWindow= window_globals.hWnd;
	if (rasterizer_globals.display_mode != _rasterizer_display_mode_fullscreen)
	{
		d3d_present_parameters.Windowed= TRUE;
	}
	else
	{
		d3d_present_parameters.Windowed= FALSE;
	}
	rasterizer_globals.back_buffer_format= D3DFMT_A8R8G8B8;
	d3d_present_parameters.EnableAutoDepthStencil= FALSE;
	d3d_present_parameters.AutoDepthStencilFormat= (D3DFORMAT)rasterizer_globals.depth_stencil_format;
	d3d_present_parameters.BackBufferFormat= (D3DFORMAT)rasterizer_globals.back_buffer_format;
	d3d_present_parameters.BackBufferWidth= rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
	d3d_present_parameters.BackBufferHeight= rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;
	d3d_present_parameters.MultiSampleType= D3DMULTISAMPLE_NONE;
	d3d_present_parameters.MultiSampleQuality= 0;
	d3d_present_parameters.SwapEffect= D3DSWAPEFFECT_DISCARD;
	if (rasterizer_globals.display_mode == _rasterizer_display_mode_fullscreen)
	{
		d3d_present_parameters.FullScreen_RefreshRateInHz= rasterizer_globals.refresh_rate;
	}
	if (shell_command_line_flag_is_set((e_shell_command_line_flag)_shell_command_line_flag_no_vsync) || g_low_quality_bitmaps || !g_system_capabilities.allow_vsync)
	{
		d3d_present_parameters.PresentationInterval= D3DPRESENT_INTERVAL_IMMEDIATE;
	}
	else
	{
		d3d_present_parameters.PresentationInterval= D3DPRESENT_INTERVAL_ONE;
	}

	if (!global_d3d_device)
	{
		s_system_memory_information memory_information;

		BEGIN_TRACKING_NONHEAP_ALLOCATION(&memory_information);

		if (rasterizer_globals.use_d3d9_ex)
		{
			D3DDISPLAYMODEEX *fs_disp_mode;
			D3DDISPLAYMODEEX fdmode;
			UINT scan_line_ordering= 1; /* progressive */
			IDirect3DDevice9Ex *temp_d3d_device= NULL;

			fs_disp_mode= &fdmode;
			fs_disp_mode->Format= (D3DFORMAT)rasterizer_globals.back_buffer_format;
			fs_disp_mode->Height= d3d_present_parameters.BackBufferHeight;
			fs_disp_mode->Width= d3d_present_parameters.BackBufferWidth;
			fs_disp_mode->RefreshRate= d3d_present_parameters.FullScreen_RefreshRateInHz;
			fs_disp_mode->Size= sizeof(D3DDISPLAYMODEEX);
			fs_disp_mode->ScanLineOrdering= scan_line_ordering;

			if (rasterizer_globals.display_mode == _rasterizer_display_mode_fullscreen)
			{
				RASTERIZER_DX9_CALL_NAMED("CreateDeviceEx", global_d3d_object->CreateDeviceEx(adapter_index, D3DDEVTYPE_HAL, window_globals.hWnd, (g_system_capabilities.hardware_vertex_processing ? D3DCREATE_HARDWARE_VERTEXPROCESSING : D3DCREATE_SOFTWARE_VERTEXPROCESSING) | D3DCREATE_MULTITHREADED | D3DCREATE_DISABLE_DRIVER_MANAGEMENT | D3DCREATE_FPU_PRESERVE, &d3d_present_parameters, fs_disp_mode, &temp_d3d_device));
			}
			else
			{
				RASTERIZER_DX9_CALL_NAMED("CreateDeviceEx", global_d3d_object->CreateDeviceEx(adapter_index, D3DDEVTYPE_HAL, window_globals.hWnd, (g_system_capabilities.hardware_vertex_processing ? D3DCREATE_HARDWARE_VERTEXPROCESSING : D3DCREATE_SOFTWARE_VERTEXPROCESSING) | D3DCREATE_MULTITHREADED | D3DCREATE_DISABLE_DRIVER_MANAGEMENT | D3DCREATE_FPU_PRESERVE, &d3d_present_parameters, NULL, &temp_d3d_device));
			}
			global_d3d_device= temp_d3d_device;
		}
		else
		{
			RASTERIZER_DX9_CALL_NAMED("CreateDevice", global_d3d_object->CreateDevice(adapter_index, D3DDEVTYPE_HAL, window_globals.hWnd, (g_system_capabilities.hardware_vertex_processing ? D3DCREATE_HARDWARE_VERTEXPROCESSING : D3DCREATE_SOFTWARE_VERTEXPROCESSING) | D3DCREATE_MULTITHREADED | D3DCREATE_DISABLE_DRIVER_MANAGEMENT | D3DCREATE_FPU_PRESERVE, &d3d_present_parameters, &global_d3d_device));
		}

		END_TRACKING_NONHEAP_ALLOCATION(&memory_information, global_d3d_device, 1542, "d3d", "global d3d device", NULL);

#ifndef TAG_BUILD
		if (global_d3d_device && global_panorama_enabled && !global_panorama_initialized)
		{
			long network_adapter_index= network_configuration_get_adapter_index();
			XLIVE_INITIALIZE_INFO xii= { 0 };
			HRESULT hr;

			xii.cbSize= sizeof(xii);
			xii.pD3D= global_d3d_device;
			xii.pD3DPP= &d3d_present_parameters;
			xii.langID= 0;
			xii.dwFlags= 0;
			xii.pszAdapterName= NULL;
			if (network_adapter_index != NONE)
			{
				xii.dwFlags= XLIVE_INITFLAG_USE_ADAPTER_NAME;
				xii.pszAdapterName= network_configuration_get_adapter_name(network_adapter_index);
			}

			hr= XLiveInitialize(&xii);
			success= success && SUCCEEDED(hr);
			if (success)
			{
				global_panorama_initialized= true;
				if (global_d3d_device && window_globals.hWnd && rasterizer_globals.display_mode == _rasterizer_display_mode_fullscreen)
				{
					position_window();
				}
			}
			else
			{
				/* 0x80040317: what xlive.dll means by it is not known */
				shell_exit_code= hr == 0x80040317 ? 1018 : 105;
				rasterizer_error(hr, "XLiveInitialize");
			}
		}
#endif
	}
#ifdef TAG_BUILD
	else if (rasterizer_globals.use_d3d9_ex)
	{
		if (rasterizer_globals.display_mode == _rasterizer_display_mode_fullscreen)
		{
			D3DDISPLAYMODEEX *fs_disp_mode;
			D3DDISPLAYMODEEX fdmode;
			UINT scan_line_ordering= 1; /* progressive */

			fs_disp_mode= &fdmode;
			fs_disp_mode->Format= (D3DFORMAT)rasterizer_globals.back_buffer_format;
			fs_disp_mode->Height= d3d_present_parameters.BackBufferHeight;
			fs_disp_mode->Width= d3d_present_parameters.BackBufferWidth;
			fs_disp_mode->RefreshRate= d3d_present_parameters.FullScreen_RefreshRateInHz;
			fs_disp_mode->Size= sizeof(D3DDISPLAYMODEEX);
			fs_disp_mode->ScanLineOrdering= scan_line_ordering;
			RASTERIZER_DX9_CALL(((IDirect3DDevice9Ex *)global_d3d_device)->ResetEx(&d3d_present_parameters,fs_disp_mode));
		}
		else
		{
			RASTERIZER_DX9_CALL(((IDirect3DDevice9Ex *)global_d3d_device)->ResetEx(&d3d_present_parameters,NULL));
		}
	}
	else
	{
		RASTERIZER_DX9_CALL(global_d3d_device->Reset(&d3d_present_parameters));
	}
#else
	else
	{
		RASTERIZER_DX9_CALL(XLiveOnResetDevice(&d3d_present_parameters));
		if (rasterizer_globals.use_d3d9_ex)
		{
			if (rasterizer_globals.display_mode == _rasterizer_display_mode_fullscreen)
			{
				D3DDISPLAYMODEEX *fs_disp_mode;
				D3DDISPLAYMODEEX fdmode;
				UINT scan_line_ordering= 1; /* progressive */

				fs_disp_mode= &fdmode;
				fs_disp_mode->Format= (D3DFORMAT)rasterizer_globals.back_buffer_format;
				fs_disp_mode->Height= d3d_present_parameters.BackBufferHeight;
				fs_disp_mode->Width= d3d_present_parameters.BackBufferWidth;
				fs_disp_mode->RefreshRate= d3d_present_parameters.FullScreen_RefreshRateInHz;
				fs_disp_mode->Size= sizeof(D3DDISPLAYMODEEX);
				fs_disp_mode->ScanLineOrdering= scan_line_ordering;
				RASTERIZER_DX9_CALL(((IDirect3DDevice9Ex *)global_d3d_device)->ResetEx(&d3d_present_parameters,fs_disp_mode));
			}
			else
			{
				RASTERIZER_DX9_CALL(((IDirect3DDevice9Ex *)global_d3d_device)->ResetEx(&d3d_present_parameters,NULL));
			}
		}
		else
		{
			if (reset)
			{
				rasterizer_blackness_window_initialize();
			}
			RASTERIZER_DX9_CALL(global_d3d_device->Reset(&d3d_present_parameters));
			if (!d3d_present_parameters.Windowed)
			{
				DwmEnableComposition(0); /* DWM_EC_DISABLECOMPOSITION */
			}
		}
	}
#endif

	if (!global_d3d_device)
	{
		success= false;
	}

	SYSTEM_DEBUG_MEMORY("after CreateDevice/ResetDevice", 1662);

	if (success)
	{
		RASTERIZER_DX9_CALL(global_d3d_device->GetDeviceCaps(&global_d3d_caps));
	}

	if (!success)
	{
		error(_error_log, "### ERROR rasterizer_device_initialize() failed");
	}

	rasterizer_globals.unknownE1= false;

	return success;
}

/* The most recently used first. */
static int __cdecl compare_textures_by_last_use(void const *a, void const *b)
{
	bitmap_data const *bitmap_a= *(bitmap_data const *const *)a;
	bitmap_data const *bitmap_b= *(bitmap_data const *const *)b;

	if (!bitmap_a)
	{
		return 1;
	}

	if (!bitmap_b)
	{
		return -1;
	}

	return (int)((long)bitmap_b->frame_indices.last_used - bitmap_a->frame_indices.last_used);
}

long d3d_format_get_bits_per_pixel(D3DFORMAT format)
{
	switch ((long)format)
	{
	case D3DFMT_A8:
	case D3DFMT_P8:
	case D3DFMT_L8:
		return 8;
	case D3DFMT_R5G6B5:
	case D3DFMT_A1R5G5B5:
	case D3DFMT_A4R4G4B4:
	case D3DFMT_A8L8:
	case D3DFMT_V8U8:
	case D3DFMT_R16F:
		return 16;
	case D3DFMT_A8R8G8B8:
	case D3DFMT_X8R8G8B8:
	case D3DFMT_G16R16:
	case D3DFMT_G16R16F:
	case D3DFMT_R32F:
		return 32;
	case D3DFMT_DXT1:
		return 4;
	case D3DFMT_DXT3:
	case D3DFMT_DXT5:
		return 8;
	case D3DFMT_A16B16G16R16F:
	case D3DFMT_G32R32F:
		return 64;
	case D3DFMT_A32B32G32R32F:
		return 128;
	default:
		return 32;
	}
}

void rasterizer_debug_frame_usage(bool enable)
{
	g_report_texture_usage= enable;
}

static void rasterizer_report_texture_usage(void)
{
	if (!g_report_texture_usage)
	{
		return;
	}

	bitmap_data **created_textures;
	unsigned long created_texture_count;
	long byte_total= 0;
	long texture_2d_count= 0;
	long texture_3d_count= 0;
	long texture_cube_count= 0;

	texture_cache_get_created_textures(&created_textures, &created_texture_count);

	for (unsigned long texture_index= 0; texture_index < created_texture_count; texture_index++)
	{
		if (!created_textures[texture_index] || !created_textures[texture_index]->hardware_format || created_textures[texture_index]->frame_indices.last_used != rasterizer_globals.frame_index)
		{
			continue;
		}

		IDirect3DBaseTexture9 *texture= (IDirect3DBaseTexture9 *)created_textures[texture_index]->hardware_format;
		long texture_bytes= 0;
		DWORD level_count= texture->GetLevelCount();
		DWORD level;

		switch (created_textures[texture_index]->type)
		{
		case _bitmap_type_2d:
			for (level= 0; level < level_count; level++)
			{
				D3DSURFACE_DESC9 theDesc;

				((IDirect3DTexture9 *)texture)->GetLevelDesc(level, &theDesc);
				texture_bytes+= theDesc.Width * theDesc.Height * d3d_format_get_bits_per_pixel(theDesc.Format) / 8;
			}
			texture_2d_count++;
			break;
		case _bitmap_type_3d:
			for (level= 0; level < level_count; level++)
			{
				D3DVOLUME_DESC9 theDesc;

				((IDirect3DVolumeTexture9 *)texture)->GetLevelDesc(level, &theDesc);
				texture_bytes+= theDesc.Width * theDesc.Height * theDesc.Depth * d3d_format_get_bits_per_pixel(theDesc.Format) / 8;
			}
			texture_3d_count++;
			break;
		case _bitmap_type_cube_map:
			for (level= 0; level < level_count; level++)
			{
				D3DSURFACE_DESC9 theDesc;

				((IDirect3DCubeTexture9 *)texture)->GetLevelDesc(level, &theDesc);
				texture_bytes+= theDesc.Width * 6 * theDesc.Height * d3d_format_get_bits_per_pixel(theDesc.Format) / 8;
			}
			texture_cube_count++;
			break;
		}

		byte_total+= texture_bytes;
	}

	error(_error_silent, "Frame %llu texture usage: %i 2d, %i 3d, %i cube, %i bytetotal", rasterizer_globals.frame_index, texture_2d_count, texture_3d_count, texture_cube_count, byte_total);
}

/* The driver compiles a shader when it is used for the first time: these two are for that. */
static void rasterizer_preload_shaders_initialize(void)
{
	bool success= true;
	ID3DXBuffer *pShader= NULL;

	RASTERIZER_DX9_CALL(global_d3d_device->CreateVertexDeclaration(global_d3d_vd_source, &global_d3d_vd_prime));
	RASTERIZER_DX9_CALL(D3DXCompileShader(global_d3d_vs_prime_source, strlen(global_d3d_vs_prime_source), NULL, NULL, "main", "vs_2_0", 0, &pShader, NULL, NULL));
	RASTERIZER_DX9_CALL(global_d3d_device->CreateVertexShader((DWORD*)pShader->GetBufferPointer(), &global_d3d_vs_prime));

	if (pShader)
	{
		pShader->Release();
	}
}

static void rasterizer_preload_shaders_dispose(void)
{
	if (global_d3d_vd_prime)
	{
		global_d3d_vd_prime->Release();
		global_d3d_vd_prime= NULL;
	}

	if (global_d3d_vs_prime)
	{
		global_d3d_vs_prime->Release();
		global_d3d_vs_prime= NULL;
	}
}

#ifdef TAG_BUILD
static void rasterizer_preload_textures_end(void)
{
}
#else
/* Draws with the buffers of the geometry, for the same reason. Only with the first of each: a MAX where a MIN was meant ends the loop. */
static void rasterizer_preload_textures_end(void)
{
	bool success= true;

	if (g_system_capabilities.hardware_vertex_processing && global_d3d_index_buffer_count > 0 && global_d3d_vertex_buffer_count > 0)
	{
		IDirect3DVertexBuffer9 **rvb_prime_list= global_d3d_vertex_buffers;
		IDirect3DIndexBuffer9 **rib_prime_list= global_d3d_index_buffers;
		long rvb_counter= 0;
		long rib_counter= 0;

		rasterizer_submit_render_target(global_d3d_surface_sun_glow_primary, NULL, false);
		RASTERIZER_DX9_CALL(global_d3d_device->SetPixelShader(global_d3d_ps_white));
		RASTERIZER_DX9_CALL(global_d3d_device->SetVertexShader(global_d3d_vs_prime));
		RASTERIZER_DX9_CALL(global_d3d_device->SetVertexDeclaration(global_d3d_vd_prime));
		while (rib_counter < global_d3d_index_buffer_count && rvb_counter < global_d3d_vertex_buffer_count)
		{
			D3DVERTEXBUFFER_DESC vDesc;

			RASTERIZER_DX9_CALL(rvb_prime_list[rvb_counter]->GetDesc(&vDesc));
			RASTERIZER_DX9_CALL(global_d3d_device->SetStreamSource(0, rvb_prime_list[rvb_counter], 0, 8));
			RASTERIZER_DX9_CALL(global_d3d_device->SetIndices(rib_prime_list[rib_counter]));
			RASTERIZER_DX9_CALL(global_d3d_device->DrawIndexedPrimitive(D3DPT_TRIANGLESTRIP, 0, 0, vDesc.Size / 4, 0, 4));
			rib_counter= MAX(rib_counter + 1, global_d3d_index_buffer_count);
			rvb_counter= MAX(rvb_counter + 1, global_d3d_vertex_buffer_count);
		}
	}
}
#endif

template<typename t_type>
inline t_type &pass_through(t_type &value)
{
	return value;
}

/* Draws the textures that exist, the most recently used first, until they fill 80 % of the video memory. */
void rasterizer_preload_created_textures(void)
{
	if (!global_rasterizer_data)
	{
		return;
	}

	bitmap_data **created_textures;
	unsigned long created_texture_count;
	unsigned long start_ms;
	long running_byte_total;
	long maximum_bytes;
	unsigned long texture_count;

	texture_cache_get_created_textures(&created_textures, &created_texture_count);
	start_ms= system_milliseconds();
	pass_through(start_ms);
	qsort(created_textures, created_texture_count, sizeof(created_textures[0]), compare_textures_by_last_use);
	running_byte_total= 0;
	maximum_bytes= (long)(g_system_capabilities.video_memory_size * 0.8);
	texture_count= rasterizer_preload_textures(created_textures, created_texture_count, maximum_bytes, &running_byte_total);
	rasterizer_preload_textures_end();
	rasterizer_submit_render_target(global_d3d_surface_sun_glow_primary, NULL, false);
	global_d3d_device->Clear(0, NULL, D3DCLEAR_TARGET, 0, 0.0f, 0);
	error(_error_silent, "%i:%i %i:%i %i(ms)\n", texture_count, created_texture_count, running_byte_total, maximum_bytes, system_milliseconds() - start_ms);
}

/* Draws a tiny quad with each texture, so that the driver takes it to video memory. Returns how many it has looked at; no limit if maximum_bytes is negative. */
static unsigned long rasterizer_preload_textures(
	bitmap_data *const *textures,
	unsigned long texture_count,
	long maximum_bytes,
	long *running_byte_total)
{
	D3DVIEWPORT8 teensy_viewport;
	s_rasterizer_unlit_vertex vertices[4];

	teensy_viewport.X= 0;
	teensy_viewport.Y= 0;
	teensy_viewport.Height= 16;
	teensy_viewport.Width= 16;
	teensy_viewport.MaxZ= 1.0f;
	teensy_viewport.MinZ= 0.0f;

	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_globals.unknownD5= true;
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);
	rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);

	vertices[0].color= vertices[1].color= vertices[2].color= vertices[3].color= 0xFFFFFFFF;
	vertices[0].texcoord.x= 0.0f;
	vertices[0].texcoord.y= 0.0f;
	vertices[0].position.x= -1.0f;
	vertices[0].position.y= 1.0f;
	vertices[0].position.z= 0.0f;
	vertices[1].texcoord.x= 0.0f;
	vertices[1].texcoord.y= 1.0f;
	vertices[1].position.x= -1.0f;
	vertices[1].position.y= -1.0f;
	vertices[1].position.z= 0.0f;
	vertices[2].texcoord.x= 1.0f;
	vertices[2].texcoord.y= 1.0f;
	vertices[2].position.x= 1.0f;
	vertices[2].position.y= -1.0f;
	vertices[2].position.z= 0.0f;
	vertices[3].texcoord.x= 1.0f;
	vertices[3].texcoord.y= 0.0f;
	vertices[3].position.x= 1.0f;
	vertices[3].position.y= 1.0f;
	vertices[3].position.z= 0.0f;

	long byte_total= 0;

	rasterizer_submit_global_vertex_shader(10);
	global_d3d_device->SetPixelShader(lens_flare_pixel_shaders[_shader_sun_texture]);
	rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_unlit);
	rasterizer_submit_stream_and_declaration_flush();
	rasterizer_submit_render_target(global_d3d_surface_sun_glow_primary, NULL, false);

	match_assert(THIS_FILE, 1871, !rasterizer_loading_screen_active() || rasterizer_loading_in_loading_thread());
	global_d3d_device->BeginScene();

	for (unsigned long texture_index= 0; texture_index < texture_count && (byte_total < (unsigned long)maximum_bytes || maximum_bytes < 0); texture_index++)
	{
		if (!textures[texture_index] || !textures[texture_index]->hardware_format)
		{
			continue;
		}

		IDirect3DBaseTexture9 *texture= (IDirect3DBaseTexture9 *)textures[texture_index]->hardware_format;
		long texture_bytes= 0;
		DWORD level_count= texture->GetLevelCount();
		DWORD level;

		switch (textures[texture_index]->type)
		{
		case _bitmap_type_2d:
			for (level= 0; level < level_count; level++)
			{
				D3DSURFACE_DESC9 theDesc;

				((IDirect3DTexture9 *)texture)->GetLevelDesc(level, &theDesc);
				texture_bytes+= theDesc.Width * theDesc.Height * d3d_format_get_bits_per_pixel(theDesc.Format) / 8;
			}
			break;
		case _bitmap_type_3d:
			continue;
			break;
		case _bitmap_type_cube_map:
			for (level= 0; level < level_count; level++)
			{
				D3DSURFACE_DESC9 theDesc;

				((IDirect3DCubeTexture9 *)texture)->GetLevelDesc(level, &theDesc);
				texture_bytes+= theDesc.Width * 6 * theDesc.Height * d3d_format_get_bits_per_pixel(theDesc.Format) / 8;
			}
			break;
		}

		rasterizer_submit_texture(0, texture);
		rasterizer_submit_primitive_up(D3DPT_TRIANGLEFAN, 2, vertices, sizeof(vertices[0]));
		byte_total+= texture_bytes;
#ifndef TAG_BUILD
		if (texture_index % 20 == 0)
		{
			HRESULT hr= global_d3d_device->TestCooperativeLevel();

			if (FAILED(hr))
			{
				rasterizer_globals.device_lost= true;
				error(_error_silent, "%x returned from TestCooperativeLevel during cache_bitmap_array\n", hr);
				break;
			}
		}
#endif
	}

	rasterizer_synchronize_textures();
	if (running_byte_total)
	{
		*running_byte_total= byte_total;
	}
	global_d3d_device->EndScene();
	rasterizer_globals.unknownD5= false;

	return texture_index;
}

void rasterizer_preload_texture_later(bitmap_data *bitmap)
{
	if (rasterizer_globals.texture_preload_queue.count < NUMBEROF(rasterizer_globals.texture_preload_queue.bitmaps) && bitmap->type != _bitmap_type_3d)
	{
		long queue_index= rasterizer_globals.texture_preload_queue.first_index;
		bool queued= false;

		for (long i= 0; i < rasterizer_globals.texture_preload_queue.count; i++)
		{
			if (rasterizer_globals.texture_preload_queue.bitmaps[queue_index] == bitmap)
			{
				queued= true;
				break;
			}

			queue_index++;
			if (queue_index == NUMBEROF(rasterizer_globals.texture_preload_queue.bitmaps))
			{
				queue_index= 0;
			}
		}

		if (!queued)
		{
			rasterizer_globals.texture_preload_queue.count++;
			rasterizer_globals.texture_preload_queue.bitmaps[queue_index]= bitmap;
		}
	}
}

/* Ten in one frame. */
static void rasterizer_preload_queued_textures(void)
{
	if (global_rasterizer_data && rasterizer_globals.texture_preload_queue.count > 0)
	{
		long texture_count= MIN(10, MIN(rasterizer_globals.texture_preload_queue.count, NUMBEROF(rasterizer_globals.texture_preload_queue.bitmaps) - rasterizer_globals.texture_preload_queue.first_index));

		rasterizer_preload_textures(&rasterizer_globals.texture_preload_queue.bitmaps[rasterizer_globals.texture_preload_queue.first_index], texture_count, NONE, NULL);
		rasterizer_globals.texture_preload_queue.first_index+= texture_count;
		rasterizer_globals.texture_preload_queue.count-= texture_count;
		if (rasterizer_globals.texture_preload_queue.first_index >= NUMBEROF(rasterizer_globals.texture_preload_queue.bitmaps))
		{
			rasterizer_globals.texture_preload_queue.first_index= 0;
		}
	}
}

void rasterizer_preload_textures_for_time(unsigned long milliseconds)
{
	match_assert(THIS_FILE, 2090, rasterizer_loading_in_loading_thread());

	DWORD end_time= GetTickCount() + milliseconds;
	DWORD time;

	do
	{
		rasterizer_preload_queued_textures();
		time= GetTickCount();
	} while (time < end_time);

	if (time < end_time)
	{
		Sleep(end_time - time);
	}
}

bool rasterizer_recreate_device(bool reset)
{
	bool success= true;

	if (rasterizer_globals.device_lost)
	{
		if (g_rasterizer_loading_thread)
		{
			rasterizer_loading_finish();
			WaitForSingleObject(g_rasterizer_loading_thread, INFINITE);
		}

		rasterizer_primary_targets_dispose();
		rasterizer_secondary_targets_dispose();
		rasterizer_targets_dispose();
		rasterizer_occlusion_dispose_from_old_map();
		rasterizer_particles_dispose();
		success= rasterizer_device_initialize(&rasterizer_globals.device_parameters, reset);
		if (success)
		{
			success= success && rasterizer_particles_initialize();
			success= success && rasterizer_primary_targets_initialize();
			success= success && rasterizer_secondary_targets_initialize();
			success= success && rasterizer_targets_initialize();
			if (success)
			{
				rasterizer_occlusion_initialize_for_new_map();
				rasterizer_globals.device_lost= false;
				rasterizer_shader_submit_initialize();
				success= !rasterizer_globals.device_lost;
			}
		}
	}

	return success;
}

void rasterizer_reset_state(void)
{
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

	match_assert(THIS_FILE, 2190, global_d3d_device);
	match_assert(THIS_FILE, 2192, parameters);
	match_assert(THIS_FILE, 2193, parameters->frame_type>_render_frame_none && parameters->frame_type<NUMBER_OF_RENDER_FRAME_TYPES);
	match_assert(THIS_FILE, 2194, parameters->time>=0.0f);
	global_frame_parameters= *parameters;
	rasterizer_globals.z_near_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_near, _rasterizer_z_value_z_buffer);
	rasterizer_globals.z_far_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_far, _rasterizer_z_value_z_buffer);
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
	match_assert(THIS_FILE, 2226, !rasterizer_loading_screen_active());
	RASTERIZER_DX9_CALL(global_d3d_device->BeginScene());
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_frame_begin failed");
	}

	if (global_d3d_caps.Caps2 & D3DCAPS2_FULLSCREENGAMMA)
	{
		static real last_gamma_power= 1.0f;
		real gamma_power= rasterizer_cinematices_globals_get_gamma_power();
		real bloom_override_amount= 0.0f;
		real bloom_override_gamma_power= 1.0f;

		scenario_get_fog_bloom_override_gamma_settings(&bloom_override_amount, &bloom_override_gamma_power);
		if (bloom_override_amount > 0.0f)
		{
			gamma_power= (bloom_override_gamma_power - gamma_power) * PIN(bloom_override_amount, 0.0f, 1.0f) + gamma_power;
		}
		if (gamma_power < 0.1f)
		{
			gamma_power= 1.0f;
		}
		if (last_gamma_power != gamma_power)
		{
			D3DGAMMARAMP ramp;

			for (long i= 0; i < 256; i++)
			{
				real value= pow(i / 255.0f, gamma_power) * 255.0f;
				word ramp_value= (word)value << 8;

				ramp.red[i]= ramp_value;
				ramp.green[i]= ramp_value;
				ramp.blue[i]= ramp_value;
			}
			global_d3d_device->SetGammaRamp(0, 0, &ramp);
			last_gamma_power= gamma_power;
		}
	}
	global_rasterizer_state.light.unknown189= false;
	global_rasterizer_state.light.rendering_lightmap_shadows= false;
	rasterizer_globals.geometry_decompression_dirty= true;
	rasterizer_globals.particle_constants_dirty= true;
	c_prt_manager::init_frame();
}

void rasterizer_setup_viewproj_xform(bool first_person_scale, bool reset_depth_range, render_projection const *projection, real *result)
{
	static bool last_first_person_scale;
	bool success= true;
	real result_storage[16];

	if (reset_depth_range)
	{
		D3DVIEWPORT8 viewport;

		RASTERIZER_DX9_CALL(global_d3d_device->GetViewport(&viewport));
		viewport.MinZ= 0.0f;
		viewport.MaxZ= 1.0f;
		RASTERIZER_DX9_CALL(global_d3d_device->SetViewport(&viewport));
	}

	{
		render_projection const *view_projection= projection ? projection : &global_window_parameters.projection;

		if (!result)
		{
			result= result_storage;
		}

		{
			real const *world_to_view= view_projection->world_to_view.n[0];
			real const (*projection_matrix)[4]= view_projection->projection_matrix;
			real z_scale= FALSE ? 16777215.0f / global_window_parameters.camera.z_far : 1.0f;
			long j;
			long i;
			long k= 0;

			for (i= 0; i < 4; i++)
			{
				for (j= 0; j < 4; j++)
				{
					match_assert(THIS_FILE, 2341, k>=0 && k<16);
					result[k]= (projection_matrix[0][i] * world_to_view[j*3 + 0] + projection_matrix[1][i] * world_to_view[j*3 + 1] + projection_matrix[2][i] * world_to_view[j*3 + 2]) * z_scale;
					k++;
				}
				match_assert(THIS_FILE, 2345, (k - 1)>=0 && (k - 1)<16);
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
		if (result == result_storage && first_person_scale != last_first_person_scale)
		{
			rasterizer_submit_vertex_shader_constants(0, result, 4, true);
			csmemcpy(window_vertex_shader_constants, result, sizeof(result_storage));
			last_first_person_scale= first_person_scale;
		}
	}
}

void rasterizer_setup_windows_vertex_shader_constants(bool is_texture_camera, render_camera const &camera, render_projection const &projection, long rasterizer_target)
{
	bool success= true;
	real vsh_constants__window[4*VSH_CONSTANTS__WINDOW_COUNT];
	real viewport_width= (real)(camera.viewport_bounds.x1 - camera.viewport_bounds.x0);
	real viewport_height= (real)(camera.viewport_bounds.y1 - camera.viewport_bounds.y0);
	real x0= (real)camera.viewport_bounds.x0;
	real y0= (real)camera.viewport_bounds.y0;
	real viewport_scale= is_texture_camera && !g_render_texture_camera_view ? PIN(g_render_texture_camera_scale, 0.0625f, 1.0f) : stencilshadow_control.viewport_scale;
	real window_offset= 0.03125f;

	if (rasterizer_target == _rasterizer_target_dynamic_environment_map)
	{
		viewport_width= (real)g_dynamic_environment_map_resolution;
		viewport_height= (real)g_dynamic_environment_map_resolution;
		x0= 0.0f;
		y0= 0.0f;
		viewport_scale= 1.0f;
		window_offset= 0.0f;
	}

	{
		D3DVIEWPORT8 viewport;

		viewport.X= camera.viewport_bounds.x0;
		viewport.Y= camera.viewport_bounds.y0;
		viewport.Width= (DWORD)viewport_width;
		viewport.Height= (DWORD)viewport_height;
		viewport.MinZ= 0.0f;
		viewport.MaxZ= 1.0f;
		RASTERIZER_DX9_CALL(global_d3d_device->SetViewport(&viewport));
	}

	rasterizer_setup_viewproj_xform(false, false, &projection, vsh_constants__window);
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
	vsh_constants__window[42]= camera.z_far - camera.z_near;
	vsh_constants__window[43]= 1.0f / (camera.z_far - camera.z_near);
	vsh_constants__window[44]= (viewport_width * 0.5f + x0) * viewport_scale + 0.5f;
	vsh_constants__window[45]= (viewport_height * 0.5f + y0) * viewport_scale + 0.5f;
	vsh_constants__window[46]= 0.0f;
	vsh_constants__window[47]= 0.0f;
	rasterizer_submit_vertex_shader_constants(0, vsh_constants__window, VSH_CONSTANTS__WINDOW_COUNT, true);
	csmemcpy(window_vertex_shader_constants, vsh_constants__window, sizeof(vsh_constants__window));
}

void rasterizer_restore_windows_vertex_shader_constants(void)
{
	rasterizer_submit_vertex_shader_constants(0, window_vertex_shader_constants, VSH_CONSTANTS__WINDOW_COUNT, true);
}

bool rasterizer_window_begin(rasterizer_window_begin_parameters const *parameters)
{
	match_assert(THIS_FILE, 2628, parameters);
	match_assert(THIS_FILE, 2629, g_rasterizer_window_stack_top<RASTERIZER_MAX_NESTED_WINDOW_DEPTH);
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
		match_unreachable(THIS_FILE, 2517);
		break;
	}
	if (!parameters->rasterizer_target)
	{
		match_assert(THIS_FILE, 2522, parameters->camera.z_near!=0.0f);
	}
	else
	{
		rasterizer_profile_enable(false);
	}
	match_assert(THIS_FILE, 2530, global_d3d_device);
	rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);
	if (true)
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

		flags|= _rasterizer_clear_z | _rasterizer_clear_stencil;
		clear_color= real_rgb_color_to_pixel32(&global_window_parameters.clear_color);
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_clear(flags, clear_color, 1.0f, 0);
		break;
	}
	default:
		match_unreachable(THIS_FILE, 2598);
		break;
	}
	rasterizer_profile_end(_rasterizer_profile_clear);
	rasterizer_submit_renderstate(D3DRS_FILLMODE, rasterizer_debug_options.wireframe_enabled ? D3DFILL_WIREFRAME : D3DFILL_SOLID);
	rasterizer_shader_submit_reset();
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
	match_assert(THIS_FILE, 2642, fog);
	*fog= global_window_parameters.fog;
}

void rasterizer_window_set_fog(s_render_fog const *fog)
{
	bool success= true;

	match_assert(THIS_FILE, 2654, fog);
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

	match_assert(THIS_FILE, 2676, parameters);
	match_assert(THIS_FILE, 2677, global_d3d_device);
	global_scene_parameters= *parameters;
	global_rasterizer_state.selfibloomination= false;
	rasterizer_globals.z_near_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_near, _rasterizer_z_value_z_buffer);
	rasterizer_globals.z_far_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_far, _rasterizer_z_value_z_buffer);
	if (parameters->depth_range == _render_scene_depth_range_far || parameters->depth_range == _render_scene_depth_range_near)
	{
		if (parameters->depth_range == _render_scene_depth_range_far)
		{
			rasterizer_globals.z_near_value= rasterizer_distance_to_z_value(parameters->depth, _rasterizer_z_value_z_buffer);
		}
		else if (parameters->depth_range == _render_scene_depth_range_near)
		{
			rasterizer_globals.z_far_value= rasterizer_distance_to_z_value(parameters->depth, _rasterizer_z_value_z_buffer);
			global_rasterizer_state.rasterizer_target= _rasterizer_target_render_secondary;
			rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
			rasterizer_clear(_rasterizer_clear_target | _rasterizer_clear_z | _rasterizer_clear_stencil, 0, 1.0f, 0);
		}
	}
	rasterizer_set_z_clipping(false, 0.0f, 0.0f);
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
		rasterizer_globals.z_far_value= 1.0f;
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_set_z_clipping(false, 0.0f, 0.0f);
	}

	return success;
}

void rasterizer_render_scene(bool lightmaps_only)
{
	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_rasterizer);
	rasterizer_shader_signal_new_view();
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

		render_scene(_render_scene_type_normal, true, lens_flares, screen_effects, _render_pass_all, _render_scene_depth_range_all, 0.0f);
	}
	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_rasterizer);
}

void rasterizer_global_bloom_initialize_for_new_map(void)
{
	if (!shell_application_type())
	{
		return;
	}

	match_assert(THIS_FILE, 2805, rasterizer_bloom_globals!=NULL);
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
	match_assert(THIS_FILE, 2834, rasterizer_bloom_globals!=NULL);
	rasterizer_bloom_globals->in_cinematics= enter;
}

void rasterizer_global_bloom_set_brightness(real brightness, real overbright, real time)
{
	real current_brightness;
	real current_overbright;
	real current_time= (real)rasterizer_time_get();

	rasterizer_get_bloom_values(&current_brightness, &current_overbright);
	time= MAX(0.0f, time);
	match_assert(THIS_FILE, 2851, rasterizer_bloom_globals!=NULL);
	rasterizer_bloom_globals->values.time_bounds.min= current_time;
	rasterizer_bloom_globals->values.time_bounds.max= current_time + time;
	rasterizer_bloom_globals->values.brightness_bounds.min= current_brightness;
	rasterizer_bloom_globals->values.brightness_bounds.max= brightness;
	rasterizer_bloom_globals->values.overbright_bounds.min= current_overbright;
	rasterizer_bloom_globals->values.overbright_bounds.max= overbright;
}

void rasterizer_global_bloom_set_cinematic_brightness(real brightness, real overbright, real time)
{
	real current_brightness;
	real current_overbright;
	real current_time= (real)rasterizer_time_get();

	rasterizer_get_bloom_values(&current_brightness, &current_overbright);
	time= MAX(0.0f, time);
	match_assert(THIS_FILE, 2875, rasterizer_bloom_globals!=NULL);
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

	match_assert(THIS_FILE, 2897, rasterizer_bloom_globals!=NULL);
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
	match_assert(THIS_FILE, 2911, time_bounds);
	match_assert(THIS_FILE, 2912, brightness_bounds);
	match_assert(THIS_FILE, 2913, overbright_bounds);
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
	bool success= true;

	rasterizer_profile_begin(_rasterizer_profile_screen_effect);
	rasterizer_profile_insert_section_begin("screen effects", NULL);
	rasterizer_shader_submit_reset();
	RASTERIZER_DX9_CALL(global_d3d_device->StretchRect(global_d3d_surface_render_primary, NULL, global_d3d_surface_render_resolved, NULL, D3DTEXF_NONE));
	rasterizer_globals.unknownD5= true;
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

	long target= _rasterizer_target_render_resolved;

	if (global_scenario && !rasterizer_multiple_page_screenshot_in_progress() && !global_window_parameters.is_texture_camera && !global_scene_parameters.depth_range && rasterizer_debug_options.screen_effects)
	{
		if (cinematic_in_progress())
		{
			rasterizer_screen_effect_parameters_OLD const *cinematic_parameters= NULL;

			cinematic_parameters= rasterizer_screen_effect_get_cinematic_parameters(cinematic_parameters);
			if (cinematic_parameters)
			{
				if (cinematic_parameters->depth_of_field_enabled && cinematic_parameters->depth_of_field_separation_distance > 0.0f)
				{
					rasterizer_depth_of_field(cinematic_parameters->depth_of_field_near_blur, cinematic_parameters->depth_of_field_far_blur, cinematic_parameters->depth_of_field_separation_distance);
				}
				if (cinematic_parameters->crossfade_amount > 0.0f)
				{
					rasterizer_profile_insert_section_begin("crossfade", NULL);
					rasterizer_crossfade(cinematic_parameters->crossfade_amount, cinematic_parameters->crossfade_exponent);
					rasterizer_profile_insert_section_end();
				}
			}
		}

		if (global_scenario->screen_effect_references.count > 0)
		{
			s_rasterizer_screen_effect_vertex mesh_vertices[4];
			long reference_index;
			long viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			long viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real offset_x= -0.5f / viewport_width;
			real offset_y= -0.5f / viewport_height;

			set_real_point2d(&mesh_vertices[0].position, -1.0f + offset_x, 1.0f + offset_y);
			set_real_point2d(&mesh_vertices[1].position, 1.0f + offset_x, 1.0f + offset_y);
			set_real_point2d(&mesh_vertices[2].position, -1.0f + offset_x, -1.0f + offset_y);
			set_real_point2d(&mesh_vertices[3].position, 1.0f + offset_x, -1.0f + offset_y);
			set_real_point2d(&mesh_vertices[0].texcoord, 0.0f, 0.0f);
			set_real_point2d(&mesh_vertices[1].texcoord, 1.0f, 0.0f);
			set_real_point2d(&mesh_vertices[2].texcoord, 0.0f, 1.0f);
			set_real_point2d(&mesh_vertices[3].texcoord, 1.0f, 1.0f);
			for (reference_index= 0; reference_index < global_scenario->screen_effect_references.count; reference_index++)
			{
				s_scenario_screen_effect_reference const *reference= TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3087, global_scenario)->screen_effect_references, reference_index, s_scenario_screen_effect_reference);

				if (reference->screen_effect.index != NONE && (reference->runtime_primary_input_interpolator_index != NONE || reference->runtime_secondary_input_interpolator_index != NONE))
				{
					real external_inputs[4]= { 0.0f, 0.0f, 0.0f, 0.0f };

					if (reference->runtime_primary_input_interpolator_index != NONE)
					{
						external_inputs[0]= scenario_interpolator_get_current_value(reference->runtime_primary_input_interpolator_index);
					}
					if (reference->runtime_secondary_input_interpolator_index != NONE)
					{
						external_inputs[1]= scenario_interpolator_get_current_value(reference->runtime_secondary_input_interpolator_index);
					}
					if (external_inputs[0] != 0.0f || external_inputs[1] != 0.0f)
					{
						target= rasterizer_screen_effect_draw(reference->screen_effect.index, external_inputs, 2, 2, mesh_vertices);
					}
				}
			}
		}
	}
	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_screen_effect);
	if (draw_lens_flares)
	{
		target= rasterizer_sun_glows_draw(target);
	}
	rasterizer_fullscreen_quad_copy_target_to_backbuffer(target);
}

void rasterizer_postprocess_frame(void)
{
}

void rasterizer_window_end(void)
{
	bool success= true;

	match_assert(THIS_FILE, 3163, global_d3d_device);
	if (global_window_parameters.rasterizer_target)
	{
		rasterizer_profile_enable(true);
	}
	match_assert(THIS_FILE, 3209, g_rasterizer_window_stack_top>=0);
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

	match_assert(THIS_FILE, 3240, global_d3d_device);
#ifndef TAG_BUILD
	if (global_panorama_initialized)
	{
		RASTERIZER_DX9_CALL(XLiveRender());
	}
#endif
	g_rasterizer_report_shader_code= false;
	RASTERIZER_DX9_CALL(global_d3d_device->EndScene());
	if (rasterizer_debug_options.frame_dump)
	{
		rasterizer_debug_options.frame_dump= false;
	}
	rasterizer_profile_frame_end();
	current_vertex_shader_index= NONE;
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_frame_end failed");
	}
}

void rasterizer_set_dirty_message(rectangle2d const *bounds, byte const *message, long pixel_intensity_scale)
{
	match_assert(THIS_FILE, 3283, bounds);
	match_assert(THIS_FILE, 3284, pixel_intensity_scale>0 && pixel_intensity_scale<256);
	dirty_message= message;
	dirty_message_bounds= *bounds;
	dirty_message_pixel_intensity_scale= pixel_intensity_scale;
}

real rasterizer_get_display_aspect_ratio(void)
{
	real aspect_ratio= rasterizer_globals.width * rasterizer_globals.render_scale / rasterizer_globals.height;

	return aspect_ratio;
}

void rasterizer_present(bitmap_data *screenshot_bitmap, bool depth_buffer)
{
	bool success= true;

#ifndef TAG_BUILD
	if (bink_playback_in_progress())
	{
		return;
	}
#endif

	match_assert(THIS_FILE, 3377, global_d3d_device);
	rasterizer_globals.unknownD5= false;
	if (screenshot_bitmap && screenshot_bitmap->base_address)
	{
		rectangle2d screenshot_bounds= rasterizer_globals.screen_bounds;
		long screenshot_width;
		long screenshot_height;

		if (success)
		{
			/* the text is all that is left of the call before it */
			if (!success)
			{
				error(_error_silent, "### D3DXLoadSurfaceFromSurface failed");
			}
		}

		screenshot_bounds.x1= MIN(screenshot_bounds.x1, screenshot_bounds.x0 + screenshot_bitmap->width);
		screenshot_bounds.y1= MIN(screenshot_bounds.y1, screenshot_bounds.y0 + screenshot_bitmap->height);
		screenshot_width= screenshot_bounds.x1 - screenshot_bounds.x0;
		screenshot_height= screenshot_bounds.y1 - screenshot_bounds.y0;
		match_assert(THIS_FILE, 3403, screenshot_width>0 && screenshot_width<=screenshot_bitmap->width);
		match_assert(THIS_FILE, 3404, screenshot_height>0 && screenshot_height<=screenshot_bitmap->height);
		if ((screenshot_bitmap->format == _bitmap_format_a8r8g8b8 || screenshot_bitmap->format == _bitmap_format_x8r8g8b8) && screenshot_bitmap->mipmap_count == 0)
		{
			D3DLOCKED_RECT d3d_locked_rect;

			RASTERIZER_DX9_CALL(global_d3d_surface_screenshot->LockRect(&d3d_locked_rect, NULL, D3DLOCK_READONLY));
			if (success && d3d_locked_rect.pBits)
			{
				long screenshot_pitch= bitmap_format_get_bits_per_pixel(screenshot_bitmap->format) * screenshot_width / 8;
				long row;

				match_assert(THIS_FILE, 3418, d3d_locked_rect.Pitch>=screenshot_pitch);
				for (row= 0; row < screenshot_height; row++)
				{
					void *destination_pixels= bitmap_2d_address(screenshot_bitmap, 0, (short)row, 0);
					void const *source_pixels= (byte *)d3d_locked_rect.pBits + d3d_locked_rect.Pitch * row;

					csmemcpy(destination_pixels, source_pixels, screenshot_pitch);
				}
				RASTERIZER_DX9_CALL(global_d3d_surface_screenshot->UnlockRect());
			}
			else
			{
				error(_error_silent, "### Failed to lock screenshot surface");
			}
		}
		else
		{
			error(_error_silent, "### ERROR rasterizer_present: invalid bitmap");
			success= false;
		}

		rasterizer_submit_render_target(global_d3d_surface_render_primary, k_rasterizer_submit_unchanged, true);
		rasterizer_clear(0, 0xFFFFFFFF, 0.0f, 0);
	}

	rasterizer_synchronize_textures();
	RASTERIZER_DX9_CALL(global_d3d_device->Present(NULL, NULL, window_globals.hWndPresentTarget, NULL));
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_present failed");
		rasterizer_globals.device_lost= true;
	}
	else
	{
		rasterizer_report_texture_usage();
		rasterizer_display_dirty_message();
		rasterizer_globals.frame_index++;
		rasterizer_particles_frame_end();
		if (!rasterizer_loading_screen_active())
		{
			rasterizer_preload_queued_textures();
		}
	}
}

static void rasterizer_display_dirty_message(void)
{
	bool success= true;

	match_assert(THIS_FILE, 3298, global_d3d_device);
	if (dirty_message && dirty_message_bounds.x0 >= 0 && dirty_message_bounds.y0 >= 0 && dirty_message_bounds.x1 <= rasterizer_get_target_width() && dirty_message_bounds.y1 <= rasterizer_get_target_height())
	{
		IDirect3DSurface9 *d3d_surface= NULL;
		D3DSURFACE_DESC9 d3d_surfacedesc;

		RASTERIZER_DX9_CALL(global_d3d_device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &d3d_surface));
		RASTERIZER_DX9_CALL(d3d_surface->GetDesc(&d3d_surfacedesc));
		if (success && (d3d_surfacedesc.Format == D3DFMT_X8R8G8B8 || d3d_surfacedesc.Format == D3DFMT_A8R8G8B8))
		{
			D3DLOCKED_RECT d3d_locked_rect;

			RASTERIZER_DX9_CALL(d3d_surface->LockRect(&d3d_locked_rect, NULL, D3DLOCK_READONLY));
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
				RASTERIZER_DX9_CALL(d3d_surface->UnlockRect());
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
		d3d_surface->Release();
	}
}

void rasterizer_dispose(void)
{
	bool success= true;

	if (!shell_application_type())
	{
		return;
	}

	rasterizer_preload_shaders_dispose();
	rasterizer_screen_effect_stop();
	rasterizer_particles_dispose();
	rasterizer_primary_targets_dispose();
	rasterizer_secondary_targets_dispose();
	rasterizer_targets_dispose();
	rasterizer_default_bitmaps_dispose();
	rasterizer_transparent_geometry_dispose();
	rasterizer_vertex_shaders_dispose();
	rasterizer_dynavobgeom_dispose();
	rasterizer_screen_effect_dispose();
	rasterizer_vertex_shaders_unused_dispose();
	render_weather_release_pixel_shaders();
	rasterizer_debug_dispose();
	rasterizer_text_cache_dispose();
	rasterizer_profile_dispose();
	rasterizer_widgets_dispose();
	rasterizer_porn_dof_dispose();
	rasterizer_cinematics_dispose();
	texture_cache_delete();
	geometry_cache_delete();
	rasterizer_occlusion_dispose();
	rasterizer_text_dispose();
	rasterizer_shader_submit_dispose();
	if (global_d3d_device)
	{
		global_d3d_device->Release();
		global_d3d_device= NULL;
	}
	if (global_d3d_object)
	{
		global_d3d_object->Release();
		global_d3d_object= NULL;
	}
	if (rasterizer_globals.display_settings_changed)
	{
		bool restored= rasterizer_restore_display_settings(0);

		success= success && restored;
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_dispose failed");
	}
}

bool rasterizer_restore_display_settings(DWORD flags)
{
	bool success= true;

	if (rasterizer_globals.saved_display_settings_valid)
	{
		bool different= true;

		if (flags == 0)
		{
#ifdef TAG_BUILD
			DEVMODEW current_settings;
#else
			DEVMODEA current_settings;
#endif
			bool valid;

			csmemset(&current_settings, 0, sizeof(current_settings));
			current_settings.dmSize= sizeof(current_settings);
			current_settings.dmDriverExtra= 0;
			current_settings.dmFields= DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY;
#ifdef TAG_BUILD
			valid= EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &current_settings) != 0;
#else
			valid= EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &current_settings) != 0;
#endif
			if (valid && current_settings.dmBitsPerPel == SAVED_DISPLAY_SETTINGS.dmBitsPerPel && current_settings.dmPelsWidth == SAVED_DISPLAY_SETTINGS.dmPelsWidth && current_settings.dmPelsHeight == SAVED_DISPLAY_SETTINGS.dmPelsHeight && current_settings.dmDisplayFrequency == SAVED_DISPLAY_SETTINGS.dmDisplayFrequency)
			{
				different= false;
			}
		}

		if (different)
		{
			LONG result;

			error(_error_silent, "resetting display settings");
			SAVED_DISPLAY_SETTINGS.dmFields= DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY;
#ifdef TAG_BUILD
			result= ChangeDisplaySettingsW(&SAVED_DISPLAY_SETTINGS, flags);
#else
			result= ChangeDisplaySettingsA(&SAVED_DISPLAY_SETTINGS, flags);
#endif
			if (result != DISP_CHANGE_SUCCESSFUL)
			{
				error(_error_silent, "ChangeDisplaySettings failed: 0x%8x", result);
				success= false;
			}
		}
	}

	return success;
}

void rasterizer_wait_until_vblank(void)
{
}

void rasterizer_set_vblank_callback(rasterizer_vblank_proc vblank_proc)
{
}

void rasterizer_set_wait_callback(rasterizer_wait_proc wait_proc)
{
}

bool rasterizer_wait_complete(void)
{
	bool pending= false;

	return !pending;
}

long rasterizer_vblank_callback(void const *data)
{
	return 0;
}

void rasterizer_crash_gpu(void)
{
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
	IDirect3DSurface9 *surface= NULL;

	if (file_name && rasterizer_globals.initialized)
	{
		switch (rasterizer_target)
		{
		case _rasterizer_target_render_primary:
			surface= global_d3d_surface_render_primary;
			break;
		case _rasterizer_target_display:
			break;
		default:
			error(_error_silent, "unsupported target");
			break;
		}
		if (surface)
		{
			s_file_reference bmp_file;

			if (file_reference_create_from_path(&bmp_file, file_name, false) && file_exists(&bmp_file))
			{
				file_delete(&bmp_file);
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
		0,
		0,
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
		0,
		0,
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

	match_assert(THIS_FILE, 3827, framebuffer_blend_function>=0 && framebuffer_blend_function<NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS);
	match_assert(THIS_FILE, 3828, srcblend_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS]==NONE);
	match_assert(THIS_FILE, 3829, destblend_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS]==NONE);
	match_assert(THIS_FILE, 3830, blendop_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS]==NONE);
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
	match_assert(THIS_FILE, 3858, stage_index>=0 && stage_index<k_max_texture_stages);
	match_assert(THIS_FILE, 3859, resolution_x);
	match_assert(THIS_FILE, 3860, resolution_y);
	*resolution_x= rasterizer_globals.texture_widths[stage_index];
	*resolution_y= rasterizer_globals.texture_heights[stage_index];
}

void rasterizer_set_texture_resolution(long stage_index, long resolution_x, long resolution_y)
{
	match_assert(THIS_FILE, 3873, stage_index>=0 && stage_index<k_max_texture_stages);
	rasterizer_globals.texture_widths[stage_index]= resolution_x;
	rasterizer_globals.texture_heights[stage_index]= resolution_y;
}

bool rasterizer_set_texture_bitmap_data(short stage, bitmap_data const *bitmap, real lod_bias)
{
	bool success= true;

	match_assert(THIS_FILE, 3888, stage>=0 && stage<k_max_texture_stages);
	if (bitmap)
	{
		void *hardware_format= texture_cache_bitmap_load((bitmap_data *)bitmap, lod_bias);

		((bitmap_data *)bitmap)->frame_indices.last_used= rasterizer_globals.frame_index;
		rasterizer_submit_texture(stage, (IDirect3DBaseTexture9 *)hardware_format);
		rasterizer_set_texture_resolution(stage, bitmap->width, bitmap->height);
	}
	else
	{
		match_vwarn(THIS_FILE, 3901, false, "### NULL texture in rasterizer_set_texture_bitmap_data");
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}

	return success;
}

bool rasterizer_set_texture_direct(short stage, long bitmap_group_index, short bitmap_index, real lod_bias)
{
	bool success= true;
	bool texture_found= false;

	match_assert(THIS_FILE, 3917, stage>=0 && stage<k_max_texture_stages);
	if (bitmap_group_index == NONE)
	{
		bitmap_index= 0;
		bitmap_group_index= global_rasterizer_data->default_textures[_bitmap_type_2d].index;
	}
	if (bitmap_group_index != NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

		sse_prefetch(rasterizer_globals.texture_widths);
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

				bitmap->frame_indices.last_used= rasterizer_globals.frame_index;
				rasterizer_submit_texture(stage, (IDirect3DBaseTexture9 *)hardware_format);
				match_assert(THIS_FILE, 3953, stage>=0 && stage<k_max_texture_stages);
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

	match_assert(THIS_FILE, 3991, stage>=0 && stage<k_max_texture_stages);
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
		match_vwarn(THIS_FILE, 4023, false, "### no texture in rasterizer_set_texture_direct_non_blocking");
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

	match_assert(THIS_FILE, 4046, stage>=0 && stage<k_max_texture_stages);
	match_assert(THIS_FILE, 4047, type>=0 && type<k_bitmap_type_count);
	match_assert(THIS_FILE, 4048, usage>=0 && usage<k_bitmap_usage_count);
	if ((rasterizer_debug_options.bump_mapping || usage != _bitmap_usage_vector) && bitmap_group_index != NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count > 0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index % group->bitmaps.count));

			if (bitmap)
			{
				if (bitmap->type == type)
				{
					rasterizer_set_texture_bitmap_data(stage, bitmap, lod_bias);
					texture_found= true;
				}
				else
				{
					error(_error_silent, "### ERROR incompatible bitmap type in shader got %s expected %s", bitmap_type_get_string(bitmap->type), bitmap_type_get_string(type));
				}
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
			match_vwarn(THIS_FILE, 4099, false, "### no texture in rasterizer_set_texture");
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

	match_assert(THIS_FILE, 4124, stage>=0 && stage<k_max_texture_stages);
	match_assert(THIS_FILE, 4125, type>=0 && type<k_bitmap_type_count);
	match_assert(THIS_FILE, 4126, usage>=0 && usage<k_bitmap_usage_count);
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
			match_vwarn(THIS_FILE, 4192, false, "### no texture in rasterizer_set_texture_non_blocking");
			error(_error_silent, "### ERROR default texture not found (stage=%d, type=%d, usage=%d)", stage, type, usage);
		}
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture_non_blocking failed");
	}

	return would_block;
}

/* The strings have the names that the program uses for the formats, the multisample type and quality and the depth surface. */
static bool rasterizer_primary_targets_initialize(void)
{
	bool success= true;

	if (success)
	{
		RASTERIZER_DX9_CALL_STRING(global_d3d_device->CreateTexture(rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0, rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0, 1, D3DUSAGE_RENDERTARGET, (D3DFORMAT)rasterizer_globals.back_buffer_format, D3DPOOL_DEFAULT, &global_d3d_texture_render_resolved, NULL), "global_d3d_device->CreateTexture( rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0, rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0, 1, D3DUSAGE_RENDERTARGET, rasterizer_globals.display_parameters.backbuffer_format, D3DPOOL_DEFAULT, &global_d3d_texture_render_resolved, NULL)");
	}
	if (success)
	{
		RASTERIZER_DX9_CALL(global_d3d_texture_render_resolved->GetSurfaceLevel(0, &global_d3d_surface_render_resolved));
	}
	if (success)
	{
		RASTERIZER_DX9_CALL_STRING(global_d3d_device->CreateRenderTarget(rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0, rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0, (D3DFORMAT)rasterizer_globals.back_buffer_format, g_rasterizer_multisample_type, g_rasterizer_multisample_quality, FALSE, &global_d3d_surface_render_primary, NULL), "global_d3d_device->CreateRenderTarget(rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0, rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0, rasterizer_globals.display_parameters.backbuffer_format, global_d3d_primary_multisampletype, global_d3d_primary_multisamplequality, FALSE, &global_d3d_surface_render_primary, NULL)");
	}
	if (success)
	{
		RASTERIZER_DX9_CALL_STRING(global_d3d_device->CreateDepthStencilSurface(rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0, rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0, (D3DFORMAT)rasterizer_globals.depth_stencil_format, g_rasterizer_multisample_type, g_rasterizer_multisample_quality, FALSE, &global_d3d_surface_render_z, NULL), "global_d3d_device->CreateDepthStencilSurface(rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0, rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0, rasterizer_globals.display_parameters.depthstencil_format, global_d3d_primary_multisampletype, global_d3d_primary_multisamplequality, FALSE, &global_d3d_surface_render_primary_z, NULL)");
	}
	if (false)
	{
		RASTERIZER_DX9_CALL_STRING(global_d3d_device->CreateTexture(rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0, rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0, 1, 0, (D3DFORMAT)rasterizer_globals.back_buffer_format, D3DPOOL_MANAGED, &global_d3d_backbuffer_snapshot, NULL), "global_d3d_device->CreateTexture(rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0, rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0, 1, 0, rasterizer_globals.display_parameters.backbuffer_format, D3DPOOL_MANAGED, &global_d3d_backbuffer_snapshot, NULL)");
	}

	char const *whiteSource= "float4 main() : COLOR { return float4(1.0f, 1.0f, 0.0f, 1.0f); }        ";
	ID3DXBuffer *pBuffer;

	RASTERIZER_DX9_CALL(D3DXCompileShader(whiteSource, strlen(whiteSource), NULL, NULL, "main", "ps_2_0", 0, &pBuffer, NULL, NULL));
	if (pBuffer)
	{
		RASTERIZER_DX9_CALL_NAMED("CreatePixelShader", global_d3d_device->CreatePixelShader((DWORD const *)pBuffer->GetBufferPointer(), &global_d3d_ps_white));
		pBuffer->Release();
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

	if (success)
	{
		RASTERIZER_DX9_CALL_STRING(global_d3d_device->CreateTexture((rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0), (rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0), 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &global_d3d_texture_z_as_target, NULL), "global_d3d_device->CreateTexture( (rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0), (rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0), 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &global_d3d_texture_z_as_target, NULL)");
		if (success)
		{
			RASTERIZER_DX9_CALL(global_d3d_texture_z_as_target->GetSurfaceLevel(0, &global_d3d_surface_z_as_target));
		}
		if (success)
		{
			if (!rasterizer_globals.unknownE1)
			{
				RASTERIZER_DX9_CALL_STRING(global_d3d_device->CreateDepthStencilSurface((rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0), (rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0), (D3DFORMAT)rasterizer_globals.depth_stencil_format, D3DMULTISAMPLE_NONE, 0, FALSE, &global_d3d_surface_render_z_as_target_z, NULL), "global_d3d_device->CreateDepthStencilSurface( (rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0), (rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0), rasterizer_globals.display_parameters.depthstencil_format, D3DMULTISAMPLE_NONE, 0, FALSE, &global_d3d_surface_render_z_as_target_z, NULL)");
			}
			else
			{
				RASTERIZER_DX9_CALL_STRING(global_d3d_device->CreateRenderTarget(rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0, rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0, (D3DFORMAT)rasterizer_globals.back_buffer_format, g_rasterizer_multisample_type, g_rasterizer_multisample_quality, FALSE, &global_d3d_surface_render_z_as_target_z, NULL), "global_d3d_device->CreateRenderTarget(rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0, rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0, rasterizer_globals.display_parameters.backbuffer_format, global_d3d_primary_multisampletype, global_d3d_primary_multisamplequality, FALSE, &global_d3d_surface_render_z_as_target_z, NULL)");
			}
		}
	}

	rasterizer_allocate_texture(g_motion_sensor_resolution, g_motion_sensor_resolution, 0, _rasterizer_texture_usage_render_target, _bitmap_format_a8r8g8b8, false, (void **)&global_d3d_texture_motion_sensor);
	match_assert(THIS_FILE, 4400, global_d3d_texture_motion_sensor);
	RASTERIZER_DX9_CALL_NAMED("GetSurfaceLevel", global_d3d_texture_motion_sensor->GetSurfaceLevel(0, &global_d3d_surface_motion_sensor));
	if (!global_d3d_texture_motion_sensor || !global_d3d_surface_motion_sensor)
	{
		success= false;
	}

	g_sun_glow_target_height= (long)(rasterizer_globals.height * g_sun_glow_scale);
	g_sun_glow_target_width= (long)(g_sun_glow_target_height * rasterizer_globals.render_scale);
	success= success && rasterizer_allocate_texture(g_sun_glow_target_width, g_sun_glow_target_height, 0, _rasterizer_texture_usage_render_target, _bitmap_format_a8r8g8b8, false, (void **)&global_d3d_texture_sun_glow_primary);
	if (success)
	{
		RASTERIZER_DX9_CALL_NAMED("GetSurfaceLevel", global_d3d_texture_sun_glow_primary->GetSurfaceLevel(0, &global_d3d_surface_sun_glow_primary));
	}
	success= success && rasterizer_allocate_texture(g_sun_glow_target_width, g_sun_glow_target_height, 0, _rasterizer_texture_usage_render_target, _bitmap_format_a8r8g8b8, false, (void **)&global_d3d_texture_sun_glow_secondary);
	if (success)
	{
		RASTERIZER_DX9_CALL_NAMED("GetSurfaceLevel", global_d3d_texture_sun_glow_secondary->GetSurfaceLevel(0, &global_d3d_surface_sun_glow_secondary));
	}
	if (!global_d3d_texture_sun_glow_primary || !global_d3d_surface_sun_glow_primary || !global_d3d_texture_sun_glow_secondary || !global_d3d_surface_sun_glow_secondary)
	{
		success= false;
	}
	SYSTEM_DEBUG_MEMORY("after allocating sun-glow render targets", 4457);
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_secondary_targets_initialize() failed to create offscreen surface(s)");
	}

	return success;
}

static void rasterizer_primary_targets_dispose(void)
{
	if (global_d3d_ps_white)
	{
		global_d3d_ps_white->Release();
		global_d3d_ps_white= NULL;
	}
	if (global_d3d_surface_screenshot)
	{
		global_d3d_surface_screenshot->Release();
		global_d3d_surface_screenshot= NULL;
	}
	if (global_d3d_texture_render_resolved)
	{
		global_d3d_texture_render_resolved->Release();
		global_d3d_texture_render_resolved= NULL;
	}
	if (global_d3d_surface_render_resolved)
	{
		global_d3d_surface_render_resolved->Release();
		global_d3d_surface_render_resolved= NULL;
	}
	if (global_d3d_backbuffer_snapshot)
	{
		global_d3d_backbuffer_snapshot->Release();
		global_d3d_backbuffer_snapshot= NULL;
	}
	if (global_d3d_surface_render_primary)
	{
		global_d3d_surface_render_primary->Release();
		global_d3d_surface_render_primary= NULL;
	}
	if (global_d3d_surface_render_z)
	{
		global_d3d_surface_render_z->Release();
		global_d3d_surface_render_z= NULL;
	}
}

static void rasterizer_secondary_targets_dispose(void)
{
	if (global_d3d_surface_motion_sensor)
	{
		global_d3d_surface_motion_sensor->Release();
		global_d3d_surface_motion_sensor= NULL;
	}
	if (global_d3d_texture_motion_sensor)
	{
		global_d3d_texture_motion_sensor->Release();
		global_d3d_texture_motion_sensor= NULL;
	}
	if (global_d3d_surface_sun_glow_primary)
	{
		global_d3d_surface_sun_glow_primary->Release();
		global_d3d_surface_sun_glow_primary= NULL;
	}
	if (global_d3d_surface_sun_glow_secondary)
	{
		global_d3d_surface_sun_glow_secondary->Release();
		global_d3d_surface_sun_glow_secondary= NULL;
	}
	if (global_d3d_texture_sun_glow_primary)
	{
		rasterizer_deallocate_texture(global_d3d_texture_sun_glow_primary);
		global_d3d_texture_sun_glow_primary= NULL;
	}
	if (global_d3d_texture_sun_glow_secondary)
	{
		rasterizer_deallocate_texture(global_d3d_texture_sun_glow_secondary);
		global_d3d_texture_sun_glow_secondary= NULL;
	}
	if (global_d3d_surface_z_as_target)
	{
		global_d3d_surface_z_as_target->Release();
		global_d3d_surface_z_as_target= NULL;
	}
	if (global_d3d_texture_z_as_target)
	{
		global_d3d_texture_z_as_target->Release();
		global_d3d_texture_z_as_target= NULL;
	}
	if (global_d3d_surface_render_z_as_target_z)
	{
		global_d3d_surface_render_z_as_target_z->Release();
		global_d3d_surface_render_z_as_target_z= NULL;
	}
}

IDirect3DSurface9 *rasterizer_get_target_surface(short rasterizer_target, short mipmap_index)
{
	IDirect3DSurface9 *surface= NULL;

	switch (rasterizer_target)
	{
	case _rasterizer_target_render_resolved:
		surface= global_d3d_surface_render_resolved;
		break;
	case _rasterizer_target_render_primary:
		match_assert(THIS_FILE, 4530, mipmap_index==0);
		surface= global_d3d_surface_render_primary;
		break;
	case _rasterizer_target_display:
		match_assert(THIS_FILE, 4534, mipmap_index==0);
		surface= global_d3d_surface_render_primary;
		break;
	case _rasterizer_target_motion_sensor:
		match_assert(THIS_FILE, 4547, mipmap_index==0);
		surface= global_d3d_surface_motion_sensor;
		break;
	case _rasterizer_target_sun_glow_primary:
		match_assert(THIS_FILE, 4552, mipmap_index==0);
		surface= global_d3d_surface_sun_glow_primary;
		break;
	case _rasterizer_target_sun_glow_secondary:
		match_assert(THIS_FILE, 4556, mipmap_index==0);
		surface= global_d3d_surface_sun_glow_secondary;
		break;
	case _rasterizer_target_dynamic_environment_map_face0:
		match_assert(THIS_FILE, 4566, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[0];
		break;
	case _rasterizer_target_dynamic_environment_map_face1:
		match_assert(THIS_FILE, 4570, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[1];
		break;
	case _rasterizer_target_dynamic_environment_map_face2:
		match_assert(THIS_FILE, 4574, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[2];
		break;
	case _rasterizer_target_dynamic_environment_map_face3:
		match_assert(THIS_FILE, 4578, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[3];
		break;
	case _rasterizer_target_dynamic_environment_map_face4:
		match_assert(THIS_FILE, 4582, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[4];
		break;
	case _rasterizer_target_dynamic_environment_map_face5:
		match_assert(THIS_FILE, 4586, mipmap_index==0);
		surface= global_d3d_surface_dynamic_cubemap[5];
		break;
	default:
		surface= rasterizer_target_get_d3d_surface_mipmap(rasterizer_target, mipmap_index);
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

	/* Clear has no way to leave out a channel, so that one is drawn. */
	if (TEST_BIT(clear_flags, _rasterizer_clear_target_red_bit) | TEST_BIT(clear_flags, _rasterizer_clear_target_green_bit) | TEST_BIT(clear_flags, _rasterizer_clear_target_blue_bit) | TEST_BIT(clear_flags, _rasterizer_clear_target_alpha_bit))
	{
		flags&= ~D3DCLEAR_TARGET;

		DWORD color_write_enable= 0;

		if (TEST_BIT(clear_flags, _rasterizer_clear_target_red_bit))
		{
			color_write_enable|= D3DCOLORWRITEENABLE_RED;
		}
		if (TEST_BIT(clear_flags, _rasterizer_clear_target_green_bit))
		{
			color_write_enable|= D3DCOLORWRITEENABLE_GREEN;
		}
		if (TEST_BIT(clear_flags, _rasterizer_clear_target_blue_bit))
		{
			color_write_enable|= D3DCOLORWRITEENABLE_BLUE;
		}
		if (TEST_BIT(clear_flags, _rasterizer_clear_target_alpha_bit))
		{
			color_write_enable|= D3DCOLORWRITEENABLE_ALPHA;
		}

		rasterizer_submit_global_vertex_shader(10);

		DWORD old_color_write_enable= rasterizer_get_renderstate(D3DRS_COLORWRITEENABLE);
		DWORD old_alpha_blend_enable;
		IDirect3DPixelShader9 *oldpixelshader;
		DWORD old_z_enable;

		RASTERIZER_DX9_CALL(global_d3d_device->GetPixelShader(&oldpixelshader));
		old_alpha_blend_enable= rasterizer_get_renderstate(D3DRS_ALPHABLENDENABLE);
		old_z_enable= rasterizer_get_renderstate(D3DRS_ZENABLE);

		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_FALSE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, color_write_enable);

		DWORD old_cull_mode= rasterizer_get_renderstate(D3DRS_CULLMODE);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		RASTERIZER_DX9_CALL(global_d3d_device->SetPixelShader(lens_flare_pixel_shaders[_shader_sun_clear]));
		rasterizer_draw_target_sized_quad(rasterizer_get_target_width(), rasterizer_get_target_height(), color_clear);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, old_cull_mode);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, old_alpha_blend_enable);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, old_color_write_enable);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, old_z_enable);
		RASTERIZER_DX9_CALL(global_d3d_device->SetPixelShader(oldpixelshader));
	}
	if (flags)
	{
		RASTERIZER_DX9_CALL_STRING(global_d3d_device->Clear(0, NULL, flags, color_clear, depth_clear, stencil_clear), "global_d3d_device->Clear( 0, NULL, flags, color_clear, depth_clear, stencil_clear)");
	}
}

void rasterizer_set_target(short rasterizer_target, short mipmap_index, bool use_z)
{
	bool success= true;
	IDirect3DSurface9 *d3d_surface= NULL;
	IDirect3DSurface9 *d3d_surface_z= NULL;
	bool primary= false;

	if (g_rasterizer_z_target_mode == 1)
	{
		rasterizer_target= _rasterizer_target_z;
	}
	switch (rasterizer_target)
	{
	case _rasterizer_target_render_resolved:
		d3d_surface= global_d3d_surface_render_resolved;
		d3d_surface_z= global_d3d_surface_render_z;
		primary= true;
		break;
	case _rasterizer_target_render_primary:
		match_assert(THIS_FILE, 4702, mipmap_index==0);
		if (!rasterizer_globals.unknownD5)
		{
			d3d_surface= global_d3d_surface_render_primary;
			d3d_surface_z= global_d3d_surface_render_z;
		}
		else
		{
			if (rasterizer_back_buffer_copy_enabled())
			{
				d3d_surface= global_d3d_surface_screenshot;
			}
			else
			{
				RASTERIZER_DX9_CALL(global_d3d_device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &d3d_surface));
				d3d_surface->Release();
			}
			d3d_surface_z= NULL;
		}
		match_assert(THIS_FILE, 4721, d3d_surface);
		primary= true;
		break;
	case _rasterizer_target_display:
		match_vassert(THIS_FILE, 4731, false, "###ERROR### attempt to set front buffer as the render target");
		break;
	case _rasterizer_target_motion_sensor:
		match_assert(THIS_FILE, 4735, mipmap_index==0);
#ifdef TAG_BUILD
		d3d_surface= global_d3d_surface_motion_sensor;
		match_assert(THIS_FILE, 4737, d3d_surface);
#else
		{
			IDirect3DSurface9 *motion_sensor_surface= global_d3d_surface_motion_sensor;
			d3d_surface= motion_sensor_surface;
			match_vassert(THIS_FILE, 4737, motion_sensor_surface, "d3d_surface");
		}
#endif
		break;
	case _rasterizer_target_sun_glow_primary:
		match_assert(THIS_FILE, 4741, mipmap_index==0);
		d3d_surface= global_d3d_surface_sun_glow_primary;
		match_assert(THIS_FILE, 4743, d3d_surface);
		break;
	case _rasterizer_target_sun_glow_secondary:
		match_assert(THIS_FILE, 4746, mipmap_index==0);
		d3d_surface= global_d3d_surface_sun_glow_secondary;
		match_assert(THIS_FILE, 4748, d3d_surface);
		break;
	case _rasterizer_target_z:
		match_assert(THIS_FILE, 4758, mipmap_index==0);
		d3d_surface= global_d3d_surface_z_as_target;
		d3d_surface_z= global_d3d_surface_render_z_as_target_z;
		match_assert(THIS_FILE, 4761, d3d_surface);
		primary= true;
		break;
	case _rasterizer_target_texture_accumulate:
	case _rasterizer_target_convolution2:
		match_assert(THIS_FILE, 4776, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= global_d3d_surface_render_z;
		match_assert(THIS_FILE, 4781, d3d_surface);
		break;
	case _rasterizer_target_render_secondary:
		match_assert(THIS_FILE, 4785, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= global_d3d_surface_render_z;
		match_assert(THIS_FILE, 4788, d3d_surface);
		break;
	case _rasterizer_target_shadow_buffer:
		match_assert(THIS_FILE, 4793, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= rasterizer_target_get_d3d_surface_mipmap(rasterizer_target, 1);
		break;
	case _rasterizer_target_shadow_primary:
	case _rasterizer_target_shadow_secondary:
	case _rasterizer_target_shadow_tertiary:
	case _rasterizer_target_convolution0:
	case _rasterizer_target_convolution1:
		match_assert(THIS_FILE, 4804, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= NULL;
		break;
	case _rasterizer_target_auxiliary1:
		d3d_surface= rasterizer_target_get_d3d_surface_mipmap(rasterizer_target, mipmap_index);
		d3d_surface_z= NULL;
		match_assert(THIS_FILE, 4815, d3d_surface);
		break;
	case _rasterizer_target_active_camo:
		match_assert(THIS_FILE, 4818, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= NULL;
		match_assert(THIS_FILE, 4823, d3d_surface);
		break;
	case _rasterizer_target_texture_camera:
		match_assert(THIS_FILE, 4826, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= NULL;
		match_assert(THIS_FILE, 4831, d3d_surface);
		break;
	case _rasterizer_target_particle_distortion:
		match_assert(THIS_FILE, 4834, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= NULL;
		match_assert(THIS_FILE, 4837, d3d_surface);
		break;
	case _rasterizer_target_bloom_primary:
	case _rasterizer_target_bloom_secondary:
	case _rasterizer_target_autoexposure_gamma_lut:
		match_assert(THIS_FILE, 4844, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= global_d3d_surface_render_z;
		match_assert(THIS_FILE, 4847, d3d_surface);
		break;
	case _rasterizer_target_dynamic_gamma:
		match_vassert(THIS_FILE, 4851, false, "_rasterizer_target_dynamic_gamma is no longer available");
		break;
	case _rasterizer_target_dynamic_environment_map_face0:
		match_assert(THIS_FILE, 4869, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[0];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face1:
		match_assert(THIS_FILE, 4874, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[1];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face2:
		match_assert(THIS_FILE, 4879, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[2];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face3:
		match_assert(THIS_FILE, 4884, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[3];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face4:
		match_assert(THIS_FILE, 4889, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[4];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_dynamic_environment_map_face5:
		match_assert(THIS_FILE, 4894, mipmap_index==0);
		d3d_surface= global_d3d_surface_dynamic_cubemap[5];
		d3d_surface_z= global_d3d_surface_dynamic_cubemap_z;
		break;
	case _rasterizer_target_water_refraction:
		match_assert(THIS_FILE, 4899, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= NULL;
		break;
	case _rasterizer_target_water_reflection:
		match_assert(THIS_FILE, 4904, mipmap_index==0);
		d3d_surface= rasterizer_target_get_d3d_surface(rasterizer_target);
		d3d_surface_z= NULL;
		break;
	default:
		match_unreachable(THIS_FILE, 4910);
		break;
	}
	if (!d3d_surface)
	{
		success= false;
	}
	else
	{
#ifdef TAG_BUILD
		rasterizer_submit_render_target(d3d_surface, use_z ? d3d_surface_z : NULL, primary);
#else
		IDirect3DSurface9 *const &z_stencil= use_z ? d3d_surface_z : NULL;
		rasterizer_submit_render_target(d3d_surface, z_stencil, primary);
#endif
		if (true)
		{
			D3DVIEWPORT8 d3d_viewport;

			if (global_window_parameters.rasterizer_target == _rasterizer_target_dynamic_environment_map)
			{
				d3d_viewport.X= 0;
				d3d_viewport.Y= 0;
				d3d_viewport.Width= g_dynamic_environment_map_resolution;
				d3d_viewport.Height= g_dynamic_environment_map_resolution;
				d3d_viewport.MinZ= 0.0f;
				d3d_viewport.MaxZ= 1.0f;
			}
			else if (rasterizer_target == _rasterizer_target_render_primary || rasterizer_target == _rasterizer_target_dynamic_environment_map || rasterizer_target == _rasterizer_target_texture_accumulate || rasterizer_target == _rasterizer_target_render_secondary || rasterizer_target == render_texture_camera_get_target())
			{
				if (rasterizer_target == render_texture_camera_get_target() && global_window_parameters.is_texture_camera)
				{
					d3d_viewport.X= 0;
					d3d_viewport.Y= 0;
					d3d_viewport.Width= rasterizer_get_target_width();
					d3d_viewport.Height= rasterizer_get_target_height();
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
				D3DSURFACE_DESC9 d3d_surface_desc;

				RASTERIZER_DX9_CALL_STRING(d3d_surface->GetDesc(&d3d_surface_desc), "IDirect3DSurface9_GetDesc(d3d_surface, &d3d_surface_desc)");
				d3d_viewport.X= 0;
				d3d_viewport.Y= 0;
				d3d_viewport.Width= d3d_surface_desc.Width;
				d3d_viewport.Height= d3d_surface_desc.Height;
				d3d_viewport.MinZ= 0.0f;
				d3d_viewport.MaxZ= 1.0f;
			}
			RASTERIZER_DX9_CALL(global_d3d_device->SetViewport(&d3d_viewport));
		}
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_target failed");
	}
}

void rasterizer_set_target_as_texture(short stage, short rasterizer_target, short max_mipmap)
{
	bool success= true;
	IDirect3DBaseTexture9 *d3d_texture= NULL;
	long resolution_x= 0;
	long resolution_y= 0;

	match_assert(THIS_FILE, 5034, stage>=0 && stage<4);
	rasterizer_target_get_resolution(rasterizer_target, &resolution_x, &resolution_y);
	rasterizer_set_texture_resolution(stage, resolution_x, resolution_y);
	switch (rasterizer_target)
	{
	case _rasterizer_target_render_primary:
	case _rasterizer_target_render_resolved:
		match_assert(THIS_FILE, 5054, max_mipmap==0);
		d3d_texture= global_d3d_texture_render_resolved;
		break;
	case _rasterizer_target_display:
		match_vassert(THIS_FILE, 5059, false, "###ERROR### attempt to set front buffer as a texture");
		break;
	case _rasterizer_target_motion_sensor:
		match_assert(THIS_FILE, 5062, max_mipmap==0);
		d3d_texture= global_d3d_texture_motion_sensor;
		break;
	case _rasterizer_target_sun_glow_primary:
		match_assert(THIS_FILE, 5066, max_mipmap==0);
		d3d_texture= global_d3d_texture_sun_glow_primary;
		break;
	case _rasterizer_target_sun_glow_secondary:
		match_assert(THIS_FILE, 5070, max_mipmap==0);
		d3d_texture= global_d3d_texture_sun_glow_secondary;
		break;
	case _rasterizer_target_z:
		match_assert(THIS_FILE, 5080, max_mipmap==0);
		d3d_texture= global_d3d_texture_z_as_target;
		break;
	case _rasterizer_target_texture_accumulate:
		match_assert(THIS_FILE, 5090, max_mipmap==0);
		d3d_texture= rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_render_secondary:
		match_assert(THIS_FILE, 5095, max_mipmap==0);
		d3d_texture= rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_active_camo:
		match_assert(THIS_FILE, 5099, max_mipmap==0);
		d3d_texture= rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_particle_distortion:
		match_assert(THIS_FILE, 5104, max_mipmap==0);
		d3d_texture= rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_auxiliary1:
		match_assert(THIS_FILE, 5108, max_mipmap==0);
		d3d_texture= rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_texture_camera:
		match_assert(THIS_FILE, 5113, max_mipmap==0);
		d3d_texture= rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_bloom_primary:
	case _rasterizer_target_bloom_secondary:
	case _rasterizer_target_autoexposure_gamma_lut:
		match_assert(THIS_FILE, 5120, max_mipmap==0);
		d3d_texture= rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	case _rasterizer_target_dynamic_gamma:
		match_vassert(THIS_FILE, 5125, false, "rasterizer_target_dynamic_gamma is no longer available");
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
		match_assert(THIS_FILE, 5154, max_mipmap==0);
		d3d_texture= rasterizer_target_get_d3d_texture(rasterizer_target);
		break;
	default:
		match_unreachable(THIS_FILE, 5158);
		break;
	}
	match_assert(THIS_FILE, 5161, d3d_texture);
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
}

void rasterizer_set_rigid_node_matrix(s_model_skinning_matrix const *matrix)
{
	rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, matrix, 3, false);
	current_model_skinning_region_index= 0;
}

void rasterizer_set_model_skinning(long region_index)
{
	long count= 0;

	if (region_index != NONE)
	{
		s_model_skinning_matrix const *matrices= model_skinning_get_region_matrices(global_rasterizer_state.model_skinning, region_index, &count);

		match_assert(THIS_FILE, 5244, count>0 && count<=MAXIMUM_NODES_PER_RENDER_MODEL_SECTION);
		rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, matrices, count * 3, true);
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
		rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, &identity, count * 3, true);
	}
}

#ifndef TAG_BUILD
/* Only the fixed-size identity copy below has the shader constant cache loop inlined. */
#pragma inline_depth(1)
static __forceinline void rasterizer_submit_model_skinning_matrices(s_model_skinning_matrix const *matrices, long count)
{
	global_vertex_shader_constant_cache.set(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, matrices, count * 3);
	global_d3d_device->SetVertexShaderConstantF(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, (float const *)matrices, count * 3);
}
#pragma inline_depth()
#endif

void rasterizer_set_model_skinning_new(long model_skinning_memory_index, long region_index)
{
	long count= 0;

	if (region_index != NONE)
	{
		s_model_skinning_matrix const *matrices= model_skinning_get_region_matrices((s_model_skinning const *)rasterizer_memory_get(model_skinning_memory_index), region_index, &count);

		match_assert(THIS_FILE, 5282, count>0 && count<=MAXIMUM_NODES_PER_RENDER_MODEL_SECTION);
#ifdef TAG_BUILD
		rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, matrices, count * 3, false);
#else
		rasterizer_submit_model_skinning_matrices(matrices, count);
#endif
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
		rasterizer_submit_vertex_shader_constant(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, &identity, count * 3, false);
	}
}

void rasterizer_set_frustum_z(real z_near, real z_far)
{
	bool success= true;

	match_assert(THIS_FILE, 5333, global_d3d_device);
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_frustum_z failed");
	}
}

void rasterizer_set_stencil_mode(short stencil_mode)
{
	bool success= true;

	match_assert(THIS_FILE, 5357, global_d3d_device);
	if (g_rasterizer_stencil_in_use)
	{
		return;
	}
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
	case _rasterizer_stencil_mode_write_mark:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, 0xCC);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 0xFFFFFFFF);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0xFFFFFFFF);
		break;
	case _rasterizer_stencil_mode_only_mark:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, 0xCC);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 0xFFFFFFFF);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0);
		break;
	case _rasterizer_stencil_mode_only_sky:
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		rasterizer_submit_renderstate(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
		rasterizer_submit_renderstate(D3DRS_STENCILREF, 0xFF);
		rasterizer_submit_renderstate(D3DRS_STENCILMASK, 0xFF);
		rasterizer_submit_renderstate(D3DRS_STENCILWRITEMASK, 0);
		break;
	default:
		match_vassert(THIS_FILE, 5457, false, "### ERROR unsupported stencil mode");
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
}

real rasterizer_distance_to_z_value(real distance, long z_value_type)
{
	real const z_buffer_maximum= 1.0f;
	real z_value;

	if (z_value_type == _rasterizer_z_value_w_buffer)
	{
		z_value= (distance / rasterizer_globals.clip_planes.z_far) * z_buffer_maximum;
	}
	else
	{
		z_value= distance;
	}
	z_value= PIN(z_value, 0.0f, z_buffer_maximum);

	return z_value;
}

/* Only calculates: Direct3D 9 has nothing to give the planes to. */
void rasterizer_set_z_clipping(bool enable, real z_near, real z_far)
{
	if (FALSE && !rasterizer_debug_options.wbuffer_clip_enable)
	{
		enable= false;
	}
	if (enable)
	{
		z_near= rasterizer_distance_to_z_value(z_near, _rasterizer_z_value_z_buffer);
		z_far= rasterizer_distance_to_z_value(z_far, _rasterizer_z_value_z_buffer);
		z_near= PIN(z_near, rasterizer_globals.z_near_value, rasterizer_globals.z_far_value);
		z_far= PIN(z_far, rasterizer_globals.z_near_value, rasterizer_globals.z_far_value);
	}
	else
	{
		z_near= rasterizer_globals.z_near_value;
		z_far= rasterizer_globals.z_far_value;
	}
}

short rasterizer_get_stencil_mode(void)
{
	return current_stencil_mode;
}

void rasterizer_set_texture_stage_usage(long stage, long usage)
{
	rasterizer_submit_sampler_state(stage, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(stage, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(stage, D3DSAMP_MAXMIPLEVEL, 0);
	switch (usage)
	{
	case _texture_stage_usage_point:
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		break;
	case _texture_stage_usage_clamp:
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
		break;
	case _texture_stage_usage_wrap:
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_WRAP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
		break;
	case _texture_stage_usage_border:
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
		break;
	case _texture_stage_usage_target_point:
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		break;
	case _texture_stage_usage_target_linear:
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		break;
	case _texture_stage_usage_target_trilinear:
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
		break;
	case _texture_stage_usage_target_border:
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSW, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
		break;
	default:
		match_unreachable(THIS_FILE, 5656);
		break;
	}
}

bool rasterizer_surface_lock(void const *surface, long *width, long *height, long *pitch, void **data)
{
	IDirect3DSurface9 *d3d_surface= (IDirect3DSurface9 *)surface;
	bool success= true;
	bool locked= false;

	match_assert(THIS_FILE, 5673, width);
	match_assert(THIS_FILE, 5674, height);
	match_assert(THIS_FILE, 5675, pitch);
	match_assert(THIS_FILE, 5676, data);
	if (d3d_surface)
	{
		D3DSURFACE_DESC9 d3d_surfacedesc;

		RASTERIZER_DX9_CALL(d3d_surface->GetDesc(&d3d_surfacedesc));
		if (success && (d3d_surfacedesc.Format == D3DFMT_X8R8G8B8 || d3d_surfacedesc.Format == D3DFMT_A8R8G8B8))
		{
			D3DLOCKED_RECT d3d_locked_rect;

			RASTERIZER_DX9_CALL(d3d_surface->LockRect(&d3d_locked_rect, NULL, 0));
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

	RASTERIZER_DX9_CALL_STRING(((IDirect3DSurface9 *)surface)->UnlockRect(), "IDirect3DSurface9_UnlockRect((IDirect3DSurface9 *) surface)");
}

void rasterizer_dump_target_to_file(short rasterizer_target, char *file_name, rectangle2d *bounds)
{
	IDirect3DSurface9 *d3d_surface= NULL;

	switch (rasterizer_target)
	{
	case _rasterizer_target_render_primary:
		d3d_surface= global_d3d_surface_render_primary;
		break;
	case _rasterizer_target_display:
		match_vassert(THIS_FILE, 5786, false, "###ERROR### attempt to dump front buffer to file");
		break;
	case _rasterizer_target_motion_sensor:
		d3d_surface= global_d3d_surface_motion_sensor;
		break;
	case _rasterizer_target_sun_glow_primary:
		d3d_surface= global_d3d_surface_sun_glow_primary;
		break;
	case _rasterizer_target_sun_glow_secondary:
		d3d_surface= global_d3d_surface_sun_glow_secondary;
		break;
	case _rasterizer_target_z:
		d3d_surface= global_d3d_surface_z_as_target;
		match_assert(THIS_FILE, 5800, d3d_surface);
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

static bool rasterizer_dump_surface_to_bmp_file_safe(IDirect3DSurface9 *surface, char const *file_name)
{
	bool success= false;

	if (surface && file_name && rasterizer_globals.initialized)
	{
#ifdef TAG_BUILD
		success= SUCCEEDED(D3DXSaveSurfaceToFileW(c_string_converter(file_name).get_wide(), D3DXIFF_BMP, surface, NULL, NULL));
#else
		success= SUCCEEDED(D3DXSaveSurfaceToFileA(file_name, D3DXIFF_BMP, surface, NULL, NULL));
#endif
	}

	return success;
}

bool rasterizer_allocate_texture(long width, long height, long mipmap_count, long usage, short format, bool linear, void **out_hardware_format)
{
	IDirect3DTexture9 *pTexture= NULL;
	bool success= true;

	linear|= IS_POWER_OF_2(width);
	linear|= IS_POWER_OF_2(height);

	D3DFORMAT hardware_format= (D3DFORMAT)rasterizer_bitmap_format_to_hardware_format(format, 0, linear);

	match_assert(THIS_FILE, 5943, out_hardware_format);
	match_assert(THIS_FILE, 5944, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_TEXTURE_USAGES));
	if (hardware_format == (D3DFORMAT)NONE)
	{
		error(_error_silent, "bitmap uses unsupported texture format");
		success= false;
	}
	else if (hardware_format == D3DFMT_P8)
	{
		error(_error_silent, "figure out why D3D won't create a P8 texture");
		success= false;
	}
	else
	{
		RASTERIZER_DX9_CREATE("CreateTexture", global_d3d_device->CreateTexture(width, height, mipmap_count + 1, texture_usage_flags[usage], hardware_format, texture_usage_pools[usage], &pTexture, NULL));
		success= success && pTexture;
		if (!success)
		{
			success= true;
			RASTERIZER_DX9_CREATE("CreateTexture", global_d3d_device->CreateTexture(width, height, mipmap_count + 1, texture_usage_flags[usage], D3DFMT_A8R8G8B8, texture_usage_pools[usage], &pTexture, NULL));
			success= success && pTexture;
		}
	}
	*out_hardware_format= pTexture;

	return success;
}

bool rasterizer_allocate_cube_texture(long width, long mipmap_count, long usage, short format, void **out_hardware_format)
{
	IDirect3DCubeTexture9 *pTexture= NULL;
	bool success= true;
	bool linear= IS_POWER_OF_2(width);
	D3DFORMAT hardware_format= (D3DFORMAT)rasterizer_bitmap_format_to_hardware_format(format, 0, linear);

	match_assert(THIS_FILE, 6004, out_hardware_format);
	match_assert(THIS_FILE, 6005, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_TEXTURE_USAGES));
	if (hardware_format == (D3DFORMAT)NONE)
	{
		error(_error_silent, "bitmap uses unsupported texture format");
		success= false;
	}
	else
	{
		RASTERIZER_DX9_CREATE("CreateCubeTexture", global_d3d_device->CreateCubeTexture(width, mipmap_count + 1, texture_usage_flags[usage], hardware_format, texture_usage_pools[usage], &pTexture, NULL));
		success= success && pTexture;
		if (!success)
		{
			success= true;
			RASTERIZER_DX9_CREATE("CreateCubeTexture", global_d3d_device->CreateCubeTexture(width, mipmap_count + 1, texture_usage_flags[usage], D3DFMT_A8R8G8B8, texture_usage_pools[usage], &pTexture, NULL));
			success= success && pTexture;
		}
	}
	*out_hardware_format= pTexture;

	return success;
}

bool rasterizer_allocate_volume_texture(long width, long height, long depth, long mipmap_count, long usage, short format, void **out_hardware_format)
{
	IDirect3DVolumeTexture9 *pTexture= NULL;
	bool success= true;
	bool linear= IS_POWER_OF_2(width);

	linear|= IS_POWER_OF_2(height);

	D3DFORMAT hardware_format= (D3DFORMAT)rasterizer_bitmap_format_to_hardware_format(format, 0, linear);

	match_assert(THIS_FILE, 6061, out_hardware_format);
	match_assert(THIS_FILE, 6062, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_TEXTURE_USAGES));
	if (hardware_format == (D3DFORMAT)NONE)
	{
		error(_error_silent, "bitmap uses unsupported texture format");
		success= false;
	}
	else
	{
		RASTERIZER_DX9_CREATE("CreateVolumeTexture", global_d3d_device->CreateVolumeTexture(width, height, depth, mipmap_count + 1, texture_usage_flags[usage], hardware_format, texture_usage_pools[usage], &pTexture, NULL));
		success= success && pTexture;
		if (!success)
		{
			success= true;
			RASTERIZER_DX9_CREATE("CreateVolumeTexture", global_d3d_device->CreateVolumeTexture(width, height, depth, mipmap_count + 1, texture_usage_flags[usage], D3DFMT_A8R8G8B8, texture_usage_pools[usage], &pTexture, NULL));
			success= success && pTexture;
		}
	}
	*out_hardware_format= pTexture;

	return success;
}

bool rasterizer_allocate_palette(void **out_hardware_format)
{
	match_assert(THIS_FILE, 6107, out_hardware_format);
	*out_hardware_format= debug_malloc(256 * sizeof(unsigned long), 0, THIS_FILE, 6108, NULL, NULL, NULL);

	return *out_hardware_format != NULL;
}

/* The hardware format of an index buffer is the number of a big Direct3D buffer, which many share, and the first index in it. */
bool rasterizer_allocate_index_buffer(long index_count, long usage, void **out_hardware_format)
{
	long hardware_format= NONE;
	bool success= index_count <= k_index_buffer_index_count;

	match_assert(THIS_FILE, 6121, out_hardware_format);
	match_assert(THIS_FILE, 6122, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_BUFFER_USAGES));
	if (shell_application_type() != _shell_application_tool && success)
	{
		if (!global_d3d_index_buffer_count || g_index_buffer_next_index + index_count > global_d3d_index_buffer_count << 18)
		{
			long buffer_size= k_index_buffer_index_count * sizeof(word);
			IDirect3DIndexBuffer9 *pIndexBuffer= NULL;

			RASTERIZER_DX9_CREATE("CreateIndexBuffer", global_d3d_device->CreateIndexBuffer(buffer_size, buffer_usage_flags[usage], D3DFMT_INDEX16, buffer_usage_pools[usage], &pIndexBuffer, NULL));
			success= success && pIndexBuffer;
			if (success && global_d3d_index_buffer_count < k_maximum_d3d_buffer_count)
			{
				global_d3d_index_buffers[global_d3d_index_buffer_count++]= pIndexBuffer;
				g_index_buffer_next_index= (global_d3d_index_buffer_count - 1) << 18;
			}
		}
		if (success)
		{
			hardware_format= g_index_buffer_next_index;
			g_index_buffer_next_index+= index_count;
		}
	}
	*out_hardware_format= (void *)hardware_format;

	return success;
}

bool rasterizer_allocate_vertex_buffer(long vertex_count, long vertex_size, long extra_size, long usage, void **out_hardware_format)
{
	IDirect3DVertexBuffer9 *pVertexBuffer= NULL;
	bool success= true;
	long buffer_size= vertex_count * vertex_size + extra_size;

	match_assert(THIS_FILE, 6167, global_d3d_device);
	match_assert(THIS_FILE, 6168, out_hardware_format);
	match_assert(THIS_FILE, 6169, usage>=0 && usage<NUMBER_OF_RASTERIZER_BUFFER_USAGES);
	RASTERIZER_DX9_CREATE("CreateVertexBuffer", global_d3d_device->CreateVertexBuffer(buffer_size, buffer_usage_flags[usage], 0, buffer_usage_pools[usage], &pVertexBuffer, NULL));
	success= success && pVertexBuffer;
	*out_hardware_format= pVertexBuffer;
	if (success && global_d3d_vertex_buffer_count < k_maximum_d3d_buffer_count)
	{
		global_d3d_vertex_buffers[global_d3d_vertex_buffer_count++]= pVertexBuffer;
	}

	return success;
}

void rasterizer_deallocate_texture(void *hardware_format)
{
	match_assert(THIS_FILE, 6193, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 6194);
	if (hardware_format)
	{
		((IDirect3DBaseTexture9 *)hardware_format)->Release();
		hardware_format= NULL;
	}
}

void rasterizer_deallocate_palette(void *hardware_format)
{
	debug_free(hardware_format, THIS_FILE, 6203);
}

long rasterizer_palette_type_get_data_size(long palette_type)
{
	match_assert(THIS_FILE, 6209, (palette_type >= 0) && (palette_type < NUMBER_OF_RASTERIZER_PALETTE_TYPES));

	return palette_type_entry_counts[palette_type] * sizeof(unsigned long);
}

unsigned long rasterizer_insert_fence(void)
{
	return 0;
}

void rasterizer_block_on_fence(unsigned long fence)
{
}

bool rasterizer_fence_is_pending(long fence)
{
	BOOL pending= FALSE;

	return pending != 0;
}

void rasterizer_begin_visibility_test(void)
{
	match_vassert(THIS_FILE, 6249, false, "BAD PROGRAMMER!!");
}

void rasterizer_end_visibility_test(long visibility_test_index)
{
	match_vassert(THIS_FILE, 6258, false, "BAD PROGRAMMER!!");
}

long rasterizer_get_visibility_test_result(long visibility_test_index, bool wait, unsigned __int64 *result)
{
	long visibility_test_result;

	match_vassert(THIS_FILE, 6270, false, "BAD PROGRAMMER!!");
	visibility_test_result= NONE;

	return visibility_test_result;
}

#ifdef TAG_BUILD
void rasterizer_flush_palettes_for_bsp_load(void)
{
	g_rasterizer_e3_hack_palette_count= 0;
	global_e3_hack_palette_last_set_index= NONE;
}

void rasterizer_flush_palettes_for_new_bsp(void)
{
	for (long stage_index= 0; stage_index < RASTERIZER_MAXIMUM_TEXTURE_STAGES; stage_index++)
	{
		rasterizer_unset_hack_palette(stage_index);
	}
	global_e3_hack_palette_last_set_index= NONE;
}

long rasterizer_e3_hack_palette_new(void const *palette_data)
{
	long palette_index= NONE;

	if (g_rasterizer_e3_hack_palette_count >= 0 && g_rasterizer_e3_hack_palette_count < k_rasterizer_e3_hack_palette_count)
	{
		if (global_e3_hack_palettes[g_rasterizer_e3_hack_palette_count])
		{
			rasterizer_palette_delete(global_e3_hack_palettes[g_rasterizer_e3_hack_palette_count]);
			global_e3_hack_palettes[g_rasterizer_e3_hack_palette_count]= NULL;
		}
		rasterizer_palette_new(_rasterizer_palette_type_256, (unsigned long const *)palette_data, (void **)&global_e3_hack_palettes[g_rasterizer_e3_hack_palette_count]);
		palette_index= g_rasterizer_e3_hack_palette_count;
		g_rasterizer_e3_hack_palette_count++;
	}
	else
	{
		match_vassert(THIS_FILE, 6419, false, "blew k_rasterizer_e3_hack_palette_count");
	}

	return palette_index;
}
#else
void rasterizer_flush_palettes_for_bsp_load(void)
{
	global_e3_hack_palette_last_set_index= NONE;
}

/* the name is a guess */
static long rasterizer_get_structure_lightmap_index(void)
{
	match_assert(THIS_FILE, 6324, global_structure_bsp_index!=NONE);

	scenario_structure_bsp_reference *reference= TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6328, global_scenario_get())->structure_bsp_references, global_structure_bsp_index, scenario_structure_bsp_reference);

	match_assert(THIS_FILE, 6330, reference);

	return reference->structure_lightmap.index;
}

/* Takes the palettes of the lightmaps, which the game has in their tags. */
void rasterizer_flush_palettes_for_new_bsp(void)
{
	long lightmap_index;

	for (long stage_index= 0; stage_index < RASTERIZER_MAXIMUM_TEXTURE_STAGES; stage_index++)
	{
		rasterizer_unset_hack_palette(stage_index);
	}
	global_e3_hack_palette_last_set_index= NONE;
	g_rasterizer_e3_hack_palette_count= 0;
	lightmap_index= rasterizer_get_structure_lightmap_index();
	if (lightmap_index != NONE)
	{
		structure_lightmap *lightmap= (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, lightmap_index);

		for (long group_index= 0; group_index < lightmap->groups.count; group_index++)
		{
			structure_lightmap_group *group= TAG_BLOCK_GET_ELEMENT(&lightmap->groups, group_index, structure_lightmap_group);

			for (long palette_index= 0; palette_index < group->section_palettes.count; palette_index++)
			{
				if (g_rasterizer_e3_hack_palette_count >= 0 && g_rasterizer_e3_hack_palette_count < k_rasterizer_e3_hack_palette_count)
				{
					bool success= true;
					unsigned long *palette= TAG_BLOCK_GET_ELEMENT(&group->section_palettes, 0, unsigned long) + 256 * palette_index;

					global_e3_hack_palettes[g_rasterizer_e3_hack_palette_count]= palette;
					RASTERIZER_DX9_CALL_NAMED("SetPaletteEntries", global_d3d_device->SetPaletteEntries(palette_index + 1, (PALETTEENTRY const *)palette));

					long hack_palette_index= g_rasterizer_e3_hack_palette_count++;

					match_vwarn(THIS_FILE, 6380, palette_index == hack_palette_index, "lightmaps will have some problems");
				}
				else
				{
					match_vassert(THIS_FILE, 6384, false, "blew k_rasterizer_e3_hack_palette_count");
				}
			}
		}
	}
}

/* The game takes its palettes from the lightmaps. */
long rasterizer_e3_hack_palette_new(void const *palette_data)
{
	return NONE;
}
#endif

void rasterizer_set_hack_palette(long stage_index, long palette_index)
{
	if (palette_index >= 0 && palette_index < g_rasterizer_e3_hack_palette_count)
	{
		match_assert(THIS_FILE, 6442, stage_index>=0 && stage_index<4);
	}
	else
	{
		match_vwarn(THIS_FILE, 6450, false, "rasterizer_set_hack_palette: invalid palette index");
	}
}

void rasterizer_unset_hack_palette(long stage_index)
{
	match_assert(THIS_FILE, 6460, stage_index>=0 && stage_index<4);
}

unsigned long rasterizer_sample_hack_palette(long palette_index, long color_index)
{
	unsigned long color= 0x00FF4060;

	if (palette_index >= 0 && palette_index < g_rasterizer_e3_hack_palette_count)
	{
		unsigned long *palette_data_pointer= NULL;

#ifdef TAG_BUILD
		palette_data_pointer= global_e3_hack_palettes[palette_index];
#else
		/* an original bug: the address in the table is meant */
		palette_data_pointer= (unsigned long *)&global_e3_hack_palettes[palette_index];
#endif
		if (palette_data_pointer)
		{
			long index= color_index & 0xFF;

			color= palette_data_pointer[index];
		}
	}
	else if (palette_index != NONE)
	{
		match_vwarn(THIS_FILE, 6499, false, "rasterizer_sample_hack_palette: invalid palette index");
	}

	return color;
}

bool rasterizer_acquire_pushbuffer_handle(s_pushbuffer_handle *handle, long size_request_in_dwords)
{
	bool success= true;

	return success;
}

void rasterizer_release_pushbuffer_handle(s_pushbuffer_handle *handle)
{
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

	use_lightmaps= use_lightmaps && !render_default_lighting;

	return use_lightmaps;
}

bool rasterizer_shader_submit_and_render_to_target(long shader_index, long layer_index, long layer_pass_index, long implementation_index, long rasterizer_target, bool draw_default_mesh_on_all_mipmaps)
{
	bool rendered= false;

	match_assert(THIS_FILE, 6858, layer_pass_index!=NONE || draw_default_mesh_on_all_mipmaps);
	if (shader_index != NONE)
	{
		long const level_of_detail_index= 0;
		s_shader_definition const *shader= (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);

		match_assert(THIS_FILE, 6864, shader);

		s_shader_template_definition const *template_definition= (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader->shader_template.index);
		s_shader_template_postprocess_definition_new const *shader_template_def= TAG_BLOCK_GET_ELEMENT(&template_definition->postprocess_definition, 0, s_shader_template_postprocess_definition_new const);

		match_assert(THIS_FILE, 6868, shader_template_def);
		if (PIN(level_of_detail_index, 0, shader_template_def->levels_of_detail.count - 1) == level_of_detail_index)
		{
			s_shader_template_postprocess_level_of_detail_new const *template_lod= shader_template_def->get_level_of_detail(level_of_detail_index);

			if (FLAG(layer_index) & template_lod->available_layer_flags)
			{
				s_tag_block_index const *layer= shader_template_def->get_layer(template_lod->layers.start_index + layer_index);

				for (long pass_index= 0; pass_index < layer->count; pass_index++)
				{
					if (layer_pass_index == NONE || layer_pass_index == pass_index)
					{
						s_shader_template_postprocess_pass_new const *template_pass_reference= shader_template_def->get_pass(layer->start_index + pass_index);
						s_shader_pass_definition const *shader_pass= (s_shader_pass_definition const *)tag_get(SHADER_PASS_DEFINITION_TAG, template_pass_reference->pass.index);
						s_shader_pass_postprocess_definition_new const *pass_postprocess= TAG_BLOCK_GET_ELEMENT(&shader_pass->postprocess_definition, 0, s_shader_pass_postprocess_definition_new const);
						s_shader_pass_postprocess_implementation_new const *implementation= pass_postprocess->get_implementation(implementation_index);

						if (implementation->vertex_shader_index != NONE)
						{
							rasterizer_shader_submit_reset();
							rasterizer_shader_submit(shader_index, 0, layer_index, pass_index, implementation_index, 0.0f);
							rasterizer_submit_geometry_vertex_shader(implementation->vertex_shader_index, 0, 0);
							rasterizer_submit_stream_and_declaration_flush();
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
	long resolution_x= 0;
	long resolution_y= 0;
	long mipmap_count= rasterizer_target_get_mipmap_count(rasterizer_target);

	rasterizer_target_get_resolution(rasterizer_target, &resolution_x, &resolution_y);
	for (long level= 0; level < mipmap_count; level++)
	{
		rasterizer_set_target((short)rasterizer_target, (short)level, false);

		real alpha= mipmap_count > 1 ? (real)level / (real)(mipmap_count - 1) : 0.0f;
		real_rectangle2d bounds;

		set_real_rectangle2d(&bounds, 0.0f, (real)resolution_x, 0.0f, (real)resolution_y);
		rasterizer_fullscreen_quad_draw(&bounds, NULL, draw_all_mipmaps_get_register, NULL, &alpha, 4, false);
		resolution_x/= 2;
		resolution_y/= 2;
	}
}

static bool draw_all_mipmaps_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
		break;
	case _fullscreen_quad_texture0_register:
	case _fullscreen_quad_texture0_register + 1:
	case _fullscreen_quad_texture0_register + 2:
	case _fullscreen_quad_texture0_register + 3:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		break;
	case _fullscreen_quad_texture0_register + 4:
	{
		real const *mipmap_fraction= (real const *)data;
		D3DCOLOR color= D3DCOLOR_ARGB((DWORD)(*mipmap_fraction * 255.0f), 0, 0, 0);

		output->i= *(real const *)&color;
		break;
	}
	default:
		return false;
	}

	return true;
}

IDirect3DVertexShader9 *rasterizer_create_vertex_shader(unsigned long const *tokens)
{
	bool success= true;
	IDirect3DVertexShader9 *shader= NULL;

	RASTERIZER_DX9_CALL(global_d3d_device->CreateVertexShader(tokens, &shader));
	match_assert(THIS_FILE, 6934, success);

	return shader;
}

void rasterizer_shader_constants_restore(void)
{
	global_d3d_device->SetVertexShaderConstantF(0, (float const *)&global_vertex_shader_constant_cache, k_rasterizer_vertex_shader_constant_count);
	global_d3d_device->SetPixelShaderConstantF(0, (float const *)&global_pixel_shader_constant_cache, k_rasterizer_pixel_shader_constant_count);
}

#ifndef TAG_BUILD
/* Nobody calls these in the game; the names are ours. */
void rasterizer_unused0(void)
{
}
#endif
