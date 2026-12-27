/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "cseries/runtime_platform.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "physics/collision_bsp_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\structures\\instanced_geometry_definitions.cpp"

enum
{
	k_maximum_instance_geometry_definitions_per_structure_bsp = 512
};

/* ---------- structures */

/* with subclusters */
struct structure_instanced_geometry_render_info_v1
{
	geometry_section_info section_info;
	geometry_block_info block_info;
	tag_block render_data;                        /* structure_cluster_data_old */
	tag_block subclusters;                        /* structure_subcluster */
};

/* the beginning of a structure_instanced_geometry_definition */
struct structure_instanced_geometry_render_info
{
	geometry_section_info section_info;
	geometry_block_info block_info;
	tag_block render_data;                        /* structure_cluster_data */
	tag_block index_reorder_table;                /* word */
};

/* with a lightmap bitmap of its own */
struct structure_instanced_geometry_instance_v2
{
	real_matrix4x3 world_transform;
	short definition_block_index;
	short runtime_subcluster_render_first_bitvector_index;
	short pad;
	short runtime_magic_render_number;
	tag_reference lightmap_bitmap;
	long transform_checksum;
	string_id name;
	short pathfinding_object_index;
	short unused;
};

/* ---------- prototypes */

void geometry_block_info_initialize(geometry_block_info *block_info);
void geometry_delete(geometry_section *geometry);
bool geometry_postprocess(long tag_index, geometry_section *geometry, geometry_section_info const *section_info);
bool geometry_section_build_block_info(long tag_index, tag_block *tag_section, geometry_block_info *block_info);
void geometry_section_move(geometry_section *destination, geometry_section *source);
bool geometry_section_verify_block_info(long tag_index, tag_block *tag_section, geometry_block_info *block_info);

static bool load_old_structure_instanced_geometry_render_info(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static void structure_instanced_geometry_definition_delete(tag_block *block, long element_index);
static bool load_old_structure_instanced_geometry_instance(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

/* ---------- globals */

extern tag_block_definition collision_bsp_physics_block;
extern tag_block_definition global_geometry_section_strip_index_block;
extern tag_block_definition structure_bsp_cluster_data_block;
extern tag_block_definition structure_bsp_cluster_data_block_new;
extern tag_block_definition structure_bsp_instanced_geometry_definition_block;
extern tag_block_definition structure_bsp_instanced_geometry_instances_block;
extern tag_block_definition structure_bsp_leaf_block;
extern tag_block_definition structure_bsp_surface_reference_block;
extern tag_block_definition structure_subcluster_block;
extern tag_struct_definition global_collision_bsp_struct;
extern tag_struct_definition global_geometry_block_info_struct;
extern tag_struct_definition global_geometry_section_info_struct;

tag_field structure_instanced_geometry_render_info_fields_v1[] =
{
	{ _field_struct, "section info*", &global_geometry_section_info_struct },
	{ _field_struct, "geometry block info*", &global_geometry_block_info_struct },
	{ _field_block, "render data*", &structure_bsp_cluster_data_block },
	{ _field_block, "instance definition subclusters", &structure_subcluster_block },
	FIELD_TERMINATOR
};

tag_field structure_instanced_geometry_render_info_fields_v2[] =
{
	{ _field_struct, "section info*", &global_geometry_section_info_struct },
	{ _field_struct, "geometry block info*", &global_geometry_block_info_struct },
	{ _field_block, "render data*", &structure_bsp_cluster_data_block_new },
	{ _field_block, "index reorder table*", &global_geometry_section_strip_index_block },
	FIELD_TERMINATOR
};

static tag_field_set structure_instanced_geometry_render_info_struct_field_sets[] =
{
	TAG_FIELD_SET(structure_instanced_geometry_render_info_fields_v1, 0, load_old_structure_instanced_geometry_render_info, sizeof(struct structure_instanced_geometry_render_info_v1)),
	TAG_FIELD_SET(structure_instanced_geometry_render_info_fields_v2, 0, NULL, sizeof(struct structure_instanced_geometry_render_info))
};

TAG_BLOCK_WITH_FIELD_SETS(structure_instanced_geometry_render_info_struct_block, "structure_instanced_geometry_render_info_struct", 1, structure_instanced_geometry_render_info_struct_field_sets, NULL, NULL, NULL, NULL);
tag_struct_definition structure_instanced_geometry_render_info_struct = { "structure_instanced_geometry_render_info_struct", 'igri', "", &structure_instanced_geometry_render_info_struct_block };

GLOBAL_TAG_BLOCK(structure_bsp_instanced_geometry_definition_block, k_maximum_instance_geometry_definitions_per_structure_bsp, sizeof(struct structure_instanced_geometry_definition), structure_instanced_geometry_definition_postprocess, NULL, structure_instanced_geometry_definition_delete)
{
	{ _field_struct, "render info", &structure_instanced_geometry_render_info_struct },
	{ _field_long_integer, "checksum*" },
	{ _field_real_point3d, "bounding sphere center" },
	{ _field_real, "bounding sphere radius" },
	{ _field_struct, "collision info", &global_collision_bsp_struct },
	{ _field_block, "bsp_physics*", &collision_bsp_physics_block },
	{ _field_block, "render leaves*", &structure_bsp_leaf_block },
	{ _field_block, "surface references*", &structure_bsp_surface_reference_block },
	FIELD_TERMINATOR
};

extern tag_reference_definition global_bitmap_reference;

TAG_FLAGS(instanced_geometry_instances_flags, 1)
{
	"not in lightprobes"
};

TAG_ENUM(instanced_geometry_instances_pathfinding_policy_enum, 3)
{
	"cut-out",
	"static",
	"none"
};

TAG_ENUM(instanced_geometry_instances_lightmapping_policy_enum, 2)
{
	"per-pixel",
	"per-vertex"
};

tag_field instanced_geometry_instance_fields_v2[] =
{
	{ _field_real, "scale" },
	{ _field_real_vector3d, "forward" },
	{ _field_real_vector3d, "left" },
	{ _field_real_vector3d, "up" },
	{ _field_real_point3d, "position" },
	{ _field_short_block_index, "instance definition*", &structure_bsp_instanced_geometry_definition_block },
	{ _field_short_integer, "render first bitvector index*" },
	FIELD_PAD(4),
	{ _field_tag_reference, "lightmap bitmap*", &global_bitmap_reference },
	{ _field_long_integer, "checksum*" },
	{ _field_string_id, "name*^" },
	{ _field_short_integer, "pathfinding object index*" },
	FIELD_SKIP(2),
	FIELD_TERMINATOR
};


tag_field instanced_geometry_instance_fields_v3[] =
{
	{ _field_real, "scale" },
	{ _field_real_vector3d, "forward" },
	{ _field_real_vector3d, "left" },
	{ _field_real_vector3d, "up" },
	{ _field_real_point3d, "position" },
	{ _field_short_block_index, "instance definition*", &structure_bsp_instanced_geometry_definition_block },
	{ _field_word_flags, "flags", &instanced_geometry_instances_flags },
	FIELD_PAD(4),
	FIELD_SKIP(12),
	FIELD_SKIP(4),
	{ _field_long_integer, "checksum*" },
	{ _field_string_id, "name*^" },
	{ _field_enum, "pathfinding policy*", &instanced_geometry_instances_pathfinding_policy_enum },
	{ _field_enum, "lightmapping policy*", &instanced_geometry_instances_lightmapping_policy_enum },
	FIELD_TERMINATOR
};

static tag_field_set structure_bsp_instanced_geometry_instances_field_sets[] =
{
	TAG_FIELD_SET(instanced_geometry_instance_fields_v2, 0, load_old_structure_instanced_geometry_instance, sizeof(struct structure_instanced_geometry_instance_v2)),
	TAG_FIELD_SET(instanced_geometry_instance_fields_v2, 0, load_old_structure_instanced_geometry_instance, sizeof(struct structure_instanced_geometry_instance_v2)),
	TAG_FIELD_SET(instanced_geometry_instance_fields_v3, 0, NULL, sizeof(struct structure_instanced_geometry_instance))
};

TAG_BLOCK_WITH_FIELD_SETS(structure_bsp_instanced_geometry_instances_block, "structure_bsp_instanced_geometry_instances_block", k_maximum_instance_geometry_instances_per_structure_bsp, structure_bsp_instanced_geometry_instances_field_sets, NULL, NULL, NULL, NULL);

/* ---------- public code */

bool structure_instanced_geometry_definition_postprocess(long tag_index, structure_instanced_geometry_definition *definition, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		if (!definition->block_info.flags.test(_geometry_block_cached_bit))
		{
			structure_cluster_data *render_data = TAG_BLOCK_GET_ELEMENT(&definition->render_data, 0, structure_cluster_data);

			geometry_block_info_initialize(&definition->block_info);

			if (geometry_postprocess(tag_index, &render_data->section, &definition->section_info))
			{
				get_runtime_platform_type();
			}
			else
			{
				success = false;
			}

			success = success && geometry_section_build_block_info(tag_index, &definition->render_data, &definition->block_info);
		}
		else
		{
			success = success && geometry_section_verify_block_info(tag_index, &definition->render_data, &definition->block_info);
		}
	}

	return success;
}

/* ---------- private code */

static bool load_old_structure_instanced_geometry_render_info(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	structure_instanced_geometry_render_info *new_render_info = (structure_instanced_geometry_render_info *)new_elements;
	structure_instanced_geometry_render_info_v1 *old_render_info = (structure_instanced_geometry_render_info_v1 *)old_elements;
	structure_cluster_data *render_data;
	structure_cluster_data_old *old_render_data;

	new_render_info->section_info = old_render_info->section_info;
	new_render_info->block_info = old_render_info->block_info;

	tag_block_resize(&new_render_info->render_data, 1);
	render_data = TAG_BLOCK_GET_ELEMENT(&new_render_info->render_data, 0, structure_cluster_data);
	old_render_data = TAG_BLOCK_GET_ELEMENT(&old_render_info->render_data, 0, structure_cluster_data_old);

	if (!old_render_data)
	{
		return false;
	}

	geometry_section_move(&render_data->section, &old_render_data->section);
	geometry_section_build_subparts_from_subclusters(&render_data->section, old_render_data, &old_render_info->subclusters, &new_render_info->index_reorder_table);
	tag_block_resize(&old_render_data->strip_segment_references, 0);
	tag_block_resize(&old_render_data->strip_segments, 0);
	tag_block_resize(&old_render_info->render_data, 0);
	new_render_info->section_info.total_subpart_count = (word)render_data->section.subparts.count;
	geometry_section_build_visibility_mopp(&render_data->section, &new_render_info->section_info);

	return true;
}

static void structure_instanced_geometry_definition_delete(tag_block *block, long element_index)
{
	structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(block, element_index, structure_instanced_geometry_definition);

	geometry_cache_block_delete(&definition->block_info);

	if (definition->render_data.count > 0)
	{
		structure_cluster_data *render_data = TAG_BLOCK_GET_ELEMENT(&definition->render_data, 0, structure_cluster_data);

		geometry_delete(&render_data->section);
	}
}

static bool load_old_structure_instanced_geometry_instance(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	structure_instanced_geometry_instance_v2 *old_instance = (structure_instanced_geometry_instance_v2 *)old_elements;
	structure_instanced_geometry_instance *new_instance = (structure_instanced_geometry_instance *)new_elements;

	match_assert(THIS_FILE, 498, version==0 || version==1);
	match_assert(THIS_FILE, 499, old_element_size==sizeof(struct structure_instanced_geometry_instance_v2));
	match_assert(THIS_FILE, 500, new_element_size==sizeof(struct structure_instanced_geometry_instance));

	new_instance->world_transform = old_instance->world_transform;
	new_instance->definition_block_index = old_instance->definition_block_index;
	new_instance->runtime_subcluster_render_first_bitvector_index = old_instance->runtime_subcluster_render_first_bitvector_index;
	new_instance->runtime_magic_render_number = old_instance->runtime_magic_render_number;
	new_instance->transform_checksum = old_instance->transform_checksum;
	new_instance->name = old_instance->name;
	destroy_tag_reference(&old_instance->lightmap_bitmap);

	return true;
}
