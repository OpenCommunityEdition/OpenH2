/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_reference_frame.h"
#include "ai/cl_engine.h"
#include "ai/firing_positions.h"
#include "ai/path_flying.h"
#include "ai/sector.h"
#include "ai/sector_analysis.h"
#include "ai/sector_environment_objects.h"
#include "ai/sector_geometry.h"
#include "ai/zone.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"

/* ---------- constants */

#define THIS_FILE "..\\ai\\sector_analysis.cpp"

static real const k_forward_cornering_firing_position_offset = 0.15f;
static real const k_sideways_cornering_firing_position_offset = 0.25f;

#ifdef TAG_BUILD
enum
{
	MAXIMUM_SECTORS_PER_BSP = UNSIGNED_SHORT_MAX - 1,
	MAXIMUM_WALL_BASES_PER_VERTEX = 2,
	k_firing_position_test_direction_count = 20,
	k_maximum_wall_height_iterations = 100
};

static real const k_minimum_leanable_wall_height = 0.35f;

/* ---------- types */

/* the links at the bases of walls that meet at a vertex */
struct wall_base_vertex
{
	short count;
	long link_indices[MAXIMUM_WALL_BASES_PER_VERTEX];
};
#endif

/* ---------- prototypes */

static bool runtime_leanable_wall_alignment(pathfinding_data *pf_data, long link_index, real_vector3d *alignment_out);
#ifdef TAG_BUILD
bool test_point_set_attachment(cs_point_set *point_set, short structure_bsp_index, structure_bsp *structure_bsp);
static long link_get_wall_sector(long link_index);
static bool wall_high_enough(long sector_index, real_point3d const *point);
static void mark_wall_base(long link_index);
static bool wall_leanable(long link_index, long wall_sector_index, bool *start_corner, bool *end_corner);
static void mark_leanable_walls(void);
static void mark_step_sectors(pathfinding_data *pf_data);
static void mark_threshold_links(pathfinding_data *pf_data);
static void create_breakable_surface_hints(pathfinding_data *pf_data);
static bool wall_base_vertex_add_link(wall_base_vertex *vertices, long vertex_count, long vertex_index, long link_index);
static bool wall_base_get_normal(pathfinding_data *pf_data, long link_index, real_vector3d *normal);
static void verify_leanable_corners(pathfinding_data *pf_data);
static void firing_position_classify(pathfinding_data *pf_data, firing_position_definition *firing_position, collision_result const *result);
bool pathfinding_attach_firing_position(pathfinding_data *pf_data, short zone_index, short firing_position_index);
#endif

/* ---------- code */

bool runtime_cornering_get_info(
	pathfinding_data *pf_data,
	long link_index,
	ai_point3d const *search_point,
	long search_sector_index,
	real_vector3d *target_vector,
	real_point3d *marker_point_out,
	real_vector3d *alignment_out,
	char *corner_out)
{
	bool found = false;
	real_vector3d alignment;
	real_point3d marker_point;

	if (link_index >= 0 && link_index < pf_data->sector_links.count && runtime_leanable_wall_alignment(pf_data, link_index, &alignment))
	{
		bool test_valid = true;
		real_vector3d local_target_vector;
		sector_link *link;
		real_point3d *p0;
		real_point3d *p1;
		real_vector3d link_vector;
		real length;

		if (target_vector != NULL)
		{
			ai_reference_frame_inverse_transform_vector(search_point->reference_frame, target_vector, &local_target_vector);
			if (dot_product3d(&local_target_vector, &alignment) < 0.0f)
			{
				test_valid = false;
			}
		}
		if (test_valid)
		{
			if (alignment_out != NULL)
			{
				*alignment_out = alignment;
			}
			link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
			p0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
			p1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
			vector_from_points3d(p0, p1, &link_vector);
			length = normalize3d(&link_vector);
			if (length > 0.0f)
			{
				bool left_corner = false;
				real_vector3d base_to_search_point;
				real t;

				vector_from_points3d(p0, &search_point->point, &base_to_search_point);
				t = dot_product3d(&base_to_search_point, &link_vector);
				t = PIN(t, 0.0f, length);
				{
					bool search_left = false;
					bool search_right = false;
					real_vector3d left;

					if (corner_out != NULL)
					{
						*corner_out = _action_corner_none;
					}
					left.i = alignment.j;
					left.j = -alignment.i;
					left.k = alignment.k;
					if (target_vector != NULL)
					{
						if (dot_product3d(&local_target_vector, &left) > 0.0f)
						{
							search_left = true;
							search_right = false;
						}
						else
						{
							search_left = false;
							search_right = true;
						}
					}
					else
					{
						search_left = true;
						search_right = true;
					}
					if (search_left)
					{
						if (t < 0.4f && TEST_BIT(link->flags, _sector_link_leanable_start_corner))
						{
							found = true;
							t = 0.0f;
						}
						if (found && corner_out != NULL)
						{
							*corner_out = _action_corner_left;
						}
						left_corner = true;
					}
					if (search_right)
					{
						if (length - t < 0.4f && TEST_BIT(link->flags, _sector_link_leanable_end_corner))
						{
							found = true;
							t = length;
						}
						if (found && corner_out != NULL)
						{
							*corner_out = _action_corner_right;
						}
						left_corner = false;
					}
				}
				point_from_line3d(p0, &link_vector, t, &marker_point);
				if (marker_point_out != NULL)
				{
					*marker_point_out = marker_point;
				}
			}
		}
	}
	return found;
}

#ifdef TAG_BUILD
/* Marks the bases of walls, and the edges that actors could fall from. */
void sector_analysis_begin(void)
{
	for (long link_index = 0; link_index < global_num_links; link_index++)
	{
		mark_wall_base(link_index);
	}
}

void sector_analysis_end(void)
{
	mark_leanable_walls();
}

void sector_analysis_store(pathfinding_data *pf_data)
{
	mark_step_sectors(pf_data);
	mark_threshold_links(pf_data);
	verify_leanable_corners(pf_data);
	create_breakable_surface_hints(pf_data);
}

static long link_get_wall_sector(long link_index)
{
	long wall_sector_index = NONE;
	link_constructor *link = link_constructor_get(link_index);
	sector_constructor *s0 = sector_constructor_get(link->sectors[0]);
	sector_constructor *s1 = sector_constructor_get(link->sectors[1]);

	if (TEST_MASK(s0->flags, _sector_wall_mask))
	{
		wall_sector_index = link->sectors[0];
	}
	else if (TEST_MASK(s1->flags, _sector_wall_mask))
	{
		wall_sector_index = link->sectors[1];
	}
	else if (link->intersection_sector_index != NONE && sector_floor(s0) && sector_floor(s1))
	{
		if (TEST_MASK(sector_constructor_get(link->intersection_sector_index)->flags, _sector_wall_mask))
		{
			wall_sector_index = link->intersection_sector_index;
		}
	}

	return wall_sector_index;
}

/* Goes up from the base of a wall, from one sector of the wall to the next. */
static bool wall_high_enough(long sector_index, real_point3d const *point)
{
	bool high_enough;
	bool test_again;
	real height = k_minimum_leanable_wall_height;
	short iteration_count = 0;
	real_point3d test_point = *point;

	do
	{
		path_collision_result result;
		long next_sector_index;

		if (sector_test_ray(&test_point, sector_index, global_up3d, height, &result, &next_sector_index))
		{
			if (result.collision)
			{
				test_again = false;
				high_enough = false;
				if (next_sector_index != NONE && TEST_MASK(sector_constructor_get(next_sector_index)->flags, _sector_wall_mask))
				{
					high_enough = true;
					test_again = true;
					height -= result.t;
					test_point = result.point;
					sector_index = next_sector_index;
				}
			}
			else
			{
				high_enough = true;
				test_again = false;
			}
		}
		else
		{
			high_enough = false;
			test_again = false;
		}

		iteration_count++;
		if (iteration_count > k_maximum_wall_height_iterations)
		{
			return false;
		}
	}
	while (test_again);

	return high_enough;
}

/* Low sectors between walkable ones are steps, and walkable. */
static void mark_step_sectors(pathfinding_data *pf_data)
{
	unsigned long step_sectors[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SECTORS_PER_BSP)];

	csmemset(step_sectors, 0, sizeof(step_sectors));

	for (long sector_index = 0; sector_index < pf_data->sectors.count; sector_index++)
	{
		sector *current_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);

		if (!sector_walkable(current_sector) &&
			!TEST_BIT(current_sector->flags, _sector_interior) &&
			(TEST_MASK(current_sector->flags, _sector_wall_mask) || sector_floor(current_sector)))
		{
			real minimum_z = k_real_max;
			real maximum_z = -k_real_max;
			short walkable_neighbor_count = 0;
			runtime_link_iterator iterator;
			sector_link *link;

			runtime_link_iterator_new(&iterator, pf_data, sector_index, false);
			while ((link = runtime_link_iterator_next(&iterator)) != NULL)
			{
				real_point3d *point = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, iterator.vertex_index, sector_vertex)->point;
				long other_sector_index;

				if (point->z > maximum_z)
				{
					maximum_z = point->z;
				}
				if (point->z < minimum_z)
				{
					minimum_z = point->z;
				}

				other_sector_index = link->sectors[0] == sector_index ? link->sectors[1] : link->sectors[0];
				if (other_sector_index >= 0 && other_sector_index < pf_data->sectors.count)
				{
					match_assert(THIS_FILE, 428, other_sector_index < MAXIMUM_SECTORS_PER_BSP);

					if (sector_walkable(TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, other_sector_index, sector)) &&
						!BIT_VECTOR_TEST_FLAG(step_sectors, other_sector_index))
					{
						walkable_neighbor_count++;
					}
				}
			}

			if (walkable_neighbor_count > 1 && maximum_z - minimum_z < 0.11f)
			{
				current_sector->flags |= FLAG(_sector_walkable) | FLAG(_sector_step);
				BIT_VECTOR_SET_FLAG(step_sectors, sector_index, true);
			}
		}
	}
}

static bool wall_base_vertex_add_link(wall_base_vertex *vertices, long vertex_count, long vertex_index, long link_index)
{
	bool success = false;

	if (vertex_index >= 0 && vertex_index < vertex_count)
	{
		wall_base_vertex *vertex = &vertices[vertex_index];

		if (vertex->count < MAXIMUM_WALL_BASES_PER_VERTEX)
		{
			vertex->link_indices[vertex->count] = link_index;
			vertex->count++;
			success = true;
		}
	}

	return success;
}

static void create_breakable_surface_hints(pathfinding_data *pf_data)
{
	for (long sector_index = 0; sector_index < pf_data->sectors.count; sector_index++)
	{
		sector *current_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);

		if (sector_breakable(current_sector))
		{
			sector_constructor *constructor = sector_constructor_get(sector_index);
			scenario *scenario = global_scenario_get();

			match_assert(THIS_FILE, 709, sector_breakable(constructor));
			match_assert(THIS_FILE, 710, !constructor->deleted);
			match_assert(THIS_FILE, 711, constructor->surface_index != NONE);
			match_assert(THIS_FILE, 712, TEST_BIT(constructor->flags, _sector_source_environment));

			if (constructor->source_object != NONE && environment_object_get_type(scenario, constructor->source_object) != NONE)
			{
				error(_error_silent, "AI WARNING: Breakable surfaces on pathfindable objects NOT supported");
			}
			else
			{
				long hint_index = create_hint(pf_data);

				if (hint_index != NONE)
				{
					pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);
					long instanced_geometry_index = NONE;

					if (constructor->source_object != NONE)
					{
						match_assert(THIS_FILE, 725, ENVIRONMENT_OBJECT_IS_POOP(scenario, constructor->source_object));
						instanced_geometry_index = environment_object_get_placement_index(scenario, constructor->source_object);
					}

					hint->type = _hint_type_breakable_floor;
					hint->breakable.surface_index = constructor->surface_index;
					hint->breakable.instanced_geometry_index = instanced_geometry_index;
					hint->next_hint = current_sector->hint_index;
					current_sector->hint_index = (short)hint_index;
				}
			}
		}
	}
}

/* A sector that actors do not walk on but can stand on. */
bool sector_is_perch(pathfinding_data *pf_data, firing_position_definition *firing_position, long sector_index)
{
	sector *current_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
	bool perch = false;

	if (!sector_walkable(current_sector) && TEST_BIT(current_sector->flags, _sector_aligned))
	{
		perch = true;
	}

	return perch;
}

/* Takes the sectors from the firing positions and the points of scripts, before new ones are made. */
void sector_analysis_clear(void)
{
	scenario *scenario = global_scenario_get();
	short zone_index;

	for (zone_index = 0; zone_index < scenario->ai_zones.count; zone_index++)
	{
		zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, zone_index, zone_definition);

		if (zone->runtime_structure_bsp_reference_index == global_structure_bsp_index)
		{
			for (short firing_position_index = 0; firing_position_index < zone->firing_points.count; firing_position_index++)
			{
				TAG_BLOCK_GET_ELEMENT(&zone->firing_points, firing_position_index, firing_position_definition)->sector_index = NONE;
			}
		}
	}

	if (scenario->cs_script_data.count > 0)
	{
		cs_script_data *script_data = cs_scenario_get_script_data(scenario);

		for (short point_set_index = 0; point_set_index < script_data->point_sets.count; point_set_index++)
		{
			cs_point_set *point_set = cs_get_point_set(point_set_index);

			if ((point_set->manual_bsp_index == NONE && test_point_set_attachment(point_set, global_structure_bsp_index, global_structure_bsp_get())) ||
				point_set->manual_bsp_index == global_structure_bsp_index)
			{
				for (short point_index = 0; point_index < point_set->point_data.count; point_index++)
				{
					TAG_BLOCK_GET_ELEMENT(&point_set->point_data, point_index, cs_point)->sector_index = NONE;
				}
			}
		}
	}
}

#endif

bool firing_position_get_normal(firing_position_ref firing_position_index, real_vector3d *normal)
{
	bool result = false;
	firing_position_definition *firing_position = firing_position_ref_get_definition(firing_position_index);
	real_vector3d local_normal;

	if (TEST_BIT(match_assert_return(THIS_FILE, 1096, firing_position)->flags, _firing_position_dynamic_cover_bit))
	{
		*normal = *global_up3d;
		result = true;
	}
	else
	{
		vector3d_from_euler_angles2d(&local_normal, &firing_position->normal);
		result = ai_reference_frame_transform_vector(firing_position->position.reference_frame, &local_normal, normal);
	}
	return result;
}

bool runtime_cornering_get_entry(
	long actor_index,
	ai_point3d const *search_point,
	long search_sector_index,
	real_point3d const *marker_point,
	real_vector3d const *alignment,
	short corner_type,
	bool open,
	ai_point3d *destination_point_out,
	long *destination_sector_index_out)
{
	long mode_name = NONE;
	bool result = false;

	switch (corner_type)
	{
	case _action_corner_left:
		mode_name = open ? _string_id_corner_open_left : _string_id_corner_cover_left;
		break;
	case _action_corner_right:
		mode_name = open ? _string_id_corner_open_right : _string_id_corner_cover_right;
		break;
	case _action_bunker:
		mode_name = open ? _string_id_bunker_open : _string_id_bunker_cover;
		break;
	default:
		break;
	}
	if (mode_name != NONE)
	{
		real_point3d destination_point;

		if (ai_hint_find_root_entry_point(
			actor_index,
			(string_id)mode_name,
			_string_id_enter,
			marker_point,
			alignment,
			&destination_point,
			NULL,
			NULL,
			NULL))
		{
			long destination_sector_index;

			destination_point.z = marker_point->z;
			if (sector_index_from_point_and_sector(
				&search_point->point,
				search_sector_index,
				&destination_point,
				&destination_sector_index))
			{
				if (destination_point_out != NULL)
				{
					destination_point_out->point = destination_point;
					destination_point_out->reference_frame = search_point->reference_frame;
				}
				if (destination_sector_index_out != NULL)
				{
					*destination_sector_index_out = destination_sector_index;
				}
				result = true;
			}
		}
	}
	return result;
}

#ifdef TAG_BUILD

/* Actors stand on a floor beside a wall: whether the wall rises from the link or falls from it. */
static void mark_wall_base(long link_index)
{
	link_constructor *link = link_constructor_get(link_index);

	if (!link->deleted && link->index != NONE && link->sectors[0] != NONE && link->sectors[1] != NONE)
	{
		sector_constructor *s0 = sector_constructor_get(link->sectors[0]);
		sector_constructor *s1 = sector_constructor_get(link->sectors[1]);
		long wall_sector_index = link_get_wall_sector(link_index);

		if (wall_sector_index != NONE && (sector_floor(s0) || sector_floor(s1)))
		{
			real_vector3d up_wall = *global_zero_vector3d;
			sector_constructor *wall_sector = sector_constructor_get(wall_sector_index);
			real_vector3d link_vector;

			if (link->sectors[0] == wall_sector_index)
			{
				vector_from_points3d(&vertex_constructor_get(link->index)->point, &vertex_constructor_get(link->index2)->point, &link_vector);
				if (normalize3d(&link_vector) > 0.0f)
				{
					cross_product3d(&wall_sector->normal, &link_vector, &up_wall);
				}
			}
			else if (link->sectors[1] == wall_sector_index)
			{
				vector_from_points3d(&vertex_constructor_get(link->index2)->point, &vertex_constructor_get(link->index)->point, &link_vector);
				if (normalize3d(&link_vector) > 0.0f)
				{
					cross_product3d(&wall_sector->normal, &link_vector, &up_wall);
				}
			}
			else
			{
				match_assert(THIS_FILE, 162, sector_floor(s0) && sector_floor(s1));
				up_wall = *global_up3d;
			}

			if (normalize3d(&up_wall) > 0.0f)
			{
				if (up_wall.k < 0.0f)
				{
					SET_BIT(link->flags, _sector_link_ledge, true);
				}
				else
				{
					SET_BIT(link->flags, _sector_link_wall_base, true);
				}
			}
		}
	}
}

/* Tests points along the base of a wall, from both of its ends. */
static bool wall_leanable(long link_index, long wall_sector_index, bool *start_corner, bool *end_corner)
{
	link_constructor *link = link_constructor_get(link_index);
	real_point3d *p0 = &vertex_constructor_get(link->index)->point;
	real_point3d *p1 = &vertex_constructor_get(link->index2)->point;
	real_vector3d link_vector;
	real_point3d test_point;
	real length;
	bool leanable;

	vector_from_points3d(p0, p1, &link_vector);
	length = normalize3d(&link_vector);

	if (length < 0.16f)
	{
		point_from_line3d(p0, &link_vector, length * 0.5f, &test_point);
		leanable = wall_high_enough(wall_sector_index, &test_point);
		if (leanable)
		{
			*start_corner = true;
			*end_corner = true;
		}
	}
	else
	{
		real test_length = length - 0.16f;
		real step_size = 0.0f;
		short step_count;
		short step_index;
		bool start_leanable = true;
		bool end_leanable = true;

		test_length = MIN(0.45f, test_length);
		step_count = (short)(test_length * 50.0f);
		if (step_count > 0)
		{
			step_size = test_length / step_count;
		}

		point_from_line3d(p0, &link_vector, 0.08f, &test_point);
		for (step_index = 0; step_index <= step_count; step_index++)
		{
			point_from_line3d(p0, &link_vector, step_index * step_size + 0.08f, &test_point);
			start_leanable = wall_high_enough(wall_sector_index, &test_point);
			if (!start_leanable)
			{
				break;
			}
		}
		if (start_leanable)
		{
			*start_corner = true;
		}

		for (step_index = 0; step_index <= step_count; step_index++)
		{
			point_from_line3d(p0, &link_vector, length - (step_index * step_size + 0.08f), &test_point);
			end_leanable = wall_high_enough(wall_sector_index, &test_point);
			if (!end_leanable)
			{
				break;
			}
		}
		if (end_leanable)
		{
			*end_corner = true;
		}

		leanable = start_leanable || end_leanable;
	}

	return leanable;
}

static void mark_leanable_walls(void)
{
	for (long link_index = 0; link_index < global_num_links; link_index++)
	{
		link_constructor *link = link_constructor_get(link_index);

		if (!link->deleted && link->index != NONE && TEST_BIT(link->flags, _sector_link_wall_base))
		{
			long wall_sector_index = link_get_wall_sector(link_index);

			if (wall_sector_index != NONE)
			{
				sector_constructor *s0 = sector_constructor_get(link->sectors[0]);
				sector_constructor *s1 = sector_constructor_get(link->sectors[1]);

				if (TEST_BIT(s0->flags ^ s1->flags, _sector_walkable))
				{
					bool end_corner;
					bool start_corner;

					if (!sector_walkable(s0))
					{
						long temp;

						temp = link->index;
						link->index = link->index2;
						link->index2 = temp;
						temp = link->links[0];
						link->links[0] = link->links[1];
						link->links[1] = temp;
						temp = link->sectors[0];
						link->sectors[0] = link->sectors[1];
						link->sectors[1] = temp;
						match_assert(THIS_FILE, 372, sector_walkable(sector_constructor_get(link->sectors[0])));
					}

					/* the original does not initialize them: they keep the values of the link before */
					if (wall_leanable(link_index, wall_sector_index, &start_corner, &end_corner))
					{
						SET_BIT(link->flags, _sector_link_leanable_wall, true);
						SET_BIT(link->flags, _sector_link_leanable_start_corner, start_corner);
						SET_BIT(link->flags, _sector_link_leanable_end_corner, end_corner);
					}
				}
			}
		}
	}
}

/* Whether actors can walk over a link. */
static __forceinline bool runtime_link_walkable(pathfinding_data *pf_data, sector_link *link)
{
	return sector_walkable(TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, link->sectors[0], sector)) &&
		sector_walkable(TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, link->sectors[1], sector));
}

/* A link is a threshold when on one of its sides no way leads around its ends. */
static void mark_threshold_links(pathfinding_data *pf_data)
{
	if (pf_data)
	{
		for (long link_index = 0; link_index < pf_data->sector_links.count; link_index++)
		{
			sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);

			if (link->sectors[0] < pf_data->sectors.count && link->sectors[1] < pf_data->sectors.count)
			{
				sector *s0 = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, link->sectors[0], sector);
				sector *s1 = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, link->sectors[1], sector);

				if (sector_walkable(s0) && sector_walkable(s1))
				{
					bool threshold = true;
					word cw_link_index = runtime_cw_link(pf_data, link_index, link->sectors[0]);
					word ccw_link_index = runtime_ccw_link(pf_data, link_index, link->sectors[0]);

					if (cw_link_index != UNSIGNED_SHORT_MAX && ccw_link_index != UNSIGNED_SHORT_MAX)
					{
						sector_link *cw_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, cw_link_index, sector_link);
						sector_link *ccw_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, ccw_link_index, sector_link);

						if (runtime_link_walkable(pf_data, cw_link) || runtime_link_walkable(pf_data, ccw_link))
						{
							long cw_link_index = runtime_cw_link(pf_data, link_index, link->sectors[1]);
							long ccw_link_index = runtime_ccw_link(pf_data, link_index, link->sectors[1]);

							if (cw_link_index == UNSIGNED_SHORT_MAX || ccw_link_index == UNSIGNED_SHORT_MAX)
							{
								threshold = false;
							}
							else
							{
								sector_link *cw_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, cw_link_index, sector_link);
								sector_link *ccw_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, ccw_link_index, sector_link);

								if (runtime_link_walkable(pf_data, cw_link) || runtime_link_walkable(pf_data, ccw_link))
								{
									threshold = false;
								}
							}
						}
					}

					SET_BIT(link->flags, _sector_link_threshold, threshold);
				}
			}
		}
	}
}

/* The other link at a vertex, when just two walls meet there. */
static inline long wall_base_vertex_get_other_link(wall_base_vertex const *vertex, long link_index)
{
	if (vertex->count == MAXIMUM_WALL_BASES_PER_VERTEX)
	{
		return vertex->link_indices[0] == link_index ? vertex->link_indices[1] : vertex->link_indices[0];
	}

	return NONE;
}

/* The direction from the walkable side of a link to the wall. */
static bool wall_base_get_normal(pathfinding_data *pf_data, long link_index, real_vector3d *normal)
{
	sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
	sector *s0 = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, link->sectors[0], sector);
	sector *s1 = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, link->sectors[1], sector);

	bool success = false;

	*normal = *global_zero_vector3d;

	if (sector_walkable(s0) != sector_walkable(s1))
	{
		real_point3d *p1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
		real_point3d *p0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
		real x = p1->x - p0->x;
		real y = p1->y - p0->y;

		if (sector_walkable(s0))
		{
			normal->i = -y;
			normal->j = x;
		}
		else if (sector_walkable(s1))
		{
			normal->i = y;
			normal->j = -x;
		}
		else
		{
			match_assert(THIS_FILE, 590, false);
		}

		if (normalize3d(normal) > 0.0f)
		{
			success = true;
		}
	}

	return success;
}

/* The end of a leanable wall is a corner only where the next wall turns away from it. */
static void verify_leanable_corners(pathfinding_data *pf_data)
{
	wall_base_vertex *vertices = (wall_base_vertex *)match_malloc(THIS_FILE, 602, pf_data->sector_vertices.count * sizeof(wall_base_vertex));
	long link_index;

	csmemset(vertices, 0, pf_data->sector_vertices.count * sizeof(wall_base_vertex));

	for (link_index = 0; link_index < pf_data->sector_links.count; link_index++)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);

		if (TEST_BIT(link->flags, _sector_link_wall_base))
		{
			wall_base_vertex_add_link(vertices, pf_data->sector_vertices.count, link->index, link_index);
			wall_base_vertex_add_link(vertices, pf_data->sector_vertices.count, link->index2, link_index);
		}
	}

	for (link_index = 0; link_index < pf_data->sector_links.count; link_index++)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
		real_vector3d normal;

		if (TEST_BIT(link->flags, _sector_link_leanable_wall) && wall_base_get_normal(pf_data, link_index, &normal))
		{
			real_vector3d link_vector;

			vector_from_points3d(
				&TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point,
				&TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point,
				&link_vector);

			if (TEST_BIT(link->flags, _sector_link_leanable_start_corner))
			{
				long other_link_index = wall_base_vertex_get_other_link(&vertices[link->index], link_index);
				real_vector3d other_normal;

				SET_BIT(link->flags, _sector_link_leanable_start_corner, false);
				if (other_link_index != NONE && wall_base_get_normal(pf_data, other_link_index, &other_normal) &&
					dot_product3d(&other_normal, &normal) < 0.75f && dot_product3d(&link_vector, &other_normal) < 0.0f)
				{
					SET_BIT(link->flags, _sector_link_leanable_start_corner, true);
				}
			}

			if (TEST_BIT(link->flags, _sector_link_leanable_end_corner))
			{
				long other_link_index = wall_base_vertex_get_other_link(&vertices[link->index2], link_index);
				real_vector3d other_normal;

				SET_BIT(link->flags, _sector_link_leanable_end_corner, false);
				if (other_link_index != NONE && wall_base_get_normal(pf_data, other_link_index, &other_normal) &&
					dot_product3d(&normal, &other_normal) < 0.75f && dot_product3d(&link_vector, &other_normal) > 0.0f)
				{
					SET_BIT(link->flags, _sector_link_leanable_end_corner, true);
				}
			}
		}
	}

	match_free(THIS_FILE, 694, vertices);
}

#endif

static bool runtime_leanable_wall_alignment(pathfinding_data *pf_data, long link_index, real_vector3d *alignment_out)
{
	bool result = false;
	sector_link *link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1119, pf_data)->sector_links, link_index, sector_link);
	real_vector3d link_vector;

	match_assert(THIS_FILE, 1122, alignment_out);

	match_assert(THIS_FILE, 1124, link);

	vector_from_points3d(
		&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1127, pf_data)->sector_vertices, link->index, sector_vertex)->point,
		&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1128, pf_data)->sector_vertices, link->index2, sector_vertex)->point,
		&link_vector);
	alignment_out->i = link_vector.j;
	alignment_out->j = -link_vector.i;
	alignment_out->k = 0.0f;
	if (normalize3d(alignment_out) > 0.0f)
	{
		result = true;
	}
	return result;
}

bool runtime_cornering_get_test_point(
	real_point3d const *point,
	real_vector3d const *alignment,
	long sector_index,
	short corner_type,
	bool open,
	real_point3d *point_out,
	long *sector_index_out)
{
	real_vector3d side_ways;

	match_assert(THIS_FILE, 1354, alignment->k == 0.0f);
	match_assert(THIS_FILE, 1355, point_out);
	if (open)
	{
		side_ways.i = -alignment->j;
		side_ways.j = alignment->i;
		side_ways.k = 0.0f;
	}
	else
	{
		side_ways.i = alignment->j;
		side_ways.j = -alignment->i;
		side_ways.k = 0.0f;
	}
	match_assert_valid_real_normal3d(THIS_FILE, 1370, &side_ways);
	point_from_line3d(point, alignment, -k_forward_cornering_firing_position_offset, point_out);
	switch (corner_type)
	{
	case _action_corner_left:
		point_from_line3d(point_out, &side_ways, -k_sideways_cornering_firing_position_offset, point_out);
		break;
	case _action_corner_right:
		point_from_line3d(point_out, &side_ways, k_sideways_cornering_firing_position_offset, point_out);
		break;
	default:
		break;
	}
	if (sector_index_out != NULL && sector_index != NONE)
	{
		sector_index_from_point_and_sector(point, sector_index, point_out, sector_index_out);
	}
	return true;
}

#ifdef TAG_BUILD

/* What a firing position is good for: whether it is open, at a wall, at a corner. */
static void firing_position_classify(pathfinding_data *pf_data, firing_position_definition *firing_position, collision_result const *result)
{
	firing_position->flags = 0;
	if (firing_position->position.reference_frame != NONE)
	{
		firing_position->flags = FLAG(_firing_position_mobile_bit);
	}

	if (firing_position->sector_index >= 0 && firing_position->sector_index < pf_data->sectors.count)
	{
		short blocked_count = 0;
		bool blocked[k_firing_position_test_direction_count];
		sector *current_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, firing_position->sector_index, sector);

		if (sector_walkable(current_sector))
		{
			for (short direction_index = 0; direction_index < k_firing_position_test_direction_count; direction_index++)
			{
				real angle = direction_index * (_pi / 10.0f);
				real_vector3d direction = *global_forward3d;
				path_collision_result collision;

				rotate_vector_about_axis(&direction, global_up3d, sine(angle), cosine(angle));
				blocked[direction_index] = false;

				pathfinding_test_ray2d(pf_data, &firing_position->position.point, firing_position->sector_index, NONE, &direction, 1.0f, &collision);
				if (collision.collision && collision.link_index != UNSIGNED_SHORT_MAX)
				{
					sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, collision.link_index, sector_link);

					if (!TEST_BIT(link->flags, _sector_link_ledge))
					{
						blocked[direction_index] = true;
						blocked_count++;

						if (TEST_BIT(link->flags, _sector_link_leanable_wall) &&
							!TEST_BIT(firing_position->flags, _firing_position_wall_lean_bit) &&
							collision.t < k_minimum_leanable_wall_height &&
							runtime_cornering_get_info(pf_data, collision.link_index, &firing_position->position, firing_position->sector_index, NULL, NULL, NULL, NULL))
						{
							SET_BIT(firing_position->flags, _firing_position_wall_lean_bit, true);
						}
					}
				}
			}
		}

		if (blocked_count == 0)
		{
			SET_BIT(firing_position->flags, _firing_position_open_bit, true);
		}
		else
		{
			bool closed = false;

			/* closed when it is blocked on two opposite sides, partial otherwise */
			for (short direction_index = 0; direction_index < k_firing_position_test_direction_count / 2; direction_index++)
			{
				if (blocked[direction_index] && blocked[direction_index + k_firing_position_test_direction_count / 2])
				{
					closed = true;
					break;
				}
			}

			if (closed)
			{
				SET_BIT(firing_position->flags, _firing_position_closed_bit, true);
			}
			else
			{
				SET_BIT(firing_position->flags, _firing_position_partial_bit, true);
			}
		}

		if (sector_is_perch(pf_data, firing_position, firing_position->sector_index))
		{
			SET_BIT(firing_position->flags, _firing_position_perch_bit, true);
		}

		if (sector_walkable(current_sector) && sector_floor(current_sector))
		{
			real_point3d position;

			ai_point_get_position(&firing_position->position, &position);
			if (fabs(position.z - result->point.z) < 0.05f)
			{
				SET_BIT(firing_position->flags, _firing_position_ground_bit, true);
			}
		}
	}
}

/* Finds the sector below a firing position, and the reference frame when the sector moves. */
bool pathfinding_attach_firing_position(pathfinding_data *pf_data, short zone_index, short firing_position_index)
{
	zone_definition *zone = zone_definition_get(zone_index);
	firing_position_definition *firing_position = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, firing_position_index, firing_position_definition);
	area_definition *area = NULL;
	collision_result result;
	real_point3d position;

	if (ai_reference_frame_verify(firing_position->position.reference_frame))
	{
		real_vector3d normal;

		if (firing_position->area_index >= 0 && firing_position->area_index < zone->areas.count)
		{
			area = TAG_BLOCK_GET_ELEMENT(&zone->areas, firing_position->area_index, area_definition);
		}

		ai_point_get_position(&firing_position->position, &position);
		{
			real_vector3d local_normal;

			vector3d_from_euler_angles2d(&local_normal, &firing_position->normal);
			if (!ai_reference_frame_transform_vector(firing_position->position.reference_frame, &local_normal, &normal))
			{
				normal = local_normal;
			}
		}

		if (area && TEST_FLAG(area->flags, 2))
		{
			firing_position->sector_index = NONE;
			firing_position->position.reference_frame = area->manual_reference_frame;
		}
		else
		{
			firing_position->sector_index = sector_index_from_point(pf_data, &position, &normal, &firing_position->position, result);
		}

		if (!ai_reference_frame_inverse_transform_point(firing_position->position.reference_frame, &position, &firing_position->position.point))
		{
			firing_position->position.reference_frame = NONE;
			firing_position->position.point = position;
		}

		if (firing_position->position.reference_frame != NONE)
		{
			real_vector3d local_normal;

			if (ai_reference_frame_inverse_transform_vector(firing_position->position.reference_frame, &normal, &local_normal))
			{
				euler_angles2d_from_vector3d(&firing_position->normal, &local_normal);
			}
		}

		firing_position_classify(pf_data, firing_position, &result);
	}
	else
	{
		firing_position->sector_index = NONE;
	}

	return true;
}

/* Gives firing positions, flight hints and the points of scripts their sectors. */
void structure_attach_sectors(void)
{
	scenario *scenario = global_scenario_get();
	pathfinding_data *pf_data = global_pathfinding_data_get();
	short zone_index;

	for (zone_index = 0; zone_index < scenario->ai_zones.count; zone_index++)
	{
		zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, zone_index, zone_definition);

		if (zone->runtime_structure_bsp_reference_index == global_structure_bsp_index)
		{
			for (short firing_position_index = 0; firing_position_index < zone->firing_points.count; firing_position_index++)
			{
				pathfinding_attach_firing_position(pf_data, zone_index, firing_position_index);
			}
		}
	}

	flight_hints_generate_area_references();

	if (scenario->cs_script_data.count > 0)
	{
		cs_script_data *script_data = cs_scenario_get_script_data(scenario);

		for (short point_set_index = 0; point_set_index < script_data->point_sets.count; point_set_index++)
		{
			cs_point_set *point_set = cs_get_point_set(point_set_index);

			if ((point_set->manual_bsp_index == NONE && test_point_set_attachment(point_set, global_structure_bsp_index, global_structure_bsp_get())) ||
				point_set->manual_bsp_index == global_structure_bsp_index)
			{
				for (short point_index = 0; point_index < point_set->point_data.count; point_index++)
				{
					cs_point *point = TAG_BLOCK_GET_ELEMENT(&point_set->point_data, point_index, cs_point);
					real_point3d position;

					ai_point_get_position(&point->position, &position);

					if (TEST_FLAG(point_set->flags, 0) && ai_reference_frame_verify(point_set->manual_reference_frame))
					{
						point->sector_index = NONE;
						point->position.reference_frame = point_set->manual_reference_frame;
					}
					else
					{
						point->sector_index = sector_index_from_point(pf_data, &position, &point->position);
					}

					if (ai_reference_frame_verify(point->position.reference_frame))
					{
						if (!ai_reference_frame_inverse_transform_point(point->position.reference_frame, &position, &point->position.point))
						{
							point->position.reference_frame = NONE;
							point->position.point = position;
						}
					}
					else
					{
						point->sector_index = NONE;
					}
				}
			}
		}
	}
}
#endif
