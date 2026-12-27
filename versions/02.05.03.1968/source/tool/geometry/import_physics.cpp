/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "errors/error_report.h"
#include "math/real_math.h"
#include "physics/physics_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_groups.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/import_physics.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/tool.h"

#include <math.h>
#include <stdio.h>

/* ---------- prototypes */

static long import_physics(file_reference *directory, char const *name, bool verbose);
static void physics_initialize(physics_definition *physics);
static void physics_import_mass_points(physics_definition *physics, connected_geometry const *geometry);
static short physics_find_or_add_mass_point(physics_definition *physics, char const *name, byte const *unused_mass_points);

/* ---------- code */

void import_physics_argv(char **arguments)
{
	file_reference directory;
	char tag_name[256];
	char directory_name[256];

	if (tool_build_paths(arguments[0], "collision", &directory, directory_name, tag_name))
	{
		long tag_index = import_physics(&directory, tag_name, false);

		if (tag_index != NONE)
		{
			tag_save(tag_index);
			tag_unload(tag_index);
		}
	}
	else
	{
		error(_error_silent, "### ERROR unable to find 'collision' data directory for '%s'", arguments[0]);
	}
}

static long import_physics(file_reference *directory, char const *name, bool verbose)
{
	long tag_index = NONE;

	if (!*name)
	{
		error(_error_silent, "### ERROR a directory must be specified.");
	}
	else
	{
		bool created = false;

		tag_index = tag_load(PHYSICS_DEFINITION_TAG, name, 7);
		if (tag_index == NONE)
		{
			tag_index = tag_new(PHYSICS_DEFINITION_TAG, name);
			created = true;
		}

		if (!tool_can_save_tag(tag_index, false))
		{
			error(_error_silent, "### ERROR unable to save tag '%s' (maybe it is read-only).", name);
			tag_unload(tag_index);
			tag_index = NONE;
		}
		else
		{
			physics_definition *physics = physics_definition_get(tag_index);
			error_report_state report_state(verbose);
			connected_geometry geometry;
			connected_geometry_load_parameters load_parameters;

			tool_progress_set_persistent(verbose);
			geometry.setup(name, name, &report_state, (verbose ? FLAG(_connected_geometry_parameter_verbose_bit) : 0) | FLAG(_connected_geometry_parameter_ignore_LODs_bit));

			csmemset(&load_parameters, 0, sizeof(load_parameters));
			load_parameters.forced_geometry_classification = NONE;
			load_parameters.flags = FLAG(_connected_geometry_load_sections_bit) |
				FLAG(_connected_geometry_load_sections_by_node_bit) |
				FLAG(_connected_geometry_load_collision_bit);
			intermediate_geometry_load_directory(directory, &geometry, verbose, &load_parameters, NULL);

			if (geometry.intermediate_geometry_failed_count > 0)
			{
				error(_error_silent, "### ERROR failed to load at least one intermediate geometry");
			}

			if (geometry.intermediate_geometry_count == 0)
			{
				char directory_name[256];

				file_reference_get_name(directory, FLAG(_name_directory_bit), directory_name);
				error(_error_silent, "### ERROR couldn't load any intermediate geometries from directory '%s'", directory_name);
			}
			else if (geometry.build())
			{
				if (created)
				{
					physics_initialize(physics);
				}

				physics_import_mass_points(physics, &geometry);
				printf("--- %s physics '%s'.\n", created ? "created" : "updated", name);
			}
		}
	}

	return tag_index;
}

static void physics_initialize(physics_definition *physics)
{
	physics->radius = 0.1f;
	physics->moment = 0.3f;
	physics->mass = 1.0f;
	physics->density = 1.0f;
	physics->gravity_scale = 1.0f;
	physics->ground_friction = 0.2f;
	physics->ground_depth = 0.2f;
	physics->ground_damp_fraction = 0.05f;
	physics->ground_normal_k1 = (real)cos(45.0f * _pi / 180.0f);
	physics->ground_normal_k0 = (real)cos(60.0f * _pi / 180.0f);
	physics->water_friction = 0.05f;
	physics->water_depth = 0.25f;
	physics->water_density = 1.0f;
	physics->air_friction = 0.001f;
}

static void physics_import_mass_points(physics_definition *physics, connected_geometry const *geometry)
{
	unsigned long unused_mass_points[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_MASS_POINTS_PER_PHYSICS)];

	csmemset(unused_mass_points, NONE, sizeof(unused_mass_points));

	for (long marker_index = 0; marker_index < geometry->markers.count; marker_index++)
	{
		connected_marker const *marker = geometry->markers.get_element(marker_index);
		short mass_point_index = physics_find_or_add_mass_point(physics, marker->name, (byte const *)unused_mass_points);

		if (mass_point_index == NONE)
		{
			error(_error_silent, "### ERROR failed to add mass point '%s'.", marker->name);
			return;
		}

		mass_point_definition *mass_point = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, mass_point_definition);
		connected_node const *node = geometry->nodes.get_element(marker->node_index);
		real_matrix4x3 matrix;

		mass_point->model_node_index = (short)marker->node_index;
		matrix4x3_from_point_and_quaternion(&matrix, &marker->orientation.translation, &marker->orientation.rotation);
		matrix4x3_multiply(&node->default_transformation_from_root, &matrix, &matrix);
		matrix4x3_to_point_and_vectors(&matrix, &mass_point->position, &mass_point->forward, &mass_point->up);
		if (marker->orientation.scale > 0.0f)
		{
			mass_point->radius = marker->orientation.scale;
		}

		BIT_VECTOR_SET_FLAG(unused_mass_points, mass_point_index, false);
	}

	for (short mass_point_index = (short)(physics->mass_points.count - 1); mass_point_index >= 0; mass_point_index--)
	{
		if (BIT_VECTOR_TEST_FLAG(unused_mass_points, mass_point_index))
		{
			mass_point_definition *mass_point = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, mass_point_definition);

			error(_error_silent, "### WARNING deleted unused mass point '%s'.", mass_point->name);
			tag_block_delete_element(&physics->mass_points, mass_point_index);
		}
	}
}

static short physics_find_or_add_mass_point(physics_definition *physics, char const *name, byte const *unused_mass_points)
{
	short mass_point_index;

	for (mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
	{
		if (BIT_VECTOR_TEST_FLAG((unsigned long const *)unused_mass_points, mass_point_index))
		{
			mass_point_definition *mass_point = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, mass_point_definition);

			if (!strcmp(mass_point->name, name))
			{
				return mass_point_index;
			}
		}
	}

	mass_point_index = (short)tag_block_add_element(&physics->mass_points);
	if (mass_point_index != NONE)
	{
		mass_point_definition *mass_point = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, mass_point_definition);

		csstrnzcpy(mass_point->name, name, sizeof(mass_point->name));
		mass_point->powered_mass_point_index = NONE;
		mass_point->model_node_index = NONE;
		mass_point->flags = 0;
		mass_point->relative_mass = 1.0f;
		mass_point->relative_density = 1.0f;
		mass_point->friction_type = _friction_type_point;
		mass_point->friction_parallel_scale = 1.0f;
		mass_point->friction_perpendicular_scale = 1.0f;
		mass_point->radius = 0.5f;
	}

	return mass_point_index;
}
