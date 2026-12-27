/* ---------- headers */

#include <stdio.h>
#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "effects/decal_definitions.h"
#include "effects/decals.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/convex_hulls.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_decals.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/old_render_debug.h"
#include "render/render_visibility.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_runtime_decals.h"
#include "structures/structures.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\effects\\decals.cpp"

enum
{
	MAXIMUM_POINTS_PER_DECAL_SURFACE = 12,
	MAXIMUM_DECAL_UNLOCK_PASSES = 100,
	k_vertices_per_triangle_count = 3,
	k_vertices_per_quad_count = 4
};

#define DECAL_TEXCOORD_SCALE 32768.0f
#define DECAL_TEXCOORD_MAXIMUM 32767.0f
#define DECAL_LOCAL_RANDOM_SEED_SALT 0xDEADC0DE
#define DECAL_WRAP_BOUNDS_TOLERANCE 0.5f

decal_wrap_parameters const decal_wrap_parameters[NUMBER_OF_DECAL_TYPES] =
{
	{ 40.0f, 110.0f, 1.5f, true },
	{ 40.0f, 110.0f, 1.5f, true },
	{ 40.0f, 110.0f, 1.5f, true },
	{ 10.0f, 10.0f, 1.5f, false }
};

/* ---------- types */

struct s_decal_globals
{
	long first_decal_indices[NUMBER_OF_DECAL_LAYERS][MAXIMUM_CLUSTERS_PER_STRUCTURE];
	long first_disconnected_decal_index;
	long locked_count;
	long permanent_count;
};

struct decal_vertex_internal
{
	real_point3d position;
	real_point2d texcoord;
	bool clipped;
};

struct decal_geometry
{
	decal_vertex_internal decal_vertices[MAXIMUM_TOTAL_VERTICES_PER_DECAL];
	short decal_vertex_count;
	short decal_surface_vertex_counts[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
	short decal_surface_count;
	long decal_surface_indices[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
};

struct decal_projection
{
	real_matrix4x3 basis;
	real_rectangle2d extent;
	real_plane3d plane;
	short axis;
	bool sign;
	real_point2d decal_points2d[k_vertices_per_quad_count];
	real_vector2d texture_u_axis;
	real_vector2d texture_v_axis;
	real texture_scale;
};

/* ---------- prototypes */

static void decal_check(long decal_index, bool layer_check);
static void decal_reinsert(long decal_index, short cluster_index, short layer);
static void decal_set_first_decal_index(short cluster_index, short layer, long decal_index);
static void decal_update(long decal_index);
static void decal_sprite_get_bounds(decal_definition const *definition, short sequence_index, short sprite_index, real radius, real_rectangle2d *sprite_bounds, real_rectangle2d *extent);
static long decal_insert(long cache_index, short cluster_index, short layer, long next_decal_index, bool permanent);
static void decal_projection_create(real_matrix4x3 const *basis, real_rectangle2d const *extent, decal_projection *projection);
static void decal_clip_to_surface(decal_projection const *projection, decal_geometry *geometry, long surface_index, bool update_queue, real radius, short type, long *surface_queue, short *surface_queue_write_index, long *deviant_surface_list, short *deviant_surface_count);
static void render_debug_decals_in_cluster(long cluster_index);

/* ---------- globals */

s_data_array *global_decal_data;
bool debug_decals;
bool decals_enabled = true;

static s_decal_globals *decal_globals;
static decal_geometry decal_geometry;

static real const k_seconds_per_tick = 1.0f / TICKS_PER_SECOND;

/* ---------- code */

void decals_initialize(void)
{
	global_decal_data = game_state_data_new("decals", MAXIMUM_DECALS_PER_MAP, sizeof(decal_datum));
	match_assert(THIS_FILE, 606, global_decal_data);
	SET_FLAG(global_decal_data->flags, _data_array_identifier_zero_invalid_bit, true);
	decal_globals = (s_decal_globals *)game_state_malloc("decal globals", NULL, sizeof(s_decal_globals));
	match_assert(THIS_FILE, 609, decal_globals);
	rasterizer_decals_initialize();
	decal_geometry.decal_vertex_count = 0;
	decal_geometry.decal_surface_count = 0;
}

void decals_dispose(void)
{
	global_decal_data = NULL;
	rasterizer_decals_dispose();
}

void decals_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 633, global_decal_data);
	match_assert(THIS_FILE, 634, decal_globals);

	csmemset(decal_globals, NONE, sizeof(decal_globals->first_decal_indices));
	decal_globals->first_disconnected_decal_index = NONE;
	decal_globals->locked_count = 0;
	decal_globals->permanent_count = 0;
	data_make_valid(global_decal_data);
	rasterizer_decals_initialize_for_new_map();
	decal_geometry.decal_vertex_count = 0;
	decal_geometry.decal_surface_count = 0;
}

void decals_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 656, global_decal_data);
	match_assert(THIS_FILE, 657, decal_globals);

	rasterizer_decals_dispose_from_old_map();
	data_make_invalid(global_decal_data);
}

void decals_initialize_for_new_structure_bsp(void)
{
	match_assert(THIS_FILE, 670, global_decal_data);

	if (global_decal_data->valid)
	{
		long decal_index;
		long loop_count = 0;

		match_assert(THIS_FILE, 678, decal_globals);

		for (decal_index = decal_globals->first_disconnected_decal_index; decal_index != NONE; )
		{
			location location;
			decal_datum *decal = decal_get(decal_index);
			long next_decal_index = decal->next_decal_index;

			if (loop_count++ > MAXIMUM_DECALS_PER_MAP)
			{
				error(_error_silent, "### ERROR decals: infinite loop -- tell Bernie!!");
				break;
			}

			match_assert(THIS_FILE, 697, decal->cluster_index==NONE);
			match_assert(THIS_FILE, 698, decal->layer>=0 && decal->layer<NUMBER_OF_DECAL_LAYERS);

			decal_check(decal_index, false);
			scenario_location_from_point(&location, &decal->position);

			if (location.cluster_index != NONE)
			{
				if (decal->next_decal_index != NONE)
				{
					decal_get(decal->next_decal_index)->prev_decal_index = decal->prev_decal_index;
				}

				if (decal->prev_decal_index != NONE)
				{
					decal_get(decal->prev_decal_index)->next_decal_index = decal->next_decal_index;
				}
				else
				{
					match_assert(THIS_FILE, 719, decal_globals->first_disconnected_decal_index==decal_index);
					decal_globals->first_disconnected_decal_index = decal->next_decal_index;
				}

				decal_reinsert(decal_index, location.cluster_index, decal->layer);
			}

			decal_check(decal_index, false);
			decal_index = next_decal_index;
		}
	}

	structure_decals_initialize_for_new_structure_bsp();
}

static void decal_check(long decal_index, bool layer_check)
{
	decal_datum const *decal = decal_get(decal_index);

	if (decal->prev_decal_index != NONE)
	{
		short cluster_index = decal_get(decal->prev_decal_index)->cluster_index;
		short layer = decal_get(decal->prev_decal_index)->layer;

		match_assert(THIS_FILE, 205, cluster_index==decal->cluster_index);
		match_assert(THIS_FILE, 206, !layer_check || layer==decal->layer);
	}

	if (decal->next_decal_index != NONE)
	{
		short cluster_index = decal_get(decal->next_decal_index)->cluster_index;
		short layer = decal_get(decal->next_decal_index)->layer;

		match_assert(THIS_FILE, 214, cluster_index==decal->cluster_index);
		match_assert(THIS_FILE, 215, !layer_check || layer==decal->layer);
	}
}

static void decal_reinsert(long decal_index, short cluster_index, short layer)
{
	long first_decal_index = decal_get_first_decal_index(cluster_index, layer);
	decal_datum *decal = decal_get(decal_index);

	decal->prev_decal_index = NONE;
	decal->next_decal_index = first_decal_index;
	decal->cluster_index = cluster_index;
	decal->layer = layer;

	if (first_decal_index != NONE)
	{
		decal_get(first_decal_index)->prev_decal_index = decal_index;
	}

	decal_set_first_decal_index(cluster_index, layer, decal_index);
}

static void decal_set_first_decal_index(short cluster_index, short layer, long decal_index)
{
	match_assert(THIS_FILE, 227, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert(THIS_FILE, 228, layer>=0 && layer<NUMBER_OF_DECAL_LAYERS);

	decal_globals->first_decal_indices[layer][cluster_index] = decal_index;
}

void decals_dispose_from_old_structure_bsp(void)
{
	match_assert(THIS_FILE, 752, global_decal_data);

	structure_decals_dispose_from_old_structure_bsp();

	if (global_decal_data->valid)
	{
		short cluster_index;

		match_assert(THIS_FILE, 760, decal_globals);

		for (cluster_index = 0; cluster_index < MAXIMUM_CLUSTERS_PER_STRUCTURE; cluster_index++)
		{
			short layer;

			for (layer = 0; layer < NUMBER_OF_DECAL_LAYERS; layer++)
			{
				long first_decal_index = decal_get_first_decal_index(cluster_index, layer);
				long decal_index = first_decal_index;
				long loop_count = 0;

				while (decal_index != NONE)
				{
					decal_datum *decal = decal_get(decal_index);
					long next_decal_index = decal->next_decal_index;

					if (loop_count++ > MAXIMUM_DECALS_PER_MAP)
					{
						error(_error_silent, "### ERROR decals: infinite loop -- tell Bernie!!");
						break;
					}

					match_assert(THIS_FILE, 787, decal->cluster_index==cluster_index);
					decal->cluster_index = NONE;

					if (decal->next_decal_index == NONE)
					{
						decal->next_decal_index = decal_globals->first_disconnected_decal_index;

						if (decal_globals->first_disconnected_decal_index != NONE)
						{
							decal_get(decal_globals->first_disconnected_decal_index)->prev_decal_index = decal_index;
						}

						decal_globals->first_disconnected_decal_index = first_decal_index;
						decal_set_first_decal_index(cluster_index, layer, NONE);
					}

					decal_index = next_decal_index;
				}
			}
		}
	}
}

void decals_unlock(bool permanent)
{
	static bool locked_count_warning_issued = false;
	static bool permanent_count_warning_issued = false;

	match_assert(THIS_FILE, 818, global_decal_data);

	if (global_decal_data->valid)
	{
		c_data_iterator<decal_datum> decal_iterator;

		match_assert(THIS_FILE, 822, decal_globals);

		decal_iterator.begin(global_decal_data);

		while (decal_iterator.next())
		{
			decal_datum *decal = decal_iterator.get_datum();

			if (TEST_FLAG(decal->flags, _decal_locked_bit))
			{
				SET_FLAG(decal->flags, _decal_locked_bit, false);
				decal_globals->locked_count--;
			}

			if (permanent && TEST_FLAG(decal->flags, _decal_permanent_bit))
			{
				SET_FLAG(decal->flags, _decal_permanent_bit, false);
				decal_globals->permanent_count--;
			}
		}

		if (decal_globals->locked_count)
		{
			if (!locked_count_warning_issued)
			{
				error(_error_silent, "### ERROR decals: locked count is invalid (#%d) -- tell Bernie!!", decal_globals->locked_count);
				locked_count_warning_issued = true;
			}

			decal_globals->locked_count = 0;
		}

		if (permanent && decal_globals->permanent_count)
		{
			if (!permanent_count_warning_issued)
			{
				error(_error_silent, "### ERROR decals: permanent count is invalid (#%d) -- tell Bernie!!", decal_globals->permanent_count);
				permanent_count_warning_issued = true;
			}

			decal_globals->permanent_count = 0;
		}
	}

	decal_geometry.decal_vertex_count = 0;
	decal_geometry.decal_surface_count = 0;
}

void decals_update(void)
{
	if (global_decal_data->valid)
	{
		c_data_iterator<decal_datum> decal_iterator;

		rasterizer_decal_vertices_begin_update();
		decal_iterator.begin(global_decal_data);

		while (decal_iterator.next())
		{
			decal_update(decal_iterator.get_index());
		}

		rasterizer_decal_vertices_end_update();
	}
}

static void decal_update(long decal_index)
{
	decal_definition const *definition;
	static bool locked_count_warning_issued = false;
	decal_datum *decal = decal_get(decal_index);
	real elapsted_time = (real)(game_time_get() - decal->creation_time) * k_seconds_per_tick;

	match_assert(THIS_FILE, 320, decal->definition_index!=NONE);
	definition = decal_definition_get(decal->definition_index);
	decal->intensity = UNSIGNED_CHAR_MAX;

	if (!TEST_FLAG(decal->flags, _decal_permanent_bit))
	{
		if (decal->lifetime == 0.0f || elapsted_time < decal->lifetime)
		{
			if (decal->lifetime > 0.0f && decal->decay_time > 0.0f && decal->lifetime - elapsted_time < decal->decay_time)
			{
				real f = (decal->lifetime - elapsted_time) / decal->decay_time;

				match_assert(THIS_FILE, 335, f>=0.0f && f<=1.0f);
				decal->intensity = (byte)real_to_long_round(f * UNSIGNED_CHAR_MAX);
			}
		}
		else
		{
			if (TEST_FLAG(decal->flags, _decal_locked_bit))
			{
				SET_FLAG(decal->flags, _decal_locked_bit, false);

				if (--decal_globals->locked_count < 0 && !locked_count_warning_issued)
				{
					error(_error_silent, "### ERROR decals: locked count is invalid (#%d) -- tell Bernie!!", decal_globals->locked_count);
					locked_count_warning_issued = true;
				}
			}

			rasterizer_decal_vertices_delete(decal_index);
		}
	}
}

void decals_delete_permanent_from_cluster(short cluster_index)
{
	match_assert(THIS_FILE, 906, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

	if (global_decal_data->valid)
	{
		short layer;

		match_assert(THIS_FILE, 912, decal_globals);

		for (layer = 0; layer < NUMBER_OF_DECAL_LAYERS; layer++)
		{
			long decal_index;

			if (cluster_index == (short)NONE)
			{
				if (!layer)
				{
					decal_index = decal_globals->first_disconnected_decal_index;
				}
				else
				{
					decal_index = NONE;
				}
			}
			else
			{
				decal_index = decal_get_first_decal_index(cluster_index, layer);
			}

			while (decal_index != NONE)
			{
				decal_datum *decal = decal_get(decal_index);
				long next_decal_index = decal->next_decal_index;

				match_assert(THIS_FILE, 939, decal->cluster_index==cluster_index);

				if (TEST_FLAG(decal->flags, _decal_permanent_bit))
				{
					SET_FLAG(decal->flags, _decal_permanent_bit, false);
					decal_globals->permanent_count--;
					match_assert(THIS_FILE, 946, !TEST_FLAG(decal->flags, _decal_locked_bit));
					rasterizer_decal_vertices_delete(decal_index);
				}

				decal_index = next_decal_index;
			}
		}

		match_assert(THIS_FILE, 955, decal_globals->permanent_count>=0);
	}
}

void decal_delete(long decal_index)
{
	static bool locked_warning_issued = false;
	static bool permanent_warning_issued = false;
	decal_datum *decal = decal_get(decal_index);

	match_assert(THIS_FILE, 966, decal);

	if (TEST_FLAG(decal->flags, _decal_locked_bit) && !locked_warning_issued)
	{
		error(_error_silent, "### ERROR decals: deleting locked decal (#%d) -- tell Bernie!!", decal_index);
		locked_warning_issued = true;
	}

	if (TEST_FLAG(decal->flags, _decal_permanent_bit) && !permanent_warning_issued)
	{
		error(_error_silent, "### ERROR decals: deleting permanent decal (#%d) -- tell Bernie!!", decal_index);
		permanent_warning_issued = true;
	}

	if (decal->next_decal_index != NONE)
	{
		decal_get(decal->next_decal_index)->prev_decal_index = decal->prev_decal_index;
	}

	if (decal->prev_decal_index != NONE)
	{
		decal_get(decal->prev_decal_index)->next_decal_index = decal->next_decal_index;
	}
	else if (decal->cluster_index == NONE)
	{
		match_assert(THIS_FILE, 1006, decal_globals->first_disconnected_decal_index==decal_index);
		decal_globals->first_disconnected_decal_index = decal->next_decal_index;
	}
	else
	{
		match_assert(THIS_FILE, 1011, decal_get_first_decal_index(decal->cluster_index, decal->layer)==decal_index);
		decal_set_first_decal_index(decal->cluster_index, decal->layer, decal->next_decal_index);
	}

	datum_delete(global_decal_data, decal_index);
}

long decal_get_first_decal_index(short cluster_index, short layer)
{
	match_assert(THIS_FILE, 1025, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert(THIS_FILE, 1026, layer>=0 && layer<NUMBER_OF_DECAL_LAYERS);

	return decal_globals->first_decal_indices[layer][cluster_index];
}

void decal_new(long definition_index, real_point3d const *origin, real_vector3d const *velocity, real radius_modifier, bool permanent, short forced_sequence_index, decal_editor_geometry *editor_geometry)
{
	if (decals_enabled)
	{
		collision_result collision;
		unsigned long collision_flags = _collision_test_environment_flags | FLAG(_collision_test_try_to_keep_location_valid_bit);
		unsigned long *local_random_seed_address = get_global_local_random_seed_address();
		unsigned long local_random_seed = 0;

		if (permanent)
		{
			match_assert(THIS_FILE, 1552, local_random_seed_address);
			match_assert(THIS_FILE, 1553, origin);

			local_random_seed = *local_random_seed_address;
			*local_random_seed_address = *(unsigned long *)&origin->x ^ *(unsigned long *)&origin->y ^ *(unsigned long *)&origin->z ^ DECAL_LOCAL_RANDOM_SEED_SALT;
		}

		collision_log_begin_user(THIS_FILE, 1562, _collision_user_decals);

		if (collision_test_vector(collision_flags, origin, velocity, NONE, &collision))
		{
			if (collision.type == _collision_result_media)
			{
			}
			else if (collision.type == _collision_result_structure && !TEST_FLAG(decal_definition_get(definition_index)->flags, _decal_definition_water_effect_bit))
			{
				decal_new_from_collision(definition_index, &collision, velocity, radius_modifier, permanent, forced_sequence_index, editor_geometry);
			}
		}

		collision_log_end_user(THIS_FILE, 1598);

		if (permanent)
		{
			match_assert(THIS_FILE, 1602, local_random_seed_address);
			*local_random_seed_address = local_random_seed;
		}
	}
}

void decal_new_from_media_collision(long decal_definition_index, collision_result const *collision, real_vector3d const *velocity, real radius_modifier, bool permanent, short forced_sequence_index, decal_editor_geometry *editor_geometry)
{
}

void decal_new_from_collision(long decal_definition_index, collision_result const *collision, real_vector3d const *velocity, real radius_modifier, bool permanent, short forced_sequence_index, decal_editor_geometry *editor_geometry)
{
	short surface_queue_read_index;
	short surface_queue_write_index;
	short deviant_surface_count;
	bitmap_group const *bitmap_group;
	real radius;
	real_rectangle2d sprite_bounds;
	short sequence_index;
	bitmap_group_sprite const *sprite;
	short sprite_index;
	long deviant_surface_list[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
	real_matrix4x3 basis;
	long surface_queue[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
	decal_projection projection;
	real_rectangle3d up_extent;
	bitmap_group_sequence const *sequence;
	decal_definition *definition;
	real_rectangle2d extent;
	collision_bsp const *collision_bsp = global_collision_bsp_get();
	short bitmap_index;
	bool geometry_inherited = false;

	match_assert(THIS_FILE, 2045, collision);
	match_assert(THIS_FILE, 2046, velocity);
	match_assert(THIS_FILE, 2047, decals_enabled);
#ifndef TAG_BUILD
	match_assert(THIS_FILE, 2049, !editor_geometry);
#endif

	while (decal_definition_index != NONE)
	{
		surface_queue_read_index = 0;
		surface_queue_write_index = 0;
		deviant_surface_count = 0;
		definition = decal_definition_get(decal_definition_index);
		bitmap_group = bitmap_group_get(definition->shader.decal.map.index);

		if (!geometry_inherited)
		{
			real cosine_angle;
			real sine_angle;
			real_vector3d left_vector;
			real_vector3d up_vector;

			if (TEST_FLAG(definition->flags, _decal_definition_no_random_rotation_bit) && dot_product3d(&collision->plane.n, velocity) < -_real_epsilon)
			{
				cosine_angle = -1.0f;
				sine_angle = 0.0f;

				if (TEST_FLAG(definition->flags, _decal_definition_SAPIEN_ONLY_snap_to_axis_bit))
				{
					real_vector3d forward_vector;
					short axis = projection_from_vector3d(velocity);
					real sign = projection_sign_from_vector3d(velocity, axis) ? 1.0f : -1.0f;

					switch (axis)
					{
					case _x:
						set_real_vector3d(&forward_vector, sign, 0.0f, 0.0f);
						break;
					case _y:
						set_real_vector3d(&forward_vector, 0.0f, sign, 0.0f);
						break;
					case _z:
						set_real_vector3d(&forward_vector, 0.0f, 0.0f, sign);
						break;
					default:
						match_vassert(THIS_FILE, 2132, false, "### ERROR unsupported projection dimension");
						break;
					}

					if (dot_product3d(&collision->plane.n, velocity) > 0.0f)
					{
						add_vectors3d(&forward_vector, &collision->plane.n, &forward_vector);
					}
					else
					{
						subtract_vectors3d(&forward_vector, &collision->plane.n, &forward_vector);
					}

					normalize3d(&forward_vector);
					cross_product3d(&collision->plane.n, &forward_vector, &left_vector);
					cross_product3d(&collision->plane.n, &left_vector, &up_vector);

					if (magnitude_squared3d(&left_vector) < _real_epsilon || magnitude_squared3d(&up_vector) < _real_epsilon)
					{
						short axis;
						real sign;

						point_from_line3d((real_point3d const *)velocity, &collision->plane.n, (-dot_product3d(velocity, &collision->plane.n)), (real_point3d *)&forward_vector);
						axis = projection_from_vector3d(&forward_vector);
						sign = projection_sign_from_vector3d(&forward_vector, axis) ? 1.0f : -1.0f;

						switch (axis)
						{
						case _x:
							set_real_vector3d(&forward_vector, sign, 0.0f, 0.0f);
							break;
						case _y:
							set_real_vector3d(&forward_vector, 0.0f, sign, 0.0f);
							break;
						case _z:
							set_real_vector3d(&forward_vector, 0.0f, 0.0f, sign);
							break;
						default:
							match_vassert(THIS_FILE, 2164, false, "### ERROR unsupported projection dimension");
							break;
						}

						if (dot_product3d(&collision->plane.n, &forward_vector) > 0.0f)
						{
							add_vectors3d(&forward_vector, &collision->plane.n, &forward_vector);
						}
						else
						{
							subtract_vectors3d(&forward_vector, &collision->plane.n, &forward_vector);
						}

						normalize3d(&forward_vector);
						cross_product3d(&collision->plane.n, &forward_vector, &left_vector);
						cross_product3d(&collision->plane.n, &left_vector, &up_vector);
					}
				}
				else
				{
					cross_product3d(&collision->plane.n, velocity, &left_vector);
					cross_product3d(&collision->plane.n, &left_vector, &up_vector);
				}
			}
			else
			{
				real angle = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 2192, 0.0f, 2.0f * _pi);

				cosine_angle = cosine(angle);
				sine_angle = sine(angle);
				perpendicular3d(&collision->plane.n, &left_vector);
				cross_product3d(&collision->plane.n, &left_vector, &up_vector);
			}

			normalize3d(&left_vector);
			normalize3d(&up_vector);
			basis.position = collision->point;
			basis.up = collision->plane.n;
			basis.forward.i = up_vector.i * cosine_angle - left_vector.i * sine_angle;
			basis.forward.j = up_vector.j * cosine_angle - left_vector.j * sine_angle;
			basis.forward.k = up_vector.k * cosine_angle - left_vector.k * sine_angle;
			basis.left.i = up_vector.i * sine_angle + left_vector.i * cosine_angle;
			basis.left.j = up_vector.j * sine_angle + left_vector.j * cosine_angle;
			basis.left.k = up_vector.k * sine_angle + left_vector.k * cosine_angle;

			if (forced_sequence_index != NONE)
			{
				sequence_index = forced_sequence_index;
			}
#ifdef TAG_BUILD
			else if (TEST_FLAG(definition->flags, _decal_definition_SAPIEN_ONLY_incremental_counter_bit))
			{
				sequence_index = definition->runtime_incremental_counter++;
				definition->runtime_incremental_counter %= bitmap_group->sequences.count;
			}
#endif
			else
			{
				sequence_index = _random_range(get_global_local_random_seed_address(), THIS_FILE, 2230, 0, (short)bitmap_group->sequences.count);

				if (sequence_index >= bitmap_group->sequences.count)
				{
					error(_error_silent, "### DECALS: Bernie doesn't understand how local_random_range() works, don't tell Jason!!");
					sequence_index = bitmap_group->sequences.count - 1;
				}
			}

			sprite_index = 0;

			if (radius_modifier == 0.0f)
			{
				radius_modifier = 1.0f;
			}

			radius = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 2245, definition->radius_lower_bounds, definition->radius_upper_bounds) * radius_modifier;
		}

		if (bitmap_group->type == _bitmap_group_type_sprites)
		{
			sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, sequence_index, bitmap_group_sequence);
			sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, sprite_index, bitmap_group_sprite);

			bitmap_index = sprite->bitmap_index;
			decal_sprite_get_bounds(definition, sequence_index, 0, radius, &sprite_bounds, &extent);
		}
		else
		{
			real aspect_ratio = 1.0f;

			sequence = NULL;
			sprite = NULL;
			bitmap_index = 0;

			if (TEST_FLAG(definition->flags, _decal_definition_preserve_aspect_bit))
			{
				bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);

				aspect_ratio = (real)bitmap->height / (real)bitmap->width;
			}

			extent.x0 = -radius;
			extent.y0 = -radius * aspect_ratio;
			extent.x1 = radius;
			extent.y1 = radius * aspect_ratio;
			sprite_bounds.x0 = sprite_bounds.y0 = 0.0f;
			sprite_bounds.x1 = sprite_bounds.y1 = 1.0f;
		}

		if (!permanent && !texture_cache_bitmap_precache(TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data), 0.0f))
		{
			break;
		}

		decal_projection_create(&basis, &extent, &projection);
#ifdef TAG_BUILD
		if (editor_geometry)
		{
			short vertex_index;

			for (vertex_index = 0; vertex_index < k_vertices_per_quad_count; vertex_index++)
			{
				real_vector2d vector;
				real u;
				real v;
				real_point3d position;

				vector_from_points2d(&projection.decal_points2d[0], &projection.decal_points2d[vertex_index], &vector);
				u = cross_product2d(&vector, &projection.texture_v_axis) * projection.texture_scale;
				v = -projection.texture_scale * cross_product2d(&vector, &projection.texture_u_axis);
				u = PIN((sprite_bounds.x1 - sprite_bounds.x0) * u + sprite_bounds.x0, 0.0f, 1.0f);
				v = PIN((sprite_bounds.y1 - sprite_bounds.y0) * v + sprite_bounds.y0, 0.0f, 1.0f);
				editor_geometry->texcoords[vertex_index].x = u;
				editor_geometry->texcoords[vertex_index].y = v;
				project_point2d(&projection.decal_points2d[vertex_index], &collision->plane, projection.axis, projection.sign, &position);
				point_from_line3d(&position, &collision->plane.n, rasterizer_debug_options.zoffset, &editor_geometry->positions[vertex_index]);
			}

			editor_geometry->sequence = sequence;
			editor_geometry->sprite = sprite;
			editor_geometry->bitmap_index = bitmap_index;
			break;
		}
#endif
		up_extent.x0 = up_extent.x1 = basis.up.i;
		up_extent.y0 = up_extent.y1 = basis.up.j;
		up_extent.z0 = up_extent.z1 = basis.up.k;
		decal_geometry.decal_surface_count = 0;
		decal_geometry.decal_vertex_count = 0;
		surface_queue[surface_queue_write_index++] = collision->surface_index;

		while (surface_queue_read_index < surface_queue_write_index)
		{
			long surface_index;

			match_assert(THIS_FILE, 2365, surface_queue_read_index<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
			match_assert(THIS_FILE, 2366, surface_queue_write_index<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);

			surface_index = surface_queue[surface_queue_read_index++];
			decal_clip_to_surface(&projection, &decal_geometry, surface_index, true, radius, definition->type, surface_queue, &surface_queue_write_index, deviant_surface_list, &deviant_surface_count);
		}

		if (decal_wrap_parameters[definition->type].wrap)
		{
			short remaining_deviant_surface_count = deviant_surface_count;

			while (remaining_deviant_surface_count > 0)
			{
				short deviant_surface_bunch_size = 0;
				long deviant_surface_bunch[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
				short deviant_surface_index;

				for (deviant_surface_index = 0; !deviant_surface_bunch_size && deviant_surface_index < deviant_surface_count; deviant_surface_index++)
				{
					long surface_index = deviant_surface_list[deviant_surface_index];

					if (surface_index != NONE)
					{
						real_plane3d surface_plane1;
						small_collision_surface const *surface1 = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, surface_index, small_collision_surface);
						short other_deviant_surface_index;

						small_bsp3d_get_plane_from_designator(&collision_bsp->bsp3d, surface1->plane_designator, &surface_plane1);
						match_assert(THIS_FILE, 2411, deviant_surface_bunch_size<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
						deviant_surface_bunch[deviant_surface_bunch_size++] = surface_index;
						deviant_surface_list[deviant_surface_index] = NONE;

						for (other_deviant_surface_index = deviant_surface_index + 1; other_deviant_surface_index < deviant_surface_count; other_deviant_surface_index++)
						{
							long other_surface_index = deviant_surface_list[other_deviant_surface_index];

							if (other_surface_index != NONE)
							{
								real_plane3d surface_plane2;
								small_collision_surface const *surface2 = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, other_surface_index, small_collision_surface);
								real surface_angle;

								small_bsp3d_get_plane_from_designator(&collision_bsp->bsp3d, surface2->plane_designator, &surface_plane2);
								surface_angle = angle_between_normals3d(&surface_plane1.n, &surface_plane2.n);

								if (surface_angle <= (_pi / 180.0f) * decal_wrap_parameters[definition->type].minimum_wrap_angle)
								{
									match_assert(THIS_FILE, 2434, deviant_surface_bunch_size<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
									deviant_surface_bunch[deviant_surface_bunch_size++] = other_surface_index;
									deviant_surface_list[other_deviant_surface_index] = NONE;
								}
							}
						}

						{
							real_point3d closest_vertex1;
							real_point3d closest_vertex2;
							real closest_distance1;
							real closest_distance2;
							real_plane3d closest_plane;
							long closest_surface_index = NONE;
							decal_projection wrap_projection;
							short bunch_index;

							for (bunch_index = 0; bunch_index < deviant_surface_bunch_size; bunch_index++)
							{
								long surface_index = deviant_surface_bunch[bunch_index];
								small_collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, surface_index, small_collision_surface);
								long edge_index = surface->first_edge_index;

								do
								{
									real distance1;
									real distance2;
									small_collision_vertex const *endpoint1;
									small_collision_vertex const *endpoint2;
									bool forward;
									small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&collision_bsp->edges, edge_index, small_collision_edge);

									forward = edge->surface_indices[1] == surface_index;
									endpoint1 = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[!forward], small_collision_vertex);
									endpoint2 = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[forward], small_collision_vertex);
									distance1 = fabs(plane3d_distance_to_point(&projection.plane, &endpoint1->point));
									distance2 = fabs(plane3d_distance_to_point(&projection.plane, &endpoint2->point));

									if (distance1 > distance2)
									{
										real temporary = distance1;

										distance1 = distance2;
										distance2 = temporary;
									}

									if (closest_surface_index == NONE || distance1 <= closest_distance1 && distance2 <= closest_distance2)
									{
										small_bsp3d_get_plane_from_designator(&collision_bsp->bsp3d, surface->plane_designator, &closest_plane);
										closest_distance1 = distance1;
										closest_distance2 = distance2;
										closest_vertex1 = endpoint1->point;
										closest_vertex2 = endpoint2->point;
										closest_surface_index = surface_index;
									}

									edge_index = edge->edge_indices[forward];
								}
								while (edge_index != surface->first_edge_index);
							}

							match_assert(THIS_FILE, 2505, closest_surface_index!=NONE);

							{
								real_vector3d axis;

								vector_from_points3d(&closest_vertex1, &closest_vertex2, &axis);

								if (normalize3d(&axis) > 0.0f)
								{
									real_matrix4x3 wrap_basis;
									real_matrix4x3 rotation_matrix;
									real angle;
									real sign = triple_product3d(&closest_plane.n, &projection.plane.n, &axis) < 0.0f ? 1.0f : -1.0f;

									angle = angle_between_normals3d(&closest_plane.n, &projection.plane.n) * sign;
									matrix4x3_rotation_from_axis_and_angle(&rotation_matrix, &axis, sine(angle), cosine(angle));
									wrap_basis.position.x = basis.position.x - closest_vertex1.x;
									wrap_basis.position.y = basis.position.y - closest_vertex1.y;
									wrap_basis.position.z = basis.position.z - closest_vertex1.z;
									matrix4x3_transform_point(&rotation_matrix, &wrap_basis.position, &wrap_basis.position);
									matrix4x3_transform_normal(&rotation_matrix, &basis.forward, &wrap_basis.forward);
									matrix4x3_transform_normal(&rotation_matrix, &basis.left, &wrap_basis.left);
									matrix4x3_transform_normal(&rotation_matrix, &basis.up, &wrap_basis.up);
									wrap_basis.position.x += closest_vertex1.x;
									wrap_basis.position.y += closest_vertex1.y;
									wrap_basis.position.z += closest_vertex1.z;
									wrap_basis.scale = 1.0f;
									decal_projection_create(&wrap_basis, &extent, &wrap_projection);
									up_extent.x0 = MIN(wrap_basis.up.i, up_extent.x0);
									up_extent.x1 = MAX(wrap_basis.up.i, up_extent.x1);
									up_extent.y0 = MIN(wrap_basis.up.j, up_extent.y0);
									up_extent.y1 = MAX(wrap_basis.up.j, up_extent.y1);
									up_extent.z0 = MIN(wrap_basis.up.k, up_extent.z0);
									up_extent.z1 = MAX(wrap_basis.up.k, up_extent.z1);
								}
								else
								{
									error(_error_silent, "### ERROR decals: failed to wrap decal around edge -- tell Bernie!!");
									wrap_projection = projection;
								}
							}

							for (bunch_index = 0; bunch_index < deviant_surface_bunch_size; bunch_index++)
							{
								long surface_index = deviant_surface_bunch[bunch_index];

								decal_clip_to_surface(&wrap_projection, &decal_geometry, surface_index, false, radius, definition->type, NULL, NULL, NULL, NULL);
							}

							remaining_deviant_surface_count -= deviant_surface_bunch_size;
						}
					}
				}
			}
		}

		if (decal_geometry.decal_surface_count > 0 && decal_geometry.decal_vertex_count > 0)
		{
			short decal_surface_index;
			long cache_size;
			long cache_index;
			real_vector3d decal_offset = { 0.0f, 0.0f, 0.0f };
			short decal_quad_count = 0;

			if (up_extent.x1 - up_extent.x0 <= DECAL_WRAP_BOUNDS_TOLERANCE &&
				up_extent.y1 - up_extent.y0 <= DECAL_WRAP_BOUNDS_TOLERANCE &&
				up_extent.z1 - up_extent.z0 <= DECAL_WRAP_BOUNDS_TOLERANCE)
			{
				set_real_vector3d(&decal_offset, up_extent.x1 + up_extent.x0, up_extent.y1 + up_extent.y0, up_extent.z1 + up_extent.z0);
				normalize3d(&decal_offset);
				scale_vector3d(&decal_offset, rasterizer_debug_options.zoffset, &decal_offset);
			}

			for (decal_surface_index = 0; decal_surface_index < decal_geometry.decal_surface_count; decal_surface_index++)
			{
				match_assert(THIS_FILE, 2662, decal_geometry.decal_surface_vertex_counts[decal_surface_index]>=k_vertices_per_triangle_count);
				decal_quad_count += (decal_geometry.decal_surface_vertex_counts[decal_surface_index] - 1) / 2;
			}

			cache_size = decal_quad_count * sizeof(decal_vertex) * k_vertices_per_quad_count;
			cache_index = rasterizer_decal_vertices_new(cache_size);

			if (cache_index != NONE)
			{
				long decal_index = decal_insert(cache_index, collision->location.cluster_index, definition->layer, NONE, permanent);

				if (decal_index != NONE)
				{
					decal_datum *decal = decal_get(decal_index);
					decal_vertex *decal_vertices = (decal_vertex *)rasterizer_decal_vertices_lock(cache_index, cache_size);

					if (decal_vertices)
					{
						decal_vertex decal_vertex_temp_cache[MAXIMUM_TOTAL_VERTICES_PER_DECAL];
						short vertex_index;
						short quad_index;

						for (vertex_index = 0; vertex_index < decal_geometry.decal_vertex_count; vertex_index++)
						{
							decal_vertex_internal const *vertex = &decal_geometry.decal_vertices[vertex_index];
							real_point2d texcoord;
							short u;
							short v;

							texcoord.x = PIN((sprite_bounds.x1 - sprite_bounds.x0) * vertex->texcoord.x + sprite_bounds.x0, 0.0f, 1.0f);
							texcoord.y = PIN((sprite_bounds.y1 - sprite_bounds.y0) * vertex->texcoord.y + sprite_bounds.y0, 0.0f, 1.0f);
							u = (short)real_to_long_floor(PIN(texcoord.x * DECAL_TEXCOORD_SCALE, 0.0f, DECAL_TEXCOORD_MAXIMUM) + 0.5f);
							v = (short)real_to_long_floor(PIN(texcoord.y * DECAL_TEXCOORD_SCALE, 0.0f, DECAL_TEXCOORD_MAXIMUM) + 0.5f);
							match_assert(THIS_FILE, 2708, (u&0x8000)==0 && (v&0x8000)==0);
							decal_vertex_temp_cache[vertex_index].texcoord_u = u;
							decal_vertex_temp_cache[vertex_index].texcoord_v = v;
							decal_vertex_temp_cache[vertex_index].position.x = vertex->position.x + decal_offset.i;
							decal_vertex_temp_cache[vertex_index].position.y = vertex->position.y + decal_offset.j;
							decal_vertex_temp_cache[vertex_index].position.z = vertex->position.z + decal_offset.k;
						}

						{
							decal->position = collision->point;
							decal->creation_time = game_time_get();
							decal->sequence_index = (char)sequence_index;
							decal->sprite_index = 0;
							decal->bitmap_index = (char)bitmap_index;
							decal->lifetime = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 2727, definition->lifetime_lower_bounds, definition->lifetime_upper_bounds);
							decal->decay_time = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 2728, definition->decay_time_lower_bounds, definition->decay_time_upper_bounds);
							decal->quad_count = decal_quad_count;
							decal->definition_index = decal_definition_index;
							{
								real intensity;
								real_rgb_color decal_color;

								intensity = _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 2736, definition->intensity_lower_bounds, definition->intensity_upper_bounds);
								rgb_colors_interpolate(&decal_color, (definition->flags >> 1) & 3, &definition->color_lower_bounds, &definition->color_upper_bounds, _real_random_range(get_global_local_random_seed_address(), THIS_FILE, 2744, 0.0f, 1.0f));
								decal->color = real_a_rgb_color_to_pixel32(intensity, &decal_color);
							}
							decal->intensity = UNSIGNED_CHAR_MAX;

							for (decal_surface_index = vertex_index = quad_index = 0; decal_surface_index < decal_geometry.decal_surface_count; decal_surface_index++)
							{
								short decal_surface_vertex_index;
								short decal_surface_vertex_count = decal_geometry.decal_surface_vertex_counts[decal_surface_index];
								match_assert(THIS_FILE, 2756, decal_surface_vertex_count>=k_vertices_per_triangle_count);

								for (decal_surface_vertex_index = 1; decal_surface_vertex_index + 1 < decal_surface_vertex_count; decal_surface_vertex_index += 2)
								{
									match_assert(THIS_FILE, 2760, decal_surface_vertex_index+1<decal_surface_vertex_count);
									decal_vertices[0] = decal_vertex_temp_cache[vertex_index];
									decal_vertices[1] = decal_vertex_temp_cache[vertex_index + decal_surface_vertex_index];
									decal_vertices[2] = decal_vertex_temp_cache[vertex_index + decal_surface_vertex_index + 1];
									decal_vertices[3] = decal_vertex_temp_cache[decal_surface_vertex_index + 2 >= decal_surface_vertex_count ? vertex_index : vertex_index + decal_surface_vertex_index + 2];
									decal_vertices += k_vertices_per_quad_count;
									quad_index++;
								}

								vertex_index += decal_surface_vertex_count;
							}

							match_assert(THIS_FILE, 2776, quad_index==decal_quad_count);
							rasterizer_decal_vertices_unlock();
							geometry_inherited = TEST_FLAG(definition->flags, _decal_definition_geometry_inherited_by_next_decal_in_chain_bit);
							decal_definition_index = definition->next_decal_in_chain.index;
						}
					}
					else
					{
						rasterizer_decal_vertices_delete(cache_index);
						decal_definition_index = NONE;

						if (debug_decals)
						{
							error(_error_silent, "### WTF decals: failed to lock vertices");
						}
					}
				}
				else
				{
					rasterizer_decal_vertices_delete(cache_index);
					decal_definition_index = NONE;

					if (debug_decals)
					{
						error(_error_silent, "### WTF decals: failed to insert decal (locked=%d, permanent=%d)", decal_globals->locked_count, decal_globals->permanent_count);
					}
				}
			}
			else
			{
				decal_definition_index = NONE;

				if (debug_decals)
				{
					error(_error_silent, "### WTF decals: failed to allocate vertices (locked=%d, permanent=%d)", decal_globals->locked_count, decal_globals->permanent_count);
				}
			}
		}
		else
		{
			decal_definition_index = NONE;
		}
	}
}

static void decal_sprite_get_bounds(decal_definition const *definition, short sequence_index, short sprite_index, real radius, real_rectangle2d *sprite_bounds, real_rectangle2d *extent)
{
	bitmap_group const *bitmap_group;
	bitmap_group_sequence const *sequence;
	bitmap_group_sprite const *sprite;
	bitmap_data const *bitmap;
	real aspect_ratio = 1.0f;

	match_assert(THIS_FILE, 276, definition);
	match_assert(THIS_FILE, 277, sprite_bounds);
	match_assert(THIS_FILE, 278, extent);

	bitmap_group = bitmap_group_get(definition->shader.decal.map.index);
	sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, sequence_index, bitmap_group_sequence);
	sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, sprite_index, bitmap_group_sprite);
	bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, sprite->bitmap_index, bitmap_data);
	*sprite_bounds = sprite->bounds;

	if (TEST_FLAG(definition->flags, _decal_definition_preserve_aspect_bit))
	{
		aspect_ratio = (sprite->bounds.x1 - sprite->bounds.x0) / (sprite->bounds.y1 - sprite->bounds.y0);
		aspect_ratio *= (real)bitmap->height / (real)bitmap->width;
	}

	{
		real scale = radius / definition->runtime_maximum_sprite_extent;
		real x_scale = (real)bitmap->width * scale;
		real height_scale = (real)bitmap->height * scale * aspect_ratio;

		extent->x0 = (-sprite->registration_point.x) * x_scale;
		extent->x1 = (-sprite->registration_point.x + sprite->bounds.x1 - sprite->bounds.x0) * x_scale;
		extent->y0 = (-sprite->registration_point.y) * height_scale;
		extent->y1 = (-sprite->registration_point.y + sprite->bounds.y1 - sprite->bounds.y0) * height_scale;
	}
}

static long decal_insert(long cache_index, short cluster_index, short layer, long next_decal_index, bool permanent)
{
	static bool locked_count_warning_issued = false;
	long decal_index = datum_new_at_index(global_decal_data, cache_index);

	match_assert(THIS_FILE, 492, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert(THIS_FILE, 493, layer>=0 && layer<NUMBER_OF_DECAL_LAYERS);

	if (decal_index != NONE)
	{
		decal_datum *decal = decal_get(decal_index);

		if (permanent)
		{
			decal->flags = FLAG(_decal_permanent_bit);
			decal_globals->permanent_count++;
		}
		else if (_random(get_global_local_random_seed_address(), THIS_FILE, 505) * 100 < DECAL_LOCK_PROBABILITY * UNSIGNED_SHORT_MAX)
		{
			decal->flags = FLAG(_decal_locked_bit);

			if (++decal_globals->locked_count > DECAL_LOCK_UPPER_LIMIT)
			{
				c_data_iterator<decal_datum> iterator;
				short loop_count = 0;

				iterator.begin(global_decal_data);

				while (decal_globals->locked_count > DECAL_LOCK_LOWER_LIMIT)
				{
					if (iterator.next())
					{
						decal_datum *unlock_decal = iterator.get_datum();

						if (TEST_FLAG(unlock_decal->flags, _decal_locked_bit) &&
							(_random(get_global_local_random_seed_address(), THIS_FILE, 525) * 100 < DECAL_UNLOCK_PROBABILITY * UNSIGNED_SHORT_MAX || unlock_decal->cluster_index == NONE))
						{
							SET_FLAG(unlock_decal->flags, _decal_locked_bit, false);
							decal_globals->locked_count--;
						}
					}
					else
					{
						iterator.begin(global_decal_data);

						if (++loop_count >= MAXIMUM_DECAL_UNLOCK_PASSES)
						{
							error(_error_silent, "### ERROR decals: failed to unlock decals during insert -- tell Bernie!!");
							return NONE;
						}
					}
				}

				if (decal_globals->locked_count < 0 && !locked_count_warning_issued)
				{
					error(_error_silent, "### ERROR decals: locked count is invalid (#%d) -- tell Bernie!!", decal_globals->locked_count);
					locked_count_warning_issued = true;
				}
			}
		}
		else
		{
			decal->flags = 0;
		}

		if (next_decal_index != NONE)
		{
			decal_datum *next = decal_get(next_decal_index);

			match_assert(THIS_FILE, 569, next->cluster_index==cluster_index);

			if (next->prev_decal_index != NONE)
			{
				decal_get(next->prev_decal_index)->next_decal_index = decal_index;
			}
			else
			{
				decal_set_first_decal_index(cluster_index, layer, decal_index);
			}

			next->prev_decal_index = decal_index;
			decal->prev_decal_index = next->prev_decal_index;
			decal->next_decal_index = next_decal_index;
			decal->cluster_index = cluster_index;
			decal->layer = layer;
		}
		else
		{
			decal_reinsert(decal_index, cluster_index, layer);
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to insert decal");
	}

	return decal_index;
}

static void decal_projection_create(real_matrix4x3 const *basis, real_rectangle2d const *extent, decal_projection *projection)
{
	real_point3d decal_point;

	match_assert(THIS_FILE, 1059, basis);
	match_assert(THIS_FILE, 1060, projection);

	projection->basis = *basis;
	projection->extent = *extent;
	plane3d_from_point_and_normal(&projection->plane, &basis->position, &basis->up);
	projection->axis = projection_from_vector3d(&projection->plane.n);
	projection->sign = projection_sign_from_vector3d(&projection->plane.n, projection->axis);

	decal_point.x = extent->x0 * basis->forward.i + basis->position.x + extent->y0 * basis->left.i;
	decal_point.y = extent->x0 * basis->forward.j + basis->position.y + extent->y0 * basis->left.j;
	decal_point.z = extent->x0 * basis->forward.k + basis->position.z + extent->y0 * basis->left.k;
	project_point3d(&decal_point, projection->axis, projection->sign, &projection->decal_points2d[0]);

	decal_point.x = extent->x1 * basis->forward.i + basis->position.x + extent->y0 * basis->left.i;
	decal_point.y = extent->x1 * basis->forward.j + basis->position.y + extent->y0 * basis->left.j;
	decal_point.z = extent->x1 * basis->forward.k + basis->position.z + extent->y0 * basis->left.k;
	project_point3d(&decal_point, projection->axis, projection->sign, &projection->decal_points2d[1]);

	decal_point.x = extent->x1 * basis->forward.i + basis->position.x + extent->y1 * basis->left.i;
	decal_point.y = extent->x1 * basis->forward.j + basis->position.y + extent->y1 * basis->left.j;
	decal_point.z = extent->x1 * basis->forward.k + basis->position.z + extent->y1 * basis->left.k;
	project_point3d(&decal_point, projection->axis, projection->sign, &projection->decal_points2d[2]);

	decal_point.x = extent->x0 * basis->forward.i + basis->position.x + extent->y1 * basis->left.i;
	decal_point.y = extent->x0 * basis->forward.j + basis->position.y + extent->y1 * basis->left.j;
	decal_point.z = extent->x0 * basis->forward.k + basis->position.z + extent->y1 * basis->left.k;
	project_point3d(&decal_point, projection->axis, projection->sign, &projection->decal_points2d[3]);

	vector_from_points2d(&projection->decal_points2d[0], &projection->decal_points2d[1], &projection->texture_u_axis);
	vector_from_points2d(&projection->decal_points2d[0], &projection->decal_points2d[3], &projection->texture_v_axis);
	projection->texture_scale = 1.0f / cross_product2d(&projection->texture_u_axis, &projection->texture_v_axis);
}

static void decal_clip_to_surface(decal_projection const *projection, struct decal_geometry *geometry, long surface_index, bool update_queue, real radius, short type, long *surface_queue, short *surface_queue_write_index, long *deviant_surface_list, short *deviant_surface_count)
{
	match_assert(THIS_FILE, 1166, type>=0 && type<NUMBER_OF_DECAL_TYPES);

	if (surface_index != NONE)
	{
		real_plane3d surface_plane;
		real surface_angle;
		short working_surface_queue_write_index;
		short working_deviant_surface_count;
		collision_bsp const *collision_bsp = global_collision_bsp_get();
		small_collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, surface_index, small_collision_surface);

		match_assert(THIS_FILE, 1179, projection);
		match_assert(THIS_FILE, 1180, geometry);

		if (update_queue)
		{
			match_assert(THIS_FILE, 1184, surface_queue);
			match_assert(THIS_FILE, 1185, surface_queue_write_index && *surface_queue_write_index>=0 && *surface_queue_write_index<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
			match_assert(THIS_FILE, 1186, deviant_surface_list);
			match_assert(THIS_FILE, 1187, deviant_surface_count && *deviant_surface_count>=0 && *deviant_surface_count<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);

			working_surface_queue_write_index = *surface_queue_write_index;
			working_deviant_surface_count = *deviant_surface_count;
		}

		small_bsp3d_get_plane_from_designator(&collision_bsp->bsp3d, surface->plane_designator, &surface_plane);
		surface_angle = angle_between_normals3d(&surface_plane.n, &projection->plane.n);

		if (!update_queue || (_pi / 180.0f) * decal_wrap_parameters[type].minimum_wrap_angle >= surface_angle)
		{
			real_point2d surface_point2d_previous;
			static real_point2d decal_points2d_temp[2][MAXIMUM_POINTS_PER_DECAL_SURFACE];
			real_point2d *output_points;
			real_point2d current_surface_point2d;
			long edge_index = surface->first_edge_index;
			short edge_count = 0;
			real_point2d const *decal_points2d_in = projection->decal_points2d;
			short input_point_count = k_vertices_per_quad_count;
			unsigned long clip_flags = 0;

			do
			{
				real_plane2d surface_edge_plane;
				small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&collision_bsp->edges, edge_index, small_collision_edge);
				bool forward = edge->surface_indices[1] == surface_index;
				small_collision_vertex const *endpoint1 = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[!forward], small_collision_vertex);

				output_points = decal_points2d_temp[edge_count & 1];

				if (!edge_count)
				{
					small_collision_vertex const *previous_vertex = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[forward], small_collision_vertex);

					project_point3d(&previous_vertex->point, projection->axis, projection->sign, &surface_point2d_previous);
				}

				project_point3d(&endpoint1->point, projection->axis, projection->sign, &current_surface_point2d);

				if (plane2d_from_points(&surface_edge_plane, &current_surface_point2d, &surface_point2d_previous))
				{
					bool clipped;

					input_point_count = convex_polygon2d_clip_to_plane(
						input_point_count,
						decal_points2d_in,
						&surface_edge_plane,
						MAXIMUM_POINTS_PER_DECAL_SURFACE,
						output_points,
						&clip_flags,
						&clipped,
						0.0f);

					if (update_queue && clipped && working_surface_queue_write_index < MAXIMUM_DECAL_SURFACE_QUEUE_SIZE)
					{
						real_vector3d surface_edge_vector;
						small_collision_vertex const *endpoint2 = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[forward], small_collision_vertex);

						vector_from_points3d(&endpoint1->point, &endpoint2->point, &surface_edge_vector);
						bool intersects = fast_vector_intersects_sphere(&endpoint1->point, &surface_edge_vector, &projection->basis.position, radius * decal_wrap_parameters[type].radius_exclusion_multiplier);

						if (intersects)
						{
							long adjacent_surface_index = edge->surface_indices[!forward];

							for (short queue_index = 0; adjacent_surface_index != NONE && queue_index < working_surface_queue_write_index; queue_index++)
							{
								if (surface_queue[queue_index] == adjacent_surface_index)
								{
									adjacent_surface_index = NONE;
								}
							}

							if (adjacent_surface_index != NONE)
							{
								match_assert(THIS_FILE, 1314, working_surface_queue_write_index<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
								surface_queue[working_surface_queue_write_index++] = adjacent_surface_index;
							}
						}
					}
				}
				else
				{
					input_point_count = 0;
				}

				decal_points2d_in = output_points;
				edge_index = edge->edge_indices[forward];
				edge_count++;
				surface_point2d_previous = current_surface_point2d;
			}
			while (edge_index != surface->first_edge_index && input_point_count > 0);

			if (input_point_count >= k_vertices_per_triangle_count &&
				input_point_count <= MAXIMUM_TOTAL_VERTICES_PER_DECAL - geometry->decal_vertex_count &&
				!TEST_FLAG(surface->flags, _collision_surface_two_sided_bit) &&
				!TEST_FLAG(surface->flags, _collision_surface_invisible_bit) &&
				!TEST_FLAG(surface->flags, _collision_surface_breakable_bit))
			{
				short point_index;

				match_assert(THIS_FILE, 1384, geometry->decal_surface_count<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
				geometry->decal_surface_indices[geometry->decal_surface_count] = surface_index;
				geometry->decal_surface_vertex_counts[geometry->decal_surface_count++] = input_point_count;

				for (point_index = 0; point_index < input_point_count; point_index++)
				{
					real_vector2d vector;
					real u;
					real v;

					vector_from_points2d(&projection->decal_points2d[0], &decal_points2d_in[point_index], &vector);
					u = cross_product2d(&vector, &projection->texture_v_axis) * projection->texture_scale;
					v = -projection->texture_scale * cross_product2d(&vector, &projection->texture_u_axis);
					geometry->decal_vertices[geometry->decal_vertex_count].texcoord.x = u;
					geometry->decal_vertices[geometry->decal_vertex_count].texcoord.y = v;
					geometry->decal_vertices[geometry->decal_vertex_count].clipped = TEST_FLAG(clip_flags, point_index);
					project_point2d(
						&decal_points2d_in[point_index],
						&surface_plane,
						projection->axis,
						projection->sign,
						&geometry->decal_vertices[geometry->decal_vertex_count].position);

					if (!TEST_FLAG(clip_flags, point_index))
					{
						point_from_line3d(
							&geometry->decal_vertices[geometry->decal_vertex_count].position,
							&surface_plane.n,
							rasterizer_debug_options.zoffset,
							&geometry->decal_vertices[geometry->decal_vertex_count].position);
					}

					geometry->decal_vertex_count++;
				}
			}
		}
		else if (update_queue)
		{
			long edge_index = surface->first_edge_index;
			short edge_count = 0;

			do
			{
				small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&collision_bsp->edges, edge_index, small_collision_edge);
				bool forward = edge->surface_indices[1] == surface_index;
				small_collision_vertex const *endpoint1 = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[!forward], small_collision_vertex);

				if (working_surface_queue_write_index < MAXIMUM_DECAL_SURFACE_QUEUE_SIZE)
				{
					real_vector3d surface_edge_vector;
					small_collision_vertex const *endpoint2 = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[forward], small_collision_vertex);

					vector_from_points3d(&endpoint1->point, &endpoint2->point, &surface_edge_vector);
					bool intersects = fast_vector_intersects_sphere(&endpoint1->point, &surface_edge_vector, &projection->basis.position, radius * decal_wrap_parameters[type].radius_exclusion_multiplier);

					if (intersects)
					{
						long adjacent_surface_index = edge->surface_indices[!forward];

						for (short queue_index = 0; adjacent_surface_index != NONE && queue_index < working_surface_queue_write_index; queue_index++)
						{
							if (surface_queue[queue_index] == adjacent_surface_index)
							{
								adjacent_surface_index = NONE;
							}
						}

						if (adjacent_surface_index != NONE)
						{
							match_assert(THIS_FILE, 1480, working_surface_queue_write_index<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
							surface_queue[working_surface_queue_write_index++] = adjacent_surface_index;
						}
					}
				}

				edge_index = edge->edge_indices[forward];
				edge_count++;
			}
			while (edge_index != surface->first_edge_index);

			if ((_pi / 180.0f) * decal_wrap_parameters[type].minimum_skip_angle >= surface_angle && working_deviant_surface_count < MAXIMUM_DECAL_SURFACE_QUEUE_SIZE)
			{
				deviant_surface_list[working_deviant_surface_count++] = surface_index;
			}
		}

		if (update_queue)
		{
			*surface_queue_write_index = working_surface_queue_write_index;
			*deviant_surface_count = working_deviant_surface_count;
		}
	}
}

void render_debug_decals(void)
{
	bool render_vertices = true;

	if (debug_decals)
	{
		short vertex_offset = 0;

		for (short decal_surface_index = 0; decal_surface_index < decal_geometry.decal_surface_count; decal_surface_index++)
		{
			short vertex_count = decal_geometry.decal_surface_vertex_counts[decal_surface_index];
			real_point3d const *previous_vertex = &decal_geometry.decal_vertices[vertex_offset + vertex_count - 1].position;

			for (short vertex_index = 0; vertex_index < decal_geometry.decal_surface_vertex_counts[decal_surface_index]; vertex_index++)
			{
				decal_vertex_internal const *vertex = &decal_geometry.decal_vertices[vertex_offset + vertex_index];
				real_point3d const *current_point = &vertex->position;

				OLD_render_debug_line(true, previous_vertex, current_point, global_real_argb_yellow);
				OLD_render_debug_point(true, current_point, 0.0625f, vertex->clipped ? global_real_argb_red : global_real_argb_white);
				previous_vertex = current_point;
			}

			for (short other_surface_index = 0; other_surface_index < decal_geometry.decal_surface_count; other_surface_index++)
			{
				if (other_surface_index != decal_surface_index && decal_geometry.decal_surface_indices[decal_surface_index] == decal_geometry.decal_surface_indices[other_surface_index])
				{
					error(_error_silent, "### ERROR decals: duplicate surface indices in queue -- tell Bernie!!");
				}
			}

			vertex_offset += vertex_count;
		}

		render_visible_clusters_iterate(render_debug_decals_in_cluster);
	}
}

static void render_debug_decals_in_cluster(long cluster_index)
{
	for (long layer = 0; layer < NUMBER_OF_DECAL_LAYERS; layer++)
	{
		long decal_index = decal_get_first_decal_index((short)cluster_index, (short)layer);

		while (decal_index != NONE)
		{
			decal_datum const *decal = decal_get(decal_index);
			char decal_string[64];

			sprintf(decal_string, "%d", k_vertices_per_quad_count * decal->quad_count);
			OLD_render_debug_string_at_point(&decal->position, decal_string, global_real_argb_red);
			decal_index = decal->next_decal_index;
		}
	}
}
