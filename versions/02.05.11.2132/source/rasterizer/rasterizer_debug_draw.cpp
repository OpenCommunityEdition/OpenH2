/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "errors/error_report_render.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_models.h"
#include "rasterizer/rasterizer_debug_draw.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_models.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "shaders/shader_setup.h"
#include "shaders/shaders.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\rasterizer_debug_draw.cpp"

enum
{
	k_maximum_error_report_bitmaps = 256
};

/* ---------- code */

void rasterizer_error_report_model_begin(void)
{
	render_model_definition const *model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, global_rasterizer_state.model->render_model_index);
	s_model_skinning const *skinning = global_rasterizer_state.model_skinning;

	match_assert(THIS_FILE, 30, model);
	match_assert(THIS_FILE, 31, skinning);

	global_rasterizer_state.error_report_point_count = 0;
	global_rasterizer_state.error_report_vertex_count = 0;
	global_rasterizer_state.error_report_triangle_count = 0;

	error_report_render(&model->errors, skinning);

	if (debug_render_model_nodes || debug_render_model_markers)
	{
		real_matrix4x3 new_worldspace_matrices[MAXIMUM_NODES_PER_MODEL];
		long node_index;

		match_assert(THIS_FILE, 46, skinning->base_node_matrix_count>=model->nodes.count);
		match_assert(THIS_FILE, 47, skinning->base_node_matrix_count<MAXIMUM_NODES_PER_MODEL);

		for (node_index = 0; node_index < model->nodes.count; node_index++)
		{
			render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, render_model_node const);
			real_matrix4x3 node_matrix;
			real_matrix4x3 default_transformation_from_root;

			model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
			matrix4x3_inverse(&node->default_inverse_matrix, &default_transformation_from_root);
			matrix4x3_multiply(&node_matrix, &default_transformation_from_root, &new_worldspace_matrices[node_index]);
		}

		if (debug_render_model_nodes)
		{
			for (node_index = 0; node_index < model->nodes.count; node_index++)
			{
				render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, render_model_node const);

				if (node->parent_node_index != NONE)
				{
					match_assert(THIS_FILE, 72, (node->parent_node_index >= 0) && (node->parent_node_index < skinning->base_node_matrix_count));

					OLD_render_debug_line(true, &new_worldspace_matrices[node_index].position, &new_worldspace_matrices[node->parent_node_index].position, global_real_argb_white);
				}

				OLD_render_debug_string_at_point(&new_worldspace_matrices[node_index].position, node->name.get_string(), global_real_argb_white);
				OLD_render_debug_matrix(true, &new_worldspace_matrices[node_index], 0.05f);
			}
		}

		if (debug_render_model_markers)
		{
			object_datum const *object = global_rasterizer_state.object_index == NONE ? NULL : object_get(global_rasterizer_state.object_index);

			for (long marker_group_index = 0; marker_group_index < model->marker_groups.count; marker_group_index++)
			{
				render_model_marker_group const *marker_group = TAG_BLOCK_GET_ELEMENT(&model->marker_groups, marker_group_index, render_model_marker_group const);

				for (long marker_index = 0; marker_index < marker_group->markers.count; marker_index++)
				{
					render_model_marker const *marker = TAG_BLOCK_GET_ELEMENT(&marker_group->markers, marker_index, render_model_marker const);
					bool marker_active = true;

					if (marker->region_index != NONE)
					{
						match_assert(THIS_FILE, 99, (marker->region_index >= 0) && (marker->region_index < MAXIMUM_REGIONS_PER_MODEL));

						marker_active = object == NULL || object->object.region_states[marker->region_index] == marker->permutation_index;
					}

					if (marker_active)
					{
						real_matrix4x3 matrix;

						matrix4x3_from_point_and_quaternion(&matrix, &marker->translation, &marker->rotation);
						matrix4x3_multiply(&new_worldspace_matrices[marker->node_index], &matrix, &matrix);
						OLD_render_debug_matrix(true, &matrix, 0.05f);
						OLD_render_debug_string_at_point(&matrix.position, marker_group->name.get_string(), global_real_argb_white);
					}
				}
			}
		}
	}
}

void rasterizer_error_report_model_section_draw(void)
{
	render_model_section const *section = global_rasterizer_state.model_section;

	match_assert(THIS_FILE, 129, section);

	global_rasterizer_state.error_report_point_count += section->section_info.opaque_point_count_OLD;
	global_rasterizer_state.error_report_vertex_count += section->section_info.total_vertex_count;
	global_rasterizer_state.error_report_triangle_count += section->section_info.total_triangle_count;
}

void rasterizer_error_report_model_end(void)
{
	if (debug_render_model_point_counts
		|| debug_render_model_vertex_counts
		|| debug_render_model_triangle_counts
		|| debug_render_model_collision_vertex_counts
		|| debug_render_model_collision_surface_counts
		|| debug_render_model_texture_usage
		|| debug_render_model_geometry_usage
		|| debug_render_model_all_costs
		|| debug_render_model_names)
	{
		object_datum const *object = global_rasterizer_state.object_index == NONE ? NULL : object_get(global_rasterizer_state.object_index);
		static real_argb_color const *detail_level_colors[NUMBER_OF_GEOMETRY_DETAIL_LEVELS] =
		{
			global_real_argb_blue,
			global_real_argb_green,
			global_real_argb_yellow,
			global_real_argb_orange,
			global_real_argb_red,
			global_real_argb_white
		};
		bool printed_anything = false;
		char tempstring[256];
		real_argb_color const *color;
		real_point3d position;

		match_assert(THIS_FILE, 166, global_rasterizer_state.model);
		match_assert(THIS_FILE, 167, global_rasterizer_state.model->level_of_detail>=0 && global_rasterizer_state.model->level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);
		color = detail_level_colors[global_rasterizer_state.model->level_of_detail];
		strcpy(tempstring, "");

		if (debug_render_model_names || debug_render_model_all_costs)
		{
			char const *render_model_name = tag_get_name(global_rasterizer_state.model->render_model_index);

			render_model_name = tag_name_strip_path(render_model_name);
			csnzappendf(tempstring, sizeof(tempstring), "%s'%s'", printed_anything ? "/" : "", render_model_name);
			printed_anything = true;
		}

		if (debug_render_model_point_counts || debug_render_model_all_costs)
		{
			csnzappendf(tempstring, sizeof(tempstring), "%sp%d", printed_anything ? "/" : "", global_rasterizer_state.error_report_point_count);
			printed_anything = true;
		}

		if (debug_render_model_vertex_counts || debug_render_model_all_costs)
		{
			csnzappendf(tempstring, sizeof(tempstring), "%sv%d", printed_anything ? "/" : "", global_rasterizer_state.error_report_vertex_count);
			printed_anything = true;
		}

		if (debug_render_model_triangle_counts || debug_render_model_all_costs)
		{
			csnzappendf(tempstring, sizeof(tempstring), "%st%d", printed_anything ? "/" : "", global_rasterizer_state.error_report_triangle_count);
			printed_anything = true;
		}

		if (object != NULL
			&& (debug_render_model_collision_vertex_counts || debug_render_model_collision_surface_counts || debug_render_model_all_costs))
		{
			collision_model_instance instance;

			if (collision_model_instance_new(&instance, global_rasterizer_state.object_index))
			{
				long vertex_count = 0;
				long surface_count = 0;
				collision_model_bsp_iterator iterator;

				collision_model_bsp_iterator_new(&iterator, instance.model, instance.collision_model, instance.region_permutation_indices);
				while (collision_model_bsp_iterator_next(&iterator))
				{
					vertex_count += iterator.bsp->vertices.count;
					surface_count += iterator.bsp->surfaces.count;
				}

				if (debug_render_model_collision_vertex_counts || debug_render_model_all_costs)
				{
					csnzappendf(tempstring, sizeof(tempstring), "%scv%d", printed_anything ? "|n" : "", vertex_count);
					printed_anything = true;
				}

				if (debug_render_model_collision_surface_counts || debug_render_model_all_costs)
				{
					csnzappendf(tempstring, sizeof(tempstring), "%scs%d", printed_anything ? "/" : "", surface_count);
					printed_anything = true;
				}
			}
		}

		if (debug_render_model_texture_usage || debug_render_model_all_costs)
		{
			render_model_definition const *render_model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, global_rasterizer_state.model->render_model_index);
			long bitmap_count = 0;
			long bitmap_size = 0;
			real average_mipmap_bias = 0.0f;
			real bias_count = 0.0f;
			long region_index;
			long bitmap_indices[k_maximum_error_report_bitmaps];

			for (region_index = 0; region_index < render_model->regions.count; region_index++)
			{
				long section_index = global_rasterizer_state.model->region_section_indices[region_index];
				render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section const);
				render_model_section_data const *section_data = render_model_section_get_cached_section_data(section);
				long part_index;

				for (part_index = 0; part_index < section_data->geometry.parts.count; part_index++)
				{
					geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part const);
					geometry_material const *material = TAG_BLOCK_GET_ELEMENT(&render_model->materials, part->material_index, geometry_material const);

					if (material->shader.index != NONE)
					{
						shader_get_bitmap_tag_indices(material->shader.index, k_maximum_error_report_bitmaps, &bitmap_count, bitmap_indices);
					}

					{
						short const texture_width = 64;
						real pixels_per_repeat = 0.0f;

						if (material->uv_space_per_world_unit_magic_number != 0.0f)
						{
							pixels_per_repeat = global_rasterizer_state.model->diameter_in_pixels / material->uv_space_per_world_unit_magic_number;
						}

						average_mipmap_bias += shader_setup_compute_mipmap_lod(texture_width, 1.0f, pixels_per_repeat);
						bias_count += 1.0f;
					}
				}
			}

			if (bias_count > 0.0f)
			{
				average_mipmap_bias /= bias_count;
			}

			csnzappendf(tempstring, sizeof(tempstring), "%sest. lod:%.1f ", printed_anything ? "/" : "", average_mipmap_bias);

			if (bitmap_count == k_maximum_error_report_bitmaps)
			{
				error(_error_silent, "### WARNING model '%s' has too many bitmaps to measure", tag_get_name(global_rasterizer_state.model->render_model_index));
			}

			for (long bitmap_index = 0; bitmap_index < bitmap_count; bitmap_index++)
			{
				if (bitmap_indices[bitmap_index] != NONE)
				{
					bitmap_group const *bitmap_group = (struct bitmap_group const *)tag_get(BITMAP_GROUP_TAG, bitmap_indices[bitmap_index]);

					if (bitmap_group->bitmaps.count > 0)
					{
						bitmap_data const *data = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, 0, bitmap_data const);

						bitmap_size += data->pixels_size[0];
					}
				}
			}

			csnzappendf(tempstring, sizeof(tempstring), "%stx%dk", printed_anything ? "|n" : "", bitmap_size / 1024);
			printed_anything = true;
		}

		if (debug_render_model_geometry_usage || debug_render_model_all_costs)
		{
			render_model_definition const *render_model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, global_rasterizer_state.model->render_model_index);
			long geometry_size = 0;
			long geometry_total = 0;

			for (long region_index = 0; region_index < render_model->regions.count; region_index++)
			{
				long section_index = global_rasterizer_state.model->region_section_indices[region_index];
				render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section const);

				geometry_size += section->block_info.geometry_block_size;
			}

			for (long section_index = 0; section_index < render_model->sections.count; section_index++)
			{
				render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section const);

				geometry_total += section->block_info.geometry_block_size;
			}

			csnzappendf(tempstring, sizeof(tempstring), "%sgm%d/%dk", printed_anything ? "|n" : "", geometry_size / 1024, geometry_total / 1024);
			printed_anything = true;
		}

		if (object != NULL)
		{
			point_from_line3d(&object->object.bounding_sphere_center, global_up3d, (object->object.bounding_sphere_radius), &position);
		}
		else if (global_rasterizer_state.model_skinning != NULL && global_rasterizer_state.model_skinning->base_node_matrix_count > 0)
		{
			model_skinning_transform_point(global_rasterizer_state.model_skinning, 0, global_origin3d, &position);
		}
		else
		{
			position = *global_origin3d;
		}

		OLD_render_debug_string_at_point(&position, tempstring, color);
	}

	{
		object_datum const *object = global_rasterizer_state.object_index == NONE ? NULL : object_get(global_rasterizer_state.object_index);
		char const *region_permutation_indices = NULL;

		if (object != NULL)
		{
			region_permutation_indices = object->object.region_states;
		}

		if (!render_model_check_shadow_manifold(global_rasterizer_state.model->render_model_index, region_permutation_indices))
		{
			char const *string;
			real_point3d position;
			real bounding_radius = 1.0f;
			real_point3d top;
			real_point3d left_point;
			real_point3d right_point;
			real_vector3d left;

			if (object != NULL)
			{
				bounding_radius = object->object.bounding_sphere_radius;
				point_from_line3d(&object->object.bounding_sphere_center, global_up3d, bounding_radius, &position);
			}
			else if (global_rasterizer_state.model_skinning != NULL && global_rasterizer_state.model_skinning->base_node_matrix_count > 0)
			{
				model_skinning_transform_point(global_rasterizer_state.model_skinning, 0, global_origin3d, &position);
			}
			else
			{
				position = *global_origin3d;
			}

			/* a triangle that faces the camera */
			cross_product3d(&render.camera.up, &render.camera.forward, &left);
			point_from_line3d(&position, &render.camera.up, (bounding_radius * 0.5f), &top);
			point_from_line3d(&position, &render.camera.up, (-bounding_radius * 1.0f), &right_point);
			left_point = right_point;
			point_from_line3d(&right_point, &left, (-bounding_radius * 0.5f * sqrtf(3.0f)), &right_point);
			point_from_line3d(&left_point, &left, (bounding_radius * 0.5f * sqrtf(3.0f)), &left_point);
			render_debug_triangle_outline(&top, &right_point, &left_point, global_real_argb_pink);

			string = "shadow-FUKT";
			OLD_render_debug_string_at_point(&position, string, global_real_argb_pink);
		}
	}
}

void rasterizer_draw_environment_error_report(void)
{
	error_report_render(&global_structure_bsp_get()->errors, NULL);

	if (global_structure_lightmap_get())
	{
		error_report_render(&global_structure_lightmap_get()->errors, NULL);
	}
}
