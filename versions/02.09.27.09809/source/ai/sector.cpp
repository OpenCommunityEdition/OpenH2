/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_reference_frame.h"
#include "ai/sector.h"
#include "ai/sector_environment_objects.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "devices/device_machines.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_model_definitions.h"
#include "physics/collisions.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\ai\\sector.cpp"

enum
{
	k_maximum_runtime_link_iterations = 2000
};

/* ---------- types */

struct bsp2d_ref
{
	long bsp2d_node_index;
};

struct sector_bsp2d_node
{
	real_plane2d plane;
	long front_child;
	long back_child;
};

/* ---------- prototypes */

bsp2d_ref const *pathfinding_find_bsp2d_ref(pathfinding_data const *pf_data, long surface_index, long object_index, dword bsp_reference);
static long recursive_traverse_sector_bsp2d_node(long ref, real_point2d const *point, pathfinding_data const *pf_data);

/* ---------- code */

bool pathfinding_data_all_valid(long scenario_index)
{
	return pathfinding_data_valid(scenario_index, NONE);
}

bool pathfinding_data_valid(long scenario_index, short test_structure_index)
{
	scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
	bool valid = true;
	short bsp_index;

	for (bsp_index = 0; bsp_index < scenario->structure_bsp_references.count; bsp_index++)
	{
		if (test_structure_index == NONE || bsp_index == test_structure_index)
		{
			scenario_structure_bsp_reference *structure_ref = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, bsp_index, scenario_structure_bsp_reference);
			if (structure_ref->structure_bsp.index != NONE)
			{
				structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_ref->structure_bsp.index);
				pathfinding_data *pf_data = NULL;
				if (structure->pathfinding_data.count > 0)
				{
					pf_data = TAG_BLOCK_GET_ELEMENT(&structure->pathfinding_data, 0, pathfinding_data);
				}
				if (pf_data == NULL || structure->import_info_checksum != pf_data->structure_checksum)
				{
					valid = false;
					break;
				}
			}
		}
	}
	return valid;
}

bool pathfinding_data_generate_all(void)
{
	bool success = true;
	error(_error_silent, "### ERROR pathfinding generation unavailable in cache file build");
	success = false;
	return success;
}

bool pathfinding_data_generate(long scenario_index, short structure_index)
{
	bool success = false;
	error(_error_silent, "### ERROR pathfinding out of date, but pathfinding generation is unavailable in cache file build");
	return success;
}

long collision_surface_get_sector(long surface_index, long instanced_geometry_index, long object_index, dword bsp_reference, real_point3d const *point)
{
	pathfinding_data *pf_data = NULL;
	struct collision_bsp *collision_bsp = NULL;
	long sector_index;
	bool transform = false;
	real_matrix4x3 object_matrix;
	long type;

	sector_index = NONE;

	if (object_index != NONE)
	{
		type = _collision_result_object;
	}
	else if (instanced_geometry_index != NONE)
	{
		type = _collision_result_instanced_geometry;
	}
	else
	{
		type = _collision_result_structure;
	}

	pf_data = global_pathfinding_data_get();
	if (pf_data != NULL)
	{
		switch (type)
		{
		case _collision_result_structure:
			collision_bsp = global_collision_bsp_get();
			if (collision_bsp != NULL && surface_index != NONE)
			{
				bsp2d_ref const *bsp2d_ref = pathfinding_find_bsp2d_ref(pf_data, surface_index, object_index, bsp_reference);
				if (bsp2d_ref != NULL)
				{
					collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, surface_index, collision_surface);
					real_plane3d real_plane;
					real_point2d point2d;
					bool sign;
					short projection_axis;

					match_assert(THIS_FILE, 3016, !TEST_BIT(surface->flags, _collision_surface_invalid_bit));
					bsp3d_get_plane_from_designator((bsp3d const *)collision_bsp, surface->plane_designator, &real_plane);
					if (transform)
					{
						matrix4x3_transform_plane(&object_matrix, &real_plane, &real_plane);
					}
					projection_axis = projection_from_vector3d(&real_plane.n);
					sign = projection_sign_from_vector3d(&real_plane.n, projection_axis);
					project_point3d(point, projection_axis, sign, &point2d);
					sector_index = recursive_traverse_sector_bsp2d_node(bsp2d_ref->bsp2d_node_index, &point2d, pf_data);
				}
			}
			break;

		case _collision_result_object:
		{
			short object_ref_index = environment_object_get_object_ref_index(object_index);
			if (object_ref_index >= 0 && object_ref_index < pf_data->object_refs.count)
			{
				pathfinding_object_reference *obj_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, object_ref_index, pathfinding_object_reference);
				short bsp_index;
				for (bsp_index = 0; bsp_index < obj_ref->bsps.count; bsp_index++)
				{
					environment_object_bsp_reference *bsp_ref = TAG_BLOCK_GET_ELEMENT(&obj_ref->bsps, bsp_index, environment_object_bsp_reference);
					if (bsp_ref->bsp_reference == bsp_reference)
					{
						if (bsp_ref->first_sector_index == NONE)
						{
							sector_index = NONE;
						}
						else if (surface_index >= 0 && surface_index <= bsp_ref->last_sector_index - bsp_ref->first_sector_index)
						{
							sector_index = surface_index + bsp_ref->first_sector_index;
							if (sector_index < 0 || sector_index >= pf_data->sectors.count)
							{
								sector_index = NONE;
							}
						}
						else
						{
							error(_error_category_ai, _error_silent, "AI ERROR: surface index out of range for object bsp reference in collision_surface_get_sector");
							sector_index = NONE;
						}
						break;
					}
				}
			}
			break;
		}

		case _collision_result_instanced_geometry:
			if (instanced_geometry_index >= 0 && instanced_geometry_index < pf_data->instanced_geometry_refs.count)
			{
				instanced_geometry_reference *poop_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->instanced_geometry_refs, instanced_geometry_index, instanced_geometry_reference);
				short object_ref_index = poop_ref->environment_object_index;
				if (object_ref_index >= 0 && object_ref_index < pf_data->object_refs.count)
				{
					pathfinding_object_reference *object_ref = TAG_BLOCK_GET_ELEMENT(&pf_data->object_refs, object_ref_index, pathfinding_object_reference);
					if (object_ref->first_sector_index == NONE)
					{
						sector_index = NONE;
					}
					else if (surface_index >= 0 && surface_index <= object_ref->last_sector_index - object_ref->first_sector_index)
					{
						sector_index = object_ref->first_sector_index + surface_index;
						if (sector_index < 0 || sector_index >= pf_data->sectors.count)
						{
							sector_index = NONE;
						}
					}
					else
					{
						error(_error_category_ai, _error_silent, "AI ERROR: surface index out of range for object bsp reference in collision_surface_get_sector");
						sector_index = NONE;
					}
				}
			}
			else
			{
				error(_error_category_ai, _error_silent, "AI WARNING: surface index out of range in collision_surface_get_sector");
			}
			break;
		}
	}
	return sector_index;
}

static long recursive_traverse_sector_bsp2d_node(long ref, real_point2d const *point, pathfinding_data const *pf_data)
{
	if (ref == NONE)
	{
		return NONE;
	}
	if (!TEST_BIT(ref, LONG_BITS - 1))
	{
		return ref;
	}
	long decoded_ref = ref & 0x7FFFFFFF;
	if (decoded_ref >= 0 && decoded_ref < pf_data->bsp2d_nodes.count)
	{
		sector_bsp2d_node *bnode = TAG_BLOCK_GET_ELEMENT(&pf_data->bsp2d_nodes, decoded_ref, sector_bsp2d_node);
		match_assert(THIS_FILE, 3128, bnode != NULL);
		if (dot_product2d((real_vector2d const *)point, &bnode->plane.n) - bnode->plane.d > 0.0)
		{
			return recursive_traverse_sector_bsp2d_node(bnode->front_child, point, pf_data);
		}
		else
		{
			return recursive_traverse_sector_bsp2d_node(bnode->back_child, point, pf_data);
		}
	}
	return NONE;
}

bsp2d_ref const *pathfinding_find_bsp2d_ref(pathfinding_data const *pf_data, long surface_index, long object_index, dword bsp_reference)
{
	bsp2d_ref const *result = NULL;
	match_assert(THIS_FILE, 3157, pf_data);
	match_assert(THIS_FILE, 3158, surface_index!=NONE);
	if (object_index == NONE)
	{
		if (surface_index >= 0 && surface_index < pf_data->bsp2d_refs.count)
		{
			result = TAG_BLOCK_GET_ELEMENT(&pf_data->bsp2d_refs, surface_index, bsp2d_ref);
		}
	}
	else
	{
		match_assert(THIS_FILE, 3171, false);
	}
	return result;
}

void get_sector_normal(struct sector *sector, real_vector3d *normal)
{
	get_sector_flags_normal(sector->flags, normal);
}

inline void get_sector_flags_normal(long flags, real_vector3d *normal)
{
	if (TEST_BIT(flags, _sector_floor))
	{
		set_real_vector3d(normal, 0.0f, 0.0f, 1.0f);
	}
	else if (TEST_BIT(flags, _sector_ceiling))
	{
		set_real_vector3d(normal, 0.0f, 0.0f, -1.0f);
	}
	else if (TEST_BIT(flags, _sector_wall_north))
	{
		set_real_vector3d(normal, 0.0f, 1.0f, 0.0f);
	}
	else if (TEST_BIT(flags, _sector_wall_south))
	{
		set_real_vector3d(normal, 0.0f, -1.0f, 0.0f);
	}
	else if (TEST_BIT(flags, _sector_wall_east))
	{
		set_real_vector3d(normal, 1.0f, 0.0f, 0.0f);
	}
	else if (TEST_BIT(flags, _sector_wall_west))
	{
		set_real_vector3d(normal, -1.0f, 0.0f, 0.0f);
	}
	else
	{
		match_assert(THIS_FILE, 3205, false);
	}
}

bool sector_broken(pathfinding_data const *pf_data, sector *sector)
{
	bool result = false;
	match_assert(THIS_FILE, 3234, TEST_BIT(sector->flags, _sector_breakable));
	long hint_index = sector->hint_index;
	while (hint_index != NONE)
	{
		pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, hint_index, pathfinding_hint_data);
		if (hint->type == _hint_type_breakable_floor)
		{
			structure_bsp *structure = global_structure_bsp_get();
			collision_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp);
			collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, hint->breakable.surface_index, collision_surface);
			if (TEST_BIT(surface->flags, _collision_surface_breakable_bit))
			{
				byte const *flags = breakable_surface_flags_get(hint->breakable.instanced_geometry_index);
				result = !BIT_VECTOR_TEST_FLAG((dword const *)flags, surface->breakable_surface_index);
			}
			break;
		}
		hint_index = hint->next_hint;
	}
	return result;
}

void runtime_link_iterator_new(runtime_link_iterator *iterator, pathfinding_data const *pf_data, long sector_index, long first_link_index, bool include_hints)
{
	iterator->sector_index = sector_index;
	sector *sect = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
	iterator->link_index = (word)NONE;
	iterator->hint_index = NONE;
	iterator->vertex_index = NONE;
	iterator->next_link_index = (word)first_link_index;
	iterator->first_link_index = (word)first_link_index;
	iterator->pf_data = pf_data;
	if (pf_data->hints.count > 0 && include_hints)
	{
		iterator->next_hint_index = sect->hint_index;
	}
	else
	{
		iterator->next_hint_index = NONE;
	}
	iterator->iteration_count = 0;
}

void runtime_link_iterator_new(runtime_link_iterator *iterator, pathfinding_data const *pf_data, long sector_index, bool include_hints)
{
	sector *sect = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
	runtime_link_iterator_new(iterator, pf_data, sector_index, sect->first_link_index, include_hints);
}

sector_link *runtime_link_iterator_next(runtime_link_iterator *iterator)
{
	sector_link *link = NULL;
	if (iterator->next_hint_index != NONE)
	{
		iterator->link_index = (word)NONE;
		iterator->hint_index = iterator->next_hint_index;
		pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&iterator->pf_data->hints, iterator->hint_index, pathfinding_hint_data);
		iterator->next_hint_index = hint->next_hint;
		if (hint->type == _hint_type_intersection)
		{
			iterator->link_index = (word)hint->intersection.link_index;
			link = TAG_BLOCK_GET_ELEMENT(&iterator->pf_data->sector_links, iterator->link_index, sector_link);
			iterator->reversed = link->sectors[1] == iterator->sector_index;
		}
		else
		{
			return runtime_link_iterator_next(iterator);
		}
	}
	else if (iterator->next_link_index != (word)NONE)
	{
		iterator->link_index = iterator->next_link_index;
		iterator->hint_index = NONE;
		link = TAG_BLOCK_GET_ELEMENT(&iterator->pf_data->sector_links, iterator->link_index, sector_link);
		iterator->reversed = link->sectors[1] == iterator->sector_index;
		iterator->next_link_index = link->links[iterator->reversed];
		if (iterator->next_link_index == iterator->first_link_index)
		{
			iterator->next_link_index = (word)NONE;
		}
	}
	if (link != NULL)
	{
		if (iterator->reversed)
		{
			iterator->vertex_index = link->index;
		}
		else
		{
			iterator->vertex_index = link->index2;
		}
	}
	iterator->iteration_count++;
	if (iterator->iteration_count > k_maximum_runtime_link_iterations)
	{
		if (AI_DEBUG_ENABLED(naimad_spew))
		{
			error(_error_silent, "WARNING: Runtime link iterator ran for > 2000 iterations for sector %i!", iterator->sector_index);
		}
		link = NULL;
	}
	return link;
}

void sector_bsps_debug_spray_proc(collision_result *collision, void *context)
{
	real_argb_color const *color_table[8] =
	{
		global_real_argb_red,
		global_real_argb_orange,
		global_real_argb_green,
		global_real_argb_blue,
		global_real_argb_lightblue,
		global_real_argb_green,
		global_real_argb_aqua,
		global_real_argb_darkgreen
	};

	if (collision->type == _collision_result_structure)
	{
		collision->object_index = NONE;
	}
	long sector_index = collision_surface_get_sector(
		collision->surface_index,
		collision->instanced_geometry_instance_index,
		collision->object_index,
		collision->bsp_reference,
		&collision->point);
	if (sector_index != NONE)
	{
		real dist = distance3d(&render.camera.position, &collision->point);
		real radius = dist * 0.01;
		render_debug_point(true, &collision->point, radius, color_table[sector_index % 8]);
	}
}

void sector_bsps_debug(void)
{
	real_argb_color const *color_table[8] =
	{
		global_real_argb_red,
		global_real_argb_orange,
		global_real_argb_green,
		global_real_argb_blue,
		global_real_argb_lightblue,
		global_real_argb_green,
		global_real_argb_aqua,
		global_real_argb_darkgreen
	};
	pathfinding_data *pf_data = global_pathfinding_data_get();
	if (pf_data == NULL)
	{
		return;
	}
	real k_collision_debug_length;
	real_vector3d v;

	render_debug_spray(sector_bsps_debug_spray_proc, _collision_test_pathfinding_flags, 60, 45, NULL);
	k_collision_debug_length = 100.0f;
	collision_result collision;
	set_real_vector3d(&v, 0.0f, 0.0f, -k_collision_debug_length);
	matrix4x3_transform_vector(&render.projection.view_to_world, &v, &v);
	if (collision_test_vector(_collision_test_pathfinding_flags, &render.camera.position, &v, NONE, NONE, &collision))
	{
		long sector_index;
		char orientation_string[20];
		char textstring[100];

		if (collision.type == _collision_result_structure)
		{
			collision.object_index = NONE;
		}
		sector_index = collision_surface_get_sector(
			collision.surface_index,
			collision.instanced_geometry_instance_index,
			collision.object_index,
			collision.bsp_reference,
			&collision.point);
		if (sector_index >= 0 && sector_index < pf_data->sectors.count)
		{
			sector *sect = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
			if (TEST_BIT(sect->flags, _sector_floor))
			{
				csnzprintf(orientation_string, sizeof(orientation_string), "Floor\n");
			}
			else if (TEST_BIT(sect->flags, _sector_ceiling))
			{
				csnzprintf(orientation_string, sizeof(orientation_string), "Ceiling\n");
			}
			else if (TEST_BIT(sect->flags, _sector_wall_north))
			{
				csnzprintf(orientation_string, sizeof(orientation_string), "North wall\n");
			}
			else if (TEST_BIT(sect->flags, _sector_wall_south))
			{
				csnzprintf(orientation_string, sizeof(orientation_string), "South wall\n");
			}
			else if (TEST_BIT(sect->flags, _sector_wall_east))
			{
				csnzprintf(orientation_string, sizeof(orientation_string), "East wall\n");
			}
			else if (TEST_BIT(sect->flags, _sector_wall_west))
			{
				csnzprintf(orientation_string, sizeof(orientation_string), "West wall\n");
			}
		}
		else
		{
			csnzprintf(orientation_string, sizeof(orientation_string), "");
		}
		if (sector_index >= 0 && sector_index < pf_data->sectors.count)
		{
			sector *sect = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
			if (TEST_BIT(sect->flags, _sector_walkable))
			{
				csnzprintf(textstring, sizeof(textstring), "Sector: %i %s WALKABLE", sector_index, orientation_string);
			}
			else if ((sect->flags & _sector_wall_mask) != 0 && TEST_BIT(sect->flags, _sector_aligned))
			{
				csnzprintf(textstring, sizeof(textstring), "Sector: %i %s NONWALKABLE (vertical)", sector_index, orientation_string);
			}
			else if (TEST_BIT(sect->flags, _sector_ceiling) && TEST_BIT(sect->flags, _sector_aligned))
			{
				csnzprintf(textstring, sizeof(textstring), "Sector: %i %s NONWALKABLE (aligned)", sector_index, orientation_string);
			}
			else
			{
				csnzprintf(textstring, sizeof(textstring), "Sector: %i %s NONWALKABLE", sector_index, orientation_string);
			}
		}
		else
		{
			csnzprintf(textstring, sizeof(textstring), "Sector: NONE\n%s", orientation_string);
		}
		render_debug_sphere(true, &collision.point, 0.1f, color_table[(sector_index + 1) % 8]);
		if (sector_index != NONE)
		{
			sector_render_debug(sector_index, pf_data);
		}
		render_debug_string(textstring);
	}
}

void sector_render_debug(long sector_index, pathfinding_data const *pf_data)
{
	sector_render_debug(sector_index, pf_data, NULL);
}

void sector_render_debug(long sector_index, pathfinding_data const *pf_data, real_argb_color const *color)
{
	sector *sect = TAG_BLOCK_GET_ELEMENT(&pf_data->sectors, sector_index, sector);
	long link_index = sect->first_link_index;
	short reference_frame = NONE;
	sector_link *link;

	reference_frame = sector_find_reference_frame(sector_index);
	while (link_index != (word)NONE)
	{
		link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
		bool rev = link->sectors[1] == sector_index;
		real_point3d pt1;
		real_point3d v1;

		match_assert(THIS_FILE, 3554, link->index != NONE);
		pt1 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
		v1 = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
		if (reference_frame != NONE)
		{
			ai_reference_frame_transform_point(reference_frame, &pt1, &pt1);
			ai_reference_frame_transform_point(reference_frame, &v1, &v1);
		}
		if (color == NULL)
		{
			if (TEST_BIT(link->flags, _sector_link_bsp2d_creation_error))
			{
				render_debug_line(true, &pt1, &v1, global_real_argb_red);
			}
			else
			{
				render_debug_line(true, &pt1, &v1, global_real_argb_blue);
			}
		}
		else
		{
			render_debug_line(true, &pt1, &v1, color);
		}
		link_index = link->links[rev];
		if (link_index == sect->first_link_index)
		{
			link_index = (word)NONE;
		}
	}
}

void sector_link_render_debug(long link_index, pathfinding_data const *pf_data, real_argb_color const *color)
{
	if (link_index >= 0 && link_index < pf_data->sector_links.count)
	{
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
		real_point3d *v1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
		real_point3d *v2 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
		real_point3d midpoint;

		add_vectors3d((real_vector3d const *)v1, (real_vector3d const *)v2, (real_vector3d *)&midpoint);
		scale_vector3d((real_vector3d const *)&midpoint, 0.5f, (real_vector3d *)&midpoint);
		render_debug_line(true, v1, v2, color);
		render_debug_sphere(true, &midpoint, 0.01f, color);
	}
}

void sector_link_render_debug_full(long link_index, pathfinding_data const *pf_data)
{
	if (link_index >= 0 && link_index < pf_data->sector_links.count)
	{
		char string[20];
		sector_link *link = TAG_BLOCK_GET_ELEMENT(&pf_data->sector_links, link_index, sector_link);
		real_point3d *v0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
		real_point3d *v1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
		real_vector3d vector;
		vector_from_points3d(v0, v1, &vector);
		real_vector3d normal = vector;
		real length = normalize3d(&normal);
		real_point3d center;

		if (link->sectors[0] != NONE && link->sectors[0] != (word)NONE)
		{
			sector_render_debug(link->sectors[0], pf_data, global_real_argb_red);
		}
		if (link->sectors[1] != NONE && link->sectors[1] != (word)NONE)
		{
			sector_render_debug(link->sectors[1], pf_data, global_real_argb_blue);
		}
		render_arrow(v0, &normal, length, global_real_argb_green);
		point_from_line3d(v0, &normal, length / 2.0f, &center);
		render_debug_string_at_point(&center, csnzprintf(string, sizeof(string), "Link %i", link_index), global_real_argb_green);
	}
}

void sector_render_links(pathfinding_data const *pf_data)
{
	real collision_debug_length = 100.0f;
	real_vector3d v;

	set_real_vector3d(&v, 0.0f, 0.0f, -collision_debug_length);
	matrix4x3_transform_vector(&render.projection.view_to_world, &v, &v);
	collision_result collision;
	if (collision_test_vector(_collision_test_pathfinding_flags, &render.camera.position, &v, NONE, NONE, &collision))
	{
		long sector_index;

		if (collision.type == _collision_result_structure)
		{
			collision.object_index = NONE;
		}
		sector_index = collision_surface_get_sector(
			collision.surface_index,
			collision.instanced_geometry_instance_index,
			collision.object_index,
			collision.bsp_reference,
			&collision.point);
		if (sector_index != NONE)
		{
			real closest_distance = k_real_max;
			long best_link_index = NONE;
			runtime_link_iterator iterator;
			sector_link *link;
			real_point3d *v0;
			real_point3d *v1;

			render_debug_sphere(true, &collision.point, 0.1f, global_real_argb_white);
			runtime_link_iterator_new(&iterator, pf_data, sector_index, false);
			while ((link = runtime_link_iterator_next(&iterator)) != NULL)
			{
				v0 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index, sector_vertex)->point;
				v1 = &TAG_BLOCK_GET_ELEMENT(&pf_data->sector_vertices, link->index2, sector_vertex)->point;
				real_vector3d line;
				real distance;

				vector_from_points3d(v0, v1, &line);
				distance = point_to_line_distance_squared3d(&collision.point, v0, &line);
				if (distance < closest_distance)
				{
					closest_distance = distance;
					best_link_index = iterator.link_index;
				}
			}
			if (best_link_index != NONE)
			{
				sector_link_render_debug_full(best_link_index, pf_data);
			}
		}
	}
}

void sector_debug_object_pathfinding(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	s_model_definition *model_definition = object_definition->object.model.index != NONE ? (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index) : NULL;
	short pathfinding_policy = _pathfinding_policy_dynamic;
	short object_type = object->object.object_identifier.get_type();

	if (!object_is_hidden(object_index))
	{
		if (object_type == _object_type_machine)
		{
			if (TEST_BIT(((machine_definition *)object_definition)->machine.flags, _machine_is_pathfinding_obstacle_bit)
				&& (!TEST_BIT(((machine_definition *)object_definition)->machine.flags, _machine_is_not_pathfinding_obstacle_when_open_bit)
					|| ((machine_datum *)object)->device.position != 1.0f))
			{
				pathfinding_policy = _pathfinding_policy_dynamic;
			}
			else
			{
				pathfinding_policy = _pathfinding_policy_none;
			}
		}
		else if (object_type == _object_type_biped)
		{
			if (object->object.damage_flags.test(_object_dead_bit))
			{
				pathfinding_policy = _pathfinding_policy_none;
			}
			else
			{
				pathfinding_policy = _pathfinding_policy_dynamic;
			}
		}
		else if (object_type == _object_type_scenery)
		{
			scenery_datum *scenery = (scenery_datum *)object;
			pathfinding_policy = scenery->scenery.pathfinding_policy;
		}

		switch (pathfinding_policy)
		{
		case _pathfinding_policy_dynamic:
			if (model_definition != NULL && model_definition->collision_model.index != NONE)
			{
				collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, model_definition->collision_model.index);
				real_matrix4x3 world_matrix;
				short sphere_index;

				object_get_world_matrix(object_index, &world_matrix);
				render_debug_string_at_point(&object->object.bounding_sphere_center, "Dynamic", global_real_argb_blue);

				for (sphere_index = 0; sphere_index < collision_model->pathfinding_spheres.count; sphere_index++)
				{
					collision_model_pathfinding_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&collision_model->pathfinding_spheres, sphere_index, collision_model_pathfinding_sphere);
					real radius;
					real_point3d center;

					if (sphere->node_index != NONE)
					{
						real_matrix4x3 *matrix = object_get_node_matrix(object_index, sphere->node_index);
						matrix4x3_transform_point(matrix, &sphere->center, &center);
						radius = matrix->scale * sphere->radius;
					}
					else
					{
						matrix4x3_transform_point(&world_matrix, &sphere->center, &center);
						radius = world_matrix.scale * sphere->radius;
					}
					render_debug_sphere(true, &center, radius, global_real_argb_blue);
				}
			}
			break;

		case _pathfinding_policy_static:
			render_debug_string_at_point(&object->object.bounding_sphere_center, "Static", global_real_argb_green);
			break;

		case _pathfinding_policy_cut_out:
			render_debug_string_at_point(&object->object.bounding_sphere_center, "Cut-out", global_real_argb_yellow);
			break;

		default:
			break;
		}
	}
}

pathfinding_data *global_pathfinding_data_get(void)
{
	pathfinding_data *result = NULL;
	structure_bsp *bsp = global_structure_bsp_get();
	if (bsp->pathfinding_data.count > 0)
	{
		result = TAG_BLOCK_GET_ELEMENT(&bsp->pathfinding_data, 0, pathfinding_data);
	}
	return result;
}
