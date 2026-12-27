#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cseries/cseries_errors.h"
#include "errors/error_report_render.h"
#include "game/players.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_models.h"
#include "rasterizer/rasterizer_debug_draw.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "shaders/shaders.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "scenario/scenario.h"
#include "structures/structure_lightmap_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_collection_collection.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_debug_draw.cpp"

enum
{
	k_maximum_error_report_stack_level = 6,
	k_maximum_error_report_bitmaps = 256
};

/* ---------- prototypes */

static void rasterizer_error_report_model_begin(long object_index, short flags);
static short object_get_sections(long object_index, long render_model_index, byte *section_indices, char level_of_detail);
static void rasterizer_error_report_model_section_increment_counters(long *point_count, long *vertex_count, long *triangle_count, render_model_section *section);
void rasterizer_error_report_model_end(long object_index, long render_model_index, long level_of_detail, byte *section_indices, long section_count, long model_point_count, long model_vertex_count, long model_triangle_count, s_model_skinning const *skinning, long base_node_matrix_count);
static void rasterizer_draw_environment_error_report(void);
static bool rasterizer_debug_drawing_active(void);

/* ---------- globals */

static long x_stack_level = 0;

/* ---------- code */

void rasterizer_render_debug(void)
{
	if (rasterizer_debug_drawing_active())
	{
		c_visibility_collection *collection = visibility_collection_get_global_camera_collection();

		collection->get_objects()->function_iterator(rasterizer_error_report_model_begin, 0, ~FLAG(_visible_item_not_rendered_bit));
		rasterizer_draw_environment_error_report();
	}
}

static void rasterizer_error_report_model_begin(long object_index, short flags)
{
	s_model_skinning const *skinning = NULL;

	if (object_index != NONE && !TEST_BIT(flags, _visible_item_not_rendered_bit))
	{
		static s_model_skinning skinning_storage;

		x_stack_level++;

		object_datum const *object = object_get(object_index);
		object_definition const *definition = (object_definition const *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 100, definition);
		long level_of_detail = _geometry_detail_super_low;

		if (render.player_window_index >= 0 && render.player_window_index < k_number_of_users && render_object_get_render_state_last_level_of_detail(object_index)[render.player_window_index] != NONE)
		{
			level_of_detail = render_object_get_render_state_last_level_of_detail(object_index)[render.player_window_index];
		}

		if (definition->object.model.index != NONE)
		{
			s_model_definition const *model_definition = (s_model_definition const *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
			render_model_definition const *model;

			if (model_definition->render_model.index != NONE)
			{

				model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, model_definition->render_model.index);
				{
					long count;
					real_matrix4x3 const *node_matrices;

					node_matrices = object_get_node_matrices(object_index, &count);
					csmemset(&skinning_storage, 0, sizeof(skinning_storage));
					skinning_storage.base_node_matrix_count = (word)render_model_build_skinning_for_base_nodes(model_definition->render_model.index, node_matrices, skinning_storage.matrices);
					skinning = &skinning_storage;
#ifdef TAG_BUILD
					error_report_render(&model->errors, skinning);
#endif
					match_assert(THIS_FILE, 149, skinning);
					match_assert(THIS_FILE, 152, skinning->base_node_matrix_count<MAXIMUM_NODES_PER_MODEL);
				}

				{
					real_matrix4x3 new_worldspace_matrices[MAXIMUM_NODES_PER_MODEL];
					long node_index;

					for (node_index = 0; node_index < model->nodes.count; node_index++)
					{
						render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, render_model_node const);
						real_matrix4x3 default_transformation_from_root;
						real_matrix4x3 node_matrix;

						model_skinning_get_node_matrix(skinning, node_index, &node_matrix);
						matrix4x3_inverse(&node->default_inverse_matrix, &default_transformation_from_root);
						matrix4x3_multiply(&node_matrix, &default_transformation_from_root, &new_worldspace_matrices[node_index]);
					}

					if (debug_render_model_nodes)
					{
						for (node_index = 0; node_index < model->nodes.count; node_index++)
						{
							render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, render_model_node const);
							real_argb_color const *color;

							if (node->parent_node_index != NONE)
							{
								render_debug_line(true, &new_worldspace_matrices[node_index].position, &new_worldspace_matrices[node->parent_node_index].position, global_real_argb_white);
							}

							color = global_real_argb_white;
							if (model_definition->render_only_node_flags.test(node_index))
							{
								color = global_real_argb_yellow;
							}

							render_debug_string_at_point(&new_worldspace_matrices[node_index].position, node->name.get_string(), color);
							render_debug_matrix(true, &new_worldspace_matrices[node_index], 0.05f);
						}
					}

					if (debug_render_model_markers)
					{
						object_datum const *marker_object = object_index == NONE ? NULL : object_get(object_index);

						for (long marker_group_index = 0; marker_group_index < model->marker_groups.count; marker_group_index++)
						{
							render_model_marker_group const *marker_group = TAG_BLOCK_GET_ELEMENT(&model->marker_groups, marker_group_index, render_model_marker_group const);

							for (long marker_index = 0; marker_index < marker_group->markers.count; marker_index++)
							{
								render_model_marker const *marker = TAG_BLOCK_GET_ELEMENT(&marker_group->markers, marker_index, render_model_marker const);
								bool marker_active = true;

								if (marker_object != NULL && marker->region_index != NONE)
								{
									long region_count;
									char *region_permutation_indices;

									object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, NULL);
									match_assert(THIS_FILE, 217, region_count==model->regions.count);
									match_assert(THIS_FILE, 219, marker->region_index>=0 && marker->region_index<region_count);
									marker_active = region_permutation_indices[marker->region_index] == marker->permutation_index;
								}

								if (marker_active)
								{
									real_matrix4x3 matrix;

									matrix4x3_from_point_and_quaternion(&matrix, &marker->translation, &marker->rotation);
									matrix4x3_multiply(&new_worldspace_matrices[marker->node_index], &matrix, &matrix);
									render_debug_matrix(true, &matrix, 0.05f);
									render_debug_string_at_point(&matrix.position, marker_group->name.get_string(), global_real_argb_white);
								}
							}
						}
					}
				}

				{
					long point_count = 0;
					long vertex_count = 0;
					long triangle_count = 0;
					byte section_indices[MAXIMUM_REGIONS_PER_MODEL];
					short region_count = object_get_sections(object_index, model_definition->render_model.index, section_indices, (char)level_of_detail);

					for (long region_index = 0; region_index < region_count; region_index++)
					{
						if (section_indices[region_index] != (byte)NONE)
						{
							render_model_section *section = TAG_BLOCK_GET_ELEMENT(&model->sections, section_indices[region_index], render_model_section);

							rasterizer_error_report_model_section_increment_counters(&point_count, &vertex_count, &triangle_count, section);
						}
					}

					rasterizer_error_report_model_end(object_index, model_definition->render_model.index, level_of_detail, section_indices, region_count, point_count, vertex_count, triangle_count, skinning, skinning_storage.base_node_matrix_count);
				}
			}
		}
	}

	if (object_index != NONE && x_stack_level < k_maximum_error_report_stack_level)
	{
		object_datum const *object = object_get(object_index);

		if (object->object.first_child_object_index != NONE)
		{
			rasterizer_error_report_model_begin(object->object.first_child_object_index, flags);
		}

		if (object->object.next_object_index != NONE)
		{
			rasterizer_error_report_model_begin(object->object.next_object_index, flags);
		}
	}

	if (object_index != NONE)
	{
		x_stack_level--;
	}
}

static short object_get_sections(long object_index, long render_model_index, byte *section_indices, char level_of_detail)
{
	long region_count;
	char *desired_permutation_indices;
	char *last_rendered_permutation_indices;
	render_model_definition const *render_model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);

	object_get_region_information(object_index, &region_count, &desired_permutation_indices, &last_rendered_permutation_indices, NULL);

	for (long region_index = 0; region_index < region_count; region_index++)
	{
		render_model_region const *region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region const);
		byte section_index = (byte)NONE;

		if (desired_permutation_indices[region_index] != NONE)
		{
			render_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, desired_permutation_indices[region_index], render_model_permutation const);

			section_index = (byte)permutation->section_indices[level_of_detail];
		}

		section_indices[region_index] = section_index;
	}

	return (short)region_count;
}

static void rasterizer_error_report_model_section_increment_counters(long *point_count, long *vertex_count, long *triangle_count, render_model_section *section)
{
	match_assert(THIS_FILE, 299, section);

	*point_count += section->section_info.opaque_point_count;
	*vertex_count += section->section_info.total_vertex_count;
	*triangle_count += section->section_info.total_triangle_count;
}

void rasterizer_error_report_model_end(long object_index, long render_model_index, long level_of_detail, byte *section_indices, long section_count, long model_point_count, long model_vertex_count, long model_triangle_count, s_model_skinning const *skinning, long base_node_matrix_count)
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
		object_datum const *object = object_index == NONE ? NULL : object_get(object_index);
		static real_argb_color const *detail_level_colors[NUMBER_OF_GEOMETRY_DETAIL_LEVELS] =
		{
			global_real_argb_blue,
			global_real_argb_green,
			global_real_argb_yellow,
			global_real_argb_orange,
			global_real_argb_red,
			global_real_argb_white
		};
		real_argb_color const *color;
		char tempstring[256];
		real_point3d position;
		bool printed_anything = false;

		match_assert(THIS_FILE, 345, level_of_detail>=0 &&level_of_detail<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);
		color = detail_level_colors[level_of_detail];
		csstrnzcpy(tempstring, "", sizeof(tempstring));

		if (debug_render_model_names || debug_render_model_all_costs)
		{
			char const *render_model_name = tag_get_name(render_model_index);

			render_model_name = tag_name_strip_path(render_model_name);
			csnzappendf(tempstring, sizeof(tempstring), "%s'%s'", printed_anything ? "/" : "", render_model_name);
			printed_anything = true;
		}

		if (debug_render_model_point_counts || debug_render_model_all_costs)
		{
			csnzappendf(tempstring, sizeof(tempstring), "%sp%d", printed_anything ? "/" : "", model_point_count);
			printed_anything = true;
		}

		if (debug_render_model_vertex_counts || debug_render_model_all_costs)
		{
			csnzappendf(tempstring, sizeof(tempstring), "%sv%d", printed_anything ? "/" : "", model_vertex_count);
			printed_anything = true;
		}

		if (debug_render_model_triangle_counts || debug_render_model_all_costs)
		{
			csnzappendf(tempstring, sizeof(tempstring), "%st%d", printed_anything ? "/" : "", model_triangle_count);
			printed_anything = true;
		}

		if (object != NULL
			&& (debug_render_model_collision_vertex_counts || debug_render_model_collision_surface_counts || debug_render_model_all_costs))
		{
			collision_model_instance instance;

			if (collision_model_instance_new(&instance, object_index))
			{
				collision_model_bsp_iterator iterator;
				long vertex_count = 0;
				long surface_count = 0;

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
			render_model_definition const *render_model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
			long bitmap_indices[k_maximum_error_report_bitmaps];
			long bitmap_count = 0;
			long region_index;
			long bitmap_size = 0;
			real average_mipmap_bias = 0.0f;
			real bias_count = 0.0f;

			for (region_index = 0; region_index < render_model->regions.count; region_index++)
			{
				byte section_index = section_indices[region_index];

				if (section_index != (byte)NONE)
				{
					render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

					if (geometry_cache_block_load(&section->block_info))
					{
						render_model_section_data const *section_data = render_model_section_get_cached_section_data(section);

						for (long part_index = 0; part_index < section_data->section.parts.count; part_index++)
						{
							geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&section_data->section.parts, part_index, geometry_part const);
							geometry_material const *material = TAG_BLOCK_GET_ELEMENT(&render_model->materials, part->material_index, geometry_material const);

							if (material->shader.index != NONE)
							{
								shader_get_bitmap_tag_indices(material->shader.index, k_maximum_error_report_bitmaps, &bitmap_count, bitmap_indices);
							}
						}
					}
				}
			}

			if (bias_count > 0.0f)
			{
				average_mipmap_bias /= bias_count;
			}

			if (bitmap_count == k_maximum_error_report_bitmaps)
			{
				error(_error_category_objects, _error_silent, "### WARNING model '%s' has too many bitmaps to measure", tag_get_name(render_model_index));
			}

			for (long bitmap_index = 0; bitmap_index < bitmap_count; bitmap_index++)
			{
				if (bitmap_indices[bitmap_index] != NONE)
				{
					bitmap_group const *bitmap_group = (struct bitmap_group const *)tag_get(BITMAP_GROUP_TAG, bitmap_indices[bitmap_index]);

					if (bitmap_group->bitmaps.count > 0)
					{
						bitmap_data const *data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 489, bitmap_group)->bitmaps, 0, bitmap_data const);

						bitmap_size += data->pixels_size[0];
					}
				}
			}

			csnzappendf(tempstring, sizeof(tempstring), "%stx%dk", printed_anything ? "|n" : "", bitmap_size / 1024);
			printed_anything = true;
		}

		if (debug_render_model_geometry_usage || debug_render_model_all_costs)
		{
			render_model_definition const *render_model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
			long geometry_size = 0;
			long geometry_total = 0;

			for (long region_index = 0; region_index < render_model->regions.count; region_index++)
			{
				byte section_index = section_indices[region_index];

				if (section_index != (byte)NONE)
				{
					render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section const);

					geometry_size += section->block_info.geometry_block_size;
				}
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
		else if (skinning != NULL && base_node_matrix_count > 0)
		{
			model_skinning_transform_point(skinning, 0, global_origin3d, &position);
		}
		else
		{
			position = *global_origin3d;
		}

		render_debug_string_at_point(&position, tempstring, color);
	}
}

static void rasterizer_draw_environment_error_report(void)
{
#ifdef TAG_BUILD
	error_report_render(&global_structure_bsp_get()->errors, NULL);

	if (global_structure_lightmap_get())
	{
		error_report_render(&global_structure_lightmap_get()->errors, NULL);
	}
#endif
}

static bool rasterizer_debug_drawing_active(void)
{
	bool active = false;

	active = debug_render_model_point_counts
		|| debug_render_model_vertex_counts
		|| debug_render_model_triangle_counts
		|| debug_render_model_collision_vertex_counts
		|| debug_render_model_collision_surface_counts
		|| debug_render_model_texture_usage
		|| debug_render_model_geometry_usage
		|| debug_render_model_all_costs
		|| debug_render_model_names
		|| debug_render_model_nodes
		|| debug_render_model_markers;
#ifdef TAG_BUILD
	active = active || error_report_render_active();
#endif

	return active;
}
