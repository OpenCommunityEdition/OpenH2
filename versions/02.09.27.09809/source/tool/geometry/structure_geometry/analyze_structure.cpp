/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "physics/collision_bsp_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/geometry/structure_geometry/analyze_structure.h"
#include "tool/tool.h"
#include <stdio.h>

/* ---------- prototypes/COLLISION_BSP_DEFINITIONS.CPP */

long collision_bsp_count_bad_surfaces(collision_bsp const *bsp);

/* ---------- prototypes */

static void analyze_structure(long structure_bsp_index);

/* ---------- public code */

void analyze_structure_argv(char **argv)
{
	if (!strcmp_debug(argv[0], "*"))
	{
		void const *index = tag_file_index_build(NULL, NULL, NULL, false);

		if (index)
		{
			tag_file_index_iterator iterator;
			tag_file_index_file file;

			tag_file_index_iterator_new(&iterator, index, STRUCTURE_BSP_TAG, NULL, false);
			while (tag_file_index_iterator_next(&iterator, &file))
			{
				long structure_bsp_index = tag_load(STRUCTURE_BSP_TAG, file.name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

				if (structure_bsp_index != NONE)
				{
					analyze_structure(structure_bsp_index);
					tag_unload(structure_bsp_index);
				}
				else
				{
					error(_error_silent, "### ERROR couldn't load structure '%s'.", file.name);
				}
			}

			tag_file_index_free(index);
		}
		else
		{
			error(_error_silent, "### ERROR couldn't build index.");
		}
	}
	else
	{
		char name[256];

		if (tool_build_paths(argv[0], NULL, NULL, name, NULL))
		{
			long structure_bsp_index = tag_load(STRUCTURE_BSP_TAG, name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

			if (structure_bsp_index != NONE)
			{
				analyze_structure(structure_bsp_index);
				tag_unload(structure_bsp_index);
			}
			else
			{
				error(_error_silent, "### ERROR couldn't find structure '%s'.", name);
			}
		}
	}

	printf("\nSpock was half vulcan.\n");
}

/* ---------- private code */

static void analyze_structure(long structure_bsp_index)
{
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, structure_bsp_index);
	long structure_bad_surface_count = collision_bsp_count_bad_surfaces(TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp));
	long instance_bad_surface_count = 0;

	for (long definition_index = 0; definition_index < structure->instanced_geometry_definitions.count; ++definition_index)
	{
		structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, definition_index, structure_instanced_geometry_definition);

		instance_bad_surface_count += collision_bsp_count_bad_surfaces(&definition->bsp);
	}

	if (structure_bad_surface_count + instance_bad_surface_count > 0)
	{
		error(_error_silent, "'%s' is HORKED (%d structure and %d instance bad surfaces)", tag_get_name(structure_bsp_index), structure_bad_surface_count, instance_bad_surface_count);
	}
	else
	{
		error(_error_silent, "'%s' is rockin", tag_get_name(structure_bsp_index));
	}
}
