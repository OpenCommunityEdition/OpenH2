#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer_dx11_targets.h"
#include <windows.h>

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_targets.cpp"

enum { k_rasterizer_target_max_mipmaps = 4 };

struct s_rasterizer_target
{
	ID3D11ShaderResourceView *d3d_texture_storage;
	ID3D11RenderTargetView *d3d_surface_storage[k_rasterizer_target_max_mipmaps];
	long mipmap_count;
	long width;
	long height;
	bool pending_deallocation;
};

static_assert(sizeof(s_rasterizer_target) == 0x38, "target stride");

static s_rasterizer_target *rasterizer_target_get(long rasterizer_target);
static s_rasterizer_target rasterizer_targets[k_rasterizer_target_count];
extern long g_sun_glow_target_width;
extern long g_sun_glow_target_height;

extern void (*rasterizer_texture_release_callback)(void *hardware_format);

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
			((IUnknown *)target->d3d_surface_storage[mip])->Release();
			target->d3d_surface_storage[mip]= NULL;
		}
	}

	if (rasterizer_texture_release_callback)
	{
		rasterizer_texture_release_callback(target->d3d_texture_storage);
	}

	if (target->d3d_texture_storage)
	{
		((IUnknown *)target->d3d_texture_storage)->Release();
		target->d3d_texture_storage= NULL;
	}
}

ID3D11ShaderResourceView *rasterizer_target_get_d3d_texture(long rasterizer_target)
{
	if (rasterizer_target==NONE)
	{
		return NULL;
	}

	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	ID3D11ShaderResourceView *result= NULL;

	if (!target->pending_deallocation)
	{
		result= rasterizer_target==_rasterizer_target_render_primary ? global_d3d_texture_render_primary : target->d3d_texture_storage;
	}

	return result;
}

ID3D11RenderTargetView *rasterizer_target_get_d3d_surface(long rasterizer_target)
{
	return rasterizer_target_get_d3d_surface_mipmap(rasterizer_target, 0);
}

ID3D11RenderTargetView *rasterizer_target_get_d3d_surface_mipmap(long rasterizer_target, long mipmap_index)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	ID3D11RenderTargetView *result= NULL;

	if (target->d3d_texture_storage && !target->pending_deallocation && mipmap_index>=0 && mipmap_index<target->mipmap_count)
	{
		match_assert(THIS_FILE, 613, mipmap_index<NUMBEROF(target->d3d_surface_storage));

		result= target->d3d_surface_storage[mipmap_index];
	}

	return result;
}

bool rasterizer_target_get_resolution(long rasterizer_target, long *resolution_x, long *resolution_y)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	bool result= false;

	match_assert(THIS_FILE, 631, resolution_x);
	match_assert(THIS_FILE, 632, resolution_y);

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
	match_assert(THIS_FILE, 738, rasterizer_target>=0 && rasterizer_target<k_rasterizer_target_count);

	return &rasterizer_targets[rasterizer_target];
}
