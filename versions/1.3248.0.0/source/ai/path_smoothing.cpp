#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_reference_frame.h"
#include "ai/path.h"
#include "ai/path_smoothing.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "cseries/profile.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\path_smoothing.cpp"

enum
{
	k_maximum_link_iterations = 50
};

static real const k_maximum_smoothed_path_length = 20.0f;

/* ---------- macros */

// path.h's sector_index_null compares against untyped NONE; matching the original
// unsigned short codegen requires casting NONE to t_type (static_cast<t_type>(NONE))
template<typename t_type>
inline bool sector_index_null_local(t_type sector_index);

// the assertions have the text of the whole expanded expression, so the argument is expanded before it becomes a string
#define EXPANDED_ASSERT_RETURN(line, pointer) match_assert_return(THIS_FILE, line, pointer)

#define SECTOR_PASSABLE_GET(line, sector_index) \
	TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, line, pf_data)->sectors, (sector_index), struct sector)

// the name is ours
#define SECTOR_PASSABLE(line, sector_index) \
	(!sector_index_null_local(sector_index) \
		&& TEST_BIT(EXPANDED_ASSERT_RETURN(line, SECTOR_PASSABLE_GET(line, sector_index))->flags, _sector_walkable) \
		&& (!TEST_BIT(EXPANDED_ASSERT_RETURN(line, SECTOR_PASSABLE_GET(line, sector_index))->flags, _sector_breakable) \
			|| !sector_broken(pf_data, SECTOR_PASSABLE_GET(line, sector_index))))

/* ---------- prototypes */

void find_tangent_point(real_point2d const *point, real_point2d const *center, real radius, bool clockwise, real_point2d *tangent_point);
void find_avoidance_point(real_point2d const *tangent_points, real_point2d const *center, real_point2d const *start_point, real radius, real_point2d *avoidance_point);
bool choose_turning_point(real_point2d const *start_point, real_point2d const *clockwise_turning_point, real_point2d const *counterclockwise_turning_point, real_point2d const *unobstructed_path_point, real_point2d const *obstructed_path_point);
bool find_turning_point(pathfinding_data const *pf_data, real_point2d const *p, real radius, long first_link_index, bool clockwise, bool ignore_broken_surfaces, real_point2d *result);

/* ---------- globals */

static profile_section ai_path_smoothing_section = { "ai_path_smoothing", NONE, true };

/* ---------- public code */

void path_smooth(
	path_state *state,
	short raw_step_count,
	path_step const *raw_steps,
	short *smoothed_step_count,
	path_step *smoothed_steps,
	bool *steps_finish_path);

/* ---------- private code */

void find_tangent_point(
	real_point2d const *point,
	real_point2d const *center,
	real radius,
	bool clockwise,
	real_point2d *tangent_point)
{
	real_vector2d center_to_point;
	vector_from_points2d(center, point, &center_to_point);

	real center_to_point_magnitude_squared = magnitude_squared2d(&center_to_point);

	real factor;
	if (center_to_point_magnitude_squared > 0.0f)
	{
		factor = radius / center_to_point_magnitude_squared;
	}
	else
	{
		factor = 0.0f;
	}

	real radical = center_to_point_magnitude_squared - radius * radius;
	if (radical > 0.0f)
	{
		radical = square_root(radical);

		real_point2d tangent_points[2];
		set_real_point2d(
			&tangent_points[0],
			(center_to_point.i * radius + center_to_point.j * radical) * factor + center->x,
			(center_to_point.j * radius - center_to_point.i * radical) * factor + center->y);
		set_real_point2d(
			&tangent_points[1],
			(center_to_point.i * radius - center_to_point.j * radical) * factor + center->x,
			(center_to_point.j * radius + center_to_point.i * radical) * factor + center->y);

		real_vector2d tangent_vectors[2];
		vector_from_points2d(point, &tangent_points[0], &tangent_vectors[0]);
		vector_from_points2d(point, &tangent_points[1], &tangent_vectors[1]);

		*tangent_point = tangent_points[(cross_product2d(&tangent_vectors[0], &tangent_vectors[1]) > 0.0f) != clockwise];
	}
	else
	{
		real_vector2d radius_vector;
		vector_from_points2d(center, point, &radius_vector);
		if (normalize2d(&radius_vector) == 0.0f)
		{
			radius_vector = *global_left2d;
		}
		point_from_line2d(center, &radius_vector, radius, tangent_point);
	}
}

void find_avoidance_point(
	real_point2d const *tangent_points,
	real_point2d const *center,
	real_point2d const *start_point,
	real radius,
	real_point2d *avoidance_point);

bool choose_turning_point(
	real_point2d const *start_point,
	real_point2d const *clockwise_turning_point,
	real_point2d const *counterclockwise_turning_point,
	real_point2d const *unobstructed_path_point,
	real_point2d const *obstructed_path_point);

bool find_turning_point(
	pathfinding_data const *pf_data,
	real_point2d const *p,
	real radius,
	long first_link_index,
	bool clockwise,
	bool ignore_broken_surfaces,
	real_point2d *result)
{
	long next_vertex_index;
	long first_vertex_index = NONE;
	long last_vertex_index = NONE;

	match_assert(THIS_FILE, 820, clockwise==true || clockwise==false);

	long link_index = first_link_index;

	while (true)
	{
		sector_link *collision_link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 825, pf_data)->sector_links, link_index, sector_link);
		match_assert(THIS_FILE, 826, collision_link);

		bool link_reversed = SECTOR_PASSABLE(827, collision_link->sectors[0]);

		long walkable_sector_index = collision_link->sectors[!link_reversed];
		if (!SECTOR_PASSABLE(831, walkable_sector_index))
		{
			return false;
		}

		sector *walkable_sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 836, pf_data)->sectors, walkable_sector_index, sector);

		if (last_vertex_index != NONE && collision_link->hint_index != NONE && pf_data->hints.count > 0)
		{
			pathfinding_hint_data *collision_hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, collision_link->hint_index, pathfinding_hint_data);
			sector_link *other_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, collision_hint->intersection.link_index, sector_link);
			long other_sector_index = other_link->sectors[other_link->sectors[1] != walkable_sector_index];
			if (!sector_index_null(other_sector_index))
			{
				sector *other_sector = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, other_sector_index, sector);
				if (TEST_BIT(match_assert_return(THIS_FILE, 848, other_sector)->flags, _sector_walkable)
					&& (!TEST_BIT(other_sector->flags, _sector_breakable) || !sector_broken(pf_data, other_sector)))
				{
					*result = *(real_point2d const *)&TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, last_vertex_index, sector_vertex)->point;
					return true;
				}
			}
		}

		{
			long i0;
			long i1;
			bool advance_to_next_vertex;

			if (link_reversed)
			{
				i0 = collision_link->index2;
				i1 = collision_link->index;
			}
			else
			{
				i0 = collision_link->index;
				i1 = collision_link->index2;
			}

			real_point2d const *e0 = (real_point2d const *)&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 875, pf_data)->sector_vertices, i0, sector_vertex)->point;
			real_point2d const *e1 = (real_point2d const *)&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 876, pf_data)->sector_vertices, i1, sector_vertex)->point;
			advance_to_next_vertex = false;

			real_point2d p_plus_r;
			real_point2d p_minus_r;
			real_vector2d e0e1;
			vector_from_points2d(e0, e1, &e0e1);

			{
				real_vector2d e0e1_perpendicular;
				set_real_vector2d(&e0e1_perpendicular, e0e1.j, -e0e1.i);
				normalize2d(&e0e1_perpendicular);

				point_from_line2d(p, &e0e1_perpendicular, radius, &p_plus_r);
				point_from_line2d(p, &e0e1_perpendicular, -radius, &p_minus_r);
			}

			real_vector2d p_plus_re0;
			vector_from_points2d(&p_plus_r, e0, &p_plus_re0);
			real_vector2d p_minus_re0;
			vector_from_points2d(&p_minus_r, e0, &p_minus_re0);

			if ((dot_product2d(&p_plus_re0, &e0e1) < 0.0f) == clockwise)
			{
				if (cross_product2d(&p_plus_re0, &e0e1) < 0.0f)
				{
					advance_to_next_vertex = true;
				}
			}

			if (cross_product2d(&p_minus_re0, &e0e1) < 0.0f)
			{
				advance_to_next_vertex = true;
			}

			if (first_vertex_index == NONE)
			{
				advance_to_next_vertex = true;
			}

			bool clockwise_vertex = (advance_to_next_vertex != link_reversed) == clockwise;
			if (clockwise_vertex)
			{
				next_vertex_index = collision_link->index2;
			}
			else
			{
				next_vertex_index = collision_link->index;
			}

			if (next_vertex_index == last_vertex_index)
			{
				*result = *(real_point2d const *)&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 936, pf_data)->sector_vertices, next_vertex_index, sector_vertex)->point;
				return true;
			}

			if (next_vertex_index == first_vertex_index)
			{
				return false;
			}

			if (first_vertex_index == NONE)
			{
				if (TEST_BIT(collision_link->flags, _sector_link_magic_hanging_link))
				{
					*result = *(real_point2d const *)&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 956, pf_data)->sector_vertices, next_vertex_index, sector_vertex)->point;
					return true;
				}
				first_vertex_index = next_vertex_index;
			}
		}

		if (!TEST_BIT(walkable_sector->flags, _sector_source_environment))
		{
			long hint_index = walkable_sector->hint_index;
			bool found_hint = false;

			while (hint_index != NONE && pf_data->hints.count > 0)
			{
				pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);
				if (hint->type == _hint_type_intersection)
				{
					long hint_link_index = hint->intersection.link_index;
					sector_link *hint_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, hint_link_index, sector_link);
					if (hint->intersection.adjacent_object_links[!clockwise] == link_index)
					{
						sector_link *environment_link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, hint->intersection.environment_link_index, sector_link);
						if (SECTOR_PASSABLE(995, environment_link->sectors[0])
							|| SECTOR_PASSABLE(996, environment_link->sectors[1]))
						{
							link_index = hint->intersection.environment_link_index;
							if (clockwise)
							{
								last_vertex_index = hint_link->index;
							}
							else
							{
								last_vertex_index = hint_link->index2;
							}
							first_vertex_index = NONE;
							found_hint = true;
							break;
						}
					}
				}
				hint_index = hint->next_hint;
			}

			if (found_hint)
			{
				continue;
			}
		}

		{
			short iterations = 0;
			long start_link_index = link_index;
			sector_link *first_link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1020, pf_data)->sector_links, start_link_index, sector_link);

			match_assert(THIS_FILE, 1021, first_link->index != static_cast<unsigned short>(NONE));

			while (true)
			{
				bool forward = next_vertex_index == collision_link->index2;
				long other_sector_index = collision_link->sectors[!forward];
				bool walkable;

				if (!sector_index_null(other_sector_index))
				{
					sector *other_sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1032, pf_data)->sectors, other_sector_index, sector);
					walkable = TEST_BIT(match_assert_return(THIS_FILE, 1033, other_sector)->flags, _sector_walkable)
						&& (!TEST_BIT(other_sector->flags, _sector_breakable) || !sector_broken(pf_data, other_sector));
				}
				else
				{
					walkable = false;
				}

				if (walkable == clockwise)
				{
					break;
				}

				link_index = collision_link->links[!forward];
				if (link_index == UNSIGNED_SHORT_MAX)
				{
					return false;
				}

				collision_link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1053, pf_data)->sector_links, link_index, sector_link);
				if (link_index == start_link_index)
				{
					return false;
				}

				match_assert(THIS_FILE, 1063, collision_link->index==next_vertex_index || collision_link->index2==next_vertex_index);

				iterations++;
				if (iterations > k_maximum_link_iterations)
				{
					return false;
				}
			}
		}

		last_vertex_index = next_vertex_index;
	}
}
