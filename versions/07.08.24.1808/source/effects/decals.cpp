/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "effects/decal_definitions.h"
#include "effects/decals.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/convex_hulls.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/object_lights.h"
#include "main/main.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_decals.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render_debug.h"
#include "render/render_primitive.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_runtime_decals.h"
#include "structures/structures.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\effects\\decals.cpp"

enum
{
	k_maximum_decal_recent_instances = 24,
	MAXIMUM_DECAL_SURFACE_QUEUE_SIZE = 1024,
	MAXIMUM_VERTICES_PER_DECAL = 1024
};

/* Where the last decal was made, and why. */
enum e_decal_source
{
	_decal_source_structure = 0,
	_decal_source_instance,
	_decal_source_nearby_instance,
	_decal_source_nearby_structure
};

enum
{
	VERTICES_PER_DECAL_QUAD = 4,
	MAXIMUM_POINTS_PER_DECAL_SURFACE = 12,
	k_vertices_per_triangle_count = 3,
	k_vertices_per_decal_quad = 2 * k_vertices_per_triangle_count
};

#define DECAL_LOCAL_RANDOM_SEED_SALT 0xDEADC0DE

enum
{
	k_decal_collision_test_flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_media_bit) |
		FLAG(_collision_test_instanced_geometry_bit) |
		FLAG(_collision_test_front_facing_surfaces_bit) |
		FLAG(_collision_test_try_to_keep_location_valid_bit),
	k_decal_instance_collision_test_flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_instanced_geometry_bit) |
		FLAG(_collision_test_front_facing_surfaces_bit)
};

/* Percentages. */
#define DECAL_LOCK_PROBABILITY 10
#define DECAL_UNLOCK_PROBABILITY 41

enum
{
	DECAL_LOCK_LOWER_LIMIT = 128,
	DECAL_LOCK_UPPER_LIMIT = 256,
	MAXIMUM_DECAL_UNLOCK_PASSES = 100
};

/* ---------- macros */

#define DECAL_COLOR_SET_ALPHA(color, alpha) ((color) = PIXEL32_RGB_BITS(color) | (((alpha) & 0xff) << 24))

/* ---------- types */

struct decal_wrap_parameters
{
	real minimum_wrap_angle;
	real minimum_skip_angle;
	real radius_exclusion_multiplier;
	bool wrap;
};

struct decal_vertex_internal
{
	real_point3d position;
	real_point2d texcoord;
	bool clipped;
};

struct decal_geometry
{
	decal_vertex_internal decal_vertices[MAXIMUM_VERTICES_PER_DECAL];
	short decal_vertex_count;
	short decal_surface_vertex_counts[MAXIMUM_VERTICES_PER_DECAL];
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
	real_point2d decal_points2d[4];
	real_vector2d texture_u_axis;
	real_vector2d texture_v_axis;
	real texture_scale;
};

/* A decal under construction. */
struct decal_new_setup
{
	decal_projection projection;
	real_rectangle3d projection_bounds;
	real radius;
	real_matrix4x3 basis;
	real_rectangle2d extent;
	real_rectangle2d sprite_bounds;
	short sequence_index;
	short sprite_index;
	short bitmap_index;
	bitmap_group const *bitmap_group;
	bitmap_group_sequence const *sequence;
	bitmap_group_sprite const *sprite;
};

/* The random numbers the decals of a chain share. */
struct s_decal_inherited_geometry
{
	bool valid;
	real radius_fraction;
	real color_fraction;
	real lifetime_fraction;
	real decay_time_fraction;
	real angle;
	long sequence_index;
};

struct s_decal_recent_instance
{
	long definition_index;
	real_point3d position;
	real radius;
	real_point3d origin;
	long source;
	real expiration_time;
	unsigned long frame_index;
};

struct s_decal_globals
{
	long first_decal_indices[k_decal_layer_count][MAXIMUM_CLUSTERS_PER_STRUCTURE];
	long first_disconnected_decal_index;
	long locked_count;
	long permanent_count;
	s_decal_recent_instance recent_instances[k_maximum_decal_recent_instances];
};

/* ---------- prototypes */

static long find_instances_in_sphere(long center_cluster_index, real_point3d const *center, real radius, long exclusion_instance_index, long maximum_count, structure_instanced_geometry_instance const **instances);
static bool decal_new_from_collision(collision_bsp const *bsp, real_matrix4x3 const *transform, long definition_index, collision_result const *collision, real_vector3d const *velocity, real radius_modifier, bool permanent, short forced_sequence_index, decal_editor_geometry *editor_geometry);
static bool decal_new_from_collision_setup(long definition_index, collision_result const *collision, real_matrix4x3 const *transform, real_vector3d const *velocity, real radius_modifier, bool permanent, short forced_sequence_index, decal_editor_geometry *editor_geometry, decal_new_setup *setup, s_decal_inherited_geometry *inherited_geometry);
static bool decal_sprite_get_bounds(decal_definition const *definition, short sequence_index, short sprite_index, real radius, real_rectangle2d *sprite_bounds, real_rectangle2d *extent);
static void decal_projection_create(real_matrix4x3 const *basis, real_rectangle2d const *extent, decal_projection *projection);
static void decal_new_attach_to_surface(collision_bsp const *bsp, long definition_index, collision_result const *collision, decal_geometry *geometry, decal_new_setup *setup);
static real decal_surface_to_plane_distance(collision_bsp const *bsp, long surface_index, real_plane3d const *plane);
static void decal_clip_to_surface(collision_bsp const *bsp, decal_projection const *projection, decal_geometry *geometry, long surface_index, bool update_queue, real radius, short type, long *surface_queue, short *surface_queue_write_index, long *deviant_surface_list, short *deviant_surface_count);
static long decal_new_reference_data_create(real_matrix4x3 const *matrix, long definition_index, collision_result const *collision, bool permanent, decal_geometry *decal_geometry, decal_new_setup const *setup, s_decal_inherited_geometry *inherited_geometry);
static void decal_check(long decal_index, bool layer_check);
static void decal_reinsert(long decal_index, short cluster_index, short layer);
static void decal_set_first_decal_index(short cluster_index, short layer, long decal_index);
static void decal_update(long decal_index);
static bool decal_update_master(long decal_index);
static long decal_insert(long cache_index, short cluster_index, short layer, long next_decal_index, long master_decal_index, bool permanent);
static bool unlock_decal(void);
static void decal_new_create_slaves(collision_result const *collision, real radius_squared, long master_decal_index);
static long decal_insert_slave(short cluster_index, long master_decal_index);

/* ---------- globals */

s_data_array *global_decal_data;
bool debug_decals;
bool decals_enabled = true;

static s_decal_globals *decal_globals;
static decal_geometry global_decal_geometry;
static long global_decal_source = NONE;
static real_point3d global_decal_origin;

static struct decal_wrap_parameters const decal_wrap_parameters[NUMBER_OF_DECAL_TYPES] =
{
	{ 40.0f, 110.0f, 1.5f, true },
	{ 40.0f, 110.0f, 1.5f, true },
	{ 40.0f, 110.0f, 1.5f, true },
	{ 10.0f, 10.0f, 1.5f, false }
};

/* ---------- code */

void decals_update_indices(long game_state_proc_flags)
{
	match_assert(THIS_FILE, 735, global_decal_data);

	if (global_decal_data->valid)
	{
		c_data_iterator<decal_datum> decal_iterator;

		match_assert(THIS_FILE, 739, decal_globals);

		decal_iterator.begin(global_decal_data);
		while (decal_iterator.next())
		{
			long decal_index = decal_iterator.get_index();

			rasterizer_decal_update_index(decal_index);
		}
	}
}

void decals_initialize(void)
{
	global_decal_data = data_new("decals", MAXIMUM_DECALS_PER_MAP, sizeof(decal_datum), 0, THIS_FILE, 759, g_gamestate_allocation);
	match_assert(THIS_FILE, 760, global_decal_data);

	decal_globals = (s_decal_globals *)game_state_malloc("decal globals", NULL, sizeof(s_decal_globals));
	match_malloc_assert(THIS_FILE, 762, decal_globals);

	rasterizer_decals_initialize();
	global_decal_geometry.decal_vertex_count = 0;
	global_decal_geometry.decal_surface_count = 0;
}

void decals_dispose(void)
{
	global_decal_data = NULL;
	rasterizer_decals_dispose();
}

void decals_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 786, global_decal_data);
	match_assert(THIS_FILE, 787, decal_globals);

	csmemset(decal_globals, 0, sizeof(s_decal_globals));
	csmemset(decal_globals->first_decal_indices, NONE, sizeof(decal_globals->first_decal_indices));
	decal_globals->first_disconnected_decal_index = NONE;
	decal_globals->locked_count = 0;
	decal_globals->permanent_count = 0;
	data_make_valid(global_decal_data);
	rasterizer_decals_initialize_for_new_map();
	global_decal_geometry.decal_vertex_count = 0;
	global_decal_geometry.decal_surface_count = 0;
}

void decals_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 810, global_decal_data);
	match_assert(THIS_FILE, 811, decal_globals);

	rasterizer_decals_dispose_from_old_map();
	data_make_invalid(global_decal_data);
}

void decals_flush(void)
{
	if (decal_globals && global_decal_data && global_decal_data->valid)
	{
		data_make_invalid(global_decal_data);
		csmemset(decal_globals, 0, sizeof(s_decal_globals));
		csmemset(decal_globals->first_decal_indices, NONE, sizeof(decal_globals->first_decal_indices));
		decal_globals->first_disconnected_decal_index = NONE;
		decal_globals->locked_count = 0;
		decal_globals->permanent_count = 0;
		data_make_valid(global_decal_data);
	}
}

void decals_initialize_for_new_structure_bsp(void)
{
	match_assert(THIS_FILE, 847, global_decal_data);

	if (global_decal_data->valid)
	{
		long decal_index;
		long loop_count = 0;

		match_assert(THIS_FILE, 855, decal_globals);

		decal_index = decal_globals->first_disconnected_decal_index;
		while (decal_index != NONE)
		{
			decal_datum *decal = decal_get(decal_index);
			long next_decal_index = decal->next_decal_index;
			location location;

#ifdef DEBUG
			if (loop_count++ > MAXIMUM_DECALS_PER_MAP)
			{
				error(_error_silent, "### ERROR decals: infinite loop -- tell Bernie!!");
				break;
			}
#endif

			match_assert(THIS_FILE, 874, decal->base_cluster_index==NONE);
			match_assert(THIS_FILE, 875, decal->layer>=0 && decal->layer<k_decal_layer_count);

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
					match_assert(THIS_FILE, 896, decal_globals->first_disconnected_decal_index==decal_index);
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
		short cluster_index = decal_get(decal->prev_decal_index)->base_cluster_index;
		short layer = decal_get(decal->prev_decal_index)->layer;

		match_assert(THIS_FILE, 270, cluster_index==decal->base_cluster_index);
		match_assert(THIS_FILE, 271, !layer_check || layer==decal->layer);
	}

	if (decal->next_decal_index != NONE)
	{
		short cluster_index = decal_get(decal->next_decal_index)->base_cluster_index;
		short layer = decal_get(decal->next_decal_index)->layer;

		match_assert(THIS_FILE, 279, cluster_index==decal->base_cluster_index);
		match_assert(THIS_FILE, 280, !layer_check || layer==decal->layer);
	}
}

static void decal_reinsert(long decal_index, short cluster_index, short layer)
{
	long first_decal_index = decal_get_first_decal_index(cluster_index, layer);
	decal_datum *decal = decal_get(decal_index);

	decal->prev_decal_index = NONE;
	decal->next_decal_index = first_decal_index;
	decal->base_cluster_index = cluster_index;
	decal->layer = (char)layer;
	decal->last_rendered_frame_index = NONE;

	if (first_decal_index != NONE)
	{
		decal_get(first_decal_index)->prev_decal_index = decal_index;
	}

	decal_set_first_decal_index(cluster_index, layer, decal_index);
}

static void decal_set_first_decal_index(short cluster_index, short layer, long decal_index)
{
	match_assert(THIS_FILE, 292, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert(THIS_FILE, 293, layer>=0 && layer<k_decal_layer_count);

	decal_globals->first_decal_indices[layer][cluster_index] = decal_index;
}

void decals_dispose_from_old_structure_bsp(void)
{
	match_assert(THIS_FILE, 929, global_decal_data);

	structure_decals_dispose_from_old_structure_bsp();

	if (global_decal_data->valid)
	{
		short cluster_index;

		match_assert(THIS_FILE, 937, decal_globals);

		for (cluster_index = 0; cluster_index < MAXIMUM_CLUSTERS_PER_STRUCTURE; cluster_index++)
		{
			short layer;

			for (layer = 0; layer < k_decal_layer_count; layer++)
			{
				long first_decal_index = decal_get_first_decal_index(cluster_index, layer);
				long decal_index = first_decal_index;
				long loop_count = 0;

				while (decal_index != NONE)
				{
					decal_datum *decal = decal_get(decal_index);
					long next_decal_index = decal->next_decal_index;

#ifdef DEBUG
					if (loop_count++ > MAXIMUM_DECALS_PER_MAP)
					{
						error(_error_silent, "### ERROR decals: infinite loop -- tell Bernie!!");
						break;
					}
#endif

					match_assert(THIS_FILE, 964, decal->base_cluster_index==cluster_index);
					decal->base_cluster_index = NONE;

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

void decals_reset(void)
{
	c_data_iterator<decal_datum> decal_iterator;

	decals_unlock(false);
	rasterizer_decal_vertices_begin_update();

	decal_iterator.begin(global_decal_data);
	while (decal_iterator.next())
	{
		long decal_index = decal_iterator.get_index();
		decal_datum *decal = decal_iterator.get_datum();

		if (decal->master_decal_index == decal_index && !TEST_BIT(decal->flags, _decal_permanent_bit))
		{
			rasterizer_decal_vertices_delete(decal->cache_index);
		}
	}

	rasterizer_decal_vertices_end_update();
}

void decals_change_pvs(unsigned long const *old_pvs, unsigned long const *new_pvs, long cluster_count)
{
	if (is_dedicated_server())
	{
		return;
	}

	structure_decals_change_pvs(old_pvs, new_pvs, cluster_count);
}

void decals_unlock(bool permanent)
{
	static bool locked_count_warning_issued = false;
	static bool permanent_count_warning_issued = false;

	match_assert(THIS_FILE, 1039, global_decal_data);

	if (global_decal_data->valid)
	{
		c_data_iterator<decal_datum> decal_iterator;

		match_assert(THIS_FILE, 1043, decal_globals);

		decal_iterator.begin(global_decal_data);
		while (decal_iterator.next())
		{
			decal_datum *decal = decal_iterator.get_datum();

			if (TEST_BIT(decal->flags, _decal_locked_bit))
			{
				SET_BIT(decal->flags, _decal_locked_bit, false);
				decal_globals->locked_count--;
			}

			if (permanent && TEST_BIT(decal->flags, _decal_permanent_bit))
			{
				SET_BIT(decal->flags, _decal_permanent_bit, false);
				decal_globals->permanent_count--;
			}
		}

#ifdef DEBUG
		if (decal_globals->locked_count != 0)
		{
			if (!locked_count_warning_issued)
			{
				error(_error_silent, "### ERROR decals: locked count is invalid (#%d) -- tell Bernie!!", decal_globals->locked_count);
				locked_count_warning_issued = true;
			}

			decal_globals->locked_count = 0;
		}

		if (permanent && decal_globals->permanent_count != 0)
		{
			if (!permanent_count_warning_issued)
			{
				error(_error_silent, "### ERROR decals: permanent count is invalid (#%d) -- tell Bernie!!", decal_globals->permanent_count);
				permanent_count_warning_issued = true;
			}

			decal_globals->permanent_count = 0;
		}
#endif
	}

	global_decal_geometry.decal_vertex_count = 0;
	global_decal_geometry.decal_surface_count = 0;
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
	decal_datum *decal = decal_get(decal_index);

	if (decal->master_decal_index == decal_index)
	{
		decal_datum const *master_datum = decal;
		long next_slave_index = decal->next_slave_decal_index;
		long intensity = PIXEL32_ALPHA(master_datum->color);

		rasterizer_decal_check_index(decal_index);

		if (!decal_update_master(decal->master_decal_index))
		{
			while (next_slave_index != NONE)
			{
				decal = decal_get(next_slave_index);
				next_slave_index = decal->next_slave_decal_index;
				DECAL_COLOR_SET_ALPHA(decal->color, intensity);
			}
		}
	}
}

static bool decal_update_master(long decal_index)
{
	static bool locked_count_warning_issued = false;
	decal_datum *decal = decal_get(decal_index);
	decal_definition const *definition;
	real elapsted_time = (real)(game_time_get() - decal->creation_time) * game_tick_length();
	bool deleted = false;

	match_assert(THIS_FILE, 435, decal->definition_index!=NONE);
	definition = decal_definition_get(decal->definition_index);
	DECAL_COLOR_SET_ALPHA(decal->color, UNSIGNED_CHAR_MAX);

	if (!TEST_BIT(decal->flags, _decal_permanent_bit))
	{
		if (decal->lifetime == 0.0f || elapsted_time < decal->lifetime)
		{
			if (decal->lifetime > 0.0f && decal->decay_time > 0.0f && decal->lifetime - elapsted_time < decal->decay_time)
			{
				real f = (decal->lifetime - elapsted_time) / decal->decay_time;

				match_assert(THIS_FILE, 451, f>=0.0f && f<=1.0f);
				DECAL_COLOR_SET_ALPHA(decal->color, (long)PIN(f * 256.0f, 0.0f, 255.0f));
			}
		}
		else
		{
			if (TEST_BIT(decal->flags, _decal_locked_bit))
			{
				long slave_decal_index;

				SET_BIT(decal->flags, _decal_locked_bit, false);
				decal_globals->locked_count--;

				slave_decal_index = decal->next_slave_decal_index;
				while (slave_decal_index != NONE)
				{
					decal_datum *slave_decal = decal_get(slave_decal_index);

					if (TEST_BIT(slave_decal->flags, _decal_locked_bit))
					{
						SET_BIT(slave_decal->flags, _decal_locked_bit, false);
						decal_globals->locked_count--;
					}

					slave_decal_index = slave_decal->next_slave_decal_index;
				}

#ifdef DEBUG
				if (decal_globals->locked_count < 0 && !locked_count_warning_issued)
				{
					error(_error_silent, "### ERROR decals: locked count is invalid (#%d) -- tell Bernie!!", decal_globals->locked_count);
					locked_count_warning_issued = true;
				}
#endif
			}

			rasterizer_decal_vertices_delete(decal->cache_index);
			deleted = true;
		}
	}

	return deleted;
}

void decals_delete_permanent_from_cluster(short cluster_index)
{
	match_assert(THIS_FILE, 1127, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

	if (global_decal_data->valid)
	{
		short layer;

		match_assert(THIS_FILE, 1133, decal_globals);

		for (layer = 0; layer < k_decal_layer_count; layer++)
		{
			long decal_index;

			if (cluster_index == NONE)
			{
				if (layer == 0)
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

				match_assert(THIS_FILE, 1160, decal->base_cluster_index==cluster_index);

				if (TEST_BIT(decal->flags, _decal_permanent_bit) && decal->master_decal_index == decal_index)
				{
					long slave_decal_index;

					SET_BIT(decal->flags, _decal_permanent_bit, false);
					decal_globals->permanent_count--;
					match_assert(THIS_FILE, 1168, !TEST_BIT(decal->flags, _decal_locked_bit));

					slave_decal_index = decal->next_slave_decal_index;
					while (slave_decal_index != NONE)
					{
						decal_datum *slave_decal = decal_get(slave_decal_index);

						if (TEST_BIT(slave_decal->flags, _decal_permanent_bit))
						{
							SET_BIT(slave_decal->flags, _decal_permanent_bit, false);
							decal_globals->permanent_count--;
						}

						slave_decal_index = slave_decal->next_slave_decal_index;
					}

					rasterizer_decal_vertices_delete(decal->cache_index);
				}

				decal_index = next_decal_index;
			}
		}

		match_assert(THIS_FILE, 1195, decal_globals->permanent_count>=0);
	}
}

void decal_delete(long decal_index)
{
	decal_datum *decal = decal_get(decal_index);
	long slave_decal_index = decal->next_slave_decal_index;

	match_assert(THIS_FILE, 1209, decal->master_decal_index==decal_index);
	decal_delete_internal(decal_index);

	while (slave_decal_index != NONE)
	{
		decal_index = slave_decal_index;
		decal = decal_get(slave_decal_index);
		slave_decal_index = decal->next_slave_decal_index;
		decal_delete_internal(decal_index);
	}
}

void decal_delete_internal(long decal_index)
{
	static bool locked_warning_issued = false;
	static bool permanent_warning_issued = false;
	decal_datum *decal = decal_get(decal_index);

	match_assert(THIS_FILE, 1230, decal);

#ifdef DEBUG
	if (TEST_BIT(decal->flags, _decal_locked_bit) && !locked_warning_issued)
	{
		error(_error_silent, "### ERROR decals: deleting locked decal (#%d) -- tell Bernie!!", decal_index);
		locked_warning_issued = true;
	}

	if (TEST_BIT(decal->flags, _decal_permanent_bit) && !permanent_warning_issued)
	{
		error(_error_silent, "### ERROR decals: deleting permanent decal (#%d) -- tell Bernie!!", decal_index);
		permanent_warning_issued = true;
	}
#endif

	if (decal->next_decal_index != NONE)
	{
		decal_get(decal->next_decal_index)->prev_decal_index = decal->prev_decal_index;
	}

	if (decal->prev_decal_index != NONE)
	{
		decal_get(decal->prev_decal_index)->next_decal_index = decal->next_decal_index;
	}
	else if (decal->base_cluster_index == NONE)
	{
		match_assert(THIS_FILE, 1270, decal_globals->first_disconnected_decal_index==decal_index);
		decal_globals->first_disconnected_decal_index = decal->next_decal_index;
	}
	else
	{
		match_assert(THIS_FILE, 1275, decal_get_first_decal_index(decal->base_cluster_index, decal->layer)==decal_index);
		decal_set_first_decal_index(decal->base_cluster_index, decal->layer, decal->next_decal_index);
	}

	datum_delete(global_decal_data, decal_index);
}

long decal_get_first_decal_index(short cluster_index, short layer)
{
	match_assert(THIS_FILE, 1289, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert(THIS_FILE, 1290, layer>=0 && layer<k_decal_layer_count);

	return decal_globals->first_decal_indices[layer][cluster_index];
}

void decal_new(long definition_index, real_point3d const *origin, real_vector3d const *velocity, real radius_modifier, bool permanent, short forced_sequence_index, decal_editor_geometry *editor_geometry, collision_result const *collision)
{
	if (decals_enabled)
	{
		decal_definition const *definition = decal_definition_get(definition_index);

		match_assert(THIS_FILE, 1934, definition);

		unsigned long const collision_test_flags = k_decal_collision_test_flags;
		unsigned long const instanced_geometry_collision_test_flags = k_decal_instance_collision_test_flags;
		unsigned long const structure_test_flags = k_decal_collision_test_flags;
		real_vector3d velocity_normalized;
		real_point3d origin_adjusted;
		unsigned long local_random_seed = get_local_random_seed();
		bool hit_structure = false;
		long collision_instance_index = NONE;
		long collision_cluster_index = NONE;
		real_point3d hit_point;

		if (permanent)
		{
			match_assert(THIS_FILE, 1959, origin);
			set_local_random_seed(*(unsigned long *)&origin->x ^ *(unsigned long *)&origin->y ^ *(unsigned long *)&origin->z ^ DECAL_LOCAL_RANDOM_SEED_SALT);
		}

		velocity_normalized = *velocity;
		normalize3d(&velocity_normalized);
		point_from_line3d(origin, &velocity_normalized, -0.01f, &origin_adjusted);

		collision_log_begin_user(THIS_FILE, 1975, _collision_user_decals);

		{
			collision_result temp_collision;

			if ((collision && collision->type != _collision_result_object) ||
				collision_test_vector(collision_test_flags, &origin_adjusted, velocity, NONE, NONE, &temp_collision))
			{
				if (!collision || collision->type == _collision_result_object)
				{
					collision = &temp_collision;
				}

				collision_cluster_index = collision->location.cluster_index;

				if (rasterizer_debug_options.decal_flush_on_create)
				{
					rasterizer_decals_flush();
				}

				if (collision->type == _collision_result_structure)
				{
					hit_structure = true;
					hit_point = collision->point;
					global_decal_source = _decal_source_structure;
					global_decal_origin = hit_point;
					decal_new_from_collision(
						global_collision_bsp_get(),
						NULL,
						definition_index,
						collision,
						velocity,
						radius_modifier,
						permanent,
						forced_sequence_index,
						editor_geometry);

					if (rasterizer_debug_options.decal_flush_on_create)
					{
						error(_error_log, "DECAL CREATED ON STRUCTURE");
					}
				}
				else if (collision->type == _collision_result_instanced_geometry)
				{
					structure_instanced_geometry_instance const *instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, collision->instanced_geometry_instance_index, structure_instanced_geometry_instance);
					structure_instanced_geometry_definition const *instance_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);
					real_vector3d local_velocity;

					if (collision != &temp_collision)
					{
						temp_collision = *collision;
					}

					collision_instance_index = collision->instanced_geometry_instance_index;
					hit_point = collision->point;
					matrix4x3_inverse_transform_point(&instance->world_transform, &temp_collision.point, &temp_collision.point);
					matrix4x3_inverse_transform_plane(&instance->world_transform, &temp_collision.plane, &temp_collision.plane);
					matrix4x3_inverse_transform_vector(&instance->world_transform, velocity, &local_velocity);
					global_decal_source = _decal_source_instance;
					global_decal_origin = hit_point;

					if (decal_new_from_collision(
						&instance_definition->bsp,
						&instance->world_transform,
						definition_index,
						&temp_collision,
						&local_velocity,
						radius_modifier,
						permanent,
						forced_sequence_index,
						editor_geometry))
					{
						if (editor_geometry)
						{
							matrix4x3_transform_points(&instance->world_transform, NUMBEROF(editor_geometry->positions), editor_geometry->positions, editor_geometry->positions);
						}

						if (rasterizer_debug_options.decal_flush_on_create)
						{
							error(_error_log, "DECAL CREATED ON INSTANCE %d", collision->instanced_geometry_instance_index);
						}
					}
				}
			}
		}

		if (2.0f * definition->radius_upper_bounds > 0.2f && !permanent && (hit_structure || collision_instance_index != NONE))
		{
			real const radius_scale = 0.25f;
			real search_radius = definition->radius_upper_bounds * radius_modifier * radius_scale;
			structure_instanced_geometry_instance const *instances[k_maximum_instance_geometry_instances_per_structure_bsp];
			long found_instance_count = find_instances_in_sphere(collision_cluster_index, &hit_point, search_radius, collision_instance_index, NUMBEROF(instances), instances);
			long loop_index;
			bool first_nearby_instance = true;
			char spewstr[512] = "";

			for (loop_index = 0; loop_index < found_instance_count; loop_index++)
			{
				structure_instanced_geometry_instance const *instance = instances[loop_index];
				structure_instanced_geometry_definition const *instance_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);
				real_point3d local_origin;
				real_vector3d local_velocity;
				collision_result local_collision;

				vector_from_points3d(&hit_point, &instance->world_bounding_sphere_center, &local_velocity);

				if (normalize3d(&local_velocity) >= 0.0001f)
				{
					point_from_line3d(&hit_point, &local_velocity, 0.01f, &local_origin);
					scale_vector3d(&local_velocity, search_radius * 2.0f, &local_velocity);

					if (collision_test_vector(instanced_geometry_collision_test_flags, &local_origin, &local_velocity, NONE, NONE, &local_collision) &&
						local_collision.type == _collision_result_instanced_geometry &&
						instance == TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, local_collision.instanced_geometry_instance_index, structure_instanced_geometry_instance))
					{
						matrix4x3_inverse_transform_point(&instance->world_transform, &local_collision.point, &local_collision.point);
						matrix4x3_inverse_transform_plane(&instance->world_transform, &local_collision.plane, &local_collision.plane);
						matrix4x3_inverse_transform_vector(&instance->world_transform, &local_velocity, &local_velocity);
						global_decal_source = _decal_source_nearby_instance;

						if (decal_new_from_collision(
							&instance_definition->bsp,
							&instance->world_transform,
							definition_index,
							&local_collision,
							&local_velocity,
							radius_modifier,
							permanent,
							forced_sequence_index,
							NULL))
						{
							if (rasterizer_debug_options.decal_flush_on_create)
							{
								long nearby_instance_index = instance - (structure_instanced_geometry_instance const *)tag_block_get_address(&global_structure_bsp_get()->instanced_geometry_instances);
								char nstr[32];

								if (!first_nearby_instance)
								{
									csstrnzcat(spewstr, ", ", sizeof(spewstr));
								}
								else
								{
									first_nearby_instance = false;
								}

								csnzprintf(nstr, sizeof(nstr), "%d", nearby_instance_index);
								csstrnzcat(spewstr, nstr, sizeof(spewstr));
							}
						}
					}
				}

				if (rasterizer_debug_options.decal_flush_on_create && spewstr[0])
				{
					error(_error_log, "DECALS CREATED ON NEARBY INSTANCES ... %s", spewstr);
				}
			}

			if (!hit_structure)
			{
				real_vector3d const k_directions[] =
				{
					{ 1.0f, 0.0f, 0.0f },
					{ -1.0f, 0.0f, 0.0f },
					{ 0.0f, 1.0f, 0.0f },
					{ 0.0f, -1.0f, 0.0f },
					{ 0.0f, 0.0f, 1.0f },
					{ 0.0f, 0.0f, -1.0f }
				};
				long direction_index;

				for (direction_index = 0; direction_index < NUMBEROF(k_directions); direction_index++)
				{
					real_point3d local_origin;
					real_vector3d local_velocity;
					collision_result local_collision;

					point_from_line3d(&hit_point, &k_directions[direction_index], 0.01f, &local_origin);
					scale_vector3d(&k_directions[direction_index], search_radius * 2.0f, &local_velocity);

					if (collision_test_vector(structure_test_flags, &local_origin, &local_velocity, NONE, NONE, &local_collision) &&
						local_collision.type == _collision_result_structure)
					{
						global_decal_source = _decal_source_nearby_structure;

						if (decal_new_from_collision(
							global_collision_bsp_get(),
							NULL,
							definition_index,
							&local_collision,
							&local_velocity,
							radius_modifier,
							permanent,
							forced_sequence_index,
							NULL))
						{
							if (rasterizer_debug_options.decal_flush_on_create)
							{
								error(_error_log, "DECAL CREATED ON NEARBY STRUCTURE dir=[%.1f, %.1f, %.1f]", local_velocity.i, local_velocity.j, local_velocity.k);
							}

							break;
						}
					}
				}
			}
		}

		collision_log_end_user(THIS_FILE, 2284);

		if (permanent)
		{
			set_local_random_seed(local_random_seed);
		}
	}
}

long find_instances_in_sphere(
	long center_cluster_index,
	real_point3d const *center,
	real radius,
	long exclusion_instance_index,
	long maximum_count,
	structure_instanced_geometry_instance const **instances)
{
	short cluster_indices[MAXIMUM_CLUSTERS_PER_STRUCTURE];
	long cluster_count = structure_clusters_in_sphere((short)center_cluster_index, center, radius, MAXIMUM_CLUSTERS_PER_STRUCTURE, cluster_indices, NULL);
	c_static_flags<k_maximum_instance_geometry_instances_per_structure_bsp> instance_bit_vector;
	long count = 0;

	instance_bit_vector.clear();

	if (exclusion_instance_index != NONE)
	{
		match_assert(THIS_FILE, 1882, exclusion_instance_index>=0 && exclusion_instance_index<k_maximum_instance_geometry_instances_per_structure_bsp);
		instance_bit_vector.set(exclusion_instance_index, true);
	}

	for (long i = 0; i < cluster_count; i++)
	{
		long cluster_index = cluster_indices[i];
		structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1889, global_structure_bsp_get())->clusters, cluster_index, structure_cluster);
		long index;

		for (index = 0; index < cluster->instanced_geometry_indices.count; index++)
		{
			long instance_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1894, cluster)->instanced_geometry_indices, index, short);

			if (!instance_bit_vector.test(instance_index) && (unsigned long)count < (unsigned long)maximum_count)
			{
				structure_instanced_geometry_instance const *instance = TAG_BLOCK_GET_ELEMENT(
					&global_structure_bsp_get()->instanced_geometry_instances,
					instance_index,
					structure_instanced_geometry_instance);

				if (point_in_sphere(&instance->world_bounding_sphere_center, center, instance->world_bounding_sphere_radius + radius))
				{
					match_assert(THIS_FILE, 1909, instance_index>=0 && instance_index<k_maximum_instance_geometry_instances_per_structure_bsp);
					instances[count++] = instance;
					instance_bit_vector.set(instance_index, true);
				}
			}
		}
	}

	return count;
}

bool decal_new_from_collision(
	collision_bsp const *bsp,
	real_matrix4x3 const *transform,
	long definition_index,
	collision_result const *collision,
	real_vector3d const *velocity,
	real radius_modifier,
	bool permanent,
	short forced_sequence_index,
	decal_editor_geometry *editor_geometry)
{
	s_decal_inherited_geometry inherited_geometry;
	bool result = false;

	match_assert(THIS_FILE, 2312, collision);
	match_assert(THIS_FILE, 2313, velocity);
	match_assert(THIS_FILE, 2314, decals_enabled);

	csmemset(&inherited_geometry, 0, sizeof(inherited_geometry));
	inherited_geometry.valid = false;

	while (definition_index != NONE && collision->location.cluster_index != NONE)
	{
		decal_new_setup setup;

		csmemset(&setup, 0, sizeof(setup));

		if (decal_new_from_collision_setup(
			definition_index,
			collision,
			transform,
			velocity,
			radius_modifier,
			permanent,
			forced_sequence_index,
			editor_geometry,
			&setup,
			&inherited_geometry))
		{
			global_decal_geometry.decal_surface_count = 0;
			decal_new_attach_to_surface(bsp, definition_index, collision, &global_decal_geometry, &setup);
			definition_index = decal_new_reference_data_create(
				transform,
				definition_index,
				collision,
				permanent,
				&global_decal_geometry,
				&setup,
				&inherited_geometry);

			if (global_decal_geometry.decal_surface_count > 0)
			{
				result = true;
			}
		}
		else
		{
			break;
		}
	}

	return result;
}

bool decal_new_from_collision_setup(
	long definition_index,
	collision_result const *collision,
	real_matrix4x3 const *transform,
	real_vector3d const *velocity,
	real radius_modifier,
	bool permanent,
	short forced_sequence_index,
	decal_editor_geometry *editor_geometry,
	decal_new_setup *setup,
	s_decal_inherited_geometry *inherited_geometry)
{
	decal_definition *definition = decal_definition_get(definition_index);

	match_assert(THIS_FILE, 2396, definition);

	real_point3d world_point = collision->point;
	bool result = true;

	match_assert(THIS_FILE, 2400, inherited_geometry);

	if (transform)
	{
		matrix4x3_transform_point(transform, &collision->point, &world_point);
	}

	if (definition->maximum_overlapping_count > 0 && !editor_geometry)
	{
		real overlap_radius_scale = definition->radius_overlap_rejection;
		real time_in_seconds = game_time_get_safe_in_seconds();
		long count = 0;
		bool rejected = false;
		long i;

		if (overlap_radius_scale == 0.0f)
		{
			overlap_radius_scale = 1.0f;
		}

		for (i = 0; i < k_maximum_decal_recent_instances; i++)
		{
			s_decal_recent_instance *instance = &decal_globals->recent_instances[i];

			if (instance->definition_index &&
				(instance->expiration_time == 0.0f || instance->expiration_time > time_in_seconds) &&
				instance->definition_index == definition_index &&
				instance->radius > 0.0f)
			{
				if (point_in_sphere(&world_point, &instance->position, (definition->radius_upper_bounds * overlap_radius_scale) + instance->radius))
				{
					count++;

					if (count >= definition->maximum_overlapping_count)
					{
						rejected = true;
						break;
					}
				}
			}
		}

		if (rejected)
		{
			return false;
		}
		else if (definition->maximum_overlapping_count > 0)
		{
			decal_definition const *instance_definition = decal_definition_get(definition_index);
			long oldest_index = NONE;
			unsigned long oldest_frame = 0;
			bool instance_inserted = false;
			long slot_index;

			for (slot_index = 0; slot_index < NUMBEROF(decal_globals->recent_instances); slot_index++)
			{
				s_decal_recent_instance *instance = &decal_globals->recent_instances[slot_index];

				if (!instance->definition_index || (instance->expiration_time > 0.0f && instance->expiration_time < time_in_seconds))
				{
					instance->definition_index = definition_index;
					instance->position = world_point;
					instance->radius = definition->radius_upper_bounds * overlap_radius_scale;
					instance->origin = global_decal_origin;
					instance->source = global_decal_source;
					instance->expiration_time = 0.0f;
					instance->frame_index = (unsigned long)rasterizer_globals.frame_index;

					if (instance_definition->lifetime_upper_bounds != 0.0f)
					{
						instance->expiration_time = game_time_get_safe_in_seconds() + instance_definition->lifetime_upper_bounds;
					}

					instance_inserted = true;
					break;
				}
				else if (instance->frame_index <= oldest_frame || oldest_frame == 0)
				{
					oldest_index = slot_index;
					oldest_frame = instance->frame_index;
				}
			}

			if (!instance_inserted && oldest_index != NONE)
			{
				s_decal_recent_instance *instance = &decal_globals->recent_instances[oldest_index];

				instance->definition_index = definition_index;
				instance->position = world_point;
				instance->radius = instance_definition->radius_upper_bounds * overlap_radius_scale;
				instance->origin = global_decal_origin;
				instance->source = global_decal_source;
				instance->expiration_time = 0.0f;
				instance->frame_index = (unsigned long)rasterizer_globals.frame_index;

				if (instance_definition->lifetime_upper_bounds != 0.0f)
				{
					instance->expiration_time = game_time_get_safe_in_seconds() + instance_definition->lifetime_upper_bounds;
				}

				instance_inserted = true;
			}
		}
	}

	{
		real_vector3d n = collision->plane.n;
		real cosine_theta;
		real sine_theta;
		real_vector3d up;
		real_vector3d right;

		if (TEST_BIT(definition->flags, _decal_definition_no_random_rotation_bit) && dot_product3d(&n, velocity) < -_real_epsilon)
		{
			cosine_theta = -1.0f;
			sine_theta = 0.0f;

			if (TEST_BIT(definition->flags, _decal_definition_SAPIEN_ONLY_snap_to_axis_bit))
			{
				real_matrix4x3 plane_transform;
				real_vector3d adjusted_velocity;
				real smallest_dot;
				long best_direction;

				matrix4x3_from_plane(&plane_transform, &collision->plane);
				matrix4x3_inverse_transform_vector(&plane_transform, velocity, &adjusted_velocity);
				smallest_dot = k_real_max;
				best_direction = k_first_orthogonal_direction;

				for (long direction = 0; direction < k_directions_count; direction++)
				{
					real_vector2d direction_vector;
					real velocity_dot;

					direction_vector.i = direction_delta_x[direction];
					direction_vector.j = direction_delta_y[direction];
					normalize2d(&direction_vector);
					velocity_dot = dot_product2d((real_vector2d const *)&adjusted_velocity, &direction_vector);

					if (velocity_dot < smallest_dot)
					{
						smallest_dot = velocity_dot;
						best_direction = direction;
					}
				}

				if (best_direction != _direction_none)
				{
					set_real_vector3d(&up, direction_delta_x[best_direction], direction_delta_y[best_direction], 0.0f);
					set_real_vector3d(&right, direction_delta_y[best_direction], -direction_delta_x[best_direction], 0.0f);
					matrix4x3_transform_vector(&plane_transform, &up, &up);
					matrix4x3_transform_vector(&plane_transform, &right, &right);
				}
				else
				{
					up = plane_transform.left;
					right = plane_transform.up;
				}
			}
			else
			{
				cross_product3d(&n, velocity, &up);
				cross_product3d(&n, &up, &right);
			}
		}
		else
		{
			real angle = 0.0f;

			if (!inherited_geometry->valid)
			{
				inherited_geometry->angle = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 2655, 0.0f, 2.0f * _pi);
			}

			angle = inherited_geometry->angle;
			cosine_theta = cosine(angle);
			sine_theta = sine(angle);
			perpendicular3d(&n, &up);
			cross_product3d(&n, &up, &right);
		}

		normalize3d(&up);
		normalize3d(&right);
		setup->basis.position = collision->point;
		setup->basis.up = n;
		setup->basis.forward.i = right.i * cosine_theta - up.i * sine_theta;
		setup->basis.forward.j = right.j * cosine_theta - up.j * sine_theta;
		setup->basis.forward.k = right.k * cosine_theta - up.k * sine_theta;
		setup->basis.left.i = right.i * sine_theta + up.i * cosine_theta;
		setup->basis.left.j = right.j * sine_theta + up.j * cosine_theta;
		setup->basis.left.k = right.k * sine_theta + up.k * cosine_theta;
	}

	setup->bitmap_group = bitmap_group_get(definition->shader.map.index);

	if (setup->bitmap_group->sequences.count > 0)
	{
		if (forced_sequence_index != NONE)
		{
			setup->sequence_index = forced_sequence_index;
		}
		else if (TEST_BIT(definition->flags, _decal_definition_SAPIEN_ONLY_incremental_counter_bit))
		{
			setup->sequence_index = definition->runtime_incremental_counter++;
			definition->runtime_incremental_counter %= setup->bitmap_group->sequences.count;
		}
		else
		{
			if (!inherited_geometry->valid)
			{
				inherited_geometry->sequence_index = _random_range(
					get_local_random_seed_address(),
					NULL,
					THIS_FILE,
					2707,
					0,
					setup->bitmap_group->sequences.count - 1);
			}

			setup->sequence_index = (short)PIN(inherited_geometry->sequence_index, 0, setup->bitmap_group->sequences.count - 1);
		}
	}
	else
	{
		setup->sequence_index = 0;
	}

	setup->sprite_index = 0;

	if (radius_modifier == 0.0f)
	{
		radius_modifier = 1.0f;
	}

	if (!inherited_geometry->valid)
	{
		inherited_geometry->radius_fraction = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 2737, 0.0f, 1.0f);
	}

	setup->radius = ((definition->radius_upper_bounds - definition->radius_lower_bounds) * inherited_geometry->radius_fraction + definition->radius_lower_bounds) * radius_modifier;

	if (setup->bitmap_group->type == _bitmap_group_type_sprites &&
		decal_sprite_get_bounds(definition, setup->sequence_index, 0, setup->radius, &setup->sprite_bounds, &setup->extent))
	{
		setup->sequence = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2754, setup->bitmap_group)->sequences, setup->sequence_index, bitmap_group_sequence);
		setup->sprite = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2755, setup->sequence)->sprites, setup->sprite_index, bitmap_group_sprite);
		match_assert(THIS_FILE, 2756, setup->sprite);
		setup->bitmap_index = setup->sprite->bitmap_index;
	}
	else
	{
		real aspect_ratio = 1.0f;

		if (TEST_BIT(definition->flags, _decal_definition_preserve_aspect_bit))
		{
			bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2767, setup->bitmap_group)->bitmaps, setup->bitmap_index, bitmap_data);

			match_assert(THIS_FILE, 2768, bitmap);

			aspect_ratio = (real)bitmap->height / (real)bitmap->width;
		}

		setup->extent.x0 = -setup->radius;
		setup->extent.y0 = -setup->radius * aspect_ratio;
		setup->extent.x1 = setup->radius;
		setup->extent.y1 = setup->radius * aspect_ratio;
		setup->sprite_bounds.y0 = 0.0f;
		setup->sprite_bounds.x0 = 0.0f;
		setup->sprite_bounds.y1 = 1.0f;
		setup->sprite_bounds.x1 = 1.0f;
	}

	if (!permanent && !texture_cache_bitmap_load(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2783, setup->bitmap_group)->bitmaps, setup->bitmap_index, bitmap_data), 0.0f))
	{
		result = false;
	}

	if (result)
	{
		decal_projection_create(&setup->basis, &setup->extent, &setup->projection);
		if (editor_geometry)
		{
			for (short vertex_index = 0; vertex_index < VERTICES_PER_DECAL_QUAD; vertex_index++)
			{
				real_vector2d vector;
				real u;
				real v;
				real_point3d position;

				vector_from_points2d(&setup->projection.decal_points2d[0], &setup->projection.decal_points2d[vertex_index], &vector);
				u = cross_product2d(&vector, &setup->projection.texture_v_axis) * setup->projection.texture_scale;
				v = -setup->projection.texture_scale * cross_product2d(&vector, &setup->projection.texture_u_axis);
				u = PIN((setup->sprite_bounds.x1 - setup->sprite_bounds.x0) * u + setup->sprite_bounds.x0, 0.0f, 1.0f);
				v = PIN((setup->sprite_bounds.y1 - setup->sprite_bounds.y0) * v + setup->sprite_bounds.y0, 0.0f, 1.0f);
				editor_geometry->texcoords[vertex_index].x = u;
				editor_geometry->texcoords[vertex_index].y = v;
				project_point2d(&setup->projection.decal_points2d[vertex_index], &collision->plane, setup->projection.axis, setup->projection.sign, &position);
				point_from_line3d(&position, &collision->plane.n, rasterizer_debug_options.decal_z_geometry_offset, &editor_geometry->positions[vertex_index]);
			}

			editor_geometry->sequence = setup->sequence;
			editor_geometry->sprite = setup->sprite;
			editor_geometry->bitmap_index = setup->bitmap_index;
		}
		setup->projection_bounds.x0 = setup->projection_bounds.x1 = setup->basis.up.i;
		setup->projection_bounds.y0 = setup->projection_bounds.y1 = setup->basis.up.j;
		setup->projection_bounds.z0 = setup->projection_bounds.z1 = setup->basis.up.k;
	}

	return result;
}

bool decal_sprite_get_bounds(
	decal_definition const *definition,
	short sequence_index,
	short sprite_index,
	real radius,
	real_rectangle2d *sprite_bounds,
	real_rectangle2d *extent)
{
	match_assert(THIS_FILE, 335, definition);
	match_assert(THIS_FILE, 336, sequence_index>=0);
	match_assert(THIS_FILE, 337, sprite_index>=0);
	match_assert(THIS_FILE, 338, sprite_bounds);
	match_assert(THIS_FILE, 339, extent);

	if (definition->shader.map.index != NONE)
	{
		bitmap_group const *bitmap_group = bitmap_group_get(definition->shader.map.index);

		match_assert(THIS_FILE, 344, bitmap_group);

		if (sequence_index < bitmap_group->sequences.count)
		{
			bitmap_group_sequence const *sequence = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 348, bitmap_group)->sequences, sequence_index, bitmap_group_sequence);

			if (sprite_index < sequence->sprites.count)
			{
				bitmap_group_sprite const *sprite = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 352, sequence)->sprites, sprite_index, bitmap_group_sprite);

				if (sprite->bitmap_index < bitmap_group->bitmaps.count)
				{
					bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 356, bitmap_group)->bitmaps, sprite->bitmap_index, bitmap_data);
					real aspect_ratio = 1.0f;

					*sprite_bounds = sprite->bounds;

					if (TEST_BIT(definition->flags, _decal_definition_preserve_aspect_bit))
					{
						aspect_ratio = (sprite->bounds.x1 - sprite->bounds.x0) / (sprite->bounds.y1 - sprite->bounds.y0);
						aspect_ratio *= (real)bitmap->height / (real)bitmap->width;
					}

					{
						real scale = radius / definition->runtime_maximum_sprite_extent;
						real x_scale = (real)bitmap->width * scale;
						real y_scale = (real)bitmap->height * scale * aspect_ratio;

						extent->x0 = (-sprite->registration_point.x) * x_scale;
						extent->x1 = (-sprite->registration_point.x + sprite->bounds.x1 - sprite->bounds.x0) * x_scale;
						extent->y0 = (-sprite->registration_point.y) * y_scale;
						extent->y1 = (-sprite->registration_point.y + sprite->bounds.y1 - sprite->bounds.y0) * y_scale;
					}

					return true;
				}
			}
		}
	}

	return false;
}

void decal_projection_create(
	real_matrix4x3 const *basis,
	real_rectangle2d const *extent,
	decal_projection *projection)
{
	real_point3d decal_point;

	match_assert(THIS_FILE, 1369, basis);
	match_assert(THIS_FILE, 1370, projection);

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

	if (magnitude_squared2d(&projection->texture_u_axis) > _real_epsilon &&
		magnitude_squared2d(&projection->texture_v_axis) > _real_epsilon)
	{
		projection->texture_scale = 1.0f / cross_product2d(&projection->texture_u_axis, &projection->texture_v_axis);
	}
	else
	{
		projection->texture_scale = 0.0f;
	}
}

void decal_new_attach_to_surface(
	collision_bsp const *bsp,
	long definition_index,
	collision_result const *collision,
	decal_geometry *geometry,
	decal_new_setup *setup)
{
	decal_definition const *definition = decal_definition_get(definition_index);

	match_assert(THIS_FILE, 2865, definition);

	long surface_queue[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
	short surface_queue_read_index = 0;
	short surface_queue_write_index = 0;
	long deviant_surface_list[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
	short deviant_surface_count;

	geometry->decal_surface_count = 0;
	geometry->decal_vertex_count = 0;
	surface_queue[surface_queue_write_index++] = collision->surface_index;
	deviant_surface_count = 0;

	while (surface_queue_read_index < surface_queue_write_index)
	{
		long surface_index;

		match_assert(THIS_FILE, 2887, surface_queue_read_index<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
		match_assert(THIS_FILE, 2888, surface_queue_write_index<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);

		surface_index = surface_queue[surface_queue_read_index++];
		decal_clip_to_surface(
			bsp,
			&setup->projection,
			geometry,
			surface_index,
			true,
			setup->radius,
			definition->type,
			surface_queue,
			&surface_queue_write_index,
			deviant_surface_list,
			&deviant_surface_count);
	}

	if (decal_wrap_parameters[definition->type].wrap)
	{
		short remaining_deviant_surface_count = deviant_surface_count;

		while (remaining_deviant_surface_count > 0)
		{
			long deviant_surface_bunch[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
			short deviant_surface_bunch_size = 0;
			short deviant_surface_index;

			for (deviant_surface_index = 0; !deviant_surface_bunch_size && deviant_surface_index < deviant_surface_count; deviant_surface_index++)
			{
				long surface_index1 = deviant_surface_list[deviant_surface_index];

				if (surface_index1 != NONE)
				{
					collision_surface const *surface1 = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index1, collision_surface);
					real_plane3d surface_plane1;
					short other_deviant_surface_index;

					bsp3d_get_plane_from_designator(&bsp->bsp3d, surface1->plane_designator, &surface_plane1);
					match_assert(THIS_FILE, 2934, deviant_surface_bunch_size<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
					deviant_surface_bunch[deviant_surface_bunch_size++] = surface_index1;
					deviant_surface_list[deviant_surface_index] = NONE;

					for (other_deviant_surface_index = deviant_surface_index + 1; other_deviant_surface_index < deviant_surface_count; other_deviant_surface_index++)
					{
						long surface_index2 = deviant_surface_list[other_deviant_surface_index];

						if (surface_index2 != NONE)
						{
							collision_surface const *surface2 = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index2, collision_surface);
							real_plane3d surface_plane2;
							real surface_angle;

							bsp3d_get_plane_from_designator(&bsp->bsp3d, surface2->plane_designator, &surface_plane2);
							surface_angle = angle_between_normals3d(&surface_plane1.n, &surface_plane2.n);

							if (surface_angle <= k_degrees_to_radians * decal_wrap_parameters[definition->type].minimum_wrap_angle &&
								decal_surface_to_plane_distance(bsp, surface_index2, &surface_plane1) < setup->radius * 0.05f &&
								decal_surface_to_plane_distance(bsp, surface_index1, &surface_plane2) < setup->radius * 0.05f)
							{
								match_assert(THIS_FILE, 2959, deviant_surface_bunch_size<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
								deviant_surface_bunch[deviant_surface_bunch_size++] = surface_index2;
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
							collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);
							long edge_index = surface->first_edge_index;

							do
							{
								collision_edge const *structure_edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge);
								bool surface_edge_reversed = structure_edge->surface_indices[1] == surface_index;
								collision_vertex const *vertex1 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, structure_edge->vertex_indices[!surface_edge_reversed], collision_vertex);
								collision_vertex const *vertex2 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, structure_edge->vertex_indices[surface_edge_reversed], collision_vertex);
								real distance1 = fabs(plane3d_distance_to_point(&setup->projection.plane, &vertex1->point));
								real distance2 = fabs(plane3d_distance_to_point(&setup->projection.plane, &vertex2->point));

								if (distance1 > distance2)
								{
									real swap = distance1;

									distance1 = distance2;
									distance2 = swap;
								}

								if (closest_surface_index == NONE || (distance1 <= closest_distance1 && distance2 <= closest_distance2))
								{
									bsp3d_get_plane_from_designator(&bsp->bsp3d, surface->plane_designator, &closest_plane);
									closest_distance1 = distance1;
									closest_distance2 = distance2;
									closest_vertex1 = vertex1->point;
									closest_vertex2 = vertex2->point;
									closest_surface_index = surface_index;
								}

								edge_index = structure_edge->edge_indices[surface_edge_reversed];
							}
							while (edge_index != surface->first_edge_index);
						}

						match_assert(THIS_FILE, 3030, closest_surface_index!=NONE);

						{
							real_vector3d wrap_axis;

							vector_from_points3d(&closest_vertex1, &closest_vertex2, &wrap_axis);

							if (normalize3d(&wrap_axis) > 0.0f)
							{
								real sign = triple_product3d(&closest_plane.n, &setup->projection.plane.n, &wrap_axis) < 0.0f ? 1.0f : -1.0f;
								real wrap_angle = angle_between_normals3d(&closest_plane.n, &setup->projection.plane.n) * sign;
								real_matrix4x3 wrap_rotation;
								real_matrix4x3 wrap_basis;

								matrix4x3_rotation_from_axis_and_angle(&wrap_rotation, &wrap_axis, sine(wrap_angle), cosine(wrap_angle));
								wrap_basis.position.x = setup->basis.position.x - closest_vertex1.x;
								wrap_basis.position.y = setup->basis.position.y - closest_vertex1.y;
								wrap_basis.position.z = setup->basis.position.z - closest_vertex1.z;
								matrix4x3_transform_point(&wrap_rotation, &wrap_basis.position, &wrap_basis.position);
								matrix4x3_transform_normal(&wrap_rotation, &setup->basis.forward, &wrap_basis.forward);
								matrix4x3_transform_normal(&wrap_rotation, &setup->basis.left, &wrap_basis.left);
								matrix4x3_transform_normal(&wrap_rotation, &setup->basis.up, &wrap_basis.up);
								wrap_basis.position.x = wrap_basis.position.x + closest_vertex1.x;
								wrap_basis.position.y = wrap_basis.position.y + closest_vertex1.y;
								wrap_basis.position.z = wrap_basis.position.z + closest_vertex1.z;
								wrap_basis.scale = 1.0f;
								decal_projection_create(&wrap_basis, &setup->extent, &wrap_projection);
								setup->projection_bounds.x0 = MIN(wrap_basis.up.i, setup->projection_bounds.x0);
								setup->projection_bounds.x1 = MAX(wrap_basis.up.i, setup->projection_bounds.x1);
								setup->projection_bounds.y0 = MIN(wrap_basis.up.j, setup->projection_bounds.y0);
								setup->projection_bounds.y1 = MAX(wrap_basis.up.j, setup->projection_bounds.y1);
								setup->projection_bounds.z0 = MIN(wrap_basis.up.k, setup->projection_bounds.z0);
								setup->projection_bounds.z1 = MAX(wrap_basis.up.k, setup->projection_bounds.z1);
							}
							else
							{
								error(_error_silent, "### ERROR decals: failed to wrap decal around edge -- tell Bernie!!");
								wrap_projection = setup->projection;
							}
						}

						for (bunch_index = 0; bunch_index < deviant_surface_bunch_size; bunch_index++)
						{
							long surface_index = deviant_surface_bunch[bunch_index];

							decal_clip_to_surface(
								bsp,
								&wrap_projection,
								geometry,
								surface_index,
								false,
								setup->radius,
								definition->type,
								NULL,
								NULL,
								NULL,
								NULL);
						}

						remaining_deviant_surface_count -= deviant_surface_bunch_size;
					}
				}
			}
		}
	}
}

static real decal_surface_to_plane_distance(collision_bsp const *bsp, long surface_index, real_plane3d const *plane)
{
	collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);
	real minimum_plane_distance = k_real_max;

	match_assert(THIS_FILE, 1338, surface);

	long edge_index = surface->first_edge_index;

	do
	{
		collision_edge const *surface_edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge);

		match_assert(THIS_FILE, 1346, surface_edge);

		bool surface_edge_reversed = surface_edge->surface_indices[1] == surface_index;
		collision_vertex const *surface_vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, surface_edge->vertex_indices[!surface_edge_reversed], collision_vertex);
		real distance = fabs(plane3d_distance_to_point(plane, &surface_vertex->point));

		minimum_plane_distance = MIN(distance, minimum_plane_distance);
		edge_index = surface_edge->edge_indices[surface_edge_reversed];
	}
	while (edge_index != surface->first_edge_index);

	return minimum_plane_distance;
}

void decal_clip_to_surface(
	collision_bsp const *bsp,
	decal_projection const *projection,
	decal_geometry *geometry,
	long surface_index,
	bool update_queue,
	real radius,
	short type,
	long *surface_queue,
	short *surface_queue_write_index,
	long *deviant_surface_list,
	short *deviant_surface_count)
{
	match_assert(THIS_FILE, 1484, type>=0 && type<NUMBER_OF_DECAL_TYPES);

	if (surface_index != NONE)
	{
		short working_surface_queue_write_index;
		short working_deviant_surface_count;
		collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);
		real_plane3d surface_plane;
		real surface_angle;

		match_assert(THIS_FILE, 1496, projection);
		match_assert(THIS_FILE, 1497, geometry);

		if (update_queue)
		{
			match_assert(THIS_FILE, 1501, surface_queue);
			match_assert(THIS_FILE, 1502, surface_queue_write_index && *surface_queue_write_index>=0 && *surface_queue_write_index<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
			match_assert(THIS_FILE, 1503, deviant_surface_list);
			match_assert(THIS_FILE, 1504, deviant_surface_count && *deviant_surface_count>=0 && *deviant_surface_count<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);

			working_surface_queue_write_index = *surface_queue_write_index;
			working_deviant_surface_count = *deviant_surface_count;
		}

		match_assert(THIS_FILE, 1510, surface);

		bsp3d_get_plane_from_designator(&bsp->bsp3d, surface->plane_designator, &surface_plane);
		surface_angle = angle_between_normals3d(&surface_plane.n, &projection->plane.n);

		if (surface_angle <= k_degrees_to_radians * decal_wrap_parameters[type].minimum_wrap_angle &&
			decal_surface_to_plane_distance(bsp, surface_index, &projection->plane) < radius * 0.05f)
		{
			static real_point2d decal_points2d_temp[2][MAXIMUM_POINTS_PER_DECAL_SURFACE];
			long edge_index = surface->first_edge_index;
			short surface_vertex_index = 0;
			real_point2d surface_point2d;
			real_point2d surface_point2d_previous;
			real_point2d const *decal_points2d_in = projection->decal_points2d;
			short decal_vertex_count = VERTICES_PER_DECAL_QUAD;
			unsigned long clip_flags = 0;

			do
			{
				collision_edge const *surface_edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge);
				bool surface_edge_reversed = surface_edge->surface_indices[1] == surface_index;
				collision_vertex const *surface_vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, surface_edge->vertex_indices[!surface_edge_reversed], collision_vertex);
				real_plane2d surface_edge_plane;
				real_point2d *decal_points2d_out = decal_points2d_temp[surface_vertex_index & 1];

				if (surface_vertex_index == 0)
				{
					collision_vertex const *previous_surface_vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, surface_edge->vertex_indices[surface_edge_reversed], collision_vertex);

					project_point3d(&previous_surface_vertex->point, projection->axis, projection->sign, &surface_point2d_previous);
				}

				project_point3d(&surface_vertex->point, projection->axis, projection->sign, &surface_point2d);

				if (plane2d_from_points(&surface_edge_plane, &surface_point2d, &surface_point2d_previous))
				{
					bool clipped;

					decal_vertex_count = convex_polygon2d_clip_to_plane(
						decal_vertex_count,
						decal_points2d_in,
						&surface_edge_plane,
						MAXIMUM_POINTS_PER_DECAL_SURFACE,
						decal_points2d_out,
						&clip_flags,
						&clipped,
						0.0f);

					if (update_queue && clipped && working_surface_queue_write_index < MAXIMUM_DECAL_SURFACE_QUEUE_SIZE)
					{
						collision_vertex const *next_surface_vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, surface_edge->vertex_indices[surface_edge_reversed], collision_vertex);
						real_vector3d surface_edge_vector;
						bool intersects;

						vector_from_points3d(&surface_vertex->point, &next_surface_vertex->point, &surface_edge_vector);
						intersects = fast_vector_intersects_sphere(
							&surface_vertex->point,
							&surface_edge_vector,
							&projection->basis.position,
							radius * decal_wrap_parameters[type].radius_exclusion_multiplier);

						if (intersects)
						{
							long adjacent_surface_index = surface_edge->surface_indices[!surface_edge_reversed];

							for (short queue_index = 0; adjacent_surface_index != NONE && queue_index < working_surface_queue_write_index; queue_index++)
							{
								if (surface_queue[queue_index] == adjacent_surface_index)
								{
									adjacent_surface_index = NONE;
								}
							}

							if (adjacent_surface_index != NONE)
							{
								match_assert(THIS_FILE, 1634, working_surface_queue_write_index<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
								surface_queue[working_surface_queue_write_index++] = adjacent_surface_index;
							}
						}
					}
				}
				else
				{
					decal_vertex_count = 0;
				}

				decal_points2d_in = decal_points2d_out;
				edge_index = surface_edge->edge_indices[surface_edge_reversed];
				surface_vertex_index++;
				surface_point2d_previous = surface_point2d;
			}
			while (edge_index != surface->first_edge_index && decal_vertex_count > 0);

			if (decal_vertex_count >= k_vertices_per_triangle_count &&
				decal_vertex_count <= MAXIMUM_VERTICES_PER_DECAL - geometry->decal_vertex_count &&
				!TEST_FLAG(surface->flags, _collision_surface_two_sided_bit) &&
				!TEST_FLAG(surface->flags, _collision_surface_invisible_bit) &&
				!TEST_FLAG(surface->flags, _collision_surface_breakable_bit) &&
				!TEST_FLAG(surface->flags, _collision_surface_conveyor_bit))
			{
				match_assert(THIS_FILE, 1708, geometry->decal_surface_count<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
				geometry->decal_surface_indices[geometry->decal_surface_count] = surface_index;
				geometry->decal_surface_vertex_counts[geometry->decal_surface_count++] = decal_vertex_count;

				for (short decal_vertex_index = 0; decal_vertex_index < decal_vertex_count; decal_vertex_index++)
				{
					real_vector2d vector;
					real u;
					real v;

					vector_from_points2d(&projection->decal_points2d[0], &decal_points2d_in[decal_vertex_index], &vector);
					u = cross_product2d(&vector, &projection->texture_v_axis) * projection->texture_scale;
					v = -projection->texture_scale * cross_product2d(&vector, &projection->texture_u_axis);

					geometry->decal_vertices[geometry->decal_vertex_count].texcoord.x = u;
					geometry->decal_vertices[geometry->decal_vertex_count].texcoord.y = v;
					geometry->decal_vertices[geometry->decal_vertex_count].clipped = TEST_FLAG(clip_flags, decal_vertex_index);
					project_point2d(
						&decal_points2d_in[decal_vertex_index],
						&surface_plane,
						projection->axis,
						projection->sign,
						&geometry->decal_vertices[geometry->decal_vertex_count].position);

					if (!TEST_FLAG(clip_flags, decal_vertex_index))
					{
						point_from_line3d(
							&geometry->decal_vertices[geometry->decal_vertex_count].position,
							&surface_plane.n,
							rasterizer_debug_options.decal_z_geometry_offset,
							&geometry->decal_vertices[geometry->decal_vertex_count].position);
					}

					geometry->decal_vertex_count++;
				}
			}
		}
		else if (update_queue)
		{
			long edge_index = surface->first_edge_index;
			short surface_vertex_index = 0;

			do
			{
				collision_edge const *surface_edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge);
				bool surface_edge_reversed = surface_edge->surface_indices[1] == surface_index;
				collision_vertex const *surface_vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, surface_edge->vertex_indices[!surface_edge_reversed], collision_vertex);

				if (working_surface_queue_write_index < MAXIMUM_DECAL_SURFACE_QUEUE_SIZE)
				{
					collision_vertex const *next_surface_vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, surface_edge->vertex_indices[surface_edge_reversed], collision_vertex);
					real_vector3d surface_edge_vector;
					bool intersects;

					vector_from_points3d(&surface_vertex->point, &next_surface_vertex->point, &surface_edge_vector);
					intersects = fast_vector_intersects_sphere(
						&surface_vertex->point,
						&surface_edge_vector,
						&projection->basis.position,
						radius * decal_wrap_parameters[type].radius_exclusion_multiplier);

					if (intersects)
					{
						long adjacent_surface_index = surface_edge->surface_indices[!surface_edge_reversed];

						for (short queue_index = 0; adjacent_surface_index != NONE && queue_index < working_surface_queue_write_index; queue_index++)
						{
							if (surface_queue[queue_index] == adjacent_surface_index)
							{
								adjacent_surface_index = NONE;
							}
						}

						if (adjacent_surface_index != NONE)
						{
							match_assert(THIS_FILE, 1804, working_surface_queue_write_index<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
							surface_queue[working_surface_queue_write_index++] = adjacent_surface_index;
						}
					}
				}

				edge_index = surface_edge->edge_indices[surface_edge_reversed];
				surface_vertex_index++;
			}
			while (edge_index != surface->first_edge_index);

			if (surface_angle <= k_degrees_to_radians * decal_wrap_parameters[type].minimum_skip_angle &&
				working_deviant_surface_count < MAXIMUM_DECAL_SURFACE_QUEUE_SIZE)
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

unsigned long decal_compress_real_vector3d_to_int32_clamp(real_vector3d const *v)
{
	unsigned long i;
	unsigned long j;
	unsigned long k;

	match_assert(THIS_FILE, 3204, v);

	i = real_to_long_floor(PIN(v->i, -1.0f, 1.0f) * 1023.5f) & MASK(11);
	j = real_to_long_floor(PIN(v->j, -1.0f, 1.0f) * 1023.5f) & MASK(11);
	k = real_to_long_floor(PIN(v->k, -1.0f, 1.0f) * 511.5f) & MASK(10);

	return (k << 22) | (j << 11) | i;
}

long decal_new_reference_data_create(
	real_matrix4x3 const *matrix,
	long definition_index,
	collision_result const *collision,
	bool permanent,
	decal_geometry *decal_geometry,
	decal_new_setup const *setup,
	s_decal_inherited_geometry *inherited_geometry)
{
	match_assert(THIS_FILE, 3242, collision);
	match_assert(THIS_FILE, 3243, inherited_geometry);

	if (decal_geometry->decal_surface_count > 0 && decal_geometry->decal_vertex_count > 0 && collision->location.cluster_index != NONE)
	{
		decal_definition const *definition = (decal_definition const *)tag_get(DECAL_DEFINITION_TAG, definition_index);
		real_vector3d decal_offset = { 0.0f, 0.0f, 0.0f };
		short decal_quad_count = 0;
		short decal_surface_index;
		long cache_size;
		long cache_index;

		/* When its surfaces all face about the same way, the decal is moved away from them along their average normal. */
		if (setup->projection_bounds.x1 - setup->projection_bounds.x0 <= 0.5f &&
			setup->projection_bounds.y1 - setup->projection_bounds.y0 <= 0.5f &&
			setup->projection_bounds.z1 - setup->projection_bounds.z0 <= 0.5f)
		{
			set_real_vector3d(
				&decal_offset,
				setup->projection_bounds.x1 + setup->projection_bounds.x0,
				setup->projection_bounds.y1 + setup->projection_bounds.y0,
				setup->projection_bounds.z1 + setup->projection_bounds.z0);
			normalize3d(&decal_offset);
			scale_vector3d(&decal_offset, rasterizer_debug_options.decal_z_geometry_offset, &decal_offset);
		}

		for (decal_surface_index = 0; decal_surface_index < decal_geometry->decal_surface_count; decal_surface_index++)
		{
			match_assert(THIS_FILE, 3282, decal_geometry->decal_surface_vertex_counts[decal_surface_index]>=k_vertices_per_triangle_count);
			decal_quad_count += (decal_geometry->decal_surface_vertex_counts[decal_surface_index] - 1) / 2;
		}

		cache_size = decal_quad_count * sizeof(decal_vertex) * k_vertices_per_decal_quad;
		cache_index = rasterizer_decal_vertices_new(cache_size);

		if (cache_index != NONE)
		{
			long decal_index = decal_insert(cache_index, collision->location.cluster_index, definition->layer, NONE, NONE, permanent);

			if (decal_index != NONE)
			{
				decal_datum *decal = decal_get(decal_index);
				decal_vertex *decal_vertices = (decal_vertex *)rasterizer_decal_vertices_lock(cache_index, cache_size);

				if (decal_vertices)
				{
					decal_vertex decal_vertex_temp_cache[MAXIMUM_VERTICES_PER_DECAL];
					short vertex_index;
					short quad_index;
					real radius_squared = 0.0f;
					real brightness = 1.0f;

					if (definition->layer == _decal_layer_lit_alpha_blend_prelight || definition->layer == _decal_layer_lit_alpha_blend)
					{
						real_rgb_color lightmap_color;

						if (lightmap_sample_at_collision(collision, &lightmap_color))
						{
							brightness = real_rgb_color_brightness(&lightmap_color);
						}
					}

					for (vertex_index = 0; vertex_index < decal_geometry->decal_vertex_count; vertex_index++)
					{
						decal_vertex_internal const *vertex = &decal_geometry->decal_vertices[vertex_index];
						real_point2d texcoord;
						real_vector3d delta;
						short u;
						short v;

						texcoord.x = PIN((setup->sprite_bounds.x1 - setup->sprite_bounds.x0) * vertex->texcoord.x + setup->sprite_bounds.x0, 0.0f, 1.0f);
						texcoord.y = PIN((setup->sprite_bounds.y1 - setup->sprite_bounds.y0) * vertex->texcoord.y + setup->sprite_bounds.y0, 0.0f, 1.0f);
						u = (short)real_to_long_floor(PIN(texcoord.x * 32768.0f, 0.0f, 32767.0f) + 0.5f);
						v = (short)real_to_long_floor(PIN(texcoord.y * 32768.0f, 0.0f, 32767.0f) + 0.5f);
						match_assert(THIS_FILE, 3345, (u&0x8000)==0 && (v&0x8000)==0);
						decal_vertex_temp_cache[vertex_index].u = u;
						decal_vertex_temp_cache[vertex_index].v = v;
						decal_vertex_temp_cache[vertex_index].position.x = vertex->position.x + decal_offset.i;
						decal_vertex_temp_cache[vertex_index].position.y = vertex->position.y + decal_offset.j;
						decal_vertex_temp_cache[vertex_index].position.z = vertex->position.z + decal_offset.k;
						delta.i = decal_vertex_temp_cache[vertex_index].position.x - collision->point.x;
						delta.j = decal_vertex_temp_cache[vertex_index].position.y - collision->point.y;
						delta.k = decal_vertex_temp_cache[vertex_index].position.z - collision->point.z;

						if (vertex_index == 0)
						{
							radius_squared = magnitude_squared3d(&delta);
						}
						else
						{
							radius_squared = MAX(magnitude_squared3d(&delta), radius_squared);
						}
					}

					decal->position = collision->point;
					decal->creation_time = game_time_get();
					decal->bitmap_index = setup->bitmap_index;

					if (rasterizer_debug_options.decal_debug_draw_grid > 0)
					{
						decal->lifetime = 0.0f;
						decal->decay_time = 0.0f;
					}
					else
					{
						if (!inherited_geometry->valid)
						{
							inherited_geometry->lifetime_fraction = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 3389, 0.0f, 1.0f);
							inherited_geometry->decay_time_fraction = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 3390, 0.0f, 1.0f);
						}

						decal->lifetime = (definition->lifetime_upper_bounds - definition->lifetime_lower_bounds) * inherited_geometry->lifetime_fraction + definition->lifetime_lower_bounds;
						decal->decay_time = (definition->decay_time_upper_bounds - definition->decay_time_lower_bounds) * inherited_geometry->decay_time_fraction + definition->decay_time_lower_bounds;
					}

					decal->quad_count = decal_quad_count;
					decal->definition_index = definition_index;

					if (!inherited_geometry->valid)
					{
						inherited_geometry->color_fraction = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 3407, 0.0f, 1.0f);
					}

					{
						real_rgb_color decal_color;

						rgb_colors_interpolate(
							&decal_color,
							(definition->flags >> _decal_definition_color_interpolate_in_hsv_bit) & MASK(2),
							&definition->color_lower_bounds,
							&definition->color_upper_bounds,
							inherited_geometry->color_fraction);
						decal->color = real_rgb_color_to_pixel32(&decal_color);
					}

					DECAL_COLOR_SET_ALPHA(decal->color, UNSIGNED_CHAR_MAX);

					decal->triangle_count = 0;

					for (decal_surface_index = vertex_index = quad_index = 0; decal_surface_index < decal_geometry->decal_surface_count; decal_surface_index++)
					{
						short decal_surface_vertex_count = decal_geometry->decal_surface_vertex_counts[decal_surface_index];
						short decal_surface_vertex_index;

						match_assert(THIS_FILE, 3430, decal_surface_vertex_count>=k_vertices_per_triangle_count);

						for (decal_surface_vertex_index = 1; decal_surface_vertex_index + 1 < decal_surface_vertex_count; decal_surface_vertex_index += 2)
						{
							match_assert(THIS_FILE, 3434, decal_surface_vertex_index+1<decal_surface_vertex_count);

							long new_vertex_count = 0;

							decal_vertices[new_vertex_count++] = decal_vertex_temp_cache[vertex_index];
							decal_vertices[new_vertex_count++] = decal_vertex_temp_cache[vertex_index + decal_surface_vertex_index];
							decal_vertices[new_vertex_count++] = decal_vertex_temp_cache[vertex_index + decal_surface_vertex_index + 1];
							decal->triangle_count++;

							if (decal_surface_vertex_index + 2 < decal_surface_vertex_count)
							{
								decal_vertices[new_vertex_count++] = decal_vertex_temp_cache[vertex_index];
								decal_vertices[new_vertex_count++] = decal_vertex_temp_cache[vertex_index + decal_surface_vertex_index + 1];
								decal_vertices[new_vertex_count++] = decal_vertex_temp_cache[vertex_index + decal_surface_vertex_index + 2];
								decal->triangle_count++;
							}

							if (matrix)
							{
								for (long i = 0; i < new_vertex_count; i++)
								{
									matrix4x3_transform_point(matrix, &decal_vertices[i].position, &decal_vertices[i].position);
								}
							}

							decal_vertices += new_vertex_count;
							quad_index++;
						}

						vertex_index += decal_surface_vertex_count;
					}

					match_assert(THIS_FILE, 3472, quad_index==decal_quad_count);
					rasterizer_decal_vertices_unlock();

					inherited_geometry->valid = TEST_FLAG(definition->flags, _decal_definition_geometry_inherited_by_next_decal_in_chain_bit);
					definition_index = definition->next_decal_in_chain.index;

					if (rasterizer_debug_options.decal_debug_draw_grid > 0)
					{
						definition_index = NONE;
					}

					decal_new_create_slaves(collision, radius_squared, decal_index);
				}
				else
				{
					rasterizer_decal_vertices_delete(cache_index);
					definition_index = NONE;

					if (debug_decals)
					{
						error(_error_silent, "### WTF decals: failed to lock vertices");
					}
				}
			}
			else
			{
				rasterizer_decal_vertices_delete(cache_index);
				definition_index = NONE;

				if (debug_decals)
				{
					error(_error_silent, "### WTF decals: failed to insert decal (locked=%d, permanent=%d)", decal_globals->locked_count, decal_globals->permanent_count);
				}
			}
		}
		else
		{
			definition_index = NONE;

			if (debug_decals)
			{
				error(_error_silent, "### WTF decals: failed to allocate vertices (locked=%d, permanent=%d)", decal_globals->locked_count, decal_globals->permanent_count);
			}
		}
	}
	else
	{
		definition_index = NONE;
	}

	return definition_index;
}

static long decal_insert(long cache_index, short cluster_index, short layer, long next_decal_index, long master_decal_index, bool permanent)
{
	long decal_index = datum_new(global_decal_data);

	match_assert(THIS_FILE, 617, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert(THIS_FILE, 618, layer>=0 && layer<k_decal_layer_count);

	if (decal_index != NONE)
	{
		decal_datum *decal = decal_get(decal_index);

		decal->cache_index = cache_index;

		bool is_master = false;

		if (master_decal_index != NONE)
		{
			decal->master_decal_index = master_decal_index;

			decal_datum const *master_decal = decal_get(master_decal_index);
			bool locked = TEST_FLAG(master_decal->flags, _decal_locked_bit);

			if (locked)
			{
				SET_FLAG(decal->flags, _decal_locked_bit, true);
				decal_globals->locked_count++;
			}
			else
			{
				SET_FLAG(decal->flags, _decal_locked_bit, false);
			}
		}
		else
		{
			decal->master_decal_index = decal_index;
			is_master = true;
		}

		decal->next_slave_decal_index = NONE;
		rasterizer_decal_update_index(decal_index);

		if (permanent)
		{
			decal->flags = FLAG(_decal_permanent_bit);
			decal_globals->permanent_count++;
		}
		else if (_random(get_local_random_seed_address(), NULL, THIS_FILE, 658) * 100 < DECAL_LOCK_PROBABILITY * UNSIGNED_SHORT_MAX && is_master)
		{
			decal->flags = FLAG(_decal_locked_bit);
			decal_globals->locked_count++;
		}
		else
		{
			decal->flags = 0;
		}

		if (decal_globals->locked_count > DECAL_LOCK_UPPER_LIMIT && !unlock_decal())
		{
			datum_delete(global_decal_data, decal_index);
			return NONE;
		}

		decal_reinsert(decal_index, cluster_index, layer);
	}
	else
	{
		error(_error_silent, "### ERROR failed to insert decal");
		rasterizer_decal_clear_at_cache_index(cache_index);
	}

	return decal_index;
}

static bool unlock_decal(void)
{
	static bool locked_count_warning_issued = false;
	c_data_iterator<decal_datum> iterator;
	short loop_count = 0;

	iterator.begin(global_decal_data);

	while (decal_globals->locked_count > DECAL_LOCK_LOWER_LIMIT)
	{
		if (iterator.next())
		{
			decal_datum *decal = iterator.get_datum();

			if (decal->master_decal_index == iterator.get_index() &&
				!TEST_FLAG(decal->flags, _decal_permanent_bit) &&
				TEST_FLAG(decal->flags, _decal_locked_bit))
			{
				if (_random(get_local_random_seed_address(), NULL, THIS_FILE, 547) * 100 < DECAL_UNLOCK_PROBABILITY * UNSIGNED_SHORT_MAX || decal->base_cluster_index == NONE)
				{
					SET_FLAG(decal->flags, _decal_locked_bit, false);
					decal_globals->locked_count--;

					long slave_decal_index = decal->next_slave_decal_index;

					while (slave_decal_index != NONE)
					{
						decal_datum *slave_decal = decal_get(slave_decal_index);

						if (TEST_FLAG(slave_decal->flags, _decal_locked_bit))
						{
							SET_FLAG(slave_decal->flags, _decal_locked_bit, false);
							decal_globals->locked_count--;
						}

						slave_decal_index = slave_decal->next_slave_decal_index;
					}
				}
			}
		}
		else
		{
			iterator.begin(global_decal_data);

			if (++loop_count >= MAXIMUM_DECAL_UNLOCK_PASSES)
			{
				error(_error_silent, "### ERROR decals: failed to unlock decals during insert -- tell Bernie!!");
				return false;
			}
		}
	}

#ifdef DEBUG
	if (decal_globals->locked_count < 0 && !locked_count_warning_issued)
	{
		error(_error_silent, "### ERROR decals: locked count is invalid (#%d) -- tell Bernie!!", decal_globals->locked_count);
		locked_count_warning_issued = true;
	}
#endif

	return true;
}

static void decal_new_create_slaves(collision_result const *collision, real radius_squared, long master_decal_index)
{
	short cluster_indices[MAXIMUM_CLUSTERS_PER_STRUCTURE];
	long count = structure_clusters_in_sphere(
		collision->location.cluster_index,
		&collision->point,
		square_root(radius_squared),
		MAXIMUM_CLUSTERS_PER_STRUCTURE,
		cluster_indices,
		NULL);
	decal_datum *decal = decal_get(master_decal_index);

	for (long i = 0; i < count; i++)
	{
		long cluster_index = cluster_indices[i];

		if (cluster_index != collision->location.cluster_index)
		{
			long slave_decal_index = decal_insert_slave((short)cluster_index, master_decal_index);

			if (slave_decal_index != NONE)
			{
				decal->next_slave_decal_index = slave_decal_index;
				decal = decal_get(slave_decal_index);
			}
			else
			{
				break;
			}
		}
	}
}

static long decal_insert_slave(short cluster_index, long master_decal_index)
{
	long decal_index = datum_new(global_decal_data);

	match_assert(THIS_FILE, 694, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

	if (decal_index != NONE)
	{
		decal_datum *decal = decal_get(decal_index);
		decal_datum const *master_decal = decal_get(master_decal_index);
		short decal_identifier = decal->identifier;

		*decal = *master_decal;
		decal->identifier = decal_identifier;
		decal->master_decal_index = master_decal_index;
		decal->next_slave_decal_index = NONE;

		match_assert(THIS_FILE, 709, cluster_index!=master_decal->base_cluster_index);

		if (TEST_FLAG(master_decal->flags, _decal_permanent_bit))
		{
			decal_globals->permanent_count++;
		}

		if (TEST_FLAG(master_decal->flags, _decal_locked_bit))
		{
			decal_globals->locked_count++;
		}

		decal_reinsert(decal_index, cluster_index, master_decal->layer);
	}
	else
	{
		error(_error_silent, "### ERROR failed to insert decal");
	}

	return decal_index;
}

void render_debug_decal_recent_instances(void)
{
	if (debug_decals && decal_globals)
	{
		for (long i = 0; i < k_maximum_decal_recent_instances; i++)
		{
			s_decal_recent_instance const *instance = &decal_globals->recent_instances[i];

			if (instance->definition_index != 0 && instance->definition_index != NONE && instance->radius > 0.0f)
			{
				char s[512];

				csnzprintf(s, sizeof(s), "(%d) %s", instance->source, tag_name_strip_path(tag_get_name(instance->definition_index)));
				render_debug_string_at_point(&instance->position, s, global_real_argb_yellow);
				render_debug_sphere(true, &instance->position, instance->radius, global_real_argb_red);

				if (instance->source == _decal_source_nearby_instance || instance->source == _decal_source_nearby_structure)
				{
					render_debug_line(true, &instance->position, &instance->origin, global_real_argb_orange);
				}
			}
		}
	}
}

void render_debug_decals(void)
{
}
