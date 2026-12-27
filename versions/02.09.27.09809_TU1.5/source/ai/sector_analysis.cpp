/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_reference_frame.h"
#include "ai/firing_positions.h"
#include "ai/sector.h"
#include "ai/sector_analysis.h"
#include "ai/sector_geometry.h"
#include "math/real_math.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\ai\\sector_analysis.cpp"

static real const k_forward_cornering_firing_position_offset = 0.15f;
static real const k_sideways_cornering_firing_position_offset = 0.25f;

/* ---------- prototypes */

static bool runtime_leanable_wall_alignment(pathfinding_data *pf_data, long link_index, real_vector3d *alignment_out);

/* ---------- code */

bool firing_position_get_normal(firing_position_ref firing_position_index, real_vector3d *normal)
{
	bool result = false;
	firing_position_definition *firing_position = firing_position_ref_get_definition(firing_position_index);
	real_vector3d local_normal;

	if (TEST_BIT(firing_position->flags, _firing_position_dynamic_cover_bit))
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

static bool runtime_leanable_wall_alignment(pathfinding_data *pf_data, long link_index, real_vector3d *alignment_out)
{
	bool result = false;
	sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
	real_vector3d link_vector;

	match_assert(THIS_FILE, 1120, alignment_out);
	vector_from_points3d(
		&TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point,
		&TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point,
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

	match_assert(THIS_FILE, 1350, alignment->k == 0.0f);
	match_assert(THIS_FILE, 1351, point_out);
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
	match_assert_valid_real_normal3d(THIS_FILE, 1366, &side_ways);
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
