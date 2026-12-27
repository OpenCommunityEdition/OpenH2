/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_particles.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_particles.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_visible_section.h"
#include "render/render_layers.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_groups.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "..\\rasterizer\\dx9\\rasterizer_dx9_particles.cpp"

#define VSH_CONSTANTS__PARTICLE_SYSTEM_START_INDEX 148
#define VSH_CONSTANTS__PARTICLE_SYSTEM_COUNT 22
#define VSH_CONSTANTS__INVERSE_XFORM_START_INDEX 174
#define VSH_CONSTANTS__INVERSE_XFORM_COUNT 3

#define PARTICLE_ROTATION_STEP_COUNT 15

#define particle_vb_size 0x40000

/* What the vertex attributes of a particle hold. */
enum
{
	_particle_vertex_attribute_direction = _rasterizer_vertex_attribute_node_indices,
	_particle_vertex_attribute_frame_fade = _rasterizer_vertex_attribute_node_weights,
	_particle_vertex_attribute_primary_texcoord = _rasterizer_vertex_attribute_texcoord,
	_particle_vertex_attribute_center = _rasterizer_vertex_attribute_binormal,
	_particle_vertex_attribute_scale_and_rotation = _rasterizer_vertex_attribute_tangent,
	_particle_vertex_attribute_corner_expand = _rasterizer_vertex_attribute_anisotropic_binormal,
	_particle_vertex_attribute_secondary_texcoord = _rasterizer_vertex_attribute_secondary_texcoord,
	_particle_vertex_attribute_color = _rasterizer_vertex_attribute_color
};

/* A particle is a quad of two triangles. */
enum
{
	k_triangles_per_particle = 2,
	k_vertices_per_particle = 3 * k_triangles_per_particle,

	k_particle_billboard_style_count = 5
};

/* ---------- macros */

#define PARTICLE_ROTATION(step) \
	{ sin((real)(step) / PARTICLE_ROTATION_STEP_COUNT * 2.0f * _pi), cos((real)(step) / PARTICLE_ROTATION_STEP_COUNT * 2.0f * _pi), 0.0f, 0.0f }

/* ---------- types */

struct s_rasterizer_particle_globals
{
	bool inside_block;

	/* nothing uses these */
	long unknown4; /* 0x4 */
	long unknown8; /* 0x8 */
};

struct s_particle_vertex
{
	real_vector4d corner;
	real_vector3d direction;
	real frame_fade;
	real_vector4d primary_texcoord;
	real_point3d position;
	real scale;
	real rotation;
	real_vector4d corner_expand;
	real_vector4d secondary_texcoord;
	unsigned long color;
};

typedef void (*particle_vertex_writer)(
	real_point3d const *position,
	real_vector3d const *direction,
	real scale,
	real rotation,
	unsigned long color,
	real frame_fade,
	unsigned long flags,
	real_vector4d const *primary_texcoords,
	real_vector4d const *secondary_texcoords,
	real_vector4d const *corner_expand,
	unsigned long corner_index,
	s_particle_vertex *vertex);

/* ---------- prototypes */

/* The program has six of these with the same code. That the parameter is the style of the billboard, with one more for unknown styles, is a guess after the table below. */
template<long billboard_style>
void particle_vertex_write(
	real_point3d const *position,
	real_vector3d const *direction,
	real scale,
	real rotation,
	unsigned long color,
	real frame_fade,
	unsigned long flags,
	real_vector4d const *primary_texcoords,
	real_vector4d const *secondary_texcoords,
	real_vector4d const *corner_expand,
	unsigned long corner_index,
	s_particle_vertex *vertex);

/* ---------- globals */

static s_rasterizer_particle_globals rasterizer_particle_globals= { false, NONE, 0 };

bool g_pushing_vertices= true;
bool g_pushing_with_drawprim= true;

long k_direction_register= NONE;
long k_frame_fade_register= NONE;
long k_primary_texcoord_register= NONE;
long k_center_register= NONE;
long k_scale_and_rotation_register= NONE;
long k_corner_expand_register= NONE;
long k_secondary_texcoord_register= NONE;
long k_color_register= NONE;

/* The particles of a group are written one after the other to this buffer, which starts again at its beginning when it is full. */
static IDirect3DVertexBuffer9 *g_DynamicVB;
/* External linkage (non-static) matches the original's alias behavior across g_DynamicVB->Lock. */
extern "C"
{
	unsigned long dynamic_byte_index;
	unsigned long dynamic_group_byte_index;
}
static byte *lockedBits;
static unsigned long dynamic_triangle_count;
static unsigned long dynamic_triangle_index;

static particle_vertex_writer particle_vertex_writers[k_particle_billboard_style_count + 1]=
{
	&particle_vertex_write<0>,
	&particle_vertex_write<1>,
	&particle_vertex_write<2>,
	&particle_vertex_write<3>,
	&particle_vertex_write<4>,
	&particle_vertex_write<5>
};
static particle_vertex_writer current_particle_vertex_writer= particle_vertex_writers[k_particle_billboard_style_count];

/* ---------- public code */

void rasterizer_upload_particle_system_constants(void)
{
	if (rasterizer_globals.particle_constants_dirty)
	{
		long rotation_index;
		real_vector4d billboarded_constants[VSH_CONSTANTS__PARTICLE_SYSTEM_COUNT]=
		{
			{ VSH_CONSTANTS__PARTICLE_SYSTEM_START_INDEX + 1, PARTICLE_ROTATION_STEP_COUNT, 0.0f, 1.0f / (2.0f * _pi) },
			PARTICLE_ROTATION(0),
			PARTICLE_ROTATION(1),
			PARTICLE_ROTATION(2),
			PARTICLE_ROTATION(3),
			PARTICLE_ROTATION(4),
			PARTICLE_ROTATION(5),
			PARTICLE_ROTATION(6),
			PARTICLE_ROTATION(7),
			PARTICLE_ROTATION(8),
			PARTICLE_ROTATION(9),
			PARTICLE_ROTATION(10),
			PARTICLE_ROTATION(11),
			PARTICLE_ROTATION(12),
			PARTICLE_ROTATION(13),
			PARTICLE_ROTATION(14),
			PARTICLE_ROTATION(15),
			{ global_window_parameters.projection.view_to_world.forward.i, global_window_parameters.projection.view_to_world.left.i, global_window_parameters.projection.view_to_world.up.i, 0.0f },
			{ global_window_parameters.projection.view_to_world.forward.j, global_window_parameters.projection.view_to_world.left.j, global_window_parameters.projection.view_to_world.up.j, 0.0f },
			{ global_window_parameters.projection.view_to_world.forward.k, global_window_parameters.projection.view_to_world.left.k, global_window_parameters.projection.view_to_world.up.k, 0.0f },
			{ 1.0f, 0.0f, 0.99f, 42.0f },
			{ 2.0f, 1.0f / 32767.0f, 1.0f, 42.0f }
		};

		for (rotation_index= 1; rotation_index < PARTICLE_ROTATION_STEP_COUNT + 2; rotation_index++)
		{
			long next_rotation_index= rotation_index == PARTICLE_ROTATION_STEP_COUNT + 1 ? 1 : rotation_index + 1;

			billboarded_constants[rotation_index].k= billboarded_constants[next_rotation_index].i - billboarded_constants[rotation_index].i;
			billboarded_constants[rotation_index].l= billboarded_constants[next_rotation_index].j - billboarded_constants[rotation_index].j;
		}

		rasterizer_submit_vertex_shader_constants(VSH_CONSTANTS__PARTICLE_SYSTEM_START_INDEX, billboarded_constants, VSH_CONSTANTS__PARTICLE_SYSTEM_COUNT, true);
		rasterizer_globals.particle_constants_dirty= false;
	}
}

bool rasterizer_particle_group_begin(
	long billboard_type,
	long level_of_detail,
	long shader_index,
	long layer_index,
	long pass_index,
	real_matrix4x3 const *local_to_world_xform)
{
	bool success= true;
	s_shader_pass_postprocess_implementation_new const *pass_implementation= shader_get_pass_implementation(shader_index, 0, layer_index, pass_index, 0);

	match_assert(THIS_FILE, 170, rasterizer_particle_globals.inside_block==false);
	rasterizer_particle_globals.inside_block= true;

	if (local_to_world_xform)
	{
		real_vector4d vsh_constants__inverse[VSH_CONSTANTS__INVERSE_XFORM_COUNT]=
		{
			{ local_to_world_xform->forward.i, local_to_world_xform->left.i, local_to_world_xform->up.i, local_to_world_xform->position.x },
			{ local_to_world_xform->forward.j, local_to_world_xform->left.j, local_to_world_xform->up.j, local_to_world_xform->position.y },
			{ local_to_world_xform->forward.k, local_to_world_xform->left.k, local_to_world_xform->up.k, local_to_world_xform->position.z }
		};

		rasterizer_submit_vertex_shader_constants(VSH_CONSTANTS__INVERSE_XFORM_START_INDEX, vsh_constants__inverse, VSH_CONSTANTS__INVERSE_XFORM_COUNT, true);
	}

	rasterizer_shader_submit(shader_index, 0, layer_index, pass_index, 0, 10000.0f);

	{
		long render_layer= global_rasterizer_state.current_render_layer;

		global_rasterizer_state.current_render_layer= _render_layer_transparent;
		rasterizer_solid_color_conspiracy();
		global_rasterizer_state.current_render_layer= render_layer;
	}

	success= success && rasterizer_vertex_shader_classification_exists(pass_implementation->vertex_shader_index, _vertex_shader_class_particle + billboard_type);

	DWORD lockFlags;

	if (dynamic_byte_index == 0 || dynamic_byte_index > particle_vb_size - k_vertices_per_particle * sizeof(s_particle_vertex))
	{
		lockFlags= D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK;
		dynamic_byte_index= 0;
	}
	else
	{
		lockFlags= D3DLOCK_NOOVERWRITE | D3DLOCK_NOSYSLOCK;
	}

	if (success)
	{
		RASTERIZER_DX9_CALL(g_DynamicVB->Lock(dynamic_byte_index, particle_vb_size - dynamic_byte_index, (void**)&lockedBits, lockFlags));
		if (!success)
		{
			lockedBits= NULL;
		}
	}

	if (success)
	{
		rasterizer_submit_vertex_shader(pass_implementation->vertex_shader_index, _vertex_shader_class_particle + billboard_type);
		dynamic_triangle_index= dynamic_byte_index / (3 * sizeof(s_particle_vertex));
		dynamic_triangle_count= 0;
		dynamic_group_byte_index= dynamic_byte_index;
		rasterizer_upload_particle_system_constants();
		rasterizer_particle_group_setup();
	}

	if (success)
	{
		if (billboard_type > k_particle_billboard_style_count)
		{
			current_particle_vertex_writer= particle_vertex_writers[k_particle_billboard_style_count];
		}
		else
		{
			current_particle_vertex_writer= particle_vertex_writers[billboard_type];
		}
	}

	if (!success)
	{
		error(_error_silent, "rasterizer_particle_group_begin failed");
		rasterizer_particle_globals.inside_block= false;
	}

	return success;
}

bool rasterizer_particles_initialize(void)
{
	bool success= true;

	RASTERIZER_DX9_CALL(global_d3d_device->CreateVertexBuffer(particle_vb_size, D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &g_DynamicVB, 0));

	return success;
}

void rasterizer_particles_frame_end(void)
{
}

void rasterizer_particles_dispose(void)
{
	if (g_DynamicVB)
	{
		g_DynamicVB->Release();
		g_DynamicVB= NULL;
	}
}

void rasterizer_particle_group_add_directionless(
	real_point3d const *position,
	real scale,
	real rotation,
	unsigned long color,
	real_rectangle2d const *texcoords)
{
}

void rasterizer_particle_group_setup(void)
{
	k_direction_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_direction);
	k_frame_fade_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_frame_fade);
	k_primary_texcoord_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_primary_texcoord);
	k_center_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_center) - 1;
	k_scale_and_rotation_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_scale_and_rotation) - 1;
	k_corner_expand_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_corner_expand) - 1;
	k_secondary_texcoord_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_secondary_texcoord) - 1;
	k_color_register= rasterizer_vertex_get_register_from_attribute(_particle_vertex_attribute_color) - 1;
}

void rasterizer_particle_group_add_directed(
	real_point3d const *position,
	real_vector3d const *direction,
	real scale,
	real rotation,
	unsigned long const color,
	real frame_fade,
	unsigned long flags,
	real_vector4d const *primary_texcoords,
	real_vector4d const *secondary_texcoords,
	real_vector4d const *corner_expand)
{
	match_assert(THIS_FILE, 362, rasterizer_particle_globals.inside_block==true);

	if (!lockedBits)
	{
		return;
	}

	s_particle_vertex *vertices= (s_particle_vertex *)lockedBits;
	long corner_indices[k_vertices_per_particle]= { 0, 1, 2, 1, 3, 2 };
	real_vector3d direction_normalized;

	set_real_vector3d(&direction_normalized, direction->i, direction->j, direction->k);
	normalize3d(&direction_normalized);

	for (long vertex_index= 0; vertex_index < k_vertices_per_particle; vertex_index++)
	{
		current_particle_vertex_writer(position, direction, scale, rotation, color, frame_fade, flags, primary_texcoords, secondary_texcoords, corner_expand, corner_indices[vertex_index], &vertices[vertex_index]);
	}

	lockedBits+= k_vertices_per_particle * sizeof(s_particle_vertex);
	dynamic_byte_index+= k_vertices_per_particle * sizeof(s_particle_vertex);
	dynamic_triangle_count+= k_triangles_per_particle;

	if (dynamic_byte_index > particle_vb_size - k_vertices_per_particle * sizeof(s_particle_vertex))
	{
		bool success= true;

		rasterizer_particle_group_end();
		rasterizer_particle_globals.inside_block= true;
		dynamic_byte_index= 0;
		dynamic_group_byte_index= 0;
		RASTERIZER_DX9_CALL(g_DynamicVB->Lock(0, particle_vb_size, (void**)&lockedBits, D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK));
		if (!success)
		{
			lockedBits= NULL;
		}
	}
}

void rasterizer_particle_group_end(void)
{
	match_assert(THIS_FILE, 420, rasterizer_particle_globals.inside_block==true);
	rasterizer_particle_globals.inside_block= false;

	bool success= true;

	if (false)
	{
		/* The program has a condition here that is always false. What depended on it is not in the program. */
	}

	RASTERIZER_DX9_CALL(g_DynamicVB->Unlock());
	lockedBits= NULL;

	rasterizer_submit_stream_and_declaration(g_DynamicVB, sizeof(s_particle_vertex), dynamic_group_byte_index, rasterizer_vertex_get_declaration(_rasterizer_vertex_declaration_particle));
	rasterizer_submit_stream_and_declaration_flush();
	if (dynamic_triangle_count > 0)
	{
		rasterizer_submit_primitive(D3DPT_TRIANGLELIST, 0, dynamic_triangle_count);
	}
	dynamic_triangle_count= 0;
}

/* ---------- private code */

template<long billboard_style>
void particle_vertex_write(
	real_point3d const *position,
	real_vector3d const *direction,
	real scale,
	real rotation,
	unsigned long color,
	real frame_fade,
	unsigned long flags,
	real_vector4d const *primary_texcoords,
	real_vector4d const *secondary_texcoords,
	real_vector4d const *corner_expand,
	unsigned long corner_index,
	s_particle_vertex *vertex)
{
	real u= (real)TEST_BIT(corner_index, 0);
	real v= (real)TEST_BIT(corner_index, 1);

	vertex->position= *position;
	vertex->direction= *direction;
	vertex->color= color;
	vertex->scale= scale;
	vertex->rotation= rotation;
	vertex->frame_fade= frame_fade;
	vertex->primary_texcoord= *primary_texcoords;
	vertex->secondary_texcoord= *secondary_texcoords;
	vertex->corner_expand= *corner_expand;
	set_real_vector4d(&vertex->corner, u, v, 0.0f, 1.0f);
}
