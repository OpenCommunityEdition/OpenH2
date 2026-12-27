/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_particles.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "shaders/shader_setup.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_particles.cpp"

enum
{
	NUMBER_OF_VERTICES_PER_PARTICLE = 4
};

/* ---------- macros */

/* The center of a particle is 128, 128 when it is in the middle. */
#define PARTICLE_CENTER_SCALE (1.0f / 128.0f)

/* The corners of a particle go around it. */
#define PARTICLE_VERTEX_IS_RIGHT(vertex_index) (((vertex_index) ^ ((vertex_index) >> 1)) & 1)
#define PARTICLE_VERTEX_IS_BOTTOM(vertex_index) ((vertex_index) & 2)

/* ---------- structures */

struct s_rasterizer_particle_globals
{
	bool inside_block;

	/* nothing uses these */
	long unknown4; /* 0x4 */
	long unknown8; /* 0x8 */
};

/* _rasterizer_vertex_declaration_particle */
struct s_rasterizer_particle_vertex
{
	real_vector4d corner;
	real_vector3d direction;
	real frame_fade;
	real_point2d texture0;
	real_point3d center;
	real scale;
	real rotation;
	real_point2d texture1;
	unsigned long color;
};

/* The bytes of a _rasterizer_vertex_declaration_particle_drawprim vertex. */
enum
{
	_particle_drawprim_vertex_corner_x = 0,
	_particle_drawprim_vertex_corner_y,
	_particle_drawprim_vertex_texture_x,
	_particle_drawprim_vertex_texture_y,
	k_particle_drawprim_vertex_size = 8
};

/* ---------- globals */

static s_rasterizer_particle_globals rasterizer_particle_globals;

bool g_pushing_vertices;

/* ---------- public code */

bool rasterizer_particle_group_begin(long billboard_type, long level_of_detail, long shader_index, long layer_index, long pass_index, real_matrix4x3 const *local_to_world_xform)
{
	match_assert(THIS_FILE, 40, local_to_world_xform != NULL);

	bool success= true;

	match_assert(THIS_FILE, 44, rasterizer_particle_globals.inside_block==false);
	rasterizer_particle_globals.inside_block= true;

	rasterizer_submit_renderstate(D3DRS_STIPPLEENABLE, FALSE);

	if (g_pushing_vertices)
	{
		rasterizer_submit_vertex_shader(_rasterizer_global_vertex_shader_particle_drawprim);
	}
	else
	{
		switch (billboard_type)
		{
			case _rasterizer_particle_billboard_camera_facing:
				rasterizer_submit_vertex_shader(_rasterizer_global_vertex_shader_particle_camera_facing);
				break;
			case _rasterizer_particle_billboard_direction_facing:
				rasterizer_submit_vertex_shader(_rasterizer_global_vertex_shader_particle_direction_facing);
				break;
			case _rasterizer_particle_billboard_axis_aligned:
				rasterizer_submit_vertex_shader(_rasterizer_global_vertex_shader_particle_axis_aligned);
				break;
			default:
				match_unreachable(THIS_FILE, 69);
				break;
		}
	}

	{
		real_vector4d vsh_constants__inverse[VSH_CONSTANTS__INVERSE_COUNT]=
		{
			{ local_to_world_xform->forward.i, local_to_world_xform->left.i, local_to_world_xform->up.i, local_to_world_xform->position.x },
			{ local_to_world_xform->forward.j, local_to_world_xform->left.j, local_to_world_xform->up.j, local_to_world_xform->position.y },
			{ local_to_world_xform->forward.k, local_to_world_xform->left.k, local_to_world_xform->up.k, local_to_world_xform->position.z }
		};

		RASTERIZER_XBOX_CALL(116, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__INVERSE_OFFSET, vsh_constants__inverse, VSH_CONSTANTS__INVERSE_COUNT));
	}

	s_shader_setup_data data;

	shader_setup(shader_index, 0, layer_index, pass_index, 0, 0.0f, &data);
	rasterizer_shader_submit(&data);

	return true;
}

void rasterizer_particle_group_add_directionless(real_point3d const *position, real scale, real rotation, unsigned long color, real_rectangle2d const *texcoords)
{
}

void rasterizer_particle_group_add_directed(real_point3d const *point, real_vector3d const *direction, real scale, real rotation, unsigned long color, real frame_fade, unsigned long flags, real_rectangle2d const *texture0_bounds, real_rectangle2d const *texture1_bounds, byte center_x, byte center_y)
{
	match_assert(THIS_FILE, 161, point);
	match_assert(THIS_FILE, 162, direction);
	match_assert(THIS_FILE, 163, texture0_bounds);
	match_assert(THIS_FILE, 164, texture1_bounds);

	if (g_pushing_vertices)
	{
		byte vertices[NUMBER_OF_VERTICES_PER_PARTICLE][k_particle_drawprim_vertex_size];
		long i;

		global_d3d_device->SetVertexData4f(1, direction->i, direction->j, direction->k, frame_fade);
		global_d3d_device->SetVertexData4f(3, texture0_bounds->x0, texture0_bounds->y0, texture0_bounds->x1 - texture0_bounds->x0, texture0_bounds->y1 - texture0_bounds->y0);
		global_d3d_device->SetVertexData4f(5, point->x, point->y, point->z, 1.0f);
		global_d3d_device->SetVertexData2f(6, scale, rotation / (2.0f * _pi));
		global_d3d_device->SetVertexData4f(8, texture1_bounds->x0, texture1_bounds->y0, texture1_bounds->x1 - texture1_bounds->x0, texture1_bounds->y1 - texture1_bounds->y0);
		global_d3d_device->SetVertexDataColor(9, color);

		for (i= 0; i < NUMBER_OF_VERTICES_PER_PARTICLE; i++)
		{
			vertices[i][_particle_drawprim_vertex_corner_x]= PARTICLE_VERTEX_IS_RIGHT(i) ? 255 - center_x : center_x;
			vertices[i][_particle_drawprim_vertex_corner_y]= PARTICLE_VERTEX_IS_BOTTOM(i) ? 255 - center_y : center_y;

			if (!(flags & FLAG(_rasterizer_particle_mirror_x_bit)))
			{
				vertices[i][_particle_drawprim_vertex_texture_x]= PARTICLE_VERTEX_IS_RIGHT(i) ? 255 : 0;
			}
			else
			{
				vertices[i][_particle_drawprim_vertex_texture_x]= PARTICLE_VERTEX_IS_RIGHT(i) ? 0 : 255;
			}

			if (!(flags & FLAG(_rasterizer_particle_mirror_y_bit)))
			{
				vertices[i][_particle_drawprim_vertex_texture_y]= PARTICLE_VERTEX_IS_BOTTOM(i) ? 255 : 0;
			}
			else
			{
				vertices[i][_particle_drawprim_vertex_texture_y]= PARTICLE_VERTEX_IS_BOTTOM(i) ? 0 : 255;
			}
		}

		rasterizer_dynamic_geometry_new(
			_rasterizer_dynamic_geometry_type_immediate,
			_rasterizer_dynamic_geometry_usage_raw_primitives,
			_rasterizer_dynamic_geometry_primitive_type_quad_list,
			_rasterizer_vertex_declaration_particle_drawprim,
			sizeof(vertices[0]),
			NUMBER_OF_VERTICES_PER_PARTICLE,
			rasterizer_dynamic_geometry_build_vertices_default,
			0,
			NULL,
			vertices);
	}
	else
	{
		s_rasterizer_particle_vertex vertices[NUMBER_OF_VERTICES_PER_PARTICLE];
		long i;

		for (i= 0; i < NUMBER_OF_VERTICES_PER_PARTICLE; i++)
		{
			vertices[i].center= *point;
			vertices[i].direction= *direction;
			vertices[i].color= color;
			vertices[i].rotation= rotation;
			vertices[i].scale= scale;
			vertices[i].frame_fade= frame_fade;

			if (!(flags & FLAG(_rasterizer_particle_mirror_x_bit)))
			{
				vertices[i].texture0.x= PARTICLE_VERTEX_IS_RIGHT(i) ? texture0_bounds->x1 : texture0_bounds->x0;
				vertices[i].texture1.x= PARTICLE_VERTEX_IS_RIGHT(i) ? texture1_bounds->x1 : texture1_bounds->x0;
			}
			else
			{
				vertices[i].texture0.x= PARTICLE_VERTEX_IS_RIGHT(i) ? texture0_bounds->x0 : texture0_bounds->x1;
				vertices[i].texture1.x= PARTICLE_VERTEX_IS_RIGHT(i) ? texture1_bounds->x0 : texture1_bounds->x1;
			}

			if (!(flags & FLAG(_rasterizer_particle_mirror_y_bit)))
			{
				vertices[i].texture0.y= PARTICLE_VERTEX_IS_BOTTOM(i) ? texture0_bounds->y1 : texture0_bounds->y0;
				vertices[i].texture1.y= PARTICLE_VERTEX_IS_BOTTOM(i) ? texture1_bounds->y1 : texture1_bounds->y0;
			}
			else
			{
				vertices[i].texture0.y= PARTICLE_VERTEX_IS_BOTTOM(i) ? texture0_bounds->y0 : texture0_bounds->y1;
				vertices[i].texture1.y= PARTICLE_VERTEX_IS_BOTTOM(i) ? texture1_bounds->y0 : texture1_bounds->y1;
			}

			set_real_vector4d(&vertices[i].corner,
				PARTICLE_VERTEX_IS_RIGHT(i) ? 1.0 - center_x * PARTICLE_CENTER_SCALE : -1.0 + center_x * PARTICLE_CENTER_SCALE,
				PARTICLE_VERTEX_IS_BOTTOM(i) ? 1.0 - center_y * PARTICLE_CENTER_SCALE : -1.0 + center_y * PARTICLE_CENTER_SCALE,
				0.0f,
				1.0f);
		}

		rasterizer_dynamic_geometry_new(
			_rasterizer_dynamic_geometry_type_immediate,
			_rasterizer_dynamic_geometry_usage_raw_primitives,
			_rasterizer_dynamic_geometry_primitive_type_quad_list,
			_rasterizer_vertex_declaration_particle,
			sizeof(s_rasterizer_particle_vertex),
			NUMBER_OF_VERTICES_PER_PARTICLE,
			rasterizer_dynamic_geometry_build_vertices_default,
			0,
			NULL,
			vertices);
	}
}

void rasterizer_particle_group_end(void)
{
	match_assert(THIS_FILE, 281, rasterizer_particle_globals.inside_block==true);
	rasterizer_particle_globals.inside_block= false;
}
