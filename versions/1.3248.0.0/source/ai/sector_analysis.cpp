#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\sector_analysis.cpp"

static real const k_forward_cornering_firing_position_offset = 0.15f;
static real const k_sideways_cornering_firing_position_offset = 0.25f;

/* ---------- prototypes */

bool runtime_leanable_wall_alignment(pathfinding_data *pf_data, long link_index, real_vector3d *alignment_out);

/* ---------- code */

__declspec(noinline) real normalize3d(real_vector3d *v);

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

bool runtime_leanable_wall_alignment(pathfinding_data *pf_data, long link_index, real_vector3d *alignment_out)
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
