/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/sector.h"
#include "animations/animation_graph_definitions.h"
#include "bitmaps/bitmap_extract.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_file_builder.h"
#include "cache/cache_file_vertex_buffers.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/geometry_cache.h"
#include "cache/predicted_resources.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/runtime_platform.h"
#include "game/game.h"
#include "game/game_options.h"
#include "geometry/geometry_block.h"
#include "hs/hs.h"
#include "items/weapon_definitions.h"
#include "main/main_game.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "memory/data.h"
#include "models/model_animation_definitions.h"
#include "models/render_model_definitions.h"
#include "objects/object_definitions.h"
#include "physics/collision_model_definitions.h"
#include "physics/physics_model_definitions.h"
#include "rasterizer/rasterizer_swizzle.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "sound/sound_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "structures/structures.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <direct.h>
#include <stdio.h>
#include "cseries/cseries_platform.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\cache\\cache_file_builder.cpp"

#define BUILD_CACHE_FILE_SCRATCH_SIZE (32 * MEG)

enum
{
	BUILD_CACHE_FILE_SCRATCH_ALIGNMENT = 32,
	BUILD_CACHE_FILE_SCRATCH_ALIGNMENT_MASK = BUILD_CACHE_FILE_SCRATCH_ALIGNMENT - 1
};

enum
{
	/* Where the xbox loads the tags. The structure bsp ends where the tag cache does. */
	k_tag_cache_base_address = 0x80061000,

	k_structure_bsp_alignment = 2048,

	k_maximum_solo_cache_file_size = 0x10600000,
	k_maximum_multiplayer_cache_file_size = 61 * MEG,
	k_maximum_main_menu_cache_file_size = 25 * MEG
};

enum
{
	MAXIMUM_SIMULTANEOUS_TAG_INSTANCES = 4000
};

enum
{
	k_string_id_cache_name_length = 128,
	k_maximum_string_id_count = 4096,
	k_maximum_string_id_storage = 0x20000
};

enum
{
	LOW_DETAIL_TEXTURE_MAX_SIZE = 16,
	k_low_detail_mipmap_count = 3
};

enum
{
	k_tags_per_progress_dot = 100
};

enum
{
	_tag_memory_tag_field = 0,
	_tag_memory_padding,
	_tag_memory_bitmap,
	_tag_memory_low_detail_bitmap,
	_tag_memory_sound,
	_tag_memory_vertex_buffer,
	_tag_memory_geometry,
	_tag_memory_total,
	k_tag_memory_count
};

enum
{
	k_tag_memory_name_length = 1024,
	k_tag_memory_line_length = 180
};

/* ---------- macros */

#define BYTES_TO_MEGABYTES(size) (size) / (real)MEG

#define TIME_BUILD_STEP(name, step) \
	{ \
		unsigned long start_time = system_milliseconds(); \
		unsigned long elapsed_time; \
\
		step; \
		elapsed_time = system_milliseconds() - start_time; \
		printf(#name " %f seconds\n", elapsed_time * 0.001f); \
		fflush(stdout); \
	}

/* ---------- types */

struct test_miplevel_color
{
	word alpha;
	word red;
	word green;
	word blue;
};

/* What a tag takes in the cache file. */
struct tag_memory_instance
{
	long memory_usage[k_tag_memory_count];
};

/* What all blocks or data of a definition take in the tags of a group. */
struct tag_memory_block
{
	tag_block_definition const *block_definition;
	tag_data_definition const *data_definition;
	long tag_block_count;
	long tag_block_element_count;
	long tag_block_field_size;
	long tag_block_padding_size;
	long tag_data_count;
	long tag_data_size;
};

struct tag_memory_group
{
	unsigned long group_tag;
	array_template<tag_memory_block> blocks;
};

/* ---------- prototypes */

static bool build_cache_file_write_header_and_compress(cache_file_header *header);
static bool build_cache_file_cull_tags(void);
static bool strip_uncompressed_animation_data(void);
static void *stream_vertex_data_to_buffer(unsigned long key, void *buffer, void *real_base_address, void *virtual_base_address, void **vertex_buffers, long *vertex_buffer_count);
static long stream_structure_bsp_to_buffer(scenario_structure_bsp_reference *reference, void *buffer, char **tag_names, bool attribute_memory, void *virtual_base_address);
static bool build_object_predicted_resources(void);
static bool build_first_person_weapon_predicted_resources(void);
static bool build_scenario_predicted_resources(void);
static bool build_cache_file_add_structure_bsps(void *scratch, char **tag_names, long *largest_structure_bsp_size);
static bool build_cache_file_add_string_ids(cache_file_header *header, void *scratch);
static bool build_cache_file_add_geometry_block(void *scratch, long owner_tag_index, void *owner_structure, long owner_structure_size, tag_block *tag_section, geometry_block_info *geometry_block, long *out_block_size);
static bool build_cache_file_add_geometry_blocks(void *scratch);
static bool build_cache_file_add_bitmap_pixels(void *scratch);
static void downsample_bitmap(bitmap_data *bitmap, long mipmap_count);
static bool write_test_miplevels_to_file(bitmap_data *bitmap, long mipmap_offset, void *scratch, long *pixels_offset, long *pixels_size);
static bool write_bitmap_to_cache_file(bitmap_data *bitmap, long mipmap_offset, bool update_flags, void *scratch, long *pixels_offset, long *pixels_size);
static bool create_transparent_default_texture(void *scratch, long *pixels_offset, long *pixels_size);
static bool create_low_detail_chain(char *path, void *scratch, bitmap_data *bitmap, long mipmap_index, long *pixels_offset, long *pixels_size, short *out_mipmap_count, short *out_format, long mipmap_count);
static void verify_low_detail_cache(void);
static bool build_cache_file_add_low_detail_bitmap_pixels(cache_file_header *header, void *scratch);
static bool build_cache_file_add_sound_samples(void *scratch);
static bool build_cache_file_strip_debug_geometry(void);
static bool build_cache_file_add_tags(cache_file_header *header, void *buffer, void *scratch, char **tag_names, long largest_structure_bsp_size);
static void *stream_tag_block_to_buffer(long tag_index, tag_block *block, char **tag_names, bool attribute_memory, void *stream, void *stream_base_address, void **virtual_base_address_reference);
static bool build_cache_file_process_all_structure_bsps(void);
static void created_vertex_buffer(rasterizer_vertex_buffer *vertex_buffer, long owner_tag_index, bool new_data);
static tag_memory_group *find_tag_memory_group(unsigned long group_tag);
static tag_memory_block *find_tag_memory_block(long tag_index, tag_block_definition const *block_definition);
static tag_memory_block *find_tag_memory_data(long tag_index, tag_data_definition const *data_definition);
static void attribute_tag_memory(long tag_index, long memory_type, long memory_size);
static void attribute_block_memory(tag_memory_block *block_memory, long element_count, long field_size);
static void attribute_block_padding(tag_memory_block *block_memory, long padding_size);
static void attribute_data_memory(tag_memory_block *block_memory, long data_size);
static void dump_tag_memory(tag_memory_instance *instances);
static void dump_group_memory(void);

/* ---------- globals */

char const *k_tag_memory_names[k_tag_memory_count] =
{
	"tag",
	"padding",
	"bitmap",
	"lowdetail",
	"sound",
	"vertices",
	"geometry",
	"total"
};

static test_miplevel_color test_miplevel_colors[] =
{
	{ 255, 255, 0, 0 },
	{ 255, 255, 128, 0 },
	{ 255, 255, 255, 0 },
	{ 255, 128, 255, 128 },
	{ 255, 0, 255, 0 },
	{ 255, 0, 255, 1 },
	{ 255, 0, 0, 1 },
	{ 255, 128, 128, 1 },
	{ 255, 0, 0, 0 },
	{ 255, 128, 128, 128 },
	{ 255, 255, 255, 1 }
};

static tag_memory_instance tag_memory_instances[MAXIMUM_SIMULTANEOUS_TAG_INSTANCES];
static array_template<tag_memory_group> tag_memory_groups;

/* ---------- code */

static inline void *align_stream(void *stream)
{
	if ((unsigned long)stream & 3)
	{
		stream = (void *)(((unsigned long)stream | 3) + 1);
	}

	return stream;
}

void build_cache_file_for_scenario(char **arguments)
{
	unsigned long build_start_time = system_milliseconds();
	char const *scenario_path = arguments[0];
	char const *scenario_name = tag_name_strip_path(scenario_path);
	void *scratch_allocation = match_malloc(THIS_FILE, 208, BUILD_CACHE_FILE_SCRATCH_SIZE + BUILD_CACHE_FILE_SCRATCH_ALIGNMENT_MASK);
	void *scratch = (void *)(((unsigned long)scratch_allocation + BUILD_CACHE_FILE_SCRATCH_ALIGNMENT_MASK) & ~BUILD_CACHE_FILE_SCRATCH_ALIGNMENT_MASK);
	void *geometry_scratch_allocation = match_malloc(THIS_FILE, 211, BUILD_CACHE_FILE_SCRATCH_SIZE + BUILD_CACHE_FILE_SCRATCH_ALIGNMENT_MASK);
	void *geometry_scratch = (void *)(((unsigned long)geometry_scratch_allocation + BUILD_CACHE_FILE_SCRATCH_ALIGNMENT_MASK) & ~BUILD_CACHE_FILE_SCRATCH_ALIGNMENT_MASK);
	unsigned long default_region_index;
	unsigned long original_region_index;
	unsigned long original_default_region_index;
	runtime_platform_type original_platform_type;
	game_options options;
	bool success;

	cache_file_vertex_buffer_regions_initialize();

	match_assert(THIS_FILE, 216, !IsBadWritePtr(scratch, BUILD_CACHE_FILE_SCRATCH_SIZE));
	match_assert(THIS_FILE, 217, !IsBadWritePtr(geometry_scratch, BUILD_CACHE_FILE_SCRATCH_SIZE));
	match_assert(THIS_FILE, 218, scratch && geometry_scratch);
	match_assert(THIS_FILE, 219, !((unsigned long)scratch&31));
	match_assert(THIS_FILE, 220, !((unsigned long)geometry_scratch&31));

	printf("starting to build cache file\n");
	_mkdir("maps");
	csmemset(tag_memory_instances, 0, sizeof(tag_memory_instances));

	original_platform_type = set_runtime_platform_type(_runtime_platform_xbox);
	default_region_index = create_cache_file_vertex_buffer_region(created_vertex_buffer);
	original_region_index = set_active_cache_file_vertex_buffer_region(default_region_index);

	csmemset(&options, 0, sizeof(options));
	options.game_mode = 5;
	csstrnzcpy(options.map_name, scenario_path, sizeof(options.map_name));

	TIME_BUILD_STEP(scenario_load, success = main_game_load_map(1, &options));

	if (success)
	{
		set_cache_file_vertex_buffer_region_key(default_region_index, global_scenario_index);

		TIME_BUILD_STEP(game_initialize_for_new_map, game_initialize_for_new_map(&options));
		TIME_BUILD_STEP(game_create_objects, game_create_objects());
		TIME_BUILD_STEP(build_cache_file_process_all_structure_bsps, success = build_cache_file_process_all_structure_bsps());

		if (success)
		{
			TIME_BUILD_STEP(game_dispose_from_old_structure_bsp, game_dispose_from_old_structure_bsp());
			TIME_BUILD_STEP(game_dispose_from_old_map, game_dispose_from_old_map());
			TIME_BUILD_STEP(hs_scenario_postprocess, success = hs_scenario_postprocess(true));

			if (success)
			{
				cache_file_header header;
				char *tag_names[MAXIMUM_SIMULTANEOUS_TAG_INSTANCES];
				long largest_structure_bsp_size;

				csmemset(&header, 0, sizeof(header));
				strncpy(header.name, scenario_name, sizeof(header.name) - 1);
				header.scenario_type = global_scenario_get()->type;
				header.header_signature = k_cache_file_header_signature;
				header.version = k_cache_file_version;
				header.footer_signature = k_cache_file_footer_signature;
				strncpy(header.build_number, BUILD_STRING, sizeof(header.build_number) - 1);
				csmemset(tag_names, 0, sizeof(tag_names));

				TIME_BUILD_STEP(build_cache_file_begin, success = build_cache_file_begin(scenario_name));

				if (success)
				{
					TIME_BUILD_STEP(build_cache_file_cull_tags, success = build_cache_file_cull_tags());
				}

				if (success)
				{
					TIME_BUILD_STEP(strip_uncompressed_animation_data, success = strip_uncompressed_animation_data());
				}

				if (success)
				{
					TIME_BUILD_STEP(build_cache_file_strip_debug_geometry, success = build_cache_file_strip_debug_geometry());
				}

				if (success)
				{
					TIME_BUILD_STEP(build_object_predicted_resources, success = build_object_predicted_resources());
				}

				if (success)
				{
					TIME_BUILD_STEP(build_first_person_weapon_predicted_resources, success = build_first_person_weapon_predicted_resources());
				}

				if (success)
				{
					TIME_BUILD_STEP(build_scenario_predicted_resources, success = build_scenario_predicted_resources());
				}

				/* the first time only finds out where the tags will be */
				if (success)
				{
					TIME_BUILD_STEP(build_cache_file_add_tags, success = build_cache_file_add_tags(&header, NULL, NULL, tag_names, 0));
				}

				if (success)
				{
					TIME_BUILD_STEP(build_cache_file_add_geometry_blocks, success = build_cache_file_add_geometry_blocks(scratch));
				}

				if (success)
				{
					TIME_BUILD_STEP(build_cache_file_add_structure_bsps, success = build_cache_file_add_structure_bsps(scratch, tag_names, &largest_structure_bsp_size));
				}

				if (success)
				{
					TIME_BUILD_STEP(build_cache_file_add_string_ids, success = build_cache_file_add_string_ids(&header, scratch));
				}

				if (success)
				{
					TIME_BUILD_STEP(build_cache_file_add_bitmap_pixels, success = build_cache_file_add_bitmap_pixels(scratch));
				}

				if (success)
				{
					TIME_BUILD_STEP(build_cache_file_add_low_detail_bitmap_pixels, success = build_cache_file_add_low_detail_bitmap_pixels(&header, scratch));
				}

				if (success)
				{
					TIME_BUILD_STEP(build_cache_file_add_sound_samples, success = build_cache_file_add_sound_samples(scratch));
				}

				if (success)
				{
					TIME_BUILD_STEP(build_cache_file_add_tags, success = build_cache_file_add_tags(&header, scratch, geometry_scratch, tag_names, largest_structure_bsp_size));
				}

				if (success)
				{
					TIME_BUILD_STEP(build_cache_file_write_header_and_compress, success = build_cache_file_write_header_and_compress(&header));
				}

				if (success)
				{
					printf("successfully built cache file.\n");
					printf("total time %f\n", (system_milliseconds() - build_start_time) * 0.001f);
				}
			}
		}
	}

	dump_tag_memory(tag_memory_instances);
	dump_group_memory();
	tag_memory_groups.clear();

	if (!success)
	{
		build_cache_file_cancel();
		error(_error_delayed, "### FAILED TO BUILD CACHE FILE.\n");
	}

	scenario_unload();

	original_default_region_index = set_active_cache_file_vertex_buffer_region(original_region_index);
	match_assert(THIS_FILE, 430, original_default_region_index==default_region_index);
	free_cache_file_vertex_buffer_region(default_region_index);
	cache_file_vertex_buffer_regions_dispose();
	set_runtime_platform_type(original_platform_type);

	match_free(THIS_FILE, 440, geometry_scratch_allocation);
	match_free(THIS_FILE, 441, scratch_allocation);
}

static bool build_cache_file_write_header_and_compress(cache_file_header *header)
{
	bool success = true;
	long maximum_size;

	header->size = build_cache_file_size();
	header->checksum = build_cache_file_checksum();

	switch (header->scenario_type)
	{
	case _scenario_type_solo:
		maximum_size = k_maximum_solo_cache_file_size;
		break;
	case _scenario_type_multiplayer:
		maximum_size = k_maximum_multiplayer_cache_file_size;
		break;
	case _scenario_type_main_menu:
		maximum_size = k_maximum_main_menu_cache_file_size;
		break;
	default:
		match_halt(THIS_FILE, 464);
		break;
	}

	if (header->size > maximum_size)
	{
		printf("cache file %.2fM too large (should be %.2fM but was %.2fM)\n",
			BYTES_TO_MEGABYTES(header->size - maximum_size),
			BYTES_TO_MEGABYTES(maximum_size),
			BYTES_TO_MEGABYTES(header->size));
		success = false;
	}
	else
	{
		printf("compressing %.2fM...", BYTES_TO_MEGABYTES(header->size));
		header->compressed = true;

		if (build_cache_file_end(header))
		{
			printf("done\n");
		}
		else
		{
			printf("FAILED!\n");
			success = false;
		}
	}

	return success;
}

static bool build_cache_file_cull_tags(void)
{
	tag_block_resize(&global_scenario_get()->hs_source_files, 0);

	return true;
}

static bool strip_uncompressed_animation_data(void)
{
	bool success = true;
	tag_iterator iterator;
	long graph_index;

	printf("\nculling uncompressed model animation data...");
	tag_iterator_new(&iterator, ANIMATION2_GRAPH_DEFINITION_TAG);

	while (success && (graph_index = tag_iterator_next(&iterator)) != NONE)
	{
		c_animation2_graph_definition *graph = animation2_graph_definition_get(graph_index);
		short rig_count;
		short rig_index;

		match_vassert(THIS_FILE, 510, graph, "failed to locate c_animation2_graph_definition\n");
		rig_count = (short)graph->m_rigs.count;

		for (rig_index = 0; success && rig_index < rig_count; rig_index++)
		{
			c_animation2_rig_definition *rig = graph->get_rig(rig_index);
			short animation_count;
			short animation_index;

			match_vassert(THIS_FILE, 519, rig, "failed to locate animation rig\n");
			animation_count = (short)rig->m_animations.count;

			for (animation_index = 0; success && animation_index < animation_count; animation_index++)
			{
				animation *animation = (struct animation *)rig->get_animation(animation_index);

				if (TEST_FLAG(animation->flags, _animation_compressed_bit) && animation->compressed_data_offset)
				{
					csmemmove(animation->data.address, (byte *)animation->data.address + animation->compressed_data_offset, animation->data.size - animation->compressed_data_offset);

					if (tag_data_resize(&animation->data, animation->data.size - animation->compressed_data_offset) && tag_data_resize(&animation->default_data, 0))
					{
						animation->compressed_data_offset = 0;
					}
					else
					{
						error(_error_silent, "### ERROR the animation graph '%s' animation '%s' failed to strip out uncompressed data", tag_get_name(graph_index), animation->name);
						success = false;
					}
				}
			}
		}
	}

	if (success)
	{
		printf("done\n");
	}
	else
	{
		printf("errors\n");
	}

	return success;
}

static void *stream_vertex_data_to_buffer(unsigned long key, void *buffer, void *real_base_address, void *virtual_base_address, void **vertex_buffers, long *vertex_buffer_count)
{
	unsigned long region_index = get_cache_file_vertex_buffer_region_from_key(key);
	cache_file_vertex_data_definition definition;

	match_assert(THIS_FILE, 703, region_index!=NONE);

	dump_cache_file_vertex_buffer_region_data(region_index, buffer, real_base_address, virtual_base_address, &definition);
	*vertex_buffer_count = definition.vertex_buffer_count;
	*vertex_buffers = definition.vertex_buffers;

	return definition.end;
}

/* returns the size */
static long stream_structure_bsp_to_buffer(scenario_structure_bsp_reference *reference, void *buffer, char **tag_names, bool attribute_memory, void *virtual_base_address)
{
	cache_file_structure_bsp_header *header = (cache_file_structure_bsp_header *)buffer;
	unsigned long key;
	void *stream;

	match_assert(THIS_FILE, 751, reference->structure_bsp.index!=NONE);

	stream = align_stream(header + 1);
	csmemset(header, 0, sizeof(*header));
	header->signature = k_cache_file_structure_bsp_header_signature;
	key = reference->structure_bsp.index;
	stream = stream_vertex_data_to_buffer(key, stream, header, virtual_base_address, (void **)&header->vertex_buffers, &header->vertex_buffer_count);

	{
		void *virtual_address = offset_pointer(virtual_base_address, pointer_difference(header, stream));
		long tag_index = reference->structure_bsp.index;

		stream = align_stream(stream_tag_block_to_buffer(tag_index, tag_get_root_block(tag_index), tag_names, attribute_memory, stream, stream, &virtual_address));
		header->structure_bsp = (structure_bsp *)virtual_address;
	}

	if (reference->structure_lightmap.index != NONE)
	{
		void *virtual_address = offset_pointer(virtual_base_address, pointer_difference(header, stream));
		long tag_index = reference->structure_lightmap.index;

		stream = align_stream(stream_tag_block_to_buffer(tag_index, tag_get_root_block(tag_index), tag_names, attribute_memory, stream, stream, &virtual_address));
		header->structure_lightmap = (structure_lightmap *)virtual_address;
	}

	return (pointer_difference(header, stream) + k_structure_bsp_alignment - 1) & ~(k_structure_bsp_alignment - 1);
}

static bool build_object_predicted_resources(void)
{
	tag_iterator iterator;
	long object_definition_index;

	tag_iterator_new(&iterator, OBJECT_DEFINITION_TAG);

	while ((object_definition_index = tag_iterator_next(&iterator)) != NONE)
	{
		object_definition *definition = object_definition_get(object_definition_index);

		predicted_resources_clear(&definition->object.predicted_resources);
		predicted_resources_add_resources_from_model_tag(&definition->object.predicted_resources, definition->object.model.index);
	}

	return true;
}

static bool build_first_person_weapon_predicted_resources(void)
{
	tag_iterator iterator;
	long weapon_definition_index;

	tag_iterator_new(&iterator, WEAPON_DEFINITION_TAG);

	for (weapon_definition_index = tag_iterator_next(&iterator); weapon_definition_index != NONE; weapon_definition_index = tag_iterator_next(&iterator))
	{
		weapon_definition *definition = weapon_definition_get(weapon_definition_index);
		tag_block *predicted_resources = &definition->weapon.predicted_resources;
		short trigger_index;

		predicted_resources_clear(predicted_resources);
		predicted_resources_add_resources_from_weapon_tag(predicted_resources, weapon_definition_index);
		predicted_resources_add_resources_from_render_model_tag(predicted_resources, definition->weapon.interface_definition.first_person.model.index);
		predicted_resources_add_resources_from_effect_tag(predicted_resources, definition->weapon.ready_effect.index);
		predicted_resources_add_resources_from_effect_tag(predicted_resources, definition->weapon.overheated_effect.index);

		for (trigger_index = 0; trigger_index < definition->weapon.triggers.count; trigger_index++)
		{
			weapon_trigger_definition *trigger = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, weapon_trigger_definition);
			short firing_effect_index;

			for (firing_effect_index = 0; firing_effect_index < trigger->firing_effects.count; firing_effect_index++)
			{
				trigger_firing_effect *firing_effect = TAG_BLOCK_GET_ELEMENT(&trigger->firing_effects, firing_effect_index, trigger_firing_effect);

				predicted_resources_add_resources_from_effect_tag(predicted_resources, firing_effect->effects[0].index);
				predicted_resources_add_resources_from_effect_tag(predicted_resources, firing_effect->effects[1].index);
				predicted_resources_add_resources_from_effect_tag(predicted_resources, firing_effect->effects[2].index);
			}
		}
	}

	return true;
}

/* The main menu needs all of its bitmaps. */
static bool build_scenario_predicted_resources(void)
{
	scenario *scenario = global_scenario_get();

	if (scenario && scenario->type == _scenario_type_main_menu)
	{
		tag_iterator iterator;
		long bitmap_group_index;

		tag_iterator_new(&iterator, BITMAP_GROUP_TAG);
		predicted_resources_clear(&scenario->predicted_ui_resources);

		for (bitmap_group_index = tag_iterator_next(&iterator); bitmap_group_index != NONE; bitmap_group_index = tag_iterator_next(&iterator))
		{
			bitmap_group *group = bitmap_group_get(bitmap_group_index);
			short bitmap_index;

			for (bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
			{
				predicted_resources_add_resource(&scenario->predicted_ui_resources, _predicted_resource_bitmap, bitmap_group_index, bitmap_index);
			}
		}
	}

	return true;
}

static bool build_cache_file_add_structure_bsps(void *scratch, char **tag_names, long *largest_structure_bsp_size)
{
	scenario *scenario = global_scenario_get();
	bool success = true;
	short reference_index;

	*largest_structure_bsp_size = 0;

	for (reference_index = 0; reference_index < scenario->structure_bsp_references.count; reference_index++)
	{
		scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, reference_index, scenario_structure_bsp_reference);
		long size = stream_structure_bsp_to_buffer(reference, scratch, tag_names, false, NULL);
		void *address = (void *)(k_tag_cache_base_address + k_tag_cache_size - size);
		unsigned long region_index;
		long offset;

		stream_structure_bsp_to_buffer(reference, scratch, tag_names, true, address);

		if (build_cache_file_add_resource(scratch, size, &offset))
		{
			reference->size = size;
			reference->offset = offset;
			reference->address = address;

			if (size > *largest_structure_bsp_size)
			{
				*largest_structure_bsp_size = size;
			}

			printf("structure bsp '%s' is %3.2fM\n", tag_get_name(reference->structure_bsp.index), BYTES_TO_MEGABYTES(size));
		}
		else
		{
			printf("failed to write the structure-bsp '%s' to the cache file\n", tag_get_name(reference->structure_bsp.index));
			success = false;
		}

		region_index = get_cache_file_vertex_buffer_region_from_key(reference->structure_bsp.index);
		match_assert(THIS_FILE, 949, region_index!=NONE);
		free_cache_file_vertex_buffer_region(region_index);
	}

	return success;
}

static bool build_cache_file_add_string_ids(cache_file_header *header, void *scratch)
{
	{
		char *buffer = (char *)scratch;
		char **string_pointers;
		long string_count;
		long string_index;

		string_id_get_pointers(&string_pointers, &string_count);

		for (string_index = 0; string_index < string_count; string_index++)
		{
			strncpy(&buffer[string_index * k_string_id_cache_name_length], string_pointers[string_index], k_string_id_cache_name_length);
		}

		build_cache_file_add_resource(buffer, string_count * k_string_id_cache_name_length, &header->string_id_buffers_offset);
		header->string_id_count = string_count;
	}

	{
		char storage[k_maximum_string_id_storage];
		long storage_offsets[k_maximum_string_id_count];
		long storage_count = 0;
		char **string_pointers;
		long string_count;
		long string_index;

		string_id_get_pointers(&string_pointers, &string_count);

		for (string_index = 0; string_index < string_count; string_index++)
		{
			char const *string = string_pointers[string_index];
			char *destination = &storage[storage_count];

			storage_offsets[string_index] = storage_count;
			match_assert(THIS_FILE, 1008, strlen("") == 0);
			storage_count += strlen(string) + 1;
			match_assert(THIS_FILE, 1011, storage_count < k_maximum_string_id_storage);
			strcpy(destination, string);
		}

		header->string_id_data_count = storage_count;
		build_cache_file_add_resource(storage_offsets, string_count * sizeof(long), &header->string_id_index_offset);

		return build_cache_file_add_resource(storage, storage_count, &header->string_id_data_offset);
	}
}

static bool build_cache_file_add_geometry_block(void *scratch, long owner_tag_index, void *owner_structure, long owner_structure_size, tag_block *tag_section, geometry_block_info *geometry_block, long *out_block_size)
{
	bool success = false;
	long block_size;

	match_assert(THIS_FILE, 1037, owner_tag_index!=NONE);
	match_assert(THIS_FILE, 1038, owner_structure);
	match_assert(THIS_FILE, 1039, owner_structure_size>=sizeof(struct tag_block));
	match_assert(THIS_FILE, 1040, tag_section);
	match_assert(THIS_FILE, 1041, geometry_block);
	match_assert(THIS_FILE, 1042, out_block_size);

	if (geometry_block_info_valid(geometry_block))
	{
		long block_offset;

		match_assert(THIS_FILE, 1047, geometry_block->geometry_block_offset==NONE);

		block_size = geometry_section_stream_to_block(owner_tag_index, tag_section, geometry_block, (byte *)scratch);

		if (build_cache_file_add_resource(scratch, block_size, &block_offset))
		{
			geometry_block->geometry_block_offset = block_offset;
			geometry_block->geometry_block_size = block_size;
			geometry_block_link(owner_tag_index, owner_structure, owner_structure_size, tag_section, geometry_block);
			success = true;
		}
	}
	else
	{
		block_size = 0;
		success = true;
	}

	*out_block_size = block_size;

	return success;
}

static bool build_cache_file_add_geometry_blocks(void *scratch)
{
	scenario *scenario = global_scenario_get();
	bool success = true;
	long geometry_block_count = 0;
	long geometry_block_size = 0;
	unsigned long old_region_index;
	unsigned long new_region_index;
	long render_model_index;
	long reference_index;

	printf("adding geometry...");

	new_region_index = get_cache_file_vertex_buffer_region_from_key(global_scenario_index);
	match_assert(THIS_FILE, 1107, new_region_index!=NONE);
	old_region_index = set_active_cache_file_vertex_buffer_region(new_region_index);

	tag_iterator iterator;
	tag_iterator_new(&iterator, RENDER_MODEL_DEFINITION_TAG);

	for (render_model_index = tag_iterator_next(&iterator); render_model_index != NONE; render_model_index = tag_iterator_next(&iterator))
	{
		render_model_definition *render_model = render_model_definition_get(render_model_index);
		long section_index;

		for (section_index = 0; section_index < render_model->sections.count; section_index++)
		{
			render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);
			long block_size;

			if (!build_cache_file_add_geometry_block(scratch, render_model_index, section, sizeof(*section), &section->section_data, &section->block_info, &block_size))
			{
				printf("failed to add model geometry to cache file.\n");
				success = false;
				break;
			}

			if (block_size > 0)
			{
				geometry_block_count++;
				geometry_block_size += block_size;
				attribute_tag_memory(render_model_index, _tag_memory_geometry, block_size);
			}
		}
	}

	set_active_cache_file_vertex_buffer_region(old_region_index);

	for (reference_index = 0; success && reference_index < scenario->structure_bsp_references.count; reference_index++)
	{
		scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, reference_index, scenario_structure_bsp_reference);
		unsigned long new_region_index = get_cache_file_vertex_buffer_region_from_key(reference->structure_bsp.index);
		unsigned long old_region_index;
		structure_bsp *structure;
		long cluster_index;

		match_assert(THIS_FILE, 1161, new_region_index!=NONE);
		old_region_index = set_active_cache_file_vertex_buffer_region(new_region_index);
		structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, reference->structure_bsp.index);

		for (cluster_index = 0; success && cluster_index < structure->clusters.count; cluster_index++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
			long block_size;

			if (!build_cache_file_add_geometry_block(scratch, reference->structure_bsp.index, cluster, sizeof(*cluster), &cluster->cluster_data, &cluster->block_info, &block_size))
			{
				printf("failed to add structure geometry to cache file.\n");
				success = false;
				break;
			}

			if (block_size > 0)
			{
				geometry_block_count++;
				geometry_block_size += block_size;
				attribute_tag_memory(reference->structure_bsp.index, _tag_memory_geometry, block_size);
			}
		}

		if (reference->structure_lightmap.index != NONE)
		{
			structure_lightmap *lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, reference->structure_lightmap.index);
			long group_index;

			for (group_index = 0; success && group_index < lightmap->groups.count; group_index++)
			{
				structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, group_index, structure_lightmap_group);
				long section_index;
				long object_index;

				for (section_index = 0; success && section_index < group->sections.count; section_index++)
				{
					structure_lightmap_section *section = TAG_BLOCK_GET_ELEMENT(&group->sections, section_index, structure_lightmap_section);
					long block_size;

					if (!build_cache_file_add_geometry_block(scratch, reference->structure_lightmap.index, section, sizeof(*section), &section->section_data, &section->block_info, &block_size))
					{
						printf("failed to add lightmap cluster geometry to cache file.\n");
						success = false;
						break;
					}

					if (block_size > 0)
					{
						geometry_block_count++;
						geometry_block_size += block_size;
						attribute_tag_memory(reference->structure_lightmap.index, _tag_memory_geometry, block_size);
					}
				}

				for (object_index = 0; success && object_index < group->scenery_objects.count; object_index++)
				{
					structure_lightmap_scenery_object *object = TAG_BLOCK_GET_ELEMENT(&group->scenery_objects, object_index, structure_lightmap_scenery_object);

					for (section_index = 0; section_index < object->sections.count; section_index++)
					{
						structure_lightmap_section *section = TAG_BLOCK_GET_ELEMENT(&object->sections, section_index, structure_lightmap_section);
						long block_size;

						if (!build_cache_file_add_geometry_block(scratch, reference->structure_lightmap.index, section, sizeof(*section), &section->section_data, &section->block_info, &block_size))
						{
							printf("failed to add lightmap object geometry to cache file.\n");
							success = false;
							break;
						}

						if (block_size > 0)
						{
							geometry_block_count++;
							geometry_block_size += block_size;
							attribute_tag_memory(reference->structure_lightmap.index, _tag_memory_geometry, block_size);
						}
					}
				}
			}
		}

		set_active_cache_file_vertex_buffer_region(old_region_index);
	}

	printf("added %d for %3.2fM\n", geometry_block_count, BYTES_TO_MEGABYTES(geometry_block_size));

	return success;
}

static bool build_cache_file_add_bitmap_pixels(void *scratch)
{
	bool success = true;
	long bitmap_count = 0;
	long bitmap_size = 0;
	long specific_count[k_texture_size_count] = { 0, 0 };
	long specific_size[k_texture_size_count] = { 0, 0 };
	tag_iterator iterator;
	long bitmap_group_index;

	printf("adding bitmaps...");
	tag_iterator_new(&iterator, BITMAP_GROUP_TAG);

	for (bitmap_group_index = tag_iterator_next(&iterator); bitmap_group_index != NONE; bitmap_group_index = tag_iterator_next(&iterator))
	{
		bitmap_group *bitmap_group = bitmap_group_get(bitmap_group_index);
		char const *group_name = tag_get_name(bitmap_group_index);
		short bitmap_index;

		for (bitmap_index = 0; bitmap_index < bitmap_group->bitmaps.count; bitmap_index++)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
			long total_pixels_size = 0;

			SET_FLAG(bitmap->flags, _bitmap_cached_bit, true);

			if (success)
			{
				bitmap_count++;
				e_texture_size texture_size_order[k_texture_size_count] = { _texture_size_low, _texture_size_standard };
				long order_index;

				for (order_index = 0; order_index < k_texture_size_count; order_index++)
				{
					e_texture_size texture_size = texture_size_order[order_index];
					long mipmap_offset = texture_size_get_mipmap_offset(texture_size);
					long pixels_offset;
					long pixels_size;

					bitmap->cache_pixels_offset[texture_size] = 0;
					bitmap->cache_block_index[texture_size] = NONE;
					bitmap->pixels_size[texture_size] = 0;
					bitmap->cache_base_address[texture_size] = NULL;

					if (TEST_FLAG(bitmap->flags, _bitmap_mipmap_debug_level_bit))
					{
						success = write_test_miplevels_to_file(bitmap, mipmap_offset, scratch, &pixels_offset, &pixels_size);
					}
					else
					{
						write_bitmap_to_cache_file(bitmap, mipmap_offset, texture_size == _texture_size_standard, scratch, &pixels_offset, &pixels_size);
					}

					bitmap->cache_pixels_offset[texture_size] = pixels_offset;
					bitmap->pixels_size[texture_size] = pixels_size;

					if (pixels_size > 0)
					{
						total_pixels_size += pixels_size;
						bitmap_size += pixels_size;
						specific_count[texture_size]++;
						specific_size[texture_size] += pixels_size;
					}
				}

				attribute_tag_memory(bitmap_group_index, _tag_memory_bitmap, total_pixels_size);
			}
			else
			{
				printf("failed to add bitmap to cache file.\n");
				success = false;
				break;
			}
		}
	}

	printf("added %d for %3.2fM. standard:%ld (%3.2fM) medium:%ld (%3.2fM)\n",
		bitmap_count,
		BYTES_TO_MEGABYTES(bitmap_size),
		specific_count[_texture_size_standard],
		BYTES_TO_MEGABYTES(specific_size[_texture_size_standard]),
		specific_count[_texture_size_low],
		BYTES_TO_MEGABYTES(specific_size[_texture_size_low]));

	return success;
}

/* takes the largest mipmaps away */
static void downsample_bitmap(bitmap_data *bitmap, long mipmap_count)
{
	void *mipmap_address = bitmap_mipmap_address(bitmap, (short)mipmap_count);
	long offset = pointer_difference(mipmap_address, bitmap->base_address);

	bitmap->base_address = mipmap_address;
	bitmap->width /= FLAG(mipmap_count);
	bitmap->height /= FLAG(mipmap_count);
	bitmap->mipmap_count -= (short)mipmap_count;
	bitmap->pixels_offset += offset;
	bitmap->pixels_size[_texture_size_standard] -= offset;
}

/* fills every mipmap with a color of its own */
static bool write_test_miplevels_to_file(bitmap_data *bitmap, long mipmap_offset, void *scratch, long *pixels_offset, long *pixels_size)
{
	bool success = false;
	unsigned long transparent_color = 0;

	if (bitmap->type != _bitmap_type_2d)
	{
		printf("  ERROR: attempt to write MIPmap test bitmap for non-2D bitmap\n");
	}
	else if (bitmap->mipmap_count < 1)
	{
		printf("  ERROR: attempt to write MIPmap test levels for un-MIPMapped 2D bitmap\n");
	}
	else
	{
		short mipmap_index;

		for (mipmap_index = 0; mipmap_index <= bitmap->mipmap_count; mipmap_index++)
		{
			word alpha = test_miplevel_colors[mipmap_index].alpha;
			word red = test_miplevel_colors[mipmap_index].red;
			word green = test_miplevel_colors[mipmap_index].green;
			word blue = test_miplevel_colors[mipmap_index].blue;
			unsigned long color = (((((alpha << 8) | red) << 8) | green) << 8) | blue;

			if (TEST_FLAG(bitmap->flags, _bitmap_compressed_bit))
			{
				bitmap_data *mipmap = bitmap_2d_new((short)MAX(bitmap->width >> mipmap_index, 1), (short)MAX(bitmap->height >> mipmap_index, 1), 0, _bitmap_format_a8r8g8b8);

				bitmap_fill_level(mipmap, 0, color);
				bitmap_compress_to_mipmap(mipmap, bitmap, mipmap_index, &transparent_color);
				bitmap_delete(mipmap);
			}
			else
			{
				switch (bitmap->format)
				{
				case _bitmap_format_r5g6b5:
					bitmap_fill_pixel16_level(bitmap, mipmap_index, (word)((((red << 6) | green) << 5) | blue));
					break;
				case _bitmap_format_a1r5g5b5:
					bitmap_fill_pixel16_level(bitmap, mipmap_index, (word)((((((alpha << 5) | red) << 5) | green) << 5) | blue));
					break;
				case _bitmap_format_a4r4g4b4:
					bitmap_fill_pixel16_level(bitmap, mipmap_index, (word)((((((alpha << 4) | red) << 4) | green) << 4) | blue));
					break;
				case _bitmap_format_x8r8g8b8:
				case _bitmap_format_a8r8g8b8:
					bitmap_fill_level(bitmap, mipmap_index, color);
					break;
				}
			}
		}

		success = write_bitmap_to_cache_file(bitmap, mipmap_offset, false, scratch, pixels_offset, pixels_size);
	}

	return success;
}

static bool write_bitmap_to_cache_file(bitmap_data *bitmap, long mipmap_offset, bool update_flags, void *scratch, long *pixels_offset, long *pixels_size)
{
	bitmap_data hardware_bitmap = *bitmap;
	bool success = false;

	*pixels_offset = 0;
	*pixels_size = 0;

	if (hardware_bitmap.mipmap_count > mipmap_offset || mipmap_offset == 0)
	{
		if (mipmap_offset > 0)
		{
			downsample_bitmap(&hardware_bitmap, mipmap_offset);
		}

		csmemcpy(scratch, hardware_bitmap.base_address, bitmap_get_pixel_data_size(&hardware_bitmap));
		hardware_bitmap.base_address = scratch;
		rasterizer_xbox_bitmap_rebuild_hardware_format(&hardware_bitmap, _texture_size_standard);
		*pixels_size = rasterizer_xbox_bitmap_get_pixel_data_size(&hardware_bitmap);
		success = build_cache_file_add_resource(hardware_bitmap.base_address, *pixels_size, pixels_offset);
		match_assert(THIS_FILE, 1557, success);
	}

	if (update_flags)
	{
		bitmap->flags = hardware_bitmap.flags;
	}

	return success;
}

static bool create_transparent_default_texture(void *scratch, long *pixels_offset, long *pixels_size)
{
	bool success = false;
	bitmap_data *bitmap = bitmap_2d_new(LOW_DETAIL_TEXTURE_MAX_SIZE, LOW_DETAIL_TEXTURE_MAX_SIZE, 0, _bitmap_format_a8r8g8b8);
	bitmap_data *compressed_bitmap = bitmap_2d_new(LOW_DETAIL_TEXTURE_MAX_SIZE, LOW_DETAIL_TEXTURE_MAX_SIZE, 0, _bitmap_format_dxt1);

	if (bitmap && compressed_bitmap)
	{
		unsigned long transparent_color;

		bitmap_fill(bitmap, 0);
		transparent_color = 0;
		bitmap_compress_to_mipmap(bitmap, compressed_bitmap, 0, &transparent_color);
		success = write_bitmap_to_cache_file(compressed_bitmap, 0, false, scratch, pixels_offset, pixels_size);
		bitmap_delete(bitmap);
		bitmap_delete(compressed_bitmap);
	}
	else
	{
		printf("   failed to allocate temporary bitmaps for transparent bitmap\n");
	}

	return success;
}

static bool create_low_detail_chain(char *path, void *scratch, bitmap_data *bitmap, long mipmap_index, long *pixels_offset, long *pixels_size, short *out_mipmap_count, short *out_format, long mipmap_count)
{
	bitmap_data *low_detail_bitmap;
	unsigned long transparent_color = 0;
	long available_mipmap_count;
	short width;
	short height;
	short depth;
	bool success = false;

	for (available_mipmap_count = 0; available_mipmap_count < mipmap_count && mipmap_index + available_mipmap_count < bitmap->mipmap_count; available_mipmap_count++)
	{
	}

	*out_mipmap_count = (short)available_mipmap_count;
	mipmap_count = available_mipmap_count;

	if (mipmap_count == 0)
	{
		mipmap_count = 1;
	}

	width = bitmap_mipmap_get_width(bitmap, (short)mipmap_index);
	height = bitmap_mipmap_get_height(bitmap, (short)mipmap_index);
	depth = bitmap_mipmap_get_depth(bitmap, (short)mipmap_index);

	if (width > LOW_DETAIL_TEXTURE_MAX_SIZE || height > LOW_DETAIL_TEXTURE_MAX_SIZE || depth > LOW_DETAIL_TEXTURE_MAX_SIZE)
	{
		real scale = (real)(MAX(width, MAX(height, depth)) / LOW_DETAIL_TEXTURE_MAX_SIZE);

		if (TEST_FLAG(bitmap->flags, _bitmap_compressed_bit))
		{
			bitmap_data *uncompressed_bitmap;

			switch (bitmap->type)
			{
			case _bitmap_type_2d:
				uncompressed_bitmap = bitmap_2d_new(width, height, 0, _bitmap_format_a8r8g8b8);
				break;
			case _bitmap_type_3d:
				uncompressed_bitmap = bitmap_3d_new(width, height, depth, 0, _bitmap_format_a8r8g8b8);
				break;
			case _bitmap_type_cube_map:
				uncompressed_bitmap = bitmap_cube_map_new(width, 0, _bitmap_format_a8r8g8b8);
				break;
			default:
				match_assert(THIS_FILE, 1659, 0);
				goto done;
			}

			bitmap_uncompress_from_mipmap(bitmap, uncompressed_bitmap, 0);
			low_detail_bitmap = bitmap_shrink(uncompressed_bitmap, (short)scale, 0, false);
			bitmap_delete(uncompressed_bitmap);
		}
		else
		{
			bitmap_data *converted_bitmap = bitmap_convert_to_a8r8g8b8(bitmap, 0);

			low_detail_bitmap = bitmap_shrink(converted_bitmap, (short)scale, 0, false);
			bitmap_delete(converted_bitmap);
		}
	}
	else if (bitmap->mipmap_count == 0)
	{
		low_detail_bitmap = bitmap;
	}
	else
	{
		low_detail_bitmap = bitmap_clone_sub_mipmap_chain(bitmap, mipmap_index, mipmap_count - 1);
	}

	if (!TEST_FLAG(bitmap->flags, _bitmap_compressed_bit) && !TEST_FLAG(bitmap->flags, _bitmap_palettized_bit) && !TEST_FLAG(bitmap->flags, _bitmap_swizzled_bit) && bitmap->type != _bitmap_type_3d)
	{
		bitmap_data *compressed_bitmap;
		long level_index;

		switch (bitmap->type)
		{
		case _bitmap_type_2d:
			compressed_bitmap = bitmap_2d_new(low_detail_bitmap->width, low_detail_bitmap->height, (short)mipmap_count, _bitmap_format_dxt1);
			break;
		case _bitmap_type_cube_map:
			compressed_bitmap = bitmap_cube_map_new(low_detail_bitmap->width, (short)mipmap_count, _bitmap_format_dxt1);
			break;
		default:
			match_assert(THIS_FILE, 1708, 0);
			goto done;
		}

		for (level_index = 0; level_index < mipmap_count; level_index++)
		{
			bitmap_data *mipmap = bitmap_extract_mipmap(low_detail_bitmap, (short)level_index);

			bitmap_compress_to_mipmap(mipmap, compressed_bitmap, (short)level_index, &transparent_color);
			bitmap_delete(mipmap);
		}

		bitmap_delete(low_detail_bitmap);
		low_detail_bitmap = compressed_bitmap;
	}

	*out_format = low_detail_bitmap->format;
	success = write_bitmap_to_cache_file(low_detail_bitmap, 0, false, scratch, pixels_offset, pixels_size);

	if (low_detail_bitmap != bitmap)
	{
		bitmap_delete(low_detail_bitmap);
	}

done:
	return success;
}

static void verify_low_detail_cache(void)
{
	tag_iterator iterator;
	long bitmap_group_index;

	tag_iterator_new(&iterator, BITMAP_GROUP_TAG);

	for (bitmap_group_index = tag_iterator_next(&iterator); bitmap_group_index != NONE; bitmap_group_index = tag_iterator_next(&iterator))
	{
		bitmap_group *group = bitmap_group_get(bitmap_group_index);
		short bitmap_index;

		for (bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

			match_assert(THIS_FILE, 1783, bitmap->low_detail_format.initialized == 0);
		}
	}
}

static bool build_cache_file_add_low_detail_bitmap_pixels(cache_file_header *header, void *scratch)
{
	bool success;
	long interface_bitmap_count = 0;
	long ui_count = 0;
	long lightmap_count = 0;
	long skipped_count = 0;
	char path[1024] = "";
	long absolute_initial_offset;
	long transparent_pixels_size;

	printf("adding low-detail bitmaps...");
	absolute_initial_offset = 0;
	transparent_pixels_size = 0;
	success = create_transparent_default_texture(scratch, &absolute_initial_offset, &transparent_pixels_size);

	if (success)
	{
		tag_iterator iterator;
		long bitmap_group_index;

		header->low_detail_texture_number = 1;
		header->low_detail_texture_offset = absolute_initial_offset;
		header->low_detail_texture_byte_count = transparent_pixels_size;

		tag_iterator_new(&iterator, BITMAP_GROUP_TAG);

		for (bitmap_group_index = tag_iterator_next(&iterator); bitmap_group_index != NONE; bitmap_group_index = tag_iterator_next(&iterator))
		{
			bitmap_group *group = bitmap_group_get(bitmap_group_index);
			char const *group_name = tag_get_name(bitmap_group_index);
			short bitmap_index;

			tag_get_path(bitmap_group_index, path);

			for (bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
			{
				bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

				csmemset(&bitmap->low_detail_format, 0, sizeof(bitmap->low_detail_format));

				if (!TEST_FLAG(bitmap->flags, _bitmap_prefer_stutter_bit))
				{
					if (csstrnicmp("tags\\ui\\", path, strlen("tags\\ui\\")) == 0)
					{
						ui_count++;
					}
					else if (!TEST_FLAG(bitmap->flags, _bitmap_has_power_of_two_dimensions_bit))
					{
						ui_count++;
					}
					else if (bitmap->format != _bitmap_format_p8)
					{
						short mipmap_index;

						header->low_detail_texture_number++;
						bitmap->low_detail_format.width = bitmap->width;
						bitmap->low_detail_format.height = bitmap->height;
						bitmap->low_detail_format.depth = bitmap->depth;

						mipmap_index = 0;

						while (bitmap->low_detail_format.width > LOW_DETAIL_TEXTURE_MAX_SIZE || bitmap->low_detail_format.height > LOW_DETAIL_TEXTURE_MAX_SIZE || bitmap->low_detail_format.depth > LOW_DETAIL_TEXTURE_MAX_SIZE)
						{
							mipmap_index++;
							bitmap->low_detail_format.width >>= 1;
							bitmap->low_detail_format.height >>= 1;
							bitmap->low_detail_format.depth >>= 1;
						}

						if (bitmap->low_detail_format.width == 0)
						{
							bitmap->low_detail_format.width = 1;
						}

						if (bitmap->low_detail_format.height == 0)
						{
							bitmap->low_detail_format.height = 1;
						}

						if (bitmap->low_detail_format.depth == 0)
						{
							bitmap->low_detail_format.depth = 1;
						}

						success = create_low_detail_chain(
							path,
							scratch,
							bitmap,
							mipmap_index < bitmap->mipmap_count ? mipmap_index : 0,
							&bitmap->low_detail_format.pixels_offset,
							&bitmap->low_detail_format.pixels_size,
							&bitmap->low_detail_mipmap_count,
							&bitmap->low_detail_format.format,
							mipmap_index < bitmap->mipmap_count ? k_low_detail_mipmap_count : 1);

						match_assert(THIS_FILE, 1902, bitmap->low_detail_format.pixels_offset > absolute_initial_offset);
						bitmap->low_detail_format.pixels_offset -= absolute_initial_offset;
						attribute_tag_memory(bitmap_group_index, _tag_memory_low_detail_bitmap, bitmap->low_detail_format.pixels_size);
					}
				}

				if (bitmap->low_detail_format.pixels_offset > 0)
				{
					header->low_detail_texture_byte_count = bitmap->low_detail_format.pixels_offset + bitmap->low_detail_format.pixels_size;
				}

				match_assert(THIS_FILE, 1915, bitmap->low_detail_format.width <= LOW_DETAIL_TEXTURE_MAX_SIZE);
				match_assert(THIS_FILE, 1916, bitmap->low_detail_format.height <= LOW_DETAIL_TEXTURE_MAX_SIZE);
				match_assert(THIS_FILE, 1917, bitmap->low_detail_format.depth <= LOW_DETAIL_TEXTURE_MAX_SIZE);
			}

			/* the pixels are in the cache file now */
			if (group->pixel_data.address)
			{
				match_free(THIS_FILE, 1924, group->pixel_data.address);
			}

			group->pixel_data.address = NULL;
			group->pixel_data.size = 0;
		}

		verify_low_detail_cache();

		printf("created(%ld) transparent/shared(%ld) UI(%ld) lightmap(%ld) skipped(%ld) for %3.2fM\n",
			header->low_detail_texture_number,
			interface_bitmap_count,
			ui_count,
			lightmap_count,
			skipped_count,
			BYTES_TO_MEGABYTES(header->low_detail_texture_byte_count));
	}

	return success;
}

static bool build_cache_file_add_sound_samples(void *scratch)
{
	bool success = true;
	long sound_count = 0;
	long sound_size = 0;
	tag_iterator iterator;
	long sound_definition_index;

	printf("adding sounds...");
	tag_iterator_new(&iterator, SOUND_DEFINITION_TAG);

	for (sound_definition_index = tag_iterator_next(&iterator); sound_definition_index != NONE; sound_definition_index = tag_iterator_next(&iterator))
	{
		sound_definition *sound = (sound_definition *)tag_get(SOUND_DEFINITION_TAG, sound_definition_index);
		char const *sound_name = tag_get_name(sound_definition_index);

		if (tag_file_open(SOUND_DEFINITION_TAG, sound_name, NULL, NULL, true, NULL))
		{
			short pitch_range_index;

			for (pitch_range_index = 0; pitch_range_index < sound->pitch_ranges.count; pitch_range_index++)
			{
				sound_pitch_range *pitch_range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, pitch_range_index, sound_pitch_range);
				short permutation_index;

				for (permutation_index = 0; permutation_index < pitch_range->permutations.count; permutation_index++)
				{
					sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&pitch_range->permutations, permutation_index, sound_permutation);

					if (tag_data_load(permutation, &permutation->samples, false, scratch))
					{
						if (build_cache_file_add_resource(scratch, permutation->samples.size, &permutation->samples.stream_position))
						{
							sound_count++;
							sound_size += permutation->samples.size;
							attribute_tag_memory(sound_definition_index, _tag_memory_sound, permutation->samples.size);
						}
						else
						{
							printf("failed to add sound to cache file.\n");
							success = false;
						}

						permutation->samples.address = NULL;
					}
					else
					{
						printf("failed to load sound for adding to cache file.\n");
						success = false;
					}
				}
			}
		}
		else
		{
			printf("failed to load sound tag for adding to cache file.\n");
			success = false;
		}
	}

	printf("done (%d sounds for %3.2fM)\n", sound_count, BYTES_TO_MEGABYTES(sound_size));

	return success;
}

static bool build_cache_file_strip_debug_geometry(void)
{
	tag_iterator iterator;
	long tag_index;
	long saved_size = 0;

	printf("stripping debug geometry...");

	tag_iterator_new(&iterator, RENDER_MODEL_DEFINITION_TAG);

	for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		render_model_definition *render_model = render_model_definition_get(tag_index);

		saved_size += tag_block_size(&render_model->import_info);
		saved_size += tag_block_size(&render_model->errors);
		tag_block_resize(&render_model->import_info, 0);
		tag_block_resize(&render_model->errors, 0);
	}

	printf("saved... %d", saved_size);

	tag_iterator_new(&iterator, COLLISION_MODEL_DEFINITION_TAG);

	for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		collision_model_definition *collision_model = collision_model_definition_get(tag_index);

		saved_size += tag_block_size(&collision_model->import_info);
		saved_size += tag_block_size(&collision_model->errors);
		tag_block_resize(&collision_model->import_info, 0);
		tag_block_resize(&collision_model->errors, 0);
	}

	printf("saved... %d", saved_size);

	tag_iterator_new(&iterator, PHYSICS_MODEL_DEFINITION_TAG);

	for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		s_physics_model_definition *physics_model = physics_model_definition_get(tag_index);

		saved_size += tag_block_size(&physics_model->import_info);
		saved_size += tag_block_size(&physics_model->errors);
		tag_block_resize(&physics_model->import_info, 0);
		tag_block_resize(&physics_model->errors, 0);
	}

	printf("saved... %d", saved_size);

	tag_iterator_new(&iterator, STRUCTURE_BSP_TAG);

	for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);

		saved_size += tag_block_size(&structure->import_info);
		saved_size += tag_block_size(&structure->errors);
		tag_block_resize(&structure->import_info, 0);
		tag_block_resize(&structure->errors, 0);
	}

	printf("saved... %d", saved_size);

	tag_iterator_new(&iterator, STRUCTURE_LIGHTMAP_TAG);

	for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		structure_lightmap *lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, tag_index);

		saved_size += tag_block_size(&lightmap->errors);
		tag_block_resize(&lightmap->errors, 0);
	}

	printf("saved... %d", saved_size);
	printf("done \n");

	return true;
}

/* Without a buffer it only stores where the names of the tags will be in tag_names. */
static bool build_cache_file_add_tags(cache_file_header *header, void *buffer, void *scratch, char **tag_names, long largest_structure_bsp_size)
{
	bool success = true;
	cache_file_tags_header *tags_header = (cache_file_tags_header *)buffer;
	cache_file_tag_instance *tag_instances = (cache_file_tag_instance *)align_stream(tags_header + 1);
	long tag_count = 0;
	void *stream;
	tag_iterator iterator;
	long tag_index;
	long index;

	tag_iterator_new(&iterator, NONE);

	while (tag_iterator_next(&iterator) != NONE)
	{
		if (buffer)
		{
			csmemset(&tag_instances[tag_count], 0, sizeof(tag_instances[tag_count]));
		}

		tag_count++;
	}

	stream = align_stream(&tag_instances[tag_count]);
	index = 0;
	tag_iterator_new(&iterator, NONE);

	for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		cache_file_tag_instance *instance = &tag_instances[index];
		char *name = (char *)offset_pointer((void *)k_tag_cache_base_address, pointer_difference(buffer, stream));

		match_assert(THIS_FILE, 2146, index<tag_count);

		if (buffer)
		{
			tag_group *group;

			instance->group_tag = tag_get_group_tag(tag_index);
			instance->tag_index = tag_index;
			group = tag_group_get(instance->group_tag);
			instance->parent_group_tags[0] = group->parent_tag;
			instance->parent_group_tags[1] = group->parent_tag == NONE ? NONE : tag_group_get(group->parent_tag)->parent_tag;
			match_vassert(THIS_FILE, 2166, tag_names[DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)]==name, "the quarter isn't under any of the cups you fuckin cheater i kill you");
			instance->name = name;
			strcpy((char *)stream, tag_get_name(tag_index));
		}
		else
		{
			match_assert(THIS_FILE, 2175, DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)>=0 && DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)<MAXIMUM_SIMULTANEOUS_TAG_INSTANCES);
			tag_names[DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)] = name;
		}

		stream = offset_pointer(stream, strlen(tag_get_name(tag_index)) + 1);
		index++;
	}

	match_assert(THIS_FILE, 2184, index==tag_count);
	stream = align_stream(stream);

	if (buffer)
	{
		long index;

		csmemset(tags_header, 0, sizeof(*tags_header));
		tags_header->tag_instances = (cache_file_tag_instance *)offset_pointer((void *)k_tag_cache_base_address, pointer_difference(buffer, tag_instances));
		tags_header->tag_count = tag_count;
		tags_header->tags_checksum = tag_groups_checksum();
		tags_header->signature = k_cache_file_tags_header_signature;
		tags_header->scenario_tag_index = global_scenario_index;

		printf("tag headers and names are %3.2fM\n", BYTES_TO_MEGABYTES(pointer_difference(buffer, stream)));

		index = 0;
		printf("streaming tags");
		tag_iterator_new(&iterator, NONE);

		for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
		{
			cache_file_tag_instance *instance = &tag_instances[index];
			long stream_offset = pointer_difference(buffer, stream);

			match_assert(THIS_FILE, 2220, index<tag_count);
			index++;

			if (index % k_tags_per_progress_dot == 0)
			{
				printf(".");
			}

			if (instance->group_tag == STRUCTURE_BSP_TAG || instance->group_tag == STRUCTURE_LIGHTMAP_TAG)
			{
				instance->base_address = NULL;
			}
			else
			{
				void *virtual_address = offset_pointer((void *)k_tag_cache_base_address, stream_offset);

				if (instance->group_tag == PHYSICS_MODEL_DEFINITION_TAG)
				{
					physics_model_breakdown_hack(tag_index);
				}

				stream = align_stream(stream_tag_block_to_buffer(tag_index, tag_get_root_block(tag_index), tag_names, true, stream, stream, &virtual_address));
				instance->base_address = virtual_address;

				if (instance->group_tag == PHYSICS_MODEL_DEFINITION_TAG)
				{
					physics_model_fixup(tag_index, false);
				}
			}
		}

		{
			long size = pointer_difference(buffer, stream);
			long offset;

			printf("done\n");
			printf("writing tags...");

			if (build_cache_file_add_resource(buffer, size, &offset))
			{
				printf("done (%d tags for %3.2fM)\n", tag_count, BYTES_TO_MEGABYTES(size));
				header->tags_offset = offset;
				header->tags_size = size;
			}
			else
			{
				printf("FAILED!\n");
				success = false;
			}

			if (size > k_tag_cache_size - largest_structure_bsp_size)
			{
				printf("tags are %.2fM too large for structure bsps (%3.2fM+%3.2fM>%3.2fM).\n",
					BYTES_TO_MEGABYTES(size + largest_structure_bsp_size - k_tag_cache_size),
					BYTES_TO_MEGABYTES(size),
					BYTES_TO_MEGABYTES(largest_structure_bsp_size),
					BYTES_TO_MEGABYTES(k_tag_cache_size));
				success = false;
			}
			else
			{
				printf("total tag size is %3.2fM (%.2fM free)\n",
					BYTES_TO_MEGABYTES(largest_structure_bsp_size + size),
					BYTES_TO_MEGABYTES(k_tag_cache_size - size - largest_structure_bsp_size));
			}
		}
	}

	return success;
}

/* returns the end of the stream; the reference gets the address of the block */
static void *stream_tag_block_to_buffer(long tag_index, tag_block *block, char **tag_names, bool attribute_memory, void *stream, void *stream_base_address, void **virtual_base_address_reference)
{
	void *elements = stream;
	void *elements_end;
	long size;
	long element_index;

	match_assert(THIS_FILE, 2326, block && block->definition && block->definition->current_field_set);
	match_assert(THIS_FILE, 2327, stream && stream_base_address);
	match_assert(THIS_FILE, 2328, virtual_base_address_reference && *virtual_base_address_reference);

	if (block->definition->current_field_set->alignment_bits)
	{
		void *aligned_address = align_pointer(*virtual_base_address_reference, block->definition->current_field_set->alignment_bits);

		stream = offset_pointer(stream, pointer_difference(*virtual_base_address_reference, aligned_address));
		*virtual_base_address_reference = aligned_address;
	}

	size = block->count * block->definition->current_field_set->element_size;
	csmemcpy(stream, block->address, size);
	elements_end = align_stream(offset_pointer(stream, size));
	stream = elements_end;

	if (attribute_memory)
	{
		tag_memory_block *block_memory = find_tag_memory_block(tag_index, block->definition);

		attribute_tag_memory(tag_index, _tag_memory_tag_field, pointer_difference(elements, elements_end));
		attribute_block_memory(block_memory, block->count, pointer_difference(elements, elements_end));
	}

	for (element_index = 0; element_index < block->count; element_index++)
	{
		tag_field_scan_state state;
		void *element = offset_pointer(elements, element_index * block->definition->current_field_set->element_size);

		tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr, element);
		tag_field_scan_state_add_field_type(&state, _field_pad);
		tag_field_scan_state_add_field_type(&state, _field_data);
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_tag_reference);

		while (tag_field_scan(&state))
		{
			switch (state.field->type)
			{
			case _field_pad:
			case _field_useless_pad:
				if (attribute_memory)
				{
					tag_memory_block *block_memory = find_tag_memory_block(tag_index, block->definition);

					attribute_tag_memory(tag_index, _tag_memory_padding, tag_field_size(state.field));
					attribute_block_padding(block_memory, tag_field_size(state.field));
				}
				break;
			case _field_data:
			{
				tag_data *data = (tag_data *)state.address;

				if (data->definition)
				{
					if (!TEST_FLAG(data->definition->flags, _tag_data_not_in_cache_file_bit))
					{
						if (data->size > 0 && data->address)
						{
							tag_memory_block *data_memory = find_tag_memory_data(tag_index, data->definition);
							void *data_stream = stream;
							void *data_end;
							void *virtual_address = offset_pointer(*virtual_base_address_reference, pointer_difference(stream_base_address, stream));

							if (data->definition->alignment_bits)
							{
								void *aligned_address = align_pointer(virtual_address, data->definition->alignment_bits);

								stream = offset_pointer(stream, pointer_difference(virtual_address, aligned_address));
								virtual_address = aligned_address;
							}

							tag_data_definition const *data_definition = (tag_data_definition const *)state.field->definition;

							if (data_definition->copy_data)
							{
								data_definition->copy_data(element, data->address, virtual_address, data->size, 1);
							}

							csmemcpy(stream, data->address, data->size);
							data_end = align_stream(offset_pointer(stream, data->size));
							stream = data_end;
							data->address = virtual_address;

							if (attribute_memory)
							{
								attribute_tag_memory(tag_index, _tag_memory_tag_field, pointer_difference(data_stream, data_end));
								attribute_data_memory(data_memory, pointer_difference(data_stream, data_end));
							}

						}
						else
						{
							data->address = NULL;
						}

						data->definition = NULL;
					}
					else
					{
						data->size = 0;
						data->address = NULL;
						data->stream_position = NONE;
						data->definition = NULL;
					}
				}
				else
				{
					((tag_data *)offset_pointer(block->address, pointer_difference(elements, data)))->address = NULL;
				}
				break;
			}
			case _field_block:
			{
				tag_block *child_block = (tag_block *)state.address;

				if (child_block->count > 0)
				{
					void *virtual_address = offset_pointer(*virtual_base_address_reference, pointer_difference(stream_base_address, stream));

					stream = stream_tag_block_to_buffer(tag_index, child_block, tag_names, attribute_memory, stream, stream, &virtual_address);
					child_block->address = virtual_address;
				}
				else
				{
					child_block->address = NULL;
				}

				child_block->definition = NULL;
				break;
			}
			case _field_tag_reference:
			{
				tag_reference *reference = (tag_reference *)state.address;

				match_assert(THIS_FILE, 2494, reference->index==NONE || (DATUM_INDEX_TO_ABSOLUTE_INDEX(reference->index)>=0 && DATUM_INDEX_TO_ABSOLUTE_INDEX(reference->index)<MAXIMUM_SIMULTANEOUS_TAG_INSTANCES));
				reference->name = reference->index == NONE ? NULL : tag_names[DATUM_INDEX_TO_ABSOLUTE_INDEX(reference->index)];
				reference->name_length = 0;
				break;
			}
			}
		}
	}

	return stream;
}

static bool build_cache_file_process_all_structure_bsps(void)
{
	scenario *scenario = global_scenario_get();
	bool success = true;
	short reference_index;

	for (reference_index = 0; success && reference_index < scenario->structure_bsp_references.count; reference_index++)
	{
		unsigned long region_index = create_cache_file_vertex_buffer_region(created_vertex_buffer);
		unsigned long old_region_index = set_active_cache_file_vertex_buffer_region(region_index);

		if (scenario_switch_structure_bsp(reference_index))
		{
			scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, reference_index, scenario_structure_bsp_reference);

			match_assert(THIS_FILE, 2556, reference->structure_bsp.index!=NONE);
			set_cache_file_vertex_buffer_region_key(region_index, reference->structure_bsp.index);
		}
		else
		{
			success = false;
		}

		set_active_cache_file_vertex_buffer_region(old_region_index);
	}

	if (success)
	{
		match_assert(THIS_FILE, 2571, pathfinding_data_all_valid(global_scenario_index));
	}

	return success;
}

static void created_vertex_buffer(rasterizer_vertex_buffer *vertex_buffer, long owner_tag_index, bool new_data)
{
	match_assert(THIS_FILE, 2582, vertex_buffer);
	match_assert(THIS_FILE, 2583, owner_tag_index!=NONE);

	if (new_data)
	{
		attribute_tag_memory(owner_tag_index, _tag_memory_vertex_buffer, rasterizer_vertex_buffer_get_size(vertex_buffer));
	}
}

static tag_memory_group *find_tag_memory_group(unsigned long group_tag)
{
	tag_memory_group *group;
	long group_index;

	for (group_index = 0; group_index < tag_memory_groups.count; group_index++)
	{
		group = tag_memory_groups.get_element(group_index);

		if (group->group_tag == group_tag)
		{
			return group;
		}
	}

	group = tag_memory_groups.get_new_element();
	group->group_tag = group_tag;

	return group;
}

static tag_memory_block *find_tag_memory_block(long tag_index, tag_block_definition const *block_definition)
{
	tag_memory_group *group = find_tag_memory_group(tag_get_group_tag(tag_index));
	tag_memory_block *block;
	long block_index;

	match_assert(THIS_FILE, 2630, block_definition);

	for (block_index = 0; block_index < group->blocks.count; block_index++)
	{
		block = group->blocks.get_element(block_index);

		if (block->block_definition == block_definition)
		{
			return block;
		}
	}

	block = group->blocks.get_new_element();
	block->block_definition = block_definition;

	return block;
}

static tag_memory_block *find_tag_memory_data(long tag_index, tag_data_definition const *data_definition)
{
	tag_memory_group *group = find_tag_memory_group(tag_get_group_tag(tag_index));
	tag_memory_block *block;
	long block_index;

	match_assert(THIS_FILE, 2661, data_definition);

	for (block_index = 0; block_index < group->blocks.count; block_index++)
	{
		block = group->blocks.get_element(block_index);

		if (block->data_definition == data_definition)
		{
			return block;
		}
	}

	block = group->blocks.get_new_element();
	block->data_definition = data_definition;

	return block;
}

static void attribute_tag_memory(long tag_index, long memory_type, long memory_size)
{
	tag_memory_instance *instance = &tag_memory_instances[DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)];

	match_assert(THIS_FILE, 2691, DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)>=0 && DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)<MAXIMUM_SIMULTANEOUS_TAG_INSTANCES);
	match_assert(THIS_FILE, 2695, memory_type>=0 && memory_type<k_tag_memory_count);
	match_assert(THIS_FILE, 2696, memory_size>0 || memory_type==_tag_memory_tag_field || memory_type==_tag_memory_total);
	match_assert(THIS_FILE, 2697, instance->memory_usage[memory_type]>=0);

	instance->memory_usage[memory_type] += memory_size;
	match_assert(THIS_FILE, 2702, instance->memory_usage[memory_type]>=0);

	if (memory_type != _tag_memory_total)
	{
		attribute_tag_memory(tag_index, _tag_memory_total, memory_size);
	}

	/* the padding is a part of the fields */
	if (memory_type == _tag_memory_padding)
	{
		attribute_tag_memory(tag_index, _tag_memory_tag_field, -memory_size);
	}
}

static void attribute_block_memory(tag_memory_block *block_memory, long element_count, long field_size)
{
	match_assert(THIS_FILE, 2724, block_memory);

	block_memory->tag_block_count++;
	block_memory->tag_block_element_count += element_count;
	block_memory->tag_block_field_size += field_size;
}

static void attribute_block_padding(tag_memory_block *block_memory, long padding_size)
{
	match_assert(THIS_FILE, 2737, block_memory);
	match_assert(THIS_FILE, 2738, block_memory->tag_block_count>0);
	match_assert(THIS_FILE, 2739, block_memory->tag_block_field_size>=padding_size);

	block_memory->tag_block_padding_size += padding_size;
	block_memory->tag_block_field_size -= padding_size;
}

static void attribute_data_memory(tag_memory_block *block_memory, long data_size)
{
	match_assert(THIS_FILE, 2751, block_memory);

	block_memory->tag_data_count++;
	block_memory->tag_data_size += data_size;
}

/* one table for the tags of the scenario, one for each structure bsp */
static void dump_tag_memory(tag_memory_instance *instances)
{
	char file_name[512];
	FILE *file;

	sprintf(file_name, "%s_tag_memory.txt", scenario_get_name());
	file = fopen(file_name, "w");

	if (file)
	{
		scenario *scenario = global_scenario_get();
		long pass_index;

		for (pass_index = 0; pass_index < scenario->structure_bsp_references.count + 1; pass_index++)
		{
			tag_memory_instance overall_memory;
			char headerstring[k_tag_memory_name_length];
			tag_group *group;
			long memory_type;
			long character_index;

			csmemset(&overall_memory, 0, sizeof(overall_memory));

			for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
			{
				bool structure_bsp_group = group->group_tag == STRUCTURE_BSP_TAG || group->group_tag == STRUCTURE_LIGHTMAP_TAG;

				if ((pass_index == 0 && !structure_bsp_group) || (pass_index > 0 && structure_bsp_group))
				{
					tag_memory_instance group_memory;
					long tag_count = 0;

					csmemset(&group_memory, 0, sizeof(group_memory));

					if (group->child_count == 0)
					{
						tag_iterator iterator;
						long tag_index;

						tag_iterator_new(&iterator, group->group_tag);

						for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
						{
							bool dump_tag = true;

							if (structure_bsp_group)
							{
								scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, pass_index - 1, scenario_structure_bsp_reference);

								dump_tag = tag_index == reference->structure_bsp.index || tag_index == reference->structure_lightmap.index;
							}

							if (dump_tag)
							{
								tag_memory_instance *instance;

								match_assert(THIS_FILE, 2820, DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)>=0 && DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)<MAXIMUM_SIMULTANEOUS_TAG_INSTANCES);
								instance = &instances[DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)];

								if (tag_count == 0)
								{
									fprintf(file, "%-100s", group->name);

									for (memory_type = 0; memory_type < k_tag_memory_count; memory_type++)
									{
										fprintf(file, " % 9s", k_tag_memory_names[memory_type]);
									}

									fprintf(file, "\n");
								}

								fprintf(file, "% 100s", tag_get_name(tag_index));

								for (memory_type = 0; memory_type < k_tag_memory_count; memory_type++)
								{
									fprintf(file, " % 9d", instance->memory_usage[memory_type]);
									group_memory.memory_usage[memory_type] += instance->memory_usage[memory_type];
									overall_memory.memory_usage[memory_type] += instance->memory_usage[memory_type];
								}

								fprintf(file, "\n");
								tag_count++;
							}
						}

						if (tag_count > 0)
						{
							char headerstring[k_tag_memory_name_length];

							csnzprintf(headerstring, sizeof(headerstring), "%s totals for %d tags", group->name, tag_count);
							fprintf(file, "% 100s", headerstring);

							for (memory_type = 0; memory_type < k_tag_memory_count; memory_type++)
							{
								fprintf(file, " % 9d", group_memory.memory_usage[memory_type]);
							}

							fprintf(file, "\n\n");
						}
					}
				}
			}

			if (pass_index == 0)
			{
				csstrnzcpy(headerstring, "totals for scenario tags:", sizeof(headerstring));
			}
			else
			{
				long reference_index = pass_index - 1;
				scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, reference_index, scenario_structure_bsp_reference);

				csnzprintf(headerstring, sizeof(headerstring), "totals for structure bsp #%d (%s):", reference_index, reference->structure_bsp.name);
			}

			fprintf(file, "%-100s", headerstring);

			for (memory_type = 0; memory_type < k_tag_memory_count; memory_type++)
			{
				fprintf(file, " % 9s", k_tag_memory_names[memory_type]);
			}

			fprintf(file, "\n");
			fprintf(file, "% 100s", "");

			for (memory_type = 0; memory_type < k_tag_memory_count; memory_type++)
			{
				fprintf(file, " % 9d", overall_memory.memory_usage[memory_type]);
			}

			fprintf(file, "\n");

			for (character_index = 0; character_index < k_tag_memory_line_length; character_index++)
			{
				fputc('=', file);
			}

			fprintf(file, "\n\n");
		}

		fclose(file);
	}
}

/* one table for each group: its blocks and data */
static void dump_group_memory(void)
{
	char file_name[512];
	FILE *file;

	sprintf(file_name, "%s_group_memory.txt", scenario_get_name());
	file = fopen(file_name, "w");

	if (file)
	{
		tag_group *group;

		for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
		{
			tag_memory_group *group_memory = find_tag_memory_group(group->group_tag);

			if (group_memory && group_memory->blocks.count > 0)
			{
				long total_count = 0;
				long total_element_count = 0;
				long total_size = 0;
				long total_padding_size = 0;
				long block_index;

				fprintf(file, "%-100s % 9s % 9s % 9s % 9s\n", group->name, "count", "elements", "size", "padding");

				for (block_index = 0; block_index < group_memory->blocks.count; block_index++)
				{
					tag_memory_block *block_memory = group_memory->blocks.get_element(block_index);
					char const *name;
					long count;
					long element_count;
					long size;
					long padding_size;

					if (block_memory->block_definition)
					{
						name = block_memory->block_definition->name;
						count = block_memory->tag_block_count;
						element_count = block_memory->tag_block_element_count;
						size = block_memory->tag_block_field_size;
						padding_size = block_memory->tag_block_padding_size;
					}
					else
					{
						name = block_memory->data_definition->name;
						count = block_memory->tag_data_count;
						element_count = block_memory->tag_data_count;
						size = block_memory->tag_data_size;
						padding_size = 0;
					}

					fprintf(file, "% 100s % 9d % 9d % 9d % 9d\n", name, count, element_count, size, padding_size);

					total_count += count;
					total_element_count += element_count;
					total_size += size;
					total_padding_size += padding_size;
				}

				fprintf(file, "% 100s % 9d % 9d % 9d % 9d\n", "totals:", total_count, total_element_count, total_size, total_padding_size);
				fprintf(file, "\n");
			}
		}

		fclose(file);
	}
}
