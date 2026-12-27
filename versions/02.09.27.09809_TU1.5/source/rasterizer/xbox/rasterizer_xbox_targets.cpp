/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cache/physical_memory_map.h"
#include "cache/texture_cache.h"
#include "cutscene/cinematics.h"
#include "math/color_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render_texture_camera.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\rasterizer\\xbox\\rasterizer_xbox_targets.cpp"

enum
{
	k_rasterizer_target_max_mipmaps = 4
};

enum e_rasterizer_target_type
{
	_rasterizer_target_type_none = 0,
	_rasterizer_target_type_static,
	_rasterizer_target_type_static_child,
	_rasterizer_target_type_texture_cache_resident,
	k_rasterizer_target_type_count
};

/* ---------- structures */

struct s_rasterizer_target
{
	long type;
	D3DTexture d3d_texture_storage;
	D3DSurface d3d_surface_storage[k_rasterizer_target_max_mipmaps];
	long mipmap_count;
	long allocated_pixel_data_size_in_bytes;
	long width;
	long height;
	void *data;
	long data_offset_in_bytes;
	byte unknown90[0x4];
	bool linear;
	bool pending_deallocation;
};

/* ---------- prototypes */

bool rasterizer_target_allocate(long rasterizer_target, long width, long height, bool unused, bool z_surface);
static long rasterizer_target_calculate_physical_pixel_data_size_in_bytes(long width, long height, long bytes_per_pixel);
bool rasterizer_target_allocate_from_static_target(long rasterizer_target, long parent_rasterizer_target, long width, long height, bool linear);
bool rasterizer_target_alias(long rasterizer_target, long parent_rasterizer_target, long width, long height, bool linear, long mipmap_count);
static void rasterizer_target_terminate(void *data, void *user_data);
static long rasterizer_target_calculate_d3d_surface_size(long width, long height, bool linear);

static s_rasterizer_target *rasterizer_target_get(long rasterizer_target);
static bool rasterizer_target_allocate_internal(long rasterizer_target, long type, long width, long height, bool unused, bool z_surface, bool linear, long mipmap_count, void *data);
static long rasterizer_target_calculate_d3d_surface_format(long width, long height, bool linear, bool z_surface, long mipmap_count);

/* ---------- globals */

static s_rasterizer_target rasterizer_targets[k_rasterizer_target_count];

/* ---------- code */

bool rasterizer_targets_initialize(void)
{
	bool success= true;

	success= success && rasterizer_target_allocate(_rasterizer_target_texture_accumulate, 640, 480, true, false);
	success= success && rasterizer_target_allocate_from_static_target(_rasterizer_target_depth_of_field_primary, _rasterizer_target_texture_accumulate, 320, 240, true);
	success= success && rasterizer_target_allocate_from_static_target(_rasterizer_target_depth_of_field_secondary, _rasterizer_target_texture_accumulate, 320, 240, true);

	success= success && rasterizer_target_allocate(_rasterizer_target_shadow_buffer, 512, 512, true, true);
	success= success && rasterizer_target_allocate_from_static_target(_rasterizer_target_shadow_primary, _rasterizer_target_shadow_buffer, 128, 128, true);
	success= success && rasterizer_target_allocate_from_static_target(_rasterizer_target_shadow_secondary, _rasterizer_target_shadow_buffer, 128, 128, true);
	success= success && rasterizer_target_allocate_from_static_target(_rasterizer_target_shadow_tertiary, _rasterizer_target_shadow_buffer, 128, 128, true);

	rasterizer_target_get(_rasterizer_target_shadow_buffer)->data_offset_in_bytes= 0;
	success= success && rasterizer_target_allocate_from_static_target(_rasterizer_target_bloom_primary, _rasterizer_target_shadow_buffer, 160, 120, true);
	success= success && rasterizer_target_allocate_from_static_target(_rasterizer_target_bloom_secondary, _rasterizer_target_shadow_buffer, 160, 120, true);
	success= success && rasterizer_target_allocate_from_static_target(_rasterizer_target_active_camo, _rasterizer_target_shadow_buffer, 320, 240, true);
	success= success && rasterizer_target_alias(_rasterizer_target_auxiliary1, _rasterizer_target_shadow_buffer, 256, 256, false, 3);

	rasterizer_target_get(_rasterizer_target_shadow_buffer)->data_offset_in_bytes= 0;
	success= success && rasterizer_target_allocate_from_static_target(_rasterizer_target_water_reflection, _rasterizer_target_shadow_buffer, 512, 256, false);
	success= success && rasterizer_target_allocate_from_static_target(_rasterizer_target_water_refraction, _rasterizer_target_shadow_buffer, 512, 256, false);

	rasterizer_target_get(_rasterizer_target_shadow_buffer)->data_offset_in_bytes= 0;
	success= success && rasterizer_target_allocate_from_static_target(_rasterizer_target_convolution0, _rasterizer_target_shadow_buffer, 320, 240, true);
	success= success && rasterizer_target_allocate_from_static_target(_rasterizer_target_convolution1, _rasterizer_target_shadow_buffer, 320, 240, true);
	success= success && rasterizer_target_allocate_from_static_target(_rasterizer_target_convolution2, _rasterizer_target_shadow_buffer, 320, 240, true);

	success= success && rasterizer_target_alias(_rasterizer_target_particle_distortion, _rasterizer_target_texture_accumulate, 320, 240, true, 1);
	success= success && rasterizer_target_allocate(_rasterizer_target_autoexposure_gamma_lut, 64, 64, false, false);

	if (false)
	{
		success= success && rasterizer_target_allocate(_rasterizer_target_texture_camera, 320, 240, false, false);
	}

	return success;
}

bool rasterizer_target_allocate(long rasterizer_target, long width, long height, bool unused, bool z_surface)
{
	long size_in_bytes= rasterizer_target_calculate_physical_pixel_data_size_in_bytes(width, height, sizeof(pixel32));
	void *data= _physical_memory_malloc(_memory_stage_game_initialize, "rasterizer target", size_in_bytes, FLAG(_physical_memory_write_combine_bit), THIS_FILE, 320);

	return rasterizer_target_allocate_internal(rasterizer_target, _rasterizer_target_type_static, width, height, unused, z_surface, true, 1, data);
}

static long rasterizer_target_calculate_physical_pixel_data_size_in_bytes(long width, long height, long bytes_per_pixel)
{
	match_assert(THIS_FILE, 147, width>=64);

	return height * ((width + 63) & ~63) * bytes_per_pixel;
}

bool rasterizer_target_allocate_from_static_target(long rasterizer_target, long parent_rasterizer_target, long width, long height, bool linear)
{
	s_rasterizer_target *parent_target= rasterizer_target_get(parent_rasterizer_target);
	long size_in_bytes= rasterizer_target_calculate_physical_pixel_data_size_in_bytes(width, height, sizeof(pixel32));
	void *data= (byte *)parent_target->data + parent_target->data_offset_in_bytes;

	{
		long parent_size_in_bytes= rasterizer_target_calculate_physical_pixel_data_size_in_bytes(parent_target->width, parent_target->height, sizeof(pixel32));

		match_assert(THIS_FILE, 354, parent_target->data_offset_in_bytes%sizeof(pixel32)==0);
		match_assert(THIS_FILE, 355, parent_target->data_offset_in_bytes>=0 && (parent_target->data_offset_in_bytes + size_in_bytes)<=parent_size_in_bytes);
	}

	match_assert(THIS_FILE, 356, parent_target->data);
	match_assert(THIS_FILE, 357, parent_target->type==_rasterizer_target_type_static);

	parent_target->data_offset_in_bytes+= size_in_bytes;

	return rasterizer_target_allocate_internal(rasterizer_target, _rasterizer_target_type_static_child, width, height, false, false, linear, 1, data);
}

bool rasterizer_target_alias(long rasterizer_target, long parent_rasterizer_target, long width, long height, bool linear, long mipmap_count)
{
	s_rasterizer_target *parent_target= rasterizer_target_get(parent_rasterizer_target);
	void *data= parent_target->data;

	match_assert(THIS_FILE, 387, parent_target->data);
	match_assert(THIS_FILE, 388, parent_target->type==_rasterizer_target_type_static);

	return rasterizer_target_allocate_internal(rasterizer_target, _rasterizer_target_type_static_child, width, height, false, false, linear, mipmap_count, data);
}

bool rasterizer_target_allocate_from_texture_cache(long rasterizer_target, long width, long height)
{
	long size_in_bytes= rasterizer_target_calculate_physical_pixel_data_size_in_bytes(width, height, sizeof(pixel32));
	void *data= texture_cache_malloc(size_in_bytes, rasterizer_screenshot_in_progress() ? _texture_cache_allocation_most_reliable : _texture_cache_allocation_more_reliable,
		THIS_FILE, 466, (void *)rasterizer_target, NULL, rasterizer_target_terminate);

	if (data)
	{
		XPhysicalProtect(data, size_in_bytes, PAGE_READWRITE | PAGE_WRITECOMBINE);
	}

	return rasterizer_target_allocate_internal(rasterizer_target, _rasterizer_target_type_texture_cache_resident, width, height, false, false, true, 1, data);
}

static void rasterizer_target_terminate(void *data, void *user_data)
{
	long rasterizer_target= (long)user_data;
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);

	if (target->data)
	{
		bool busy= true;
		long tries= 0;

		do
		{
			busy= target->d3d_texture_storage.IsBusy();
			if (!busy)
			{
				for (long mipmap_index= 0; mipmap_index<target->mipmap_count; mipmap_index++)
				{
					if (target->d3d_surface_storage[mipmap_index].IsBusy())
					{
						busy= true;
						break;
					}
				}
			}

			tries++;
			if (tries>100000)
			{
				match_vwarn(THIS_FILE, 435, false, "rasterizer_target_terminate failed after 100000 tries");
				busy= false;
			}
		}
		while (busy);

		texture_cache_free(target->data, THIS_FILE, 441);
		target->width= 0;
		target->height= 0;
		target->data= NULL;
		target->pending_deallocation= false;
		target->type= _rasterizer_target_type_none;
	}
}

void rasterizer_target_deallocate_from_texture_cache(long rasterizer_target)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);

	match_assert(THIS_FILE, 490, target->type==_rasterizer_target_type_texture_cache_resident);

	target->pending_deallocation= true;
}

D3DTexture const *rasterizer_target_get_d3d_texture(long rasterizer_target)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	D3DTexture const *result= NULL;

	if (target->data && !target->pending_deallocation)
	{
		result= &target->d3d_texture_storage;
	}

	return result;
}

D3DSurface const *rasterizer_target_get_d3d_surface(long rasterizer_target)
{
	return rasterizer_target_get_d3d_surface_mipmap(rasterizer_target, 0);
}

D3DSurface const *rasterizer_target_get_d3d_surface_mipmap(long rasterizer_target, long mipmap_index)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	D3DSurface const *result= NULL;

	if (target->data && !target->pending_deallocation && mipmap_index>=0 && mipmap_index<target->mipmap_count)
	{
		match_assert(THIS_FILE, 529, mipmap_index<NUMBEROF(target->d3d_surface_storage));

		result= &target->d3d_surface_storage[mipmap_index];
	}

	return result;
}

bool rasterizer_target_get_resolution(long rasterizer_target, long *resolution_x, long *resolution_y)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	bool result= false;

	match_assert(THIS_FILE, 544, resolution_x);
	match_assert(THIS_FILE, 545, resolution_y);

	if (target->data && !target->pending_deallocation)
	{
		*resolution_x= target->width;
		*resolution_y= target->height;
		result= true;
	}
	else if (rasterizer_target==_rasterizer_target_render_primary || rasterizer_target==_rasterizer_target_z || rasterizer_target==_rasterizer_target_z_texture)
	{
		*resolution_x= 640;
		*resolution_y= 480;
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

	if (target->data && !target->pending_deallocation)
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

void rasterizer_target_set_resolution(long rasterizer_target, long width, long height)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	long new_pixel_data_size_in_bytes= rasterizer_target_calculate_physical_pixel_data_size_in_bytes(width, height, sizeof(pixel32));

	match_assert(THIS_FILE, 606, target->data);
	match_assert(THIS_FILE, 607, !target->pending_deallocation);
	match_assert(THIS_FILE, 608, target->allocated_pixel_data_size_in_bytes>=new_pixel_data_size_in_bytes);
	match_assert(THIS_FILE, 609, target->mipmap_count==1);

	target->d3d_texture_storage.Size= rasterizer_target_calculate_d3d_surface_size(width, height, target->linear);
	target->d3d_surface_storage[0].Size= target->d3d_texture_storage.Size;
	target->width= width;
	target->height= height;
}

static long rasterizer_target_calculate_d3d_surface_size(long width, long height, bool linear)
{
	long d3d_size= (width - 1) | ((height - 1) << D3DSIZE_HEIGHT_SHIFT) | ((width * sizeof(pixel32) / D3DTEXTURE_PITCH_ALIGNMENT - 1) << D3DSIZE_PITCH_SHIFT);

	return linear ? d3d_size : 0;
}

bool rasterizer_target_is_usable(long rasterizer_target)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	bool is_usable= false;

	if (target->data && !target->pending_deallocation)
	{
		is_usable= true;
	}

	return is_usable;
}

bool rasterizer_target_is_allocated(long rasterizer_target)
{
	s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
	bool is_allocated= false;

	if (target->data)
	{
		is_allocated= true;
	}

	return is_allocated;
}

void rasterizer_targets_idle(void)
{
	for (long rasterizer_target= 0; rasterizer_target<k_rasterizer_target_count; rasterizer_target++)
	{
		s_rasterizer_target *target= rasterizer_target_get(rasterizer_target);
		bool deallocate= false;

		if (target->pending_deallocation)
		{
			if (target->data && !target->d3d_texture_storage.IsBusy())
			{
				bool busy= false;

				for (long mipmap_index= 0; mipmap_index<target->mipmap_count; mipmap_index++)
				{
					if (target->d3d_surface_storage[mipmap_index].IsBusy())
					{
						busy= true;
						break;
					}
				}

				if (!busy)
				{
					texture_cache_free(target->data, THIS_FILE, 679);
					deallocate= true;
				}
			}
		}
		else if (!target->data)
		{
			deallocate= true;
		}

		if (deallocate)
		{
			target->width= 0;
			target->height= 0;
			target->data= NULL;
			target->pending_deallocation= false;
			target->type= _rasterizer_target_type_none;
		}
	}

	if (cinematic_in_progress() || render_texture_camera_is_active())
	{
		if (!rasterizer_target_is_allocated(_rasterizer_target_render_secondary))
		{
			rasterizer_target_allocate_from_texture_cache(_rasterizer_target_render_secondary, 640, 480);
		}
	}
	else if (rasterizer_target_is_usable(_rasterizer_target_render_secondary))
	{
		rasterizer_target_deallocate_from_texture_cache(_rasterizer_target_render_secondary);
	}
}

static s_rasterizer_target *rasterizer_target_get(long rasterizer_target)
{
	match_assert(THIS_FILE, 734, rasterizer_target>=0 && rasterizer_target<k_rasterizer_target_count);

	return &rasterizer_targets[rasterizer_target];
}

static bool rasterizer_target_allocate_internal(long rasterizer_target, long type, long width, long height, bool unused, bool z_surface, bool linear, long mipmap_count, void *data)
{
	static long warning_count= 0;
	bool success= true;

	match_assert(THIS_FILE, 752, rasterizer_target>=0 && rasterizer_target<k_rasterizer_target_count);
	match_assert(THIS_FILE, 753, type>=0 && type<k_rasterizer_target_type_count);

	if (data)
	{
		s_rasterizer_target *target= &rasterizer_targets[rasterizer_target];

		if (!target->data && !target->pending_deallocation)
		{
			long mipmap_index;
			long surface_data_offset_in_bytes= 0;

			target->type= type;
			target->width= width;
			target->height= height;
			target->data= data;
			target->data_offset_in_bytes= 0;
			target->mipmap_count= PIN(mipmap_count, 0, k_rasterizer_target_max_mipmaps);
			target->allocated_pixel_data_size_in_bytes= 0;
			target->linear= linear;

			match_assert(THIS_FILE, 774, linear || !z_surface);
			match_assert(THIS_FILE, 775, linear || ((width&(width - 1))==0 && (height&(height - 1))==0));
			match_assert(THIS_FILE, 776, !linear || mipmap_count==1);

			target->d3d_texture_storage.Common= D3DCOMMON_TYPE_TEXTURE | 1;
			target->d3d_texture_storage.Data= 0;
			target->d3d_texture_storage.Lock= 0;
			target->d3d_texture_storage.Size= rasterizer_target_calculate_d3d_surface_size(width, height, linear);
			target->d3d_texture_storage.Format= rasterizer_target_calculate_d3d_surface_format(width, height, linear, z_surface, mipmap_count);
			target->d3d_texture_storage.Register(data);

			for (mipmap_index= 0; mipmap_index<target->mipmap_count; mipmap_index++)
			{
				long pixel_data_size_in_bytes= rasterizer_target_calculate_physical_pixel_data_size_in_bytes(width, height, sizeof(pixel32));

				pixel_data_size_in_bytes>>= 2 * mipmap_index;

				match_assert(THIS_FILE, 795, mipmap_index<k_rasterizer_target_max_mipmaps);

				target->d3d_surface_storage[mipmap_index].Common= D3DCOMMON_TYPE_SURFACE | 1;
				target->d3d_surface_storage[mipmap_index].Data= target->d3d_texture_storage.Data + surface_data_offset_in_bytes;
				target->d3d_surface_storage[mipmap_index].Lock= target->d3d_texture_storage.Lock;
				target->d3d_surface_storage[mipmap_index].Size= target->d3d_texture_storage.Size;
				target->d3d_surface_storage[mipmap_index].Format= rasterizer_target_calculate_d3d_surface_format(width >> mipmap_index, height >> mipmap_index, linear, z_surface, 1);
				target->d3d_surface_storage[mipmap_index].Parent= &target->d3d_texture_storage;
				target->d3d_texture_storage.Common++;
				surface_data_offset_in_bytes+= pixel_data_size_in_bytes;
				target->allocated_pixel_data_size_in_bytes+= pixel_data_size_in_bytes;
			}
		}
		else
		{
			match_vwarn(THIS_FILE, 828, false, "rasterizer target failed to allocate; it was already resident in the texture cache");
			success= false;
		}
	}
	else if (warning_count<10)
	{
		error(_error_silent, "### WARNING rasterizer target failed to allocate; texture cache insufficient memory");
		warning_count++;
	}

	return success;
}

static long rasterizer_target_calculate_d3d_surface_format(long width, long height, bool linear, bool z_surface, long mipmap_count)
{
	long format= linear ? (z_surface ? D3DFMT_LIN_D24S8 : D3DFMT_LIN_A8R8G8B8) : (z_surface ? D3DFMT_LIN_D24S8 : D3DFMT_A8R8G8B8);
	long d3d_format= (format << D3DFORMAT_FORMAT_SHIFT) | (D3DFORMAT_DMACHANNEL_A | D3DFORMAT_BORDERSOURCE_COLOR | (2 << D3DFORMAT_DIMENSION_SHIFT)) | (mipmap_count << D3DFORMAT_MIPMAP_SHIFT);

	if (!linear)
	{
		long log2_width= 1;
		long log2_height= 1;

		while ((1 << log2_width)<width)
		{
			log2_width++;
		}
		while ((1 << log2_height)<height)
		{
			log2_height++;
		}

		d3d_format|= log2_width << D3DFORMAT_USIZE_SHIFT;
		d3d_format|= log2_height << D3DFORMAT_VSIZE_SHIFT;
	}

	return d3d_format;
}
