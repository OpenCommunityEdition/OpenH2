/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/render_geometry/render_geometry.h"
#include "tool/geometry/structure_geometry/structure_builder.h"
#include "tool/tool.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\render_geometry\\render_geometry_import_structure.cpp"

/* ---------- code */

void render_geometry::write_to_structure_tag(structure_bsp *structure) const
{
	long compression_mask = 0;

	match_assert(THIS_FILE, 43, builder);
	match_assert(THIS_FILE, 44, structure);
	match_assert(THIS_FILE, 45, status_flags==(FLAG(NUMBER_OF_RENDER_GEOMETRY_STATUS_FLAGS) - 1));

	/* surface references */
	{
		long leaf_count = builder->leaves.size();
		long leaf_index;

		tag_block_resize(&structure->surface_references, 0);

		for (leaf_index = 0; leaf_index < leaf_count; leaf_index++)
		{
			structure_builder_leaf const *builder_leaf = builder->leaves.get_element(leaf_index);
			render_section const *r_section = sections.get_element(builder_leaf->cluster_index);
			structure_leaf *leaf = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 60, structure)->leaves, leaf_index, structure_leaf);
			long surface_reference_count = builder_leaf->surface_references.size();
			long surface_reference_index;

			leaf->first_surface_reference_index = structure->surface_references.count;

			for (surface_reference_index = 0; surface_reference_index < surface_reference_count; surface_reference_index++)
			{
				leaf_surface_reference const *builder_surface_reference = builder_leaf->surface_references.get_element(surface_reference_index);
				long connected_triangle_index = builder_surface_reference->connected_triangle_index;
				connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);
				connected_triangle_render_mapping const *triangle_mapping = connected_triangle_mappings.get_element(connected_triangle_index);
				long side;

				for (side = 0; side < NUMBER_OF_RENDER_SIDES; side++)
				{
					if (triangle_mapping->triangle_indices[side] != NONE)
					{
						long triangle_index = triangle_mapping->triangle_indices[side];
						render_triangle const *r_triangle = r_section->triangles.get_element(triangle_index);
						long new_surface_reference_index = tag_block_add_element(&structure->surface_references);
						structure_surface_reference *surface_reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 82, structure)->surface_references, new_surface_reference_index, structure_surface_reference);

						surface_reference->bsp3d_node_index = builder_surface_reference->bsp3d_node_index;
						surface_reference->strip_index = (word)r_triangle->indices_start_index;
						surface_reference->lightmap_triangle_index = (word)triangle_index;
					}
				}
			}

			leaf->surface_reference_count = (short)(structure->surface_references.count - leaf->first_surface_reference_index);
		}
	}

	/* clusters */
	{
		long section_index;

		progress_new(c_string_resource(0x134b).c_str());

		match_assert(THIS_FILE, 106, structure->clusters.count == sections.count);

		for (section_index = 0; section_index < sections.count; section_index++)
		{
			render_section const *r_section = sections.get_element(section_index);
			connected_section const *c_section = geometry->sections.get_element(section_index);
			structure_builder_cluster const *builder_cluster = builder->clusters.get_element(section_index);
			structure_cluster *s_cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 113, structure)->clusters, section_index, structure_cluster);
			structure_cluster_data *cluster_data;

			progress_update(section_index, sections.count);

			tool_tag_block_resize(THIS_FILE, 118, &s_cluster->cluster_data, 1);
			cluster_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 119, s_cluster)->cluster_data, 0, structure_cluster_data);

			write_to_geometry_section(section_index, &s_cluster->section_info, &cluster_data->section, compression_mask, _render_geometry_visibility_mopp);
			s_cluster->bounds = r_section->bounds;
		}

		progress_done();
	}

	/* materials */
	{
		long material_index;

		tool_tag_block_resize(THIS_FILE, 134, &structure->materials, materials.count);

		for (material_index = 0; material_index < materials.count; material_index++)
		{
			render_material const *r_material = materials.get_element(material_index);
			geometry_material *material = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 139, structure)->materials, material_index, geometry_material);
			char shader_tag_path_char[260];

			if (!WideCharToMultiByte(CP_UTF8, 0, r_material->shader_name, NONE, shader_tag_path_char, sizeof(shader_tag_path_char), NULL, NULL))
			{
				match_assert(THIS_FILE, 144, false);
			}

			if (r_material->shader_group_tag == SHADER_DEFINITION_TAG)
			{
				tag_reference_set(&material->shader, r_material->shader_group_tag, shader_tag_path_char);
			}
			else
			{
				tag_reference_set(&material->old_shader, r_material->shader_group_tag, shader_tag_path_char);
			}

			material->breakable_surface_index = (char)r_material->breakable_surface_index;

			tool_tag_block_resize(THIS_FILE, 161, &material->properties, r_material->properties.count);

			long property_index;

			for (property_index = 0; property_index < r_material->properties.count; property_index++)
			{
				render_material_property const *r_property = r_material->properties.get_element(property_index);
				geometry_material_property *property = TAG_BLOCK_GET_ELEMENT(&material->properties, property_index, geometry_material_property);

				property->type = r_property->type;
				property->integer_value = r_property->int_value;
				property->real_value = r_property->real_value;
			}
		}
	}

	/* transparent planes */
	{
		long transparent_plane_index;

		tag_block_resize(&structure->transparent_planes, transparent_planes.count);

		for (transparent_plane_index = 0; transparent_plane_index < transparent_planes.count; transparent_plane_index++)
		{
			*TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 183, structure)->transparent_planes, transparent_plane_index, s_transparent_plane) = *(s_transparent_plane const *)transparent_planes.get_element(transparent_plane_index);
		}
	}
}
