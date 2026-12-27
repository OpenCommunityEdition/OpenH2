/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/profile.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "objects/widgets/cloth.h"
#include "objects/widgets/widgets.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "render/render_primitive.h"
#include "render/render_submit.h"
#include "saved_games/game_state_allocation.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

#ifdef TAG_BUILD
#include <new>
#endif
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "..\\objects\\widgets\\cloth.cpp"

/* A cloth is updated every tick, whatever time has passed. */
#define CLOTH_UPDATES_EVERY_TICK true

enum
{
	k_cloth_new_iterations = 5,
	k_cloth_maximum_iterations = 15
};

/* ---------- types */

struct cloth_vertex
{
	real_point3d position;
	real_point3d last_position;
	real_vector3d normal;
};

struct cloth_vertex_attachment
{
	short vertex_index;
	short marker_index;
	short unknown4;
};

struct cloth_datum
{
	s_datum_header header;
	long definition_index;
	long object_index;
	real time_accumulator;
	real_point3d last_attached_object_position;
	real object_velocity;
	cloth_vertex dynamic_vertices[k_maximum_vertices_per_cloth];
	unsigned long attached_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_vertices_per_cloth)];
	cloth_vertex_attachment attachments[k_maximum_attachments_per_cloth];
	short attachment_count;
};

/* what cloth_render_opaque builds for the device; the names of this type and of its members are ours */
struct cloth_render_vertex
{
	real_point3d position;
	real_vector3d normal;
	real_vector3d tangent;
	real_vector3d binormal;
	real_point2d uvs;
};

/* ---------- prototypes */

void rasterizer_submit_geometry_decompression(unsigned long compression_flags, struct geometry_compression_info const *compression_info);

static void cloth_check_for_delete(long cloth_datum_index);
static bool cloth_should_render(long cloth_datum_index);
static bool cloth_new_attachment(long cloth_datum_index, long object_index);
static bool cloth_setup_attachments(long cloth_datum_index);
static void cloth_datum_update(long cloth_datum_index, real dt);
static void cloth_calculate_normals(long cloth_datum_index);
static void cloth_constrain_positions_relaxation(long cloth_datum_index);
static void cloth_enforce_attachments(long cloth_datum_index);
static void cloth_update_positions_verlet(long cloth_datum_index);
static void cloth_update_wind(long cloth_datum_index, real_vector3d *wind_acceleration);
static void real_vector3d_exclude_from_pole_by_angle(real_vector3d *repulsive_vector, real angle, real_vector3d *result);
static void cloth_reset_flag_to_default_positions(long cloth_datum_index);

#ifdef TAG_BUILD
short cloth_find_link(long definition_index, short vertex_index1, short vertex_index2);
long cloth_add_link(long definition_index, long vertex_index1, long vertex_index2, real_argb_color const *color);
void cloth_add_rod(long definition_index, long vertex_index1, long vertex_index2, real inverse_default_distance);
short cloth_find_opposite_vertex(long definition_index, short vertex_index1, short vertex_index2, short known_vertex_index);
void cloth_add_rods_around_vertex(long definition_index, short vertex_index1, short vertex_index2, real default_distance);
void cloth_build_links(long definition_index);
void cloth_build_grid(long definition_index);
bool cloth_postprocess(long definition_index, bool for_editing);
#endif

/* ---------- globals */

s_data_array *cloth_data;
bool render_debug_cloth;

/* both names are ours */
static bool cloth_dump_to_file = true;
static real cloth_vertex_shader_constant[4] = { 2.0f, 2.0f, -0.5f, -0.225f };

static profile_section cloth_section = { "cloth", NONE, true };

/* ---------- tag definitions */

#ifdef TAG_BUILD

extern tag_reference_definition global_shader_reference;

TAG_FLAGS(cloth_flags, 2)
{
	"Doesn't use wind",
	"Uses grid attach top"
};

TAG_ENUM(cloth_properties_integration_type_enum, 1)
{
	"verlet"
};

TAG_STRUCT(cloth_properties, 'clpr', "cloth properties", sizeof(struct cloth_properties))
{
	{ _field_enum, "Integration type*", &cloth_properties_integration_type_enum },
	{ _field_short_integer, "Number iterations#[1-8] sug 1" },
	{ _field_real, "weight#[-10.0 - 10.0] sug 1.0" },
	{ _field_real, "drag#[0.0 - 0.5] sug 0.07" },
	{ _field_real, "wind_scale#[0.0 - 3.0] sug 1.0" },
	{ _field_real, "wind_flappiness_scale#[0.0 - 1.0] sug 0.75" },
	{ _field_real, "longest_rod#[1.0 - 10.0] sug 3.5" },
	FIELD_PAD(24),
	FIELD_TERMINATOR
};

TAG_BLOCK(cloth_vertices_block, k_maximum_vertices_per_cloth, sizeof(cloth_vertex_definition), NULL, NULL, NULL)
{
	{ _field_real_point3d, "initial position*" },
	{ _field_real_vector2d, "uv*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(cloth_indices_block, k_maximum_indices_per_cloth, sizeof(cloth_index_definition), NULL, NULL, NULL)
{
	{ _field_short_integer, "index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(cloth_links_block, k_maximum_links_per_cloth, sizeof(cloth_link_definition), NULL, NULL, NULL)
{
	{ _field_long_integer, "attachment bits*" },
	{ _field_short_integer, "index1*" },
	{ _field_short_integer, "index2*" },
	{ _field_real, "default_distance*" },
	{ _field_real, "damping_multiplier*" },
	FIELD_TERMINATOR
};

TAG_GROUP(cloth, CLOTH_DEFINITION_TAG, 0, sizeof(cloth_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, cloth_postprocess)
{
	{ _field_long_flags, "flags", &cloth_flags },
	{ _field_string_id, "marker attachment name" },
	{ _field_tag_reference, "Shader", &global_shader_reference },
	FIELD_EXPLANATION("Default cloth vertices", "if not importing from a render model, type a grid size"),
	{ _field_short_integer, "grid x dimension" },
	{ _field_short_integer, "grid y dimension" },
	{ _field_real, "grid spacing x" },
	{ _field_real, "grid spacing y" },
	FIELD_EXPLANATION("Cloth Properties", ""),
	{ _field_struct, "properties", &cloth_properties },
	FIELD_EXPLANATION("Import or grid data", ""),
	{ _field_block, "vertices*", &cloth_vertices_block },
	{ _field_block, "indices*", &cloth_indices_block },
	{ _field_block, "strip indices*", &cloth_indices_block },
	{ _field_block, "links*", &cloth_links_block },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- public code */

void cloth_update(real dt)
{
	for (long cloth_index = data_next_index(cloth_data, NONE); cloth_index != NONE; cloth_index = data_next_index(cloth_data, cloth_index))
	{
		cloth_datum *cloth = DATUM_GET(cloth_data, cloth_index, cloth_datum);

		cloth->time_accumulator = cloth->time_accumulator + dt;

		if (CLOTH_UPDATES_EVERY_TICK)
		{
			cloth->time_accumulator = 0.0f;
			cloth_datum_update(cloth_index, cloth->time_accumulator);
			cloth_check_for_delete(cloth_index);
		}
	}
}

long cloth_new(long cloth_definition_index, long object_index)
{
	long cloth_index = NONE;

	if (cloth_definition_index != NONE && object_index != NONE)
	{
		cloth_index = datum_new(cloth_data);

		if (cloth_index != NONE)
		{
			cloth_datum *cloth = DATUM_GET(cloth_data, cloth_index, cloth_datum);

			cloth->definition_index = cloth_definition_index;
			cloth->object_index = object_index;
			cloth->time_accumulator = 0.0f;

			if (!cloth_new_attachment(cloth_index, object_index))
			{
				datum_delete(cloth_data, cloth_index);
				cloth_index = NONE;
			}
		}
	}

	return cloth_index;
}

void cloth_delete(long cloth_datum_index)
{
	datum_delete(cloth_data, cloth_datum_index);
}

void cloth_initialize(void)
{
	cloth_data = data_new("cloth", k_maximum_cloths, sizeof(cloth_datum), 0, THIS_FILE, 156, g_gamestate_allocation);

	if (!cloth_data)
	{
		match_vassert(THIS_FILE, 160, false, "couldn't allocate cloth globals");
	}
}

void cloth_initialize_for_new_map(void)
{
	data_make_valid(cloth_data);
}

void cloth_dispose_from_old_map(void)
{
	data_make_invalid(cloth_data);
}

void cloth_dispose(void)
{
	if (cloth_data)
	{
		data_dispose(cloth_data, THIS_FILE, 181);
		cloth_data = NULL;
	}
}

long cloth_get_shader_index(long cloth_datum_index)
{
	cloth_datum const *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum const);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
	match_assert(THIS_FILE, 191, cloth_definition);

	return cloth_definition->shader.index;
}

void cloth_render_submit(short list_index, long cloth_datum_index)
{
}

void cloth_render_opaque(long shader_index, short list_index, long level_of_detail, long render_layer, long pass_index, long cloth_datum_index, s_rendered_geometry const *rendered_geometry)
{
	if (cloth_should_render(cloth_datum_index))
	{
		/* the render layer as a real in a stage state that no shader reads: left over from some experiment */
		real render_layer_as_real = (real)render_layer;

		global_d3d_device->SetTextureStageState(7, D3DTSS_BUMPENVLSCALE, *(unsigned long *)&render_layer_as_real);

		cloth_datum const *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum const);
		::cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);

		rasterizer_shader_signal_new_extern_info(render_object_get_render_state_info(cloth->object_index));
		rasterizer_submit_geometry_decompression(0, NULL);
		rasterizer_dynamic_geometry_submit_shaders(shader_index, rendered_geometry->implementation_index, level_of_detail, render_layer, pass_index);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_cloth);
		rasterizer_submit_stream_and_declaration_flush();
		rasterizer_submit_vertex_shader_constants(18, cloth_vertex_shader_constant, 1, true);
		rasterizer_submit_sampler_state(5, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(5, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);

		cloth_render_vertex *vertices = new cloth_render_vertex[cloth_definition->strip_indices.count];
		FILE *f = NULL;

		if (cloth_dump_to_file)
		{
			fopen_s(&f, "cloth.txt", "w");
			cloth_dump_to_file = false;
		}

		for (long cloth_side = 0; cloth_side < 2; cloth_side++)
		{
			real side_scale = (real)(cloth_side == 0 ? 1 : -1);

			rasterizer_submit_renderstate(D3DRS_CULLMODE, cloth_side ? D3DCULL_CW : D3DCULL_CCW);

			cloth_render_vertex *next_vertex = vertices;

			for (long index_index = 0; index_index < cloth_definition->strip_indices.count; index_index++, next_vertex++)
			{
				long vertex_index = TAG_BLOCK_GET_ELEMENT(&cloth_definition->strip_indices, index_index, cloth_index_definition)->index;
				cloth_vertex_definition const *vertex = TAG_BLOCK_GET_ELEMENT(&cloth_definition->vertices, vertex_index, cloth_vertex_definition);
				cloth_vertex const *dynamic_vertex = &cloth->dynamic_vertices[vertex_index];
				cloth_render_vertex *render_vertex = &vertices[index_index];

				render_vertex->position.x = dynamic_vertex->position.x;
				render_vertex->position.y = dynamic_vertex->position.y;
				render_vertex->position.z = dynamic_vertex->position.z;
				render_vertex->normal.i = side_scale * dynamic_vertex->normal.i;
				render_vertex->normal.j = side_scale * dynamic_vertex->normal.j;
				render_vertex->normal.k = side_scale * dynamic_vertex->normal.k;
				render_vertex->binormal.i = side_scale * global_up3d->i;
				render_vertex->binormal.j = side_scale * global_up3d->j;
				render_vertex->binormal.k = side_scale * global_up3d->k;
				render_vertex->tangent.i = side_scale * global_forward3d->i;
				render_vertex->tangent.j = side_scale * global_forward3d->j;
				render_vertex->tangent.k = side_scale * global_forward3d->k;
				render_vertex->uvs.x = vertex->uvs.x;
				render_vertex->uvs.y = vertex->uvs.y;

				if (f)
				{
					fprintf(f, "P: %f %f %f N: %f %f %f B: %f %f %f T: %f %f %f T: %f %f\n",
						render_vertex->position.x, render_vertex->position.y, render_vertex->position.z,
						render_vertex->normal.i, render_vertex->normal.j, render_vertex->normal.k,
						render_vertex->binormal.i, render_vertex->binormal.j, render_vertex->binormal.k,
						render_vertex->tangent.i, render_vertex->tangent.j, render_vertex->tangent.k,
						render_vertex->uvs.x, render_vertex->uvs.y);
				}
			}

			rasterizer_submit_primitive_up(D3DPT_TRIANGLESTRIP, cloth_definition->strip_indices.count - 2, vertices, sizeof(cloth_render_vertex));
		}

		if (f)
		{
			fclose(f);
		}

		delete[] vertices;
	}
}

void cloth_render_transparent(byte *user_data)
{
	render_submit_render_transparent(user_data, widgets_render_build_default, cloth_render_opaque);
}

void cloth_render(long object_index, long cloth_datum_index)
{
	cloth_datum const *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum const);

	match_assert(THIS_FILE, 343, cloth->object_index==object_index);

	if (render_debug_cloth)
	{
		cloth_datum const *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum const);
		cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
		match_assert(THIS_FILE, 352, cloth_definition);

		for (long link_index = 0; link_index < cloth_definition->links.count; link_index++)
		{
			cloth_link_definition const *link = TAG_BLOCK_GET_ELEMENT(&cloth_definition->links, link_index, cloth_link_definition);

			render_debug_line(true, &cloth->dynamic_vertices[link->indices[0]].position, &cloth->dynamic_vertices[link->indices[1]].position, global_real_argb_red);
		}

		for (long vertex_index = 0; vertex_index < cloth_definition->vertices.count; vertex_index++)
		{
			real_vector3d normal = cloth->dynamic_vertices[vertex_index].normal;

			point_from_line3d(&cloth->dynamic_vertices[vertex_index].position, &cloth->dynamic_vertices[vertex_index].normal, 0.1f, (real_point3d *)&normal);
			render_debug_line(true, &cloth->dynamic_vertices[vertex_index].position, (real_point3d *)&normal, global_real_argb_yellow);
		}
	}
}

/* ---------- private code */

static void cloth_check_for_delete(long cloth_datum_index)
{
	real const k_time_to_delete_on_dead_body = 10.0f;
	cloth_datum const *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum const);
	long parent_object_index = cloth->object_index;

	if (parent_object_index != NONE)
	{
		object_datum const *parent_object = object_get(parent_object_index);

		if (object_get_type(parent_object_index) == _object_type_biped && parent_object->object.damage_flags.test(_object_dead_bit))
		{
			real idle_time = game_ticks_to_seconds((real)(game_time_get() - parent_object->object.last_motion_time));

			if (idle_time > k_time_to_delete_on_dead_body)
			{
				widget_delete_type_datum(parent_object_index, cloth_datum_index);
			}
		}
	}
}

static bool cloth_should_render(long cloth_datum_index)
{
	cloth_datum const *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum const);
	bool should_render = false;

	should_render = true;

	long ultimate_parent_object_index = object_get_ultimate_parent(cloth->object_index);

	if (object_get_type(ultimate_parent_object_index) == _object_type_biped
		&& render.user_index != NONE
		&& director_get_perspective(render.user_index) == _director_perspective_first_person)
	{
		unit_datum const *unit = unit_get(ultimate_parent_object_index);

		if (player_index_from_user_index(render.user_index) == unit->unit.player_index)
		{
			should_render = false;
		}
	}

	return should_render;
}

static bool cloth_new_attachment(long cloth_datum_index, long object_index)
{
	real_point3d center;
	real radius;
	bool success;
	cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);

	match_assert(THIS_FILE, 508, cloth->object_index==object_index);
	match_assert(THIS_FILE, 509, object_index!=NONE);

	success = cloth_setup_attachments(cloth_datum_index);

	if (success)
	{
		object_get_bounding_sphere(object_index, &center, &radius);

		for (long vertex_index = 0; vertex_index < cloth_definition->vertices.count; vertex_index++)
		{
			cloth_vertex_definition const *vertex_definition = TAG_BLOCK_GET_ELEMENT(&cloth_definition->vertices, vertex_index, cloth_vertex_definition);

			point_from_line3d(&vertex_definition->initial_position, (real_vector3d *)&center, 1.0f, &cloth->dynamic_vertices[vertex_index].position);
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 524, cloth->attached_bit_vector), vertex_index, false);
		}

		for (long iteration = 0; iteration < k_cloth_new_iterations; iteration++)
		{
			cloth_constrain_positions_relaxation(cloth_datum_index);
		}
	}

	return success;
}

static bool cloth_setup_attachments(long cloth_datum_index)
{
	cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);
	match_assert(THIS_FILE, 429, cloth);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
	match_assert(THIS_FILE, 431, cloth_definition);
	object_marker marker[k_maximum_attachments_per_cloth];
	long order[k_maximum_attachments_per_cloth] = { 0, 1, 2, 3 };
	long position_sort_index;

	cloth->attachment_count = object_get_markers_by_string_id(cloth->object_index, cloth_definition->marker_attach_name, marker, NUMBEROF(marker));
	position_sort_index = 2;

	if (TEST_BIT(cloth_definition->flags, _cloth_uses_grid_attach_top_bit))
	{
		position_sort_index = 0;
	}

	for (long marker_index = 0; marker_index < cloth->attachment_count; marker_index++)
	{
		for (long marker_other_index = marker_index + 1; marker_other_index < cloth->attachment_count; marker_other_index++)
		{
			if (marker[marker_index].matrix.position.n[position_sort_index] > marker[marker_other_index].matrix.position.n[position_sort_index])
			{
				object_marker temp = marker[marker_index];

				marker[marker_index] = marker[marker_other_index];
				marker[marker_other_index] = temp;

				long order_swap = order[marker_index];

				order[marker_index] = order[marker_other_index];
				order[marker_other_index] = order_swap;
			}
		}
	}

	if (cloth->attachment_count > 0)
	{
		real increment = (real)cloth_definition->grid[1] / (real)cloth->attachment_count;

		for (long marker_index = 0; marker_index < cloth->attachment_count; marker_index++)
		{
			long index;
			cloth_vertex_attachment *attachment = &cloth->attachments[marker_index];

			if (marker_index == 0)
			{
				index = 0;
			}
			else if (marker_index == cloth->attachment_count - 1)
			{
				index = (cloth_definition->grid[1] - 1) * cloth_definition->grid[0];
			}
			else
			{
				index = (long)(ceilf((real)marker_index * increment) * cloth_definition->grid[0]);
			}

			attachment->marker_index = (short)order[marker_index];
			attachment->vertex_index = (short)index;
		}
	}

	return cloth->attachment_count > 0;
}

static void cloth_datum_update(long cloth_datum_index, real dt)
{
	profile_enter(cloth_section);
	cloth_constrain_positions_relaxation(cloth_datum_index);
	cloth_update_positions_verlet(cloth_datum_index);
	cloth_calculate_normals(cloth_datum_index);
	profile_exit(cloth_section);
}

static void cloth_calculate_normals(long cloth_datum_index)
{
	cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);
	match_assert(THIS_FILE, 566, cloth);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
	match_assert(THIS_FILE, 568, cloth_definition);

	for (long triangle_index = 0; triangle_index < cloth_definition->indices.count; triangle_index += 3)
	{
		real_vector3d one;
		real_vector3d two;
		real_vector3d normal;
		cloth_vertex *vertices[3] =
		{
			&cloth->dynamic_vertices[TAG_BLOCK_GET_ELEMENT(&cloth_definition->indices, triangle_index, cloth_index_definition)->index],
			&cloth->dynamic_vertices[TAG_BLOCK_GET_ELEMENT(&cloth_definition->indices, triangle_index + 1, cloth_index_definition)->index],
			&cloth->dynamic_vertices[TAG_BLOCK_GET_ELEMENT(&cloth_definition->indices, triangle_index + 2, cloth_index_definition)->index]
		};

		vector_from_points3d(&vertices[0]->position, &vertices[1]->position, &one);
		vector_from_points3d(&vertices[0]->position, &vertices[2]->position, &two);
		cross_product3d(&one, &two, &normal);
		normalize3d(&normal);

		add_vectors3d(&normal, &vertices[0]->normal, &vertices[0]->normal);
		add_vectors3d(&normal, &vertices[1]->normal, &vertices[1]->normal);
		add_vectors3d(&normal, &vertices[2]->normal, &vertices[2]->normal);
	}

	for (long vertex_index = 0; vertex_index < cloth_definition->vertices.count; vertex_index++)
	{
		if (normalize3d(&cloth->dynamic_vertices[vertex_index].normal) == 0.0f)
		{
			cloth->dynamic_vertices[vertex_index].normal = *global_left3d;
		}
	}
}

static void cloth_constrain_positions_relaxation(long cloth_datum_index)
{
	cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
	real const k_error_max = 2.0f;
	long iterations;

	cloth_enforce_attachments(cloth_datum_index);

	/* A cloth that moves fast needs more iterations to stay together. */
	iterations = cloth_definition->properties.number_iterations;
	iterations += cloth->object_velocity * 3.0f;
	iterations = PIN(iterations, 1, k_cloth_maximum_iterations);

	for (long iteration_index = 0; iteration_index < iterations; iteration_index++)
	{
		for (long attachment_link_index = 0; attachment_link_index < cloth_definition->links.count; attachment_link_index++)
		{
			real delta;
			real_vector3d rod;
			cloth_link_definition const *link = TAG_BLOCK_GET_ELEMENT(&cloth_definition->links, attachment_link_index, cloth_link_definition);
			cloth_vertex *vertex1 = &cloth->dynamic_vertices[link->indices[0]];
			cloth_vertex *vertex2 = &cloth->dynamic_vertices[link->indices[1]];
			real distance_squared = link->default_distance * link->default_distance;

			vector_from_points3d(&vertex1->position, &vertex2->position, &rod);
			delta = approximate_square_root(magnitude_squared3d(&rod));

			if (delta < 0.0001f)
			{
				delta = 0.0001f;
			}

			scale_vector3d(&rod, 1.0f / delta, &rod);
			delta = (distance_squared / (delta * delta + distance_squared) - 0.5f) * delta;
			scale_vector3d(&rod, delta, &rod);

			/* When one end is attached, the other one moves for both. */
			if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 649, cloth->attached_bit_vector), link->indices[0]))
			{
				point_from_line3d(&vertex1->position, &rod, -1.0f, &vertex1->position);

				if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 652, cloth->attached_bit_vector), link->indices[1]))
				{
					point_from_line3d(&vertex1->position, &rod, -1.0f, &vertex1->position);
				}
			}

			if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 654, cloth->attached_bit_vector), link->indices[1]))
			{
				point_from_line3d(&vertex2->position, &rod, 1.0f, &vertex2->position);

				if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 657, cloth->attached_bit_vector), link->indices[0]))
				{
					point_from_line3d(&vertex2->position, &rod, 1.0f, &vertex2->position);
				}
			}

			if (fabs(delta) > k_error_max)
			{
				cloth_reset_flag_to_default_positions(cloth_datum_index);
				iteration_index--;
			}
		}

		cloth_enforce_attachments(cloth_datum_index);
	}
}

static void cloth_enforce_attachments(long cloth_datum_index)
{
	cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);
	match_assert(THIS_FILE, 675, cloth);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);

	{
		real_point3d position;
		real radius;
		real const k_distance_to_teleport = 0.4f;
		real_vector3d velocity;

		object_get_bounding_sphere(cloth->object_index, &position, &radius);

		if (distance_squared3d(&position, &cloth->last_attached_object_position) > k_distance_to_teleport * k_distance_to_teleport)
		{
			real_vector3d offset;

			vector_from_points3d(&cloth->last_attached_object_position, &position, &offset);

			match_assert(THIS_FILE, 694, cloth_definition);

			for (long point_index = 0; point_index < cloth_definition->vertices.count; point_index++)
			{
				point_from_line3d(&cloth->dynamic_vertices[point_index].position, &offset, 1.0f, &cloth->dynamic_vertices[point_index].position);
				cloth->dynamic_vertices[point_index].last_position = cloth->dynamic_vertices[point_index].position;
			}
		}

		object_get_velocities(cloth->object_index, &velocity, NULL);
		cloth->object_velocity = magnitude3d(&velocity);
		cloth->last_attached_object_position = position;
	}

	for (long attachment_index = 0; attachment_index < cloth->attachment_count; attachment_index++)
	{
		object_marker marker[k_maximum_attachments_per_cloth];
		cloth_vertex_attachment const *attachment = &cloth->attachments[attachment_index];

		match_assert(THIS_FILE, 712, cloth_definition);

		if (object_get_markers_by_string_id(cloth->object_index, cloth_definition->marker_attach_name, marker, NUMBEROF(marker)) > 0)
		{
			if (render_debug_cloth)
			{
				render_debug_matrix(true, &marker[0].matrix, 0.5f);
			}

			cloth->dynamic_vertices[attachment->vertex_index].position = marker[attachment->marker_index].matrix.position;
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 722, cloth->attached_bit_vector), attachment->vertex_index, true);
		}
	}
}

static void cloth_update_positions_verlet(long cloth_datum_index)
{
	cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);
	match_assert(THIS_FILE, 822, cloth);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
	match_assert(THIS_FILE, 824, cloth_definition);
	real_vector3d wind_acceleration;
	real const k_no_physics_object_speed = 1.5f;

	cloth_update_wind(cloth_datum_index, &wind_acceleration);

	if (cloth->object_velocity < k_no_physics_object_speed)
	{
		real gravity = -cloth_definition->properties.gravity_multiplier * 9.78f * 0.328084f / (real)game_tick_rate() / 32.0f;
		real_vector3d acceleration = *global_zero_vector3d;
		real drag_coefficient1 = 2.0f - cloth_definition->properties.drag;
		real drag_coefficient2 = 1.0f - cloth_definition->properties.drag;

		acceleration.k = acceleration.k + gravity;

		for (long vertex_index = 0; vertex_index < cloth_definition->vertices.count; vertex_index++)
		{
			cloth_vertex *vertex = &cloth->dynamic_vertices[vertex_index];
			real_vector3d vertex_wind = wind_acceleration;

			if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 845, cloth->attached_bit_vector), vertex_index))
			{
				real_point3d position = vertex->position;
				real_point3d last_position = vertex->last_position;
				real_vector3d velocity_parallel;
				real_vector3d velocity_perpendicular;

				scale_vector3d((real_vector3d *)&position, drag_coefficient1, (real_vector3d *)&position);
				scale_vector3d((real_vector3d *)&last_position, drag_coefficient2, (real_vector3d *)&last_position);
				subtract_vectors3d((real_vector3d *)&position, (real_vector3d *)&last_position, (real_vector3d *)&position);
				add_vectors3d((real_vector3d *)&position, &acceleration, (real_vector3d *)&position);

				component_vectors_from_normal3d(&vertex_wind, &vertex->normal, &velocity_parallel, &velocity_perpendicular);
				scale_vector3d(&velocity_perpendicular, cloth_definition->properties.wind_flappiness_scale, &velocity_perpendicular);
				subtract_vectors3d(&vertex_wind, &velocity_perpendicular, &vertex_wind);
				add_vectors3d((real_vector3d *)&position, &vertex_wind, (real_vector3d *)&position);

				vertex->last_position = vertex->position;
				vertex->position = position;
			}
		}
	}
	else
	{
		for (long vertex_index = 0; vertex_index < cloth_definition->vertices.count; vertex_index++)
		{
			cloth_vertex *vertex = &cloth->dynamic_vertices[vertex_index];

			vertex->last_position = vertex->position;
		}
	}
}

static void cloth_update_wind(long cloth_datum_index, real_vector3d *wind_acceleration)
{
	static real x_scale;
	static long x_last_frame_index;
	static real_vector3d x_wind;
	static bool x_start;

	cloth_datum const *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum const);
	match_assert(THIS_FILE, 766, cloth);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
	match_assert(THIS_FILE, 768, cloth_definition);
	real_vector3d random_dir;
	real delta;
	real t = (real)game_time_get() * (real)game_tick_rate();
	real theta = _real_random(get_local_random_seed_address(), NULL, THIS_FILE, 783) * cosine(t * 0.005f) * cosine(t * 0.005f) * 0.15f;

	if (!x_start)
	{
		_random_direction3d(get_local_random_seed_address(), NULL, THIS_FILE, 787, &x_wind);

		if (!realcmp(normalize3d(&x_wind), 0.0f))
		{
			x_start = true;
		}
	}

	if (render_globals.frame_index > x_last_frame_index)
	{
		_random_direction3d(get_local_random_seed_address(), NULL, THIS_FILE, 793, &random_dir);
		rotate_vector_about_axis(&x_wind, &random_dir, sine(theta), cosine(theta));
		real_vector3d_exclude_from_pole_by_angle(&x_wind, 20.0f * k_degrees_to_radians, &x_wind);
		x_last_frame_index = render_globals.frame_index;
	}

	delta = 0.01f * sine(t * 0.005) * cosine(t * 0.0001f) + 0.01f * cosine(t * 0.0006f) * cosine(t * 0.001) * cosine(t * 0.0001f);
	delta = delta * 0.3f;
	x_scale += delta;
	x_scale = PIN(x_scale, -0.1f, 0.1f);
	scale_vector3d(&x_wind, (fabs(x_scale) + 0.0075f) * 0.4f * 0.2f * cloth_definition->properties.wind_scale, wind_acceleration);

	if (render_debug_cloth)
	{
		real_point3d offset;

		point_from_line3d(&cloth->dynamic_vertices[0].position, &x_wind, 0.3f, &offset);
		render_debug_line(true, &cloth->dynamic_vertices[0].position, &offset, global_real_argb_green);
	}
}

static void real_vector3d_exclude_from_pole_by_angle(real_vector3d *repulsive_vector, real angle, real_vector3d *result)
{
	real cosine_angle = cosine(angle);
	real k = fabs(repulsive_vector->k);

	*result = *repulsive_vector;

	if (k > cosine_angle)
	{
		result->k = repulsive_vector->k < 0.0f ? -cosine_angle : cosine_angle;
	}

	if ((fabs(result->i) < 0.01f && fabs(result->j) < 0.01f) || realcmp(normalize2d((real_vector2d *)result), 0.0f))
	{
		result->i = 1.0f;
		result->j = 0.0f;
	}

	normalize2d((real_vector2d *)result);
	scale_vector2d((real_vector2d *)result, square_root(1.0f - result->k * result->k), (real_vector2d *)result);

	match_assert(THIS_FILE, 753, realcmp(magnitude3d(result), 1.f));
}

static void cloth_reset_flag_to_default_positions(long cloth_datum_index)
{
	cloth_datum *cloth = DATUM_GET(cloth_data, cloth_datum_index, cloth_datum);
	match_assert(THIS_FILE, 904, cloth);
	cloth_definition const *cloth_definition = (::cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, cloth->definition_index);
	match_assert(THIS_FILE, 906, cloth_definition);

	for (long vertex_index = 0; vertex_index < cloth_definition->vertices.count; vertex_index++)
	{
		cloth_vertex *vertex = &cloth->dynamic_vertices[vertex_index];
		cloth_vertex_definition const *vertex_definition = TAG_BLOCK_GET_ELEMENT(&cloth_definition->vertices, vertex_index, cloth_vertex_definition);

		vertex->position = vertex_definition->initial_position;
		vertex->last_position = vertex->position;
		vertex->normal = *global_left3d;
	}

	cloth->last_attached_object_position = *global_origin3d;
	cloth_enforce_attachments(cloth_datum_index);
}

#ifdef TAG_BUILD

short cloth_find_link(long definition_index, short vertex_index1, short vertex_index2)
{
	cloth_definition const *definition = (cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, definition_index);

	for (long link_index = 0; link_index < definition->links.count; link_index++)
	{
		cloth_link_definition const *link = TAG_BLOCK_GET_ELEMENT(&definition->links, link_index, cloth_link_definition);

		if ((link->indices[0] == vertex_index1 && link->indices[1] == vertex_index2) ||
			(link->indices[1] == vertex_index1 && link->indices[0] == vertex_index2))
		{
			return (short)link_index;
		}
	}

	return NONE;
}

long cloth_add_link(long definition_index, long vertex_index1, long vertex_index2, real_argb_color const *color)
{
	cloth_definition *definition = (cloth_definition *)tag_get(CLOTH_DEFINITION_TAG, definition_index);

	match_assert(THIS_FILE, 1005, vertex_index1!=vertex_index2);

	long link_index = tag_block_add_element(&definition->links);
	cloth_link_definition *link = TAG_BLOCK_GET_ELEMENT(&definition->links, link_index, cloth_link_definition);
	cloth_vertex_definition const *vertex1 = TAG_BLOCK_GET_ELEMENT(&definition->vertices, vertex_index1, cloth_vertex_definition);
	cloth_vertex_definition const *vertex2 = TAG_BLOCK_GET_ELEMENT(&definition->vertices, vertex_index2, cloth_vertex_definition);

	link->indices[0] = (short)vertex_index1;
	link->indices[1] = (short)vertex_index2;
	link->default_distance = distance3d(&vertex1->initial_position, &vertex2->initial_position);
	link->damping_multiplier = 1.0f;

	return link_index;
}

/* a longer link that keeps the cloth from folding: its length is relative to the link it goes along with */
void cloth_add_rod(long definition_index, long vertex_index1, long vertex_index2, real inverse_default_distance)
{
	if (vertex_index1 != vertex_index2 && cloth_find_link(definition_index, (short)vertex_index1, (short)vertex_index2) == NONE)
	{
		cloth_definition *definition = (cloth_definition *)tag_get(CLOTH_DEFINITION_TAG, definition_index);
		cloth_vertex_definition const *vertex1 = TAG_BLOCK_GET_ELEMENT(&definition->vertices, vertex_index1, cloth_vertex_definition);
		cloth_vertex_definition const *vertex2 = TAG_BLOCK_GET_ELEMENT(&definition->vertices, vertex_index2, cloth_vertex_definition);
		real length = distance3d(&vertex1->initial_position, &vertex2->initial_position);

		if (length * inverse_default_distance <= definition->properties.longest_relative_rod)
		{
			long link_index = cloth_add_link(definition_index, vertex_index1, vertex_index2, global_real_argb_green);
			cloth_link_definition *link = TAG_BLOCK_GET_ELEMENT(&definition->links, link_index, cloth_link_definition);

			link->damping_multiplier = inverse_default_distance * link->default_distance;
		}
	}
}

/* the third vertex of the other triangle at an edge */
short cloth_find_opposite_vertex(long definition_index, short vertex_index1, short vertex_index2, short known_vertex_index)
{
	cloth_definition const *cloth = (cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, definition_index);
	match_assert(THIS_FILE, 1057, cloth);

	for (long triangle_index = 0; triangle_index < cloth->indices.count; triangle_index += 3)
	{
		cloth_index_definition const *triangle = TAG_BLOCK_GET_ELEMENT(&cloth->indices, triangle_index, cloth_index_definition);

		for (long edge_index = 0; edge_index < 3; edge_index++)
		{
			short edge_vertex_index1 = triangle[edge_index].index;
			short edge_vertex_index2 = triangle[(edge_index + 1) % 3].index;
			short edge_vertex_index3 = triangle[(edge_index + 2) % 3].index;

			if ((edge_vertex_index1 == vertex_index1 && edge_vertex_index2 == vertex_index2) ||
				(edge_vertex_index1 == vertex_index2 && edge_vertex_index2 == vertex_index1))
			{
				if (triangle[(edge_index + 2) % 3].index != known_vertex_index)
				{
					return triangle[(edge_index + 2) % 3].index;
				}
			}
		}
	}

	return NONE;
}

void cloth_add_rods_around_vertex(long definition_index, short vertex_index1, short vertex_index2, real default_distance)
{
	if (vertex_index1 != vertex_index2)
	{
		cloth_definition const *cloth = (cloth_definition const *)tag_get(CLOTH_DEFINITION_TAG, definition_index);
		match_assert(THIS_FILE, 1093, cloth);

		match_assert(THIS_FILE, 1095, default_distance!=0.f);

		real inverse_default_distance = 1.0f / default_distance;

		for (long triangle_index = 0; triangle_index < cloth->indices.count; triangle_index += 3)
		{
			cloth_index_definition const *triangle = TAG_BLOCK_GET_ELEMENT(&cloth->indices, triangle_index, cloth_index_definition);
			short index0 = triangle[0].index;
			short index1 = triangle[1].index;
			short index2 = triangle[2].index;

			if ((index0 == vertex_index1 || index1 == vertex_index1 || index2 == vertex_index1) &&
				index0 != vertex_index2 && index1 != vertex_index2 && index2 != vertex_index2)
			{
				cloth_add_rod(definition_index, vertex_index1, index0, inverse_default_distance);
				cloth_add_rod(definition_index, vertex_index1, index1, inverse_default_distance);
				cloth_add_rod(definition_index, vertex_index1, index2, inverse_default_distance);
			}
		}
	}
}

void cloth_build_links(long definition_index)
{
	cloth_definition *cloth = (cloth_definition *)tag_get(CLOTH_DEFINITION_TAG, definition_index);
	match_assert(THIS_FILE, 1125, cloth);

	for (long triangle_index = 0; triangle_index < cloth->indices.count; triangle_index += 3)
	{
		cloth_index_definition const *triangle = TAG_BLOCK_GET_ELEMENT(&cloth->indices, triangle_index, cloth_index_definition);

		for (long edge_index = 0; edge_index < 3; edge_index++)
		{
			long link_index = cloth_find_link(definition_index, triangle[edge_index].index, triangle[(edge_index + 1) % 3].index);

			if (link_index == NONE)
			{
				cloth_add_link(definition_index, triangle[edge_index].index, triangle[(edge_index + 1) % 3].index, global_real_argb_yellow);
			}
			else
			{
				short vertex_index3 = triangle[(edge_index + 2) % 3].index;
				short opposite_vertex_index;

				if (vertex_index3 != NONE)
				{
					cloth_link_definition const *link = TAG_BLOCK_GET_ELEMENT(&cloth->links, link_index, cloth_link_definition);

					opposite_vertex_index = cloth_find_opposite_vertex(definition_index, link->indices[0], link->indices[1], vertex_index3);

					if (opposite_vertex_index != NONE)
					{
						cloth_add_rod(definition_index, vertex_index3, opposite_vertex_index, 1.0f / link->default_distance);
					}
				}
			}
		}
	}

	/* the loop adds links: only those that were there before */
	long link_count = cloth->links.count;

	for (long link_index = 0; link_index < link_count; link_index++)
	{
		cloth_link_definition const *link = TAG_BLOCK_GET_ELEMENT(&cloth->links, link_index, cloth_link_definition);

		cloth_add_rods_around_vertex(definition_index, link->indices[0], link->indices[1], link->default_distance);
		cloth_add_rods_around_vertex(definition_index, link->indices[1], link->indices[0], link->default_distance);
	}
}

void cloth_build_grid(long definition_index)
{
	cloth_definition *cloth_definition = (struct cloth_definition *)tag_get(CLOTH_DEFINITION_TAG, definition_index);
	match_assert(THIS_FILE, 1304, cloth_definition);

	if (cloth_definition->grid[0] * cloth_definition->grid[1] > k_maximum_vertices_per_cloth)
	{
		long longer_axis = cloth_definition->grid[1] > cloth_definition->grid[0];

		cloth_definition->grid[longer_axis] = k_maximum_vertices_per_cloth / cloth_definition->grid[1 - longer_axis];
		error(_error_silent, "Created a flag with too many vertices (>%d)", k_maximum_vertices_per_cloth);
	}

	long number_quads = (cloth_definition->grid[0] - 1) * (cloth_definition->grid[1] - 1);
	long number_triangles = number_quads * 2;
	/* three indices begin a row, one more begins each row after the first, two follow for each quad between, and two end the row */
	long number_strip_indices =
		(cloth_definition->grid[1] - 1) * 3 + cloth_definition->grid[1] - 2 + 2 * (cloth_definition->grid[0] - 2) * (cloth_definition->grid[1] - 1) + 2 * (cloth_definition->grid[1] - 1);

	tag_block_resize(&cloth_definition->vertices, cloth_definition->grid[0] * cloth_definition->grid[1]);
	tag_block_resize(&cloth_definition->indices, number_triangles * 3);
	tag_block_resize(&cloth_definition->strip_indices, number_strip_indices);

	real texture_scale = 1.0f / (real)MAX(cloth_definition->grid[0] - 1, cloth_definition->grid[1] - 1);

	if (cloth_definition->grid[0] > 1 && cloth_definition->grid[1] > 1)
	{
		for (long y = 0; y < cloth_definition->grid[1]; y++)
		{
			for (long x = 0; x < cloth_definition->grid[0]; x++)
			{
				long vertex_index = x + y * cloth_definition->grid[0];
				real v_offset = ((real)cloth_definition->grid[1] - 1.0f) * texture_scale;
				cloth_vertex_definition *vertex = TAG_BLOCK_GET_ELEMENT(&cloth_definition->vertices, vertex_index, cloth_vertex_definition);

				vertex->initial_position.x = (real)x * cloth_definition->grid_spacing[0];
				vertex->initial_position.y = 0.0f;
				vertex->initial_position.z = (real)-y * cloth_definition->grid_spacing[1];
				vertex->uvs.x = (real)x * texture_scale;
				vertex->uvs.y = v_offset - (real)y * texture_scale;
			}
		}

		long index_index = 0;
		for (long y = 0; y < cloth_definition->grid[1] - 1; y++)
		{
			for (long x = 0; x < cloth_definition->grid[0] - 1; x++)
			{
				cloth_index_definition *triangle = TAG_BLOCK_GET_ELEMENT(&cloth_definition->indices, index_index, cloth_index_definition);
				long vertex_index = x + y * cloth_definition->grid[0];

				triangle[0].index = vertex_index;
				triangle[1].index = vertex_index + cloth_definition->grid[0];
				triangle[2].index = vertex_index + 1;
				triangle[3].index = vertex_index + 1;
				triangle[4].index = vertex_index + cloth_definition->grid[0];
				triangle[5].index = vertex_index + cloth_definition->grid[0] + 1;
				index_index += 6;
			}
		}

		long strip_index_index = 0;
		for (long y = 0; y < cloth_definition->grid[1] - 1; y++)
		{
			for (long x = 0; x < cloth_definition->grid[0] - 1; x++)
			{
				long vertex_index = x + y * cloth_definition->grid[0];

				if (x == 0)
				{
					cloth_index_definition *strip_index;

					/* degenerate triangles lead from the end of one row to the start of the next */
					if (y != 0)
					{
						strip_index = TAG_BLOCK_GET_ELEMENT(&cloth_definition->strip_indices, strip_index_index++, cloth_index_definition);
						strip_index->index = vertex_index;
					}

					strip_index = TAG_BLOCK_GET_ELEMENT(&cloth_definition->strip_indices, strip_index_index++, cloth_index_definition);
					strip_index->index = vertex_index;
					strip_index = TAG_BLOCK_GET_ELEMENT(&cloth_definition->strip_indices, strip_index_index++, cloth_index_definition);
					strip_index->index = vertex_index + cloth_definition->grid[0];
					strip_index = TAG_BLOCK_GET_ELEMENT(&cloth_definition->strip_indices, strip_index_index++, cloth_index_definition);
					strip_index->index = vertex_index + 1;
				}
				else
				{
					cloth_index_definition *strip_index;

					strip_index = TAG_BLOCK_GET_ELEMENT(&cloth_definition->strip_indices, strip_index_index++, cloth_index_definition);
					strip_index->index = vertex_index + cloth_definition->grid[0];
					strip_index = TAG_BLOCK_GET_ELEMENT(&cloth_definition->strip_indices, strip_index_index++, cloth_index_definition);
					strip_index->index = vertex_index + 1;

					if (x == cloth_definition->grid[0] - 2)
					{
						cloth_index_definition *strip_index;

						strip_index = TAG_BLOCK_GET_ELEMENT(&cloth_definition->strip_indices, strip_index_index++, cloth_index_definition);
						strip_index->index = vertex_index + cloth_definition->grid[0] + 1;
						strip_index = TAG_BLOCK_GET_ELEMENT(&cloth_definition->strip_indices, strip_index_index++, cloth_index_definition);
						strip_index->index = vertex_index + cloth_definition->grid[0] + 1;
					}
				}
			}
		}

		match_assert(THIS_FILE, 1418, strip_index_index==number_strip_indices);
		cloth_build_links(definition_index);
	}
}

bool cloth_postprocess(long definition_index, bool for_editing)
{
	cloth_definition *cloth = (cloth_definition *)tag_get(CLOTH_DEFINITION_TAG, definition_index);
	bool success = true;

	if (!for_editing)
	{
		match_assert(THIS_FILE, 1433, cloth);

		if (cloth->vertices.count == 0)
		{
			cloth->grid[0] = PIN(cloth->grid[0], 2, 32);
			cloth->grid[1] = PIN(cloth->grid[1], 2, 32);
			cloth_build_grid(definition_index);
		}

		cloth->properties.drag = PIN(cloth->properties.drag, 0.0f, 0.5f);
		cloth->properties.number_iterations = PIN(cloth->properties.number_iterations, 1, 8);
		cloth->properties.gravity_multiplier = PIN(cloth->properties.gravity_multiplier, -10.0f, 10.0f);
		cloth->properties.wind_scale = PIN(cloth->properties.wind_scale, 0.0f, 3.0f);
		cloth->properties.longest_relative_rod = PIN(cloth->properties.longest_relative_rod, 1.0f, 10.0f);
		cloth->grid[0] = PIN(cloth->grid[0], 0, 32);
		cloth->grid[1] = PIN(cloth->grid[1], 0, 32);
	}

	return success;
}

#endif // TAG_BUILD
