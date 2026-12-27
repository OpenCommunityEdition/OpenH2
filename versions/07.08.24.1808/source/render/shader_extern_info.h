#ifndef __SHADER_EXTERN_INFO_H__
#define __SHADER_EXTERN_INFO_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "render/render.h"
#include "tag_files/tag_groups.h"

/* ---------- types */

struct shader_extern_info
{
	long context;
	real (*context_interface)(long context, string_id name);
	long skinning_memory_index;

	/* The window in the upper two bits, the frame in the others. */
	unsigned long render_frame_allocated;

	render_lighting lighting;
	pixel32 change_colors[4];
	byte change_color_count;
	byte tron_amount;
	byte active_camo_amount;

	/* of the effect shader that replaces the section's own, unless that is active camouflage */
	byte effect_amount;
};

/* ---------- prototypes */

void initialize_default_shader_extern_info(shader_extern_info *info);

#endif // __SHADER_EXTERN_INFO_H__
