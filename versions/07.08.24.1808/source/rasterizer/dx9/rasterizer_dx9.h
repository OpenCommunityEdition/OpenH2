#ifndef __RASTERIZER_DX9_H__
#define __RASTERIZER_DX9_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "main/main_screenshot.h"
#endif
#include "math/color_math.h"
#include "rasterizer/dx9/d3d9_interfaces.h"

#include <xmmintrin.h>

/* ---------- constants */

#define RASTERIZER_DX9_H "e:\\h2v\\main\\source\\rasterizer\\dx9\\rasterizer_dx9.h"

enum
{
	k_rasterizer_vertex_shader_constant_count = 256,
	k_rasterizer_pixel_shader_constant_count = 32
};

/* ---------- types */

/* What the registers of a shader hold, so that setting them to the same values again can be skipped. Its name and those of its methods are made up. */
template<unsigned long size>
class c_shader_constant_cache
{
public:
	c_shader_constant_cache()
	{
		clear();
	}

	void clear()
	{
		csmemset(m_registers, 0, sizeof(m_registers));
	}

	void set(unsigned long index, void const *data, unsigned long count)
	{
		s_register const *source= (s_register const *)data;
		s_register *destination= &m_registers[index];

		for (unsigned long i= 0; i < count; i++)
		{
			_mm_storeu_ps(destination[i].n, _mm_loadu_ps(source[i].n));
		}
	}

	bool set_if_different(unsigned long index, void const *data, unsigned long count)
	{
		match_assert(RASTERIZER_DX9_H, 73, index < size && index + count <= size);

		s_register const *source= (s_register const *)data;
		s_register *destination= &m_registers[index];

		for (unsigned long i= 0; i < count; i++)
		{
			if (unsigned long difference= (source[i].bits[0] ^ destination[i].bits[0]) | (source[i].bits[1] ^ destination[i].bits[1]) | (source[i].bits[2] ^ destination[i].bits[2]) | (source[i].bits[3] ^ destination[i].bits[3]))
			{
				set(index + i, &source[i], count - i);
				return true;
			}
		}

		return false;
	}

	float const *get_registers() const
	{
		return m_registers[0].n;
	}

private:
	union s_register
	{
		float n[4];
		unsigned long bits[4];
	};

	s_register m_registers[size];
};

/* A color as shaders want it. The names are made up. */
struct real_rgba_constant
{
	real_rgba_constant(real_rgb_color const &color, real color_alpha)
	{
		rgb= color;
		alpha= color_alpha;
	}

	real_rgb_color rgb;
	real alpha;
};

/* ---------- globals */

extern IDirect3D9Ex *global_d3d_object;
extern IDirect3DDevice9 *global_d3d_device;
extern D3DCAPS9 global_d3d_caps;
extern c_shader_constant_cache<k_rasterizer_vertex_shader_constant_count> global_vertex_shader_constant_cache;
extern c_shader_constant_cache<k_rasterizer_pixel_shader_constant_count> global_pixel_shader_constant_cache;

extern IDirect3DSurface9 *global_d3d_surface_render_primary;
extern IDirect3DSurface9 *global_d3d_surface_render_z;
extern IDirect3DTexture9 *global_d3d_texture_render_resolved;
extern IDirect3DTexture9 *global_d3d_texture_z_as_target;
extern IDirect3DTexture9 *global_d3d_texture_sun_glow_primary;
extern IDirect3DSurface9 *global_d3d_surface_sun_glow_primary;
extern IDirect3DTexture9 *global_d3d_texture_sun_glow_secondary;
extern IDirect3DSurface9 *global_d3d_surface_sun_glow_secondary;
extern IDirect3DTexture9 *global_d3d_texture_motion_sensor;
extern IDirect3DSurface9 *global_d3d_surface_motion_sensor;
extern IDirect3DSurface9 *global_d3d_surface_render_z_as_target_z;
extern IDirect3DSurface9 *global_d3d_surface_render_resolved;
extern IDirect3DSurface9 *global_d3d_surface_z_as_target;

/* Drawn to in place of the back buffer when rasterizer_back_buffer_copy_enabled() says so, which it never does. Its name is from an assertion. */
extern IDirect3DSurface9 *global_d3d_surface_screenshot;

/* 31's name for it, for render.cpp */
#define global_d3d_surface_screenshot global_d3d_surface_screenshot

/* 0: not drawing depth; 1: drawing it into _rasterizer_target_z; 2: drawing it into a second target together with the color. The name is made up. */
extern long g_rasterizer_z_target_mode;

/* the size of the targets for the glow of the sun, chosen in rasterizer_dx9_main.cpp; the names are made up */
extern long g_sun_glow_target_height;
extern long g_sun_glow_target_width;

/* While it is set, rasterizer_set_stencil_mode does nothing. The name is made up. */
extern bool g_rasterizer_stencil_in_use;

/* Until the end of the frame every change of the vertex shader is written to the log. The name is made up. */
extern bool g_rasterizer_report_shader_code;

/* The index buffers of the geometry cache (pc_texture_cache.cpp clears them). The name is made up. */
extern IDirect3DIndexBuffer9 *global_d3d_index_buffers[];

/* ---------- prototypes */

void rasterizer_shader_constants_restore(void);
IDirect3DSurface9 *rasterizer_get_target_surface(short rasterizer_target, short mipmap_index);

/* ---------- public code */

/* An index buffer in the hardware format of a tag: its number, and the index in it where the indices start. The name of the first one is made up after the second's. */
__forceinline IDirect3DIndexBuffer9 *GetIB(long thelong)
{
	match_assert(RASTERIZER_DX9_H, 346, thelong != NONE);

	return global_d3d_index_buffers[thelong >> 18];
}

__forceinline long GetIBStart(long thelong)
{
	match_assert(RASTERIZER_DX9_H, 351, thelong != NONE);

	return thelong & 0x3FFFF;
}

inline void rasterizer_submit_vertex_shader_constants(unsigned long start_register, void const *data, unsigned long count, bool skip_if_same)
{
	if (!skip_if_same)
	{
		global_vertex_shader_constant_cache.set(start_register, data, count);
	}
	else if (!global_vertex_shader_constant_cache.set_if_different(start_register, data, count))
	{
		return;
	}

	global_d3d_device->SetVertexShaderConstantF(start_register, (float const *)data, count);
}

inline bool rasterizer_submit_vertex_shader_constant(unsigned long start_register, void const *data, unsigned long count, bool skip_if_same)
{
	rasterizer_submit_vertex_shader_constants(start_register, data, count, skip_if_same);

	return true;
}

inline void rasterizer_submit_pixel_shader_constants(unsigned long start_register, void const *data, unsigned long count, bool skip_if_same)
{
	if (!skip_if_same)
	{
		global_pixel_shader_constant_cache.set(start_register, data, count);
	}
	else if (!global_pixel_shader_constant_cache.set_if_different(start_register, data, count))
	{
		return;
	}

	global_d3d_device->SetPixelShaderConstantF(start_register, (float const *)data, count);
}

/* render.obj and rasterizer_dx9_main.obj each have their own copy */
static inline bool rasterizer_back_buffer_copy_enabled(void)
{
#ifdef TAG_BUILD
	return false;
#else
	return screenshot_in_progress();
#endif
}

#endif // __RASTERIZER_DX9_H__
