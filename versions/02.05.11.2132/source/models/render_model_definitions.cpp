/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/runtime_platform.h"
#include "errors/error_report.h"
#include "geometry/geometry_block.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_buffers.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef TAG_BUILD
#include "tag_files/tag_import_definitions.h"
#endif

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\models\\render_model_definitions.cpp"

#ifdef TAG_BUILD

/* ---------- prototypes */

static bool render_model_postprocess(long tag_index, bool for_editing);
static bool render_model_postprocess_section_block(long tag_index, render_model_section *section, bool for_editing);
static void render_model_section_data_delete(tag_block *block, long section_data_index);

/* ---------- definitions */

TAG_FLAGS(render_model_flags, NUMBER_OF_RENDER_MODEL_FLAGS)
{
	"UNUSED",
	"force carmack-reverse"
};

TAG_BLOCK_NAMED(render_model_permutation_block, "permutation", MAXIMUM_PERMUTATIONS_PER_MODEL_REGION, sizeof(render_model_permutation), NULL, NULL, NULL)
{
	{ _field_old_string_id, "name^*" },
	{ _field_short_integer, "L1 section index*:(super low)" },
	{ _field_short_integer, "L2 section index*:(low)" },
	{ _field_short_integer, "L3 section index*:(medium)" },
	{ _field_short_integer, "L4 section index*:(high)" },
	{ _field_short_integer, "L5 section index*:(super high)" },
	{ _field_short_integer, "L6 section index*:(hollywood)" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_region_block, "region", MAXIMUM_REGIONS_PER_MODEL, sizeof(render_model_region), NULL, NULL, NULL)
{
	{ _field_old_string_id, "name^*" },
	{ _field_short_integer, "node map offset (OLD)*" },
	{ _field_short_integer, "node map size (OLD)*" },
	{ _field_block, "permutations*", &render_model_permutation_block },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_node_block, "node", MAXIMUM_NODES_PER_MODEL, sizeof(render_model_node), NULL, NULL, NULL)
{
	{ _field_old_string_id, "name^*" },
	{ _field_short_block_index, "parent node*", &render_model_node_block },
	{ _field_short_block_index, "first child node*", &render_model_node_block },
	{ _field_short_block_index, "next sibling node*", &render_model_node_block },
	{ _field_short_integer, "import node index*" },
	{ _field_real_point3d, "default translation*" },
	{ _field_real_quaternion, "default rotation*" },
	{ _field_real_vector3d, "inverse forward*" },
	{ _field_real_vector3d, "inverse left*" },
	{ _field_real_vector3d, "inverse up*" },
	{ _field_real_point3d, "inverse position*" },
	{ _field_real, "inverse scale*" },
	{ _field_real, "distance from parent*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_node_map_block, "index", MAXIMUM_NODES_PER_RENDER_MODEL_SECTION, sizeof(byte), NULL, NULL, NULL)
{
	{ _field_char_integer, "node index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_forward_shared_edge_block, "forward shared edge", MAXIMUM_SHARED_EDGES_PER_GEOMETRY_SECTION, sizeof(render_model_forward_shared_edge), NULL, NULL, NULL)
{
	{ _field_short_integer, "triangle index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_shared_edge_group_block, "shared edge group", MAXIMUM_SHARED_EDGE_GROUPS_PER_GEOMETRY_SECTION, sizeof(render_model_shared_edge_group), NULL, NULL, NULL)
{
	{ _field_short_integer, "first shared edge index*" },
	{ _field_short_integer, "shared edge count*" },
	FIELD_PAD(1),
	{ _field_char_integer, "adjacent region index*" },
	FIELD_PAD(1),
	{ _field_char_integer, "section set index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_backward_shared_edge_block, "backward shared edge", MAXIMUM_SHARED_EDGES_PER_GEOMETRY_SECTION, sizeof(render_model_backward_shared_edge), NULL, NULL, NULL)
{
	{ _field_array_start, "vertex indices*", (void *)2 },
	{ _field_short_integer, "vertex index*" },
	FIELD_ARRAY_END,
	{ _field_short_integer, "triangle index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_dsq_raw_vertex_block, "vertex", MAXIMUM_DSQ_VERTICES_PER_RENDER_MODEL_SECTION, sizeof(render_model_dsq_raw_vertex), NULL, NULL, NULL)
{
	{ _field_real_point3d, "position*" },
	{ _field_real_plane3d, "plane*" },
	{ _field_long_integer, "node index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_dsq_strip_index_block, "index", MAXIMUM_DSQ_STRIP_INDICES_PER_RENDER_MODEL_SECTION, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "vertex index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_dsq_silhouette_quad_block, "quad", MAXIMUM_DSQ_SILHOUETTE_QUADS_PER_RENDER_MODEL_SECTION, sizeof(render_model_dsq_silhouette_quad), NULL, NULL, NULL)
{
	{ _field_array_start, "vertex indices*", (void *)4 },
	{ _field_short_integer, "vertex index*" },
	FIELD_ARRAY_END,
	FIELD_TERMINATOR
};

TAG_BLOCK(render_model_section_data_block, 1, sizeof(render_model_section_data), NULL, NULL, render_model_section_data_delete)
{
	{ _field_struct, "section*", &global_geometry_section_struct },
	{ _field_struct, "point data*", &global_geometry_point_data_struct },
	{ _field_block, "node map*", &render_model_node_map_block },
	FIELD_EXPLANATION("ISQ INFO", ""),
	{ _field_struct, "isq info*", &global_geometry_isq_info_struct },
	{ _field_block, "forward shared edges*", &render_model_forward_shared_edge_block },
	{ _field_block, "forward shared edge groups*", &render_model_shared_edge_group_block },
	{ _field_block, "backward shared edges*", &render_model_backward_shared_edge_block },
	{ _field_block, "backward shared edge groups*", &render_model_shared_edge_group_block },
	FIELD_EXPLANATION("DSQ INFO", ""),
	{ _field_block, "raw vertices*", &render_model_dsq_raw_vertex_block },
	{ _field_block, "strip indices*", &render_model_dsq_strip_index_block },
	{ _field_block, "silhouette quads*", &render_model_dsq_silhouette_quad_block },
	{ _field_short_integer, "Carmack-silhouette quad count*" },
	FIELD_PAD(2),
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_section_block, "section", MAXIMUM_SECTIONS_PER_RENDER_MODEL, sizeof(render_model_section), render_model_postprocess_section_block, NULL, NULL)
{
	{ _field_enum, "", &global_geometry_classification_enum_definition },
	FIELD_PAD(2),
	{ _field_struct, "section info*", &global_geometry_section_info_struct },
	{ _field_short_block_index, "rigid node*", &render_model_node_block },
	FIELD_PAD(2),
	{ _field_block, "section data*", &render_model_section_data_block },
	{ _field_struct, "geometry block info*", &global_geometry_block_info_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_invalid_section_pairs_block, "bitvector", BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SECTIONS_PER_RENDER_MODEL*(MAXIMUM_SECTIONS_PER_RENDER_MODEL - 1)/2), sizeof(long), NULL, NULL, NULL)
{
	{ _field_long_integer, "bits*" },
	FIELD_TERMINATOR
};

TAG_FLAGS(render_model_section_group_detail_levels_flags, NUMBER_OF_GEOMETRY_DETAIL_LEVELS)
{
	"L1 (super low)",
	"L2 (low)",
	"L3 (medium)",
	"L4 (high)",
	"L5 (super high)",
	"L6 (hollywood)"
};

TAG_BLOCK_NAMED(render_model_compound_node_block, "compound node", MAXIMUM_NODES_PER_MODEL, sizeof(render_model_compound_node), NULL, NULL, NULL)
{
	{ _field_array_start, "node indices*", (void *)MAXIMUM_NODES_PER_GEOMETRY_VERTEX },
	{ _field_char_integer, "node index*" },
	FIELD_ARRAY_END,
	{ _field_array_start, "node weights*", (void *)(MAXIMUM_NODES_PER_GEOMETRY_VERTEX - 1) },
	{ _field_real, "node weight*" },
	FIELD_ARRAY_END,
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_section_group_block, "section group", NUMBER_OF_GEOMETRY_DETAIL_LEVELS, sizeof(render_model_section_group), NULL, NULL, NULL)
{
	{ _field_word_flags, "detail levels*", &render_model_section_group_detail_levels_flags },
	FIELD_PAD(2),
	{ _field_block, "compound nodes*", &render_model_compound_node_block },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_node_map_block_OLD, "index", MAXIMUM_NODES_PER_RENDER_MODEL_SECTION*MAXIMUM_REGIONS_PER_MODEL, sizeof(byte), NULL, NULL, NULL)
{
	{ _field_char_integer, "node index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_marker_block, "marker", MAXIMUM_MARKERS_PER_RENDER_MODEL_MARKER_GROUP, sizeof(render_model_marker), NULL, NULL, NULL)
{
	{ _field_char_integer, "region index*" },
	{ _field_char_integer, "permutation index*" },
	{ _field_char_integer, "node index*" },
	FIELD_PAD(1),
	{ _field_real_point3d, "translation*" },
	{ _field_real_quaternion, "rotation*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_marker_group_block, "marker group", MAXIMUM_MARKER_GROUPS_PER_RENDER_MODEL, sizeof(render_model_marker_group), NULL, NULL, NULL)
{
	{ _field_old_string_id, "name^*" },
	{ _field_block, "markers*", &render_model_marker_block },
	FIELD_TERMINATOR
};

TAG_GROUP(render_model, RENDER_MODEL_DEFINITION_TAG, 5, sizeof(render_model_definition), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, render_model_postprocess)
{
	{ _field_old_string_id, "name*" },
	{ _field_word_flags, "flags*", &render_model_flags },
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_block, "import info*", &global_tag_import_info_block },
	{ _field_block, "compression info*", &global_geometry_compression_info_block },
	{ _field_block, "regions*", &render_model_region_block },
	{ _field_block, "sections*", &render_model_section_block },
	{ _field_block, "invalid section pair bits*", &render_model_invalid_section_pairs_block },
	{ _field_block, "section groups*", &render_model_section_group_block },
	{ _field_char_integer, "L1 section group index*:(super low)" },
	{ _field_char_integer, "L2 section group index*:(low)" },
	{ _field_char_integer, "L3 section group index*:(medium)" },
	{ _field_char_integer, "L4 section group index*:(high)" },
	{ _field_char_integer, "L5 section group index*:(super high)" },
	{ _field_char_integer, "L6 section group index*:(hollywood)" },
	FIELD_PAD(2),
	{ _field_long_integer, "node list checksum*" },
	{ _field_block, "nodes*", &render_model_node_block },
	{ _field_block, "node map (OLD)*", &render_model_node_map_block_OLD },
	{ _field_block, "marker groups*", &render_model_marker_group_block },
	{ _field_block, "materials*", &global_geometry_material_block },
	{ _field_block, "errors*", &global_error_report_categories_block },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_node_table_block, "index", MAXIMUM_NODES_PER_RENDER_MODEL_SECTION*MAXIMUM_REGIONS_PER_MODEL, sizeof(byte), NULL, NULL, NULL)
{
	{ _field_char_integer, "node index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_vertex_point_index_block, "index", MAXIMUM_VERTICES_PER_GEOMETRY_SECTION, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "index*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_NAMED(render_model_strip_index_block, "index", MAXIMUM_STRIP_INDICES_PER_GEOMETRY_SECTION, sizeof(word), NULL, NULL, NULL)
{
	{ _field_short_integer, "vertex index*" },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- code */

#ifdef TAG_BUILD

/* The node maps were in the regions, before the sections had their own. */
static void render_model_postprocess_unfuck_old_model(render_model_definition *render_model)
{
	long region_index;

	match_assert(THIS_FILE, 481, render_model);

	for (region_index = 0; region_index < render_model->regions.count; region_index++)
	{
		render_model_region *region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region);

		if (render_model->section_groups.count == 0)
		{
			long permutation_index;

			for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
			{
				render_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, render_model_permutation);
				long detail_level;

				for (detail_level = 0; detail_level < NUMBER_OF_GEOMETRY_DETAIL_LEVELS; detail_level++)
				{
					long section_index = permutation->section_indices[detail_level];

					if (section_index != NONE)
					{
						render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

						if (section->section_data.count > 0)
						{
							render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);

							if (region->node_map_size_OLD > 0)
							{
								if (tag_block_resize(&section_data->node_map, region->node_map_size_OLD))
								{
									byte *node_map = TAG_BLOCK_GET_ELEMENT(&render_model->node_map, region->node_map_offset_OLD, byte);

									csmemcpy(section_data->node_map.address, node_map, region->node_map_size_OLD);
								}
								else
								{
									error(_error_silent, "### ERROR tag_block_resize() failed on render model '%s'", render_model->name);
									match_unreachable(THIS_FILE, 522);
								}
							}
						}
					}
				}
			}
		}

		region->node_map_offset_OLD = NONE;
		region->node_map_size_OLD = 0;
	}

	if (render_model->section_groups.count == 0)
	{
		if (tag_block_resize(&render_model->section_groups, 1))
		{
			render_model_section_group *section_group = TAG_BLOCK_GET_ELEMENT(&render_model->section_groups, 0, render_model_section_group);

			section_group->detail_level_flags = MASK(NUMBER_OF_GEOMETRY_DETAIL_LEVELS);
		}
		else
		{
			error(_error_silent, "### ERROR tag_block_resize() failed on render model '%s'", render_model->name);
			match_unreachable(THIS_FILE, 548);
		}
	}

	tag_block_resize(&render_model->node_map, 0);
}

static bool render_model_postprocess(long tag_index, bool for_editing)
{
	render_model_definition *render_model = render_model_definition_get(tag_index);
	bool success = true;

	if (!for_editing)
	{
		render_model_postprocess_unfuck_old_model(render_model);
		geometry_postprocess_materials(tag_index, &render_model->materials);

		/* the largest scale of the parts of each material */
		{
			long material_index;
			long section_index;

			for (material_index = 0; material_index < render_model->materials.count; material_index++)
			{
				geometry_material *material = TAG_BLOCK_GET_ELEMENT(&render_model->materials, material_index, geometry_material);

				material->uv_space_per_world_unit_magic_number = 0.0f;
			}

			for (section_index = 0; section_index < render_model->sections.count; section_index++)
			{
				render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

				if (section->section_data.count > 0)
				{
					render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);
					long part_index;

					for (part_index = 0; part_index < section_data->geometry.parts.count; part_index++)
					{
						geometry_part *part = TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part);
						geometry_material *material = TAG_BLOCK_GET_ELEMENT(&render_model->materials, part->material_index, geometry_material);

						material->uv_space_per_world_unit_magic_number = MAX(material->uv_space_per_world_unit_magic_number, part->uv_space_per_world_unit_magic_number);
					}
				}
				else
				{
					success = false;
				}
			}
		}

		/* the counts that skinning in software needs */
		{
			long section_index;

			for (section_index = 0; section_index < render_model->sections.count; section_index++)
			{
				render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

				if (section->section_data.count > 0)
				{
					render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);
					long software_transformed_plane_count = 0;
					long group_index;

					for (group_index = 0; group_index < section_data->shadow_info.rigid_plane_groups.count; group_index++)
					{
						geometry_rigid_plane_group *group = TAG_BLOCK_GET_ELEMENT(&section_data->shadow_info.rigid_plane_groups, group_index, geometry_rigid_plane_group);

						if (group->rigid_node_index == UNSIGNED_CHAR_MAX)
						{
							software_transformed_plane_count += group->triangle_count;
						}
					}

					match_assert(THIS_FILE, 636, software_transformed_plane_count<=UNSIGNED_SHORT_MAX);
					section->section_info.software_plane_count = (word)software_transformed_plane_count;

					match_assert(THIS_FILE, 639, section_data->node_map.count<=UNSIGNED_CHAR_MAX);
					section->section_info.node_map_size = (byte)section_data->node_map.count;
				}
				else
				{
					success = false;
				}
			}
		}

		/* the materials of transparent parts */
		{
			long section_index;

			for (section_index = 0; section_index < render_model->sections.count; section_index++)
			{
				render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);

				if (section->section_data.count > 0)
				{
					render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);

					geometry_postprocess_check_material_transparency(tag_index, &section_data->geometry, &render_model->materials);
				}
			}
		}

		render_model->runtime_import_info_checksum = NONE;

		if (render_model->import_info.count > 0)
		{
			render_model->runtime_import_info_checksum = tag_import_build_checksum(TAG_BLOCK_GET_ELEMENT(&render_model->import_info, 0, tag_import_info));
			tag_block_resize(&render_model->import_info, 0);
		}
	}

	return success;
}

static bool render_model_postprocess_section_block(long tag_index, render_model_section *section, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		if (section->section_data.count > 0)
		{
			render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);

			section->section_info.shadow_casting_rigid_triangle_count_OLD = (word)section_data->shadow_info.raw_planes.count;
			section->section_info.geometry_classification_OLD = section->geometry_classification;

			if (section->section_info.geometry_classification_OLD == _geometry_classification_unsupported_reimport)
			{
				section->section_info.geometry_classification_OLD = _geometry_classification_skinned;
			}

			section->section_info.geometry_compression_flags &= ~(FLAG(_geometry_compression_position_bit) | FLAG(_geometry_compression_texcoord_bit));

			if (geometry_postprocess(tag_index, &section_data->geometry, &section_data->point_data, &section_data->shadow_info, &section->section_info, NULL))
			{
				if (get_runtime_platform_type() != _runtime_platform_xbox && section_data->geometry.strip_indices.count > 0)
				{
					long triangle_count = section_data->geometry.strip_indices.count - 2;
					triangle_buffer buffer;

					match_assert(THIS_FILE, 725, triangle_count>0);

					if (rasterizer_triangle_buffer_new(&buffer, _triangle_buffer_type_precompiled_strip, triangle_count, section_data->geometry.strip_indices.address))
					{
						section_data->runtime_dx8_index_buffer = buffer.hardware_format;
					}
					else
					{
						success = false;
					}
				}
			}
			else
			{
				success = false;
			}

			tag_block_resize(&section->section_info.compression_info, 0);

			success = success && geometry_section_build_block_info(tag_index, &section->section_data, &section->block_info);
		}
		else
		{
			success = false;
		}
	}

	return success;
}

#endif // TAG_BUILD

render_model_section_data const *render_model_section_get_cached_section_data(render_model_section const *section)
{
	render_model_section_data const *section_data = NULL;

	if (!geometry_cache_in_use() || geometry_cache_block_loaded(&section->block_info))
	{
		section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);
	}

	match_vassert(THIS_FILE, 788, section_data, "render_model_section_data is unavailable (you must load it using geometry_cache_block_load!)");

	return section_data;
}

#ifdef TAG_BUILD

static void render_model_section_data_delete(tag_block *block, long section_data_index)
{
	render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(block, section_data_index, render_model_section_data);

	geometry_delete(&section_data->geometry);
	rasterizer_index_buffer_delete(section_data->runtime_dx8_index_buffer);
}

#endif // TAG_BUILD
