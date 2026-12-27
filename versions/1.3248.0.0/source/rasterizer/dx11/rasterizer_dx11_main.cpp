#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "shell/shell.h"
#include <windows.h>
#include "rasterizer_dx11_constants.h"
#include "cache/cache_files.h"
#include "tag_files/tag_files.h"
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "shaders/shader_definitions.h"
#include "cache/texture_cache.h"
#include "bitmaps/bitmap_group.h"
#include "game/game_globals.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_fullscreen_passes.h"
#undef memset

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_main.cpp"

extern void *rasterizer_device;
extern void (*rasterizer_texture_release_callback)(void *hardware_format);

void **rasterizer_get_device_address(void)
{
	return &rasterizer_device;
}

void rasterizer_deallocate_texture(void *hardware_format)
{
	match_assert(THIS_FILE, 6170, hardware_format);
	if ((unsigned long)(size_t)hardware_format != 0xDEADBABE)
	{
		debug_track_nonheap_free(hardware_format, THIS_FILE, 6173);

		if (rasterizer_texture_release_callback)
			rasterizer_texture_release_callback(hardware_format);
		if (hardware_format)
			((IUnknown *)hardware_format)->Release();
	}
}

void rasterizer_deallocate_index_buffer(void *hardware_format)
{
	match_assert(THIS_FILE, 6191, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 6192);
	if (hardware_format)
		((IUnknown *)hardware_format)->Release();
}

void rasterizer_deallocate_vertex_buffer(void *hardware_format)
{
	match_assert(THIS_FILE, 6201, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 6202);
	if (hardware_format)
		((IUnknown *)hardware_format)->Release();
}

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

s_rasterizer_bloom_globals *rasterizer_bloom_globals;
static long const palette_type_entry_counts[NUMBER_OF_RASTERIZER_PALETTE_TYPES] = { 32, 64, 128, 256 };

static void rasterizer_get_bloom_values(real *brightness, real *overbright);

void rasterizer_global_bloom_initialize_for_new_map(void)
{
	if (!shell_application_type())
	{
		return;
	}

	match_assert(THIS_FILE, 2454, rasterizer_bloom_globals!=NULL);
	memset(rasterizer_bloom_globals, 0, sizeof(*rasterizer_bloom_globals));
	rasterizer_bloom_globals->values.brightness_bounds.max= 0.5f;
	rasterizer_bloom_globals->values.overbright_bounds.max= 0.5f;
	rasterizer_bloom_globals->cinematic_values.brightness_bounds.max= 0.5f;
	rasterizer_bloom_globals->cinematic_values.overbright_bounds.max= 0.5f;
	rasterizer_bloom_override_globals_initialize_for_new_map();
}

void rasterizer_global_bloom_enter_cinematics(bool enter)
{
	match_assert(THIS_FILE, 2515, rasterizer_bloom_globals!=NULL);
	rasterizer_bloom_globals->in_cinematics= enter;
}

void rasterizer_global_bloom_set_brightness(real brightness, real overbright, real time)
{
	real current_brightness;
	real current_overbright;
	real current_time= (real)rasterizer_time_get();

	rasterizer_get_bloom_values(&current_brightness, &current_overbright);
	time= MAX(0.0f, time);
	match_assert(THIS_FILE, 2532, rasterizer_bloom_globals!=NULL);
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
	match_assert(THIS_FILE, 2556, rasterizer_bloom_globals!=NULL);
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

	match_assert(THIS_FILE, 2578, rasterizer_bloom_globals!=NULL);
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
	match_assert(THIS_FILE, 2592, time_bounds);
	match_assert(THIS_FILE, 2593, brightness_bounds);
	match_assert(THIS_FILE, 2594, overbright_bounds);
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

long rasterizer_palette_type_get_data_size(long palette_type)
{
	match_assert(THIS_FILE, 6212, (palette_type >= 0) && (palette_type < NUMBER_OF_RASTERIZER_PALETTE_TYPES));

	return palette_type_entry_counts[palette_type] * sizeof(unsigned long);
}

enum { k_max_texture_stages = 8 };
void rasterizer_get_texture_resolution(long stage_index, long *resolution_x, long *resolution_y)
{
	match_assert(THIS_FILE, 3472, stage_index>=0 && stage_index<k_max_texture_stages);
	match_assert(THIS_FILE, 3473, resolution_x);
	match_assert(THIS_FILE, 3474, resolution_y);
	*resolution_x= rasterizer_globals.texture_widths[stage_index];
	*resolution_y= rasterizer_globals.texture_heights[stage_index];
}

__declspec(noinline) void rasterizer_set_texture_resolution(long stage_index, long resolution_x, long resolution_y)
{
	match_assert(THIS_FILE, 3487, stage_index>=0 && stage_index<k_max_texture_stages);
	rasterizer_globals.texture_widths[stage_index]= resolution_x;
	rasterizer_globals.texture_heights[stage_index]= resolution_y;
}

extern ID3D11Device *rasterizer_d3d_device;

ID3D11Device **rasterizer_get_d3d_device(void)
{
	return &rasterizer_d3d_device;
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

bool draw_all_mipmaps_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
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
		unsigned long color = (unsigned long)(*mipmap_fraction * 255.0f) << 24;

		output->i= *(real const *)&color;
		break;
	}
	default:
		return false;
	}

	return true;
}

struct ID3D11ShaderResourceView;
bool rasterizer_submit_texture(unsigned long stage, ID3D11ShaderResourceView *texture);
void rasterizer_submit_renderstate(unsigned long state, unsigned long value);

bool rasterizer_allocate_palette(void **out_hardware_format)
{
	*out_hardware_format = (void *)(size_t)0xDEADBABE;
	return true;
}

bool rasterizer_set_texture_bitmap_data(short stage, bitmap_data const *bitmap, real lod_bias)
{
	bool success= true;

	match_assert(THIS_FILE, 3502, stage>=0 && stage<k_max_texture_stages);
	if (bitmap)
	{
		void *hardware_format= texture_cache_bitmap_load((bitmap_data *)bitmap, lod_bias);

		if ((unsigned long)(size_t)hardware_format == 0xDEADBABE)
		{
			hardware_format = NULL;
		}

		((bitmap_data *)bitmap)->frame_indices.last_used= rasterizer_globals.frame_index;
		rasterizer_submit_texture(stage, (ID3D11ShaderResourceView *)hardware_format);
		rasterizer_set_texture_resolution(stage, bitmap->width, bitmap->height);
	}
	else
	{
		match_vwarn(THIS_FILE, 3526, false, "### NULL texture in rasterizer_set_texture_bitmap_data");
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}

	return success;
}

enum
{
	D3DBLEND_ONE = 2,
	D3DBLEND_SRCCOLOR = 3,
	D3DBLEND_DESTCOLOR = 9,
	D3DBLENDOP_REVSUBTRACT = 3,
	D3DBLENDOP_MIN = 4,
	D3DBLENDOP_MAX = 5
};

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

void rasterizer_set_framebuffer_blend_function(short framebuffer_blend_function)
{
	match_assert(THIS_FILE, 3441, framebuffer_blend_function>=0 && framebuffer_blend_function<NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, framebuffer_blend_function != _shader_framebuffer_blend_function_none);
	if (framebuffer_blend_function != _shader_framebuffer_blend_function_none)
	{
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, srcblend_table[framebuffer_blend_function]);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, destblend_table[framebuffer_blend_function]);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, blendop_table[framebuffer_blend_function]);
	}
}

#undef strlen
extern long g_current_vertex_shader_index;
extern GUID const WKPDID_D3DDebugObjectName;

ID3D11VertexShader *rasterizer_create_vertex_shader(unsigned long const *tokens, size_t length)
{
	ID3D11VertexShader *shader = NULL;
	HRESULT result = global_d3d->CreateVertexShader(tokens, length, NULL, &shader);
	if (result < 0)
		rasterizer_dx11_error(result, "global_d3d->CreateVertexShader(tokens, length, NULL, &shader)");
	bool success = result >= 0;
	match_assert(THIS_FILE, 6672, success);

	char const *name = g_current_vertex_shader_index != NONE ? tag_name_strip_path(tag_get_name(g_current_vertex_shader_index)) : "unknown";
	if (shader)
		shader->SetPrivateData(WKPDID_D3DDebugObjectName, (UINT)strlen(name), name);
	return shader;
}

void rasterizer_deallocate_palette(void *hardware_format)
{
	debug_free(hardware_format, THIS_FILE, 6185);
}

static short last_texture_width;
static short last_texture_height;

void rasterizer_set_texture(short stage, e_bitmap_type type, e_bitmap_usage usage, long bitmap_group_index, short bitmap_index, real lod_bias)
{
	bool success= true;
	bool texture_found= false;

	match_assert(THIS_FILE, 3690, stage>=0 && stage<k_max_texture_stages);
	match_assert(THIS_FILE, 3691, type>=0 && type<k_bitmap_type_count);
	match_assert(THIS_FILE, 3692, usage>=0 && usage<k_bitmap_usage_count);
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
			match_vwarn(THIS_FILE, 3743, false, "### no texture in rasterizer_set_texture");
			error(_error_silent, "### ERROR default texture not found (stage=%d, type=%d, usage=%d)", stage, type, usage);
		}
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture failed");
	}
}

bool rasterizer_set_texture_direct_non_blocking(short stage, long bitmap_group_index, short bitmap_index)
{
	bool success= true;
	bool texture_found= false;
	bool would_block= false;

	match_assert(THIS_FILE, 3635, stage>=0 && stage<k_max_texture_stages);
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
		match_vwarn(THIS_FILE, 3667, false, "### no texture in rasterizer_set_texture_direct_non_blocking");
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture_direct failed");
	}

	return would_block;
}

bool rasterizer_set_texture_non_blocking(short stage, e_bitmap_type type, e_bitmap_usage usage, long bitmap_group_index, short bitmap_index)
{
	bool success= true;
	bool texture_found= false;
	bool would_block= false;

	match_assert(THIS_FILE, 3768, stage>=0 && stage<k_max_texture_stages);
	match_assert(THIS_FILE, 3769, type>=0 && type<k_bitmap_type_count);
	match_assert(THIS_FILE, 3770, usage>=0 && usage<k_bitmap_usage_count);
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
			match_vwarn(THIS_FILE, 3836, false, "### no texture in rasterizer_set_texture_non_blocking");
			error(_error_silent, "### ERROR default texture not found (stage=%d, type=%d, usage=%d)", stage, type, usage);
		}
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture_non_blocking failed");
	}

	return would_block;
}

void *shell_get_game_engine(void);
struct s_rasterizer_game_engine
{
	struct s_vtable
	{
		void *unknown[0x248 / sizeof(void *)];
		void *(*get_texture)(s_rasterizer_game_engine *, void *);
	} *vtable;
};

extern void *rasterizer_texture_override;
extern long rasterizer_texture_override_offset;

bool rasterizer_set_texture_direct(short stage, long bitmap_group_index, short bitmap_index, real lod_bias)
{
	bool success= true;
	bool texture_found= false;

	match_assert(THIS_FILE, 3542, stage>=0 && stage<k_max_texture_stages);
	if (bitmap_group_index == NONE)
	{
		bitmap_index= 0;
		bitmap_group_index= global_rasterizer_data->default_textures[_bitmap_type_2d].index;
	}
	if (bitmap_group_index != NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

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
				void *hardware_format;
				if (rasterizer_texture_override && bitmap->cache_pixels_offset[0] == rasterizer_texture_override_offset && bitmap_index != 0)
				{
					s_rasterizer_game_engine *engine= (s_rasterizer_game_engine *)shell_get_game_engine();
					hardware_format= engine->vtable->get_texture(engine, rasterizer_texture_override);
					rasterizer_texture_override= NULL;
				}
				else
				{
					hardware_format= texture_cache_bitmap_load(bitmap, lod_bias);
				}

				if ((unsigned long)(size_t)hardware_format == 0xDEADBABE)
					hardware_format= NULL;

				bitmap->frame_indices.last_used= rasterizer_globals.frame_index;
				rasterizer_submit_texture(stage, (ID3D11ShaderResourceView *)hardware_format);
				match_assert(THIS_FILE, 3597, stage>=0 && stage<k_max_texture_stages);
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

#define RASTERIZER_DX11_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11.h"

enum { D3D11_BIND_CONSTANT_BUFFER = 4 };

template<unsigned int size>
void c_shader_constants<size>::initialize(void)
{
	if (buffer)
	{
		buffer->Release();
		buffer = NULL;
	}

	memset(registers, 0, sizeof(registers));
	D3D11_BUFFER_DESC desc;
	desc.ByteWidth = sizeof(registers);
	desc.Usage = D3D11_USAGE_DYNAMIC;
	desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	desc.MiscFlags = 0;
	desc.StructureByteStride = 0;

	if (rasterizer_d3d_call_begin)
		rasterizer_d3d_call_begin(RASTERIZER_DX11_H, 200);
	HRESULT result = global_d3d->CreateBuffer(&desc, NULL, &buffer);
	if (result < 0)
		rasterizer_dx11_error(result, "global_d3d->CreateBuffer(&desc, NULL, &buffer)");
	if (rasterizer_d3d_call_end)
		rasterizer_d3d_call_end();
}

void rasterizer_initialize_shader_constants(void)
{
	g_vertex_shader_constants.initialize();
	g_pixel_shader_constants.initialize();
	g_vertex_shader_constants.update();
	rasterizer_get_context()->VSSetConstantBuffers(0, 1, g_vertex_shader_constants.get_buffer_address());
	g_pixel_shader_constants.update();
	rasterizer_get_context()->PSSetConstantBuffers(0, 1, g_pixel_shader_constants.get_buffer_address());
}

void rasterizer_set_debug_object_name(ID3D11DeviceChild *object, char const *name)
{
	if (object)
		object->SetPrivateData(WKPDID_D3DDebugObjectName, (UINT)strlen(name), name);
}
