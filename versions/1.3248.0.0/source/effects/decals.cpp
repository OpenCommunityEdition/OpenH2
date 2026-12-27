#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\decals.cpp"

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

bool decal_sprite_get_bounds(decal_definition const *definition, short sequence_index, short sprite_index, real radius, real_rectangle2d *sprite_bounds, real_rectangle2d *extent);
void decal_projection_create(real_matrix4x3 const *basis, real_rectangle2d const *extent, decal_projection *projection);
void decal_new_attach_to_surface(collision_bsp const *bsp, long definition_index, collision_result const *collision, decal_geometry *geometry, decal_new_setup *setup);
real decal_surface_to_plane_distance(collision_bsp const *bsp, long surface_index, real_plane3d const *plane);
void decal_clip_to_surface(collision_bsp const *bsp, decal_projection const *projection, decal_geometry *geometry, long surface_index, bool update_queue, real radius, short type, long *surface_queue, short *surface_queue_write_index, long *deviant_surface_list, short *deviant_surface_count);
void decal_set_first_decal_index(short cluster_index, short layer, long decal_index);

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

__declspec(noinline) real normalize2d(real_vector2d *v);
__declspec(noinline) real_point3d *project_point2d(real_point2d const *p2d, real_plane3d const *plane, short projection, bool sign, real_point3d *p3d);

void decals_update_indices(long game_state_proc_flags)
{
	match_assert(THIS_FILE, 738, global_decal_data);

	if (global_decal_data->valid)
	{
		c_data_iterator<decal_datum> decal_iterator;

		match_assert(THIS_FILE, 742, decal_globals);

		decal_iterator.begin(global_decal_data);
		while (decal_iterator.next())
		{
			long decal_index = decal_iterator.get_index();

			rasterizer_decal_update_index(decal_index);
		}
	}
}

void decals_dispose(void)
{
	global_decal_data = NULL;
	rasterizer_decals_dispose();
}

void decals_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 813, global_decal_data);
	match_assert(THIS_FILE, 814, decal_globals);

	rasterizer_decals_dispose_from_old_map();
	data_make_invalid(global_decal_data);
}

void decal_set_first_decal_index(short cluster_index, short layer, long decal_index)
{
	match_assert(THIS_FILE, 295, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert(THIS_FILE, 296, layer>=0 && layer<k_decal_layer_count);

	decal_globals->first_decal_indices[layer][cluster_index] = decal_index;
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

	match_assert(THIS_FILE, 1044, global_decal_data);

	if (global_decal_data->valid)
	{
		c_data_iterator<decal_datum> decal_iterator;

		match_assert(THIS_FILE, 1048, decal_globals);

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

long decal_get_first_decal_index(short cluster_index, short layer)
{
	match_assert(THIS_FILE, 1294, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert(THIS_FILE, 1295, layer>=0 && layer<k_decal_layer_count);

	return decal_globals->first_decal_indices[layer][cluster_index];
}

bool decal_sprite_get_bounds(
	decal_definition const *definition,
	short sequence_index,
	short sprite_index,
	real radius,
	real_rectangle2d *sprite_bounds,
	real_rectangle2d *extent)
{
	match_assert(THIS_FILE, 338, definition);
	match_assert(THIS_FILE, 339, sequence_index>=0);
	match_assert(THIS_FILE, 340, sprite_index>=0);
	match_assert(THIS_FILE, 341, sprite_bounds);
	match_assert(THIS_FILE, 342, extent);

	if (definition->shader.map.index != NONE)
	{
		bitmap_group const *bitmap_group = bitmap_group_get(definition->shader.map.index);

		match_assert(THIS_FILE, 347, bitmap_group);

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
	decal_projection *projection);

void decal_new_attach_to_surface(
	collision_bsp const *bsp,
	long definition_index,
	collision_result const *collision,
	decal_geometry *geometry,
	decal_new_setup *setup)
{
	decal_definition const *definition = decal_definition_get(definition_index);

	match_assert(THIS_FILE, 2917, definition);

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

		match_assert(THIS_FILE, 2939, surface_queue_read_index<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
		match_assert(THIS_FILE, 2940, surface_queue_write_index<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);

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
					match_assert(THIS_FILE, 2986, deviant_surface_bunch_size<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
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
								match_assert(THIS_FILE, 3011, deviant_surface_bunch_size<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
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

						match_assert(THIS_FILE, 3082, closest_surface_index!=NONE);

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

real decal_surface_to_plane_distance(collision_bsp const *bsp, long surface_index, real_plane3d const *plane)
{
	collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);
	real minimum_plane_distance = k_real_max;

	match_assert(THIS_FILE, 1343, surface);

	long edge_index = surface->first_edge_index;

	do
	{
		collision_edge const *surface_edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, collision_edge);

		match_assert(THIS_FILE, 1351, surface_edge);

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
	match_assert(THIS_FILE, 1489, type>=0 && type<NUMBER_OF_DECAL_TYPES);

	if (surface_index != NONE)
	{
		short working_surface_queue_write_index;
		short working_deviant_surface_count;
		collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, collision_surface);
		real_plane3d surface_plane;
		real surface_angle;

		match_assert(THIS_FILE, 1501, projection);
		match_assert(THIS_FILE, 1502, geometry);

		if (update_queue)
		{
			match_assert(THIS_FILE, 1506, surface_queue);
			match_assert(THIS_FILE, 1507, surface_queue_write_index && *surface_queue_write_index>=0 && *surface_queue_write_index<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
			match_assert(THIS_FILE, 1508, deviant_surface_list);
			match_assert(THIS_FILE, 1509, deviant_surface_count && *deviant_surface_count>=0 && *deviant_surface_count<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);

			working_surface_queue_write_index = *surface_queue_write_index;
			working_deviant_surface_count = *deviant_surface_count;
		}

		match_assert(THIS_FILE, 1515, surface);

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
				match_assert(THIS_FILE, 1713, geometry->decal_surface_count<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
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

void decal_update(long decal_index);
long find_instances_in_sphere(
	long center_cluster_index,
	real_point3d const *center,
	real radius,
	long exclusion_instance_index,
	long maximum_count,
	structure_instanced_geometry_instance const **instances);
bool decal_new_from_collision(
	collision_bsp const *bsp,
	real_matrix4x3 const *transform,
	long definition_index,
	collision_result const *collision,
	real_vector3d const *velocity,
	real radius_modifier,
	bool permanent,
	short forced_sequence_index,
	decal_editor_geometry *editor_geometry);


void decals_initialize(void)
{
	global_decal_data = data_new("decals", MAXIMUM_DECALS_PER_MAP, sizeof(decal_datum), 0, THIS_FILE, 762, g_gamestate_allocation);
	match_assert(THIS_FILE, 763, global_decal_data);

	decal_globals = (s_decal_globals *)game_state_malloc("decal globals", NULL, sizeof(s_decal_globals));
	match_malloc_assert(THIS_FILE, 765, decal_globals);

	rasterizer_decals_initialize();
	global_decal_geometry.decal_vertex_count = 0;
	global_decal_geometry.decal_surface_count = 0;
}

void decal_check(long decal_index, bool layer_check)
{
	decal_datum const *decal = decal_get(decal_index);

	if (decal->prev_decal_index != NONE)
	{
		short cluster_index = decal_get(decal->prev_decal_index)->base_cluster_index;
		short layer = decal_get(decal->prev_decal_index)->layer;

		match_assert(THIS_FILE, 273, cluster_index==decal->base_cluster_index);
		match_assert(THIS_FILE, 274, !layer_check || layer==decal->layer);
	}

	if (decal->next_decal_index != NONE)
	{
		short cluster_index = decal_get(decal->next_decal_index)->base_cluster_index;
		short layer = decal_get(decal->next_decal_index)->layer;

		match_assert(THIS_FILE, 282, cluster_index==decal->base_cluster_index);
		match_assert(THIS_FILE, 283, !layer_check || layer==decal->layer);
	}
}

__declspec(noinline) void decal_reinsert(long decal_index, short cluster_index, short layer)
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

void decals_dispose_from_old_structure_bsp(void)
{
	match_assert(THIS_FILE, 932, global_decal_data);

	structure_decals_dispose_from_old_structure_bsp();

	if (global_decal_data->valid)
	{
		short cluster_index;

		match_assert(THIS_FILE, 940, decal_globals);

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

					match_assert(THIS_FILE, 967, decal->base_cluster_index==cluster_index);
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


bool decal_update_master(long decal_index)
{
	static bool locked_count_warning_issued = false;
	decal_datum *decal = decal_get(decal_index);
	decal_definition const *definition;
	real elapsted_time = (real)(game_time_get() - decal->creation_time) * game_tick_length();
	bool deleted = false;

	match_assert(THIS_FILE, 438, decal->definition_index!=NONE);
	definition = decal_definition_get(decal->definition_index);
	DECAL_COLOR_SET_ALPHA(decal->color, UNSIGNED_CHAR_MAX);

	if (!TEST_BIT(decal->flags, _decal_permanent_bit))
	{
		if (decal->lifetime == 0.0f || elapsted_time < decal->lifetime)
		{
			if (decal->lifetime > 0.0f && decal->decay_time > 0.0f && decal->lifetime - elapsted_time < decal->decay_time)
			{
				real f = (decal->lifetime - elapsted_time) / decal->decay_time;

				match_assert(THIS_FILE, 454, f>=0.0f && f<=1.0f);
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
	match_assert(THIS_FILE, 1132, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

	if (global_decal_data->valid)
	{
		short layer;

		match_assert(THIS_FILE, 1138, decal_globals);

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

				match_assert(THIS_FILE, 1165, decal->base_cluster_index==cluster_index);

				if (TEST_BIT(decal->flags, _decal_permanent_bit) && decal->master_decal_index == decal_index)
				{
					long slave_decal_index;

					SET_BIT(decal->flags, _decal_permanent_bit, false);
					decal_globals->permanent_count--;
					match_assert(THIS_FILE, 1173, !TEST_BIT(decal->flags, _decal_locked_bit));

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

		match_assert(THIS_FILE, 1200, decal_globals->permanent_count>=0);
	}
}

void decal_new(long definition_index, real_point3d const *origin, real_vector3d const *velocity, real radius_modifier, bool permanent, short forced_sequence_index, decal_editor_geometry *editor_geometry, collision_result const *collision)
{
	if (decals_enabled)
	{
		decal_definition const *definition = decal_definition_get(definition_index);

		match_assert(THIS_FILE, 1939, definition);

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
			match_assert(THIS_FILE, 1964, origin);
			set_local_random_seed(*(unsigned long *)&origin->x ^ *(unsigned long *)&origin->y ^ *(unsigned long *)&origin->z ^ DECAL_LOCAL_RANDOM_SEED_SALT);
		}

		velocity_normalized = *velocity;
		normalize3d(&velocity_normalized);
		point_from_line3d(origin, &velocity_normalized, -0.01f, &origin_adjusted);

		collision_log_begin_user(THIS_FILE, 1980, _collision_user_decals);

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

		collision_log_end_user(THIS_FILE, 2289);

		if (permanent)
		{
			set_local_random_seed(local_random_seed);
		}
	}
}

void decal_update(long decal_index);


void decals_initialize_for_new_structure_bsp(void)
{
	match_assert(THIS_FILE, 850, global_decal_data);

	if (global_decal_data->valid)
	{
		long decal_index;
		long loop_count = 0;

		match_assert(THIS_FILE, 858, decal_globals);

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

			match_assert(THIS_FILE, 877, decal->base_cluster_index==NONE);
			match_assert(THIS_FILE, 878, decal->layer>=0 && decal->layer<k_decal_layer_count);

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
					match_assert(THIS_FILE, 899, decal_globals->first_disconnected_decal_index==decal_index);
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

void decal_delete(long decal_index)
{
	decal_datum *decal = decal_get(decal_index);
	long slave_decal_index = decal->next_slave_decal_index;

	match_assert(THIS_FILE, 1214, decal->master_decal_index==decal_index);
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

	match_assert(THIS_FILE, 1235, decal);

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
		match_assert(THIS_FILE, 1275, decal_globals->first_disconnected_decal_index==decal_index);
		decal_globals->first_disconnected_decal_index = decal->next_decal_index;
	}
	else
	{
		match_assert(THIS_FILE, 1280, decal_get_first_decal_index(decal->base_cluster_index, decal->layer)==decal_index);
		decal_set_first_decal_index(decal->base_cluster_index, decal->layer, decal->next_decal_index);
	}

	datum_delete(global_decal_data, decal_index);
}

void decal_update(long decal_index)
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
