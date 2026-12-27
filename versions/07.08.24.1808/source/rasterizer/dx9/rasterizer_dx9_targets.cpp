/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_targets.cpp"

enum
{
	k_rasterizer_target_max_mipmaps = 4
};

/* ---------- structures */

struct s_rasterizer_target
{
	IDirect3DTexture9 *d3d_texture_storage;
	IDirect3DSurface9 *d3d_surface_storage[k_rasterizer_target_max_mipmaps];
	long mipmap_count;
	long width;
	long height;
	bool pending_deallocation;
};

/* ---------- prototypes */

bool rasterizer_target_allocate(long rasterizer_target, long width, long height, bool z_surface, long mipmap_count);
void rasterizer_target_deallocate(long rasterizer_target);
static s_rasterizer_target *rasterizer_target_get(long rasterizer_target);

/* ---------- globals */

static s_rasterizer_target rasterizer_targets[k_rasterizer_target_count];

/* ---------- code */

bool rasterizer_targets_initialize(void)
{
	bool success= true;
	real aspect_ratio= (real)rasterizer_get_target_width() / (real)rasterizer_get_target_height();

	success= success && rasterizer_target_allocate(_rasterizer_target_texture_accumulate, rasterizer_get_target_width(), rasterizer_get_target_height(), false, 1);

	success= success && rasterizer_target_allocate(_rasterizer_target_shadow_buffer, g_shadow_buffer_resolution, g_shadow_buffer_resolution, true, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_shadow_primary, g_shadow_buffer_resolution / 4, g_shadow_buffer_resolution / 4, false, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_shadow_secondary, g_shadow_buffer_resolution / 4, g_shadow_buffer_resolution / 4, false, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_shadow_tertiary, g_shadow_buffer_resolution / 4, g_shadow_buffer_resolution / 4, false, 1);

	success= success && rasterizer_target_allocate(_rasterizer_target_bloom_primary, (long)(g_bloom_target_height * aspect_ratio), g_bloom_target_height, false, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_bloom_secondary, (long)(g_bloom_target_height * aspect_ratio), g_bloom_target_height, false, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_active_camo, rasterizer_get_target_width() / g_active_camo_divisor, rasterizer_get_target_height() / g_active_camo_divisor, false, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_auxiliary1, g_shadow_buffer_resolution / 2, g_shadow_buffer_resolution / 2, false, 3);

	success= success && rasterizer_target_allocate(_rasterizer_target_water_reflection, g_shadow_buffer_resolution, g_shadow_buffer_resolution / 2, false, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_water_refraction, g_shadow_buffer_resolution, g_shadow_buffer_resolution / 2, false, 1);

	success= success && rasterizer_target_allocate(_rasterizer_target_convolution0, (long)(g_convolution_target_height * aspect_ratio), g_convolution_target_height, false, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_convolution1, (long)(g_convolution_target_height * aspect_ratio), g_convolution_target_height, false, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_convolution2, rasterizer_get_target_width(), rasterizer_get_target_height(), false, 1);

	success= success && rasterizer_target_allocate(_rasterizer_target_particle_distortion, rasterizer_get_target_width() / g_particle_distortion_divisor, rasterizer_get_target_height() / g_particle_distortion_divisor, false, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_autoexposure_gamma_lut, g_autoexposure_gamma_lut_width, g_autoexposure_gamma_lut_height, false, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_render_secondary, rasterizer_get_target_width(), rasterizer_get_target_height(), false, 1);

	return success;
}

void rasterizer_targets_dispose(void)
{
	rasterizer_target_deallocate(_rasterizer_target_texture_accumulate);
	rasterizer_target_deallocate(_rasterizer_target_shadow_buffer);
	rasterizer_target_deallocate(_rasterizer_target_shadow_primary);
	rasterizer_target_deallocate(_rasterizer_target_shadow_secondary);
	rasterizer_target_deallocate(_rasterizer_target_shadow_tertiary);
	rasterizer_target_deallocate(_rasterizer_target_bloom_primary);
	rasterizer_target_deallocate(_rasterizer_target_bloom_secondary);
	rasterizer_target_deallocate(_rasterizer_target_active_camo);
	rasterizer_target_deallocate(_rasterizer_target_auxiliary1);
	rasterizer_target_deallocate(_rasterizer_target_water_reflection);
	rasterizer_target_deallocate(_rasterizer_target_water_refraction);
	rasterizer_target_deallocate(_rasterizer_target_convolution0);
	rasterizer_target_deallocate(_rasterizer_target_convolution1);
	rasterizer_target_deallocate(_rasterizer_target_convolution2);
	rasterizer_target_deallocate(_rasterizer_target_particle_distortion);
	rasterizer_target_deallocate(_rasterizer_target_autoexposure_gamma_lut);
	rasterizer_target_deallocate(_rasterizer_target_render_secondary);
}

bool rasterizer_target_allocate(long rasterizer_target, long width, long height, bool z_surface, long mipmap_count)
{
	bool success= true;
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);

	if (rasterizer_target==_rasterizer_target_shadow_buffer)
	{
		mipmap_count= 1;
	}

	if (!target->d3d_texture_storage && !target->pending_deallocation)
	{
		target->mipmap_count= PIN(mipmap_count, 0, k_rasterizer_target_max_mipmaps);
		target->width= width;
		target->height= height;

		RASTERIZER_DX9_CALL(global_d3d_device->CreateTexture(width, height, target->mipmap_count, D3DUSAGE_RENDERTARGET, z_surface ? D3DFMT_R32F: D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &target->d3d_texture_storage, (HANDLE*)NULL));

		csmemset(target->d3d_surface_storage, 0, sizeof(target->d3d_surface_storage));
		for (long mip= 0; success && mip<mipmap_count; mip++)
		{
			RASTERIZER_DX9_CALL(target->d3d_texture_storage->GetSurfaceLevel((UINT)mip, &target->d3d_surface_storage[mip]));
		}

		/* the second surface of the shadow buffer is its depth buffer */
		if (rasterizer_target==_rasterizer_target_shadow_buffer)
		{
			RASTERIZER_DX9_CALL(global_d3d_device->CreateDepthStencilSurface(width, height, D3DFMT_D24X8, D3DMULTISAMPLE_NONE, 0, true, &target->d3d_surface_storage[1], (HANDLE*)NULL));
			target->mipmap_count= 2;
		}
	}

	return success;
}

void rasterizer_target_deallocate(long rasterizer_target)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);

	if (!target->d3d_texture_storage)
	{
		return;
	}

	for (long mip= 0; mip<k_rasterizer_target_max_mipmaps; mip++)
	{
		if (target->d3d_surface_storage[mip])
		{
			target->d3d_surface_storage[mip]->Release();
			target->d3d_surface_storage[mip]= NULL;
		}
	}

	if (target->d3d_texture_storage)
	{
		target->d3d_texture_storage->Release();
		target->d3d_texture_storage= NULL;
	}
}

IDirect3DTexture9 *rasterizer_target_get_d3d_texture(long rasterizer_target)
{
	if (rasterizer_target==NONE)
	{
		return NULL;
	}

	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	IDirect3DTexture9 *result= NULL;

	if (!target->pending_deallocation)
	{
		result= target->d3d_texture_storage;
	}

	return result;
}

IDirect3DSurface9 *rasterizer_target_get_d3d_surface(long rasterizer_target)
{
	return rasterizer_target_get_d3d_surface_mipmap(rasterizer_target, 0);
}

IDirect3DSurface9 *rasterizer_target_get_d3d_surface_mipmap(long rasterizer_target, long mipmap_index)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	IDirect3DSurface9 *result= NULL;

	if (target->d3d_texture_storage && !target->pending_deallocation && mipmap_index>=0 && mipmap_index<target->mipmap_count)
	{
		match_assert(THIS_FILE, 380, mipmap_index<NUMBEROF(target->d3d_surface_storage));

		result= target->d3d_surface_storage[mipmap_index];
	}

	return result;
}

bool rasterizer_target_get_resolution(long rasterizer_target, long *resolution_x, long *resolution_y)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	bool result= false;

	match_assert(THIS_FILE, 398, resolution_x);
	match_assert(THIS_FILE, 399, resolution_y);

	if (target->d3d_texture_storage && !target->pending_deallocation)
	{
		*resolution_x= target->width;
		*resolution_y= target->height;
		result= true;
	}
	else if (rasterizer_target==_rasterizer_target_render_primary || rasterizer_target==_rasterizer_target_render_resolved || rasterizer_target==_rasterizer_target_z || rasterizer_target==_rasterizer_target_z_texture)
	{
		*resolution_x= rasterizer_get_target_width();
		*resolution_y= rasterizer_get_target_height();
		result= true;
	}
	else if (rasterizer_target==_rasterizer_target_sun_glow_primary || rasterizer_target==_rasterizer_target_sun_glow_secondary)
	{
		*resolution_x= g_sun_glow_target_width;
		*resolution_y= g_sun_glow_target_height;
		result= true;
	}
	else
	{
		*resolution_x= 0;
		*resolution_y= 0;
		result= false;
	}

	return result;
}

long rasterizer_target_get_mipmap_count(long rasterizer_target)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	long mipmap_count= 0;

	if (target->d3d_texture_storage && !target->pending_deallocation)
	{
		mipmap_count= target->mipmap_count;
	}
	else if (rasterizer_target==_rasterizer_target_render_primary || rasterizer_target==_rasterizer_target_z)
	{
		mipmap_count= 1;
	}
	else
	{
		mipmap_count= 0;
	}

	return mipmap_count;
}

bool rasterizer_target_is_usable(long rasterizer_target)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	bool is_usable= false;

	if (target->d3d_texture_storage && !target->pending_deallocation)
	{
		is_usable= true;
	}

	return is_usable;
}

bool rasterizer_target_is_allocated(long rasterizer_target)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	bool is_allocated= false;

	if (target->d3d_texture_storage)
	{
		is_allocated= true;
	}

	return is_allocated;
}

static s_rasterizer_target *rasterizer_target_get(long rasterizer_target)
{
	match_assert(THIS_FILE, 504, rasterizer_target>=0 && rasterizer_target<k_rasterizer_target_count);

	return &rasterizer_targets[rasterizer_target];
}
