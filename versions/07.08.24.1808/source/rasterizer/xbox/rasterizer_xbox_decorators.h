#ifndef __RASTERIZER_XBOX_DECORATORS_H__
#define __RASTERIZER_XBOX_DECORATORS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct s_rendered_geometry;

/* ---------- types */

/* The user data of the groups of decorators. */
union s_decorator_render_data
{
	long value;
	struct
	{
		unsigned long visible_cell_index : 8;
		unsigned long group_index : 22;
		unsigned long fade_distance : 2;
	};
};

/* ---------- prototypes */

bool rasterizer_decorator_model_build(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *geometry);
bool rasterizer_decorator_decal_build(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *geometry);
bool rasterizer_decorator_sprite_build(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *geometry);
void rasterizer_decorator_model_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry);
void rasterizer_decorator_decal_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry);
void rasterizer_decorator_screen_sprite_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry);
void rasterizer_decorator_axis_sprite_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry);
void rasterizer_decorator_cross_sprite_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry);

#endif // __RASTERIZER_XBOX_DECORATORS_H__
