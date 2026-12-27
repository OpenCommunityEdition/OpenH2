#include "mcc/vista.h"

/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/runtime_platform.h"
#include "geometry/geometry_block.h"
#include "geometry/geometry_definitions_new.h"
#include "math/geometry.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/render_model_definitions.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_types.h"
#include "tag_files/tag_group_dependencies.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_import_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\models\\render_model_definitions.cpp"

enum
{
	k_max_lod_to_include_in_deterministic_set = 3,
	k_geometry_classification_unsupported_reimport = 4
};

/* ---------- public code */

render_model_section_data const *render_model_section_get_cached_section_data(render_model_section const *section)
{
	render_model_section_data const *section_data = NULL;

	if (!geometry_cache_in_use() || geometry_cache_block_loaded(&section->block_info))
	{
		section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);
	}

	match_vassert(THIS_FILE, 1237, section_data, "render_model_section_data is unavailable (you must load it using geometry_cache_block_load!)");

	return section_data;
}

void render_model_definition_get_node_orientation(render_model_definition const *definition, short node_index, real_orientation *output)
{
	render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&definition->nodes, node_index, render_model_node);
	match_assert(THIS_FILE, 1248, node);

	output->rotation = node->default_rotation;
	output->translation = node->default_translation;
	output->scale = 1.0f;
}
