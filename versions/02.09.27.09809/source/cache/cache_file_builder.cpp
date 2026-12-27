/* ---------- headers */

#define STATIC_STRING_HAS_VPRINT

#include "cseries/cseries.h"
#include "animations/animation_compression_stats.h"
#include "animations/animation_definitions.h"
#include "bitmaps/bitmap_extract.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_file_builder.h"
#include "ai/sector.h"
#include "cache/cache_file_dynamic.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/geometry_cache.h"
#include "cache/predicted_resources.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/runtime_platform.h"
#include "cseries/sort.h"
#include "effects/particle_model_definitions.h"
#include "decorators/decorator_definitions.h"
#include "decorators/decorators.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_options.h"
#include "geometry/geometry_block.h"
#include "geometry/geometry_definitions_new.h"
#include "items/item_definitions.h"
#include "items/weapon_definitions.h"
#include "main/main_game.h"
#include "memory/array.h"
#include "memory/resource_database.h"
#include "models/render_model_definitions.h"
#include "objects/object_definitions.h"
#include "physics/collision_model_definitions.h"
#include "physics/physics_model_definitions.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "render/weather_system_definitions.h"
#include "render/render_water.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shell/shell.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "sound/sound_effect_template_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/files.h"
#include "tag_files/string_id_constants.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_files_sync_host_target.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "units/unit_definitions.h"

#include "cseries/atl_debug_memory.h"

#include <atlstr.h>
#include <direct.h>
#include <map>
#include <set>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\cache\\cache_file_builder.cpp"

enum
{
	/* Where the xbox loads the tags. */
	k_tag_cache_base_address = 0x80061000
};

enum
{
	MAXIMUM_SIMULTANEOUS_TAG_INSTANCES = 10000
};

enum
{
	k_maximum_simulation_definition_table_elements = 512
};

enum
{
	_tag_memory_tag_field = 0,
	_tag_memory_string,
	_tag_memory_padding,
	_tag_memory_tag_splat,
	_tag_memory_infidel,
	_tag_memory_bitmap,
	_tag_memory_low_detail_bitmap,
	_tag_memory_sound,
	_tag_memory_vertex_buffer,
	_tag_memory_geometry,
	_tag_memory_shared,
	_tag_memory_duplicate,
	_tag_memory_total,
	k_tag_memory_count
};

enum
{
	k_tag_memory_name_length = 1024,
	k_tag_memory_line_length = 230
};

enum
{
	BUILD_CACHE_FILE_SCRATCH_SIZE = 0x4000000
};

enum
{
	k_low_detail_texture_max_size = 8
};

enum
{
	/* a larger block is reported */
	k_maximum_safe_geometry_block_size = 400 * 1024
};

enum
{
	k_maximum_string_id_storage = 0x60000
};

enum
{
	k_language_pack_buffer_size = 0x40000,
	k_max_strings_per_language = 0x8000
};

/* What becomes of a resource. The first is _add_resource_succeeded. */
enum e_add_shared_resource_result
{
	_add_shared_resource_failed = 0,
	_add_shared_resource_added,
	_add_shared_resource_duplicate,
	_add_shared_resource_shared
};

/* ---------- macros */

#define ALIGN_UP(value, bits) (((value) + MASK(bits)) & ~MASK(bits))
#define ADD_STRING_ID(array, name) { string_id new_name = (name); (array).add_element(&new_name); }
#define BYTES_TO_MEGABYTES(size) (size) / (real)MEG

/* ---------- types */

/* What is left of a block, a data and a reference in the cache file. */
struct s_cache_file_tag_block
{
	long count;
	unsigned long address;
};

struct s_cache_file_tag_data
{
	long size;
	unsigned long address;
};

struct s_cache_file_tag_reference
{
	unsigned long group_tag;
	long index;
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

/* How often the blocks of a definition are in the cache file, and what they take. */
struct s_block_memory
{
	s_block_memory() :
		count(0),
		size(0)
	{
	}

	long count;
	long size;
};

/* What the other cache files have already, by e_shared_resource_database_type, and what this one has. */
struct s_cache_file_sharing_globals
{
	e_scenario_type scenario_type;
	c_resource_database<long> databases[k_shared_resource_database_type_count];
	c_resource_database<long> duplicate_database;
	c_static_array<bool, k_shared_resource_database_type_count> database_valid;
};

/* What stands before a structure bsp and its lightmap in the cache file. */
struct s_cache_file_structure_bsp_header
{
	unsigned long size;
	unsigned long structure_bsp_address;
	unsigned long structure_lightmap_address;
	unsigned long signature;
};

/* Collects the strings of all string lists, by language. */
class c_language_packer
{
public:
	static bool pack_languages(void);
	static void write_language_packs(void);

private:
	static c_language_pack *m_language_packs[k_language_count];
};

/* An element size as its definition has it in the source, and what is left of it in the cache file. */
struct s_cache_file_block_size
{
	char const *element_size_string;
	long cache_file_element_size;
};

/* Compares the sizes that the blocks of all tag groups have in the cache file with those of tag_group_redemption_list.h. */
class c_cache_file_block_size_verifier
{
public:
	c_cache_file_block_size_verifier();

	bool verify(void);
	void print_list(void);

private:
	void verify_group(tag_group const *group);
	void verify_block(tag_block_definition const *definition, long cache_file_element_size);
	void verify_children(tag_block_definition const *definition);

	std::map<CAtlString, long> m_sizes;
	std::set<tag_block_definition const *> m_verified_blocks;
	bool m_valid;
	bool m_print_list;
};

/* ---------- prototypes */

bool build_cache_file(char const *scenario_name, long minor_version);
void build_cache_file_for_scenario_and_sync(char **arguments);
void build_cache_file_for_scenario_and_run(char **arguments);
void build_cache_file_language(char **arguments);
void build_cache_file_language_version(char **arguments);

bool verify_cache_file_block_sizes(void);
void build_cache_file_printf(char const *format, ...);
static void build_cache_file_vprintf(char const *format, va_list arguments);
bool build_cache_file_cull_tags(void);
static bool postprocess_animation_data(char const *scenario_name);
bool build_simulation_definition_table(void);
bool build_object_predicted_resources(void);
bool build_shader_predicted_resources(void);
bool build_first_person_weapon_predicted_resources(void);
bool build_scenario_predicted_resources(void);
void build_cache_file_reset_bitmap_hardware_formats(void);
bool build_cache_file_strip_debug_geometry(void);
static bool find_shared_block(void const *block, long block_size, unsigned long virtual_base_address, unsigned long *in_out_virtual_base_address);
static tag_memory_group *find_tag_memory_group(unsigned long group_tag);
static tag_memory_block *find_tag_memory_block(long tag_index, tag_block_definition const *block_definition);
static tag_memory_block *find_tag_memory_data(long tag_index, tag_data_definition const *data_definition);
static void attribute_tag_memory(long tag_index, long memory_type, long memory_size);
static void attribute_block_memory(tag_memory_block *block_memory, long element_count, long field_size);
static void attribute_block_padding(tag_memory_block *block_memory, long padding_size);
static void attribute_data_memory(tag_memory_block *block_memory, long data_size);
void dump_tag_memory(tag_memory_instance *instances);
void dump_sound_memory(void);
void dump_scenario_tags(void);
void dump_group_memory(void);
void dump_block_memory(void);

static e_shared_resource_database_type get_own_shared_resource_database_type(void);
static void build_cache_file_log_open(void);
static bool __cdecl tag_group_sort_proc(void const *a, void const *b, void const *context);
static bool shared_resource_database_read(e_shared_resource_database_type database_type, s_cache_file_header *header);
static bool shared_resource_database_write(e_shared_resource_database_type database_type, s_cache_file_header const *header);
static bool scenario_uses_shared_resource_database(e_shared_resource_database_type database_type);
static bool build_cache_file_begin_sharing(s_cache_file_header *header);
static bool build_cache_file_end_sharing(s_cache_file_header const *header);
static bool build_cache_file_process_all_structure_bsps(void);
static bool build_cache_file_add_string_ids(s_cache_file_header *header, char *scratch);
static bool build_cache_file_add_debug_tag_names(s_cache_file_header *header, char *scratch);
static unsigned long build_cache_file_stream_structure_bsp(s_cache_file_structure_bsp_header *header, scenario_structure_bsp_reference const *reference, bool for_cache_file, unsigned long virtual_base_address);
static bool build_cache_file_add_structure_bsps(void *scratch, long tags_header_size, long *out_maximum_structure_bsp_size);
bool build_cache_file_add_tags(s_cache_file_header *header, byte *scratch, long *in_out_tags_header_size, long maximum_structure_bsp_size);
static bool build_cache_file_write_header_and_compress(s_cache_file_header *header);
static e_add_resource_result build_cache_file_add_shared_resource(void *context, void const *data, long data_size, long *out_offset);
static bool build_cache_file_add_geometry_block(void *scratch, long owner_tag_index, void *owner_structure, long owner_structure_size, tag_block_definition const *owner_block_definition, tag_block *tag_section, geometry_block_info *geometry_block, long *out_block_size);
bool build_cache_file_add_geometry_blocks(void *scratch);
bool build_cache_file_add_sound_samples(void *scratch);
static long add_resource_result_get_memory_type(long result, long memory_type);
static bool build_cache_file_add_animation_blocks(void);
static void lightmap_bitmaps_attach_palettes(void);
static void bitmap_apply_palette(bitmap_data *bitmap, unsigned long const *palette);
static bool bitmap_write_low_detail_pixels(bitmap_data *bitmap, void *buffer);
static void verify_low_detail_formats(void);
static bool build_cache_file_add_low_detail_bitmap_pixels(s_cache_file_header *header, void *scratch);
static bool build_cache_file_add_bitmap_pixels(void *scratch);

bool scenario_write_patch_file_for_global_scenario(void);
bool hs_scenario_postprocess(bool hack);
char const *tag_name_strip_path(char const *name);
bool file_reference_create_temporary(s_file_reference *out_file);
bool game_launch_file_write(char const *map_name, unsigned long launch_option_flags, char const *initial_script, char const *output_name);
bool runtime_platform_set_language_by_name(char const *language_name);
bool xbox_sync_files(s_xbox_sync_file const *files, long file_count, bool cache_targets);
void xbox_reboot_to_cache_build(void);
void predicted_resources_clear(tag_block *predicted_resources);
void predicted_resources_add_resource(tag_block *predicted_resources, short type, long tag_index, short resource_index);
void predicted_resources_add_resources_from_model_tag(tag_block *predicted_resources, long model_index, bool add_geometry, bool add_bitmaps);
void predicted_resources_add_resources_from_render_model_tag(tag_block *predicted_resources, long render_model_index, bool add_geometry, bool add_bitmaps);
void predicted_resources_add_resources_from_shader_tag(tag_block *predicted_resources, long shader_index);
void predicted_resources_add_resources_from_effect_tag(tag_block *predicted_resources, long effect_index);
void predicted_resources_add_resources_from_weapon_tag(tag_block *predicted_resources, long weapon_index);

/* ---------- globals */

extern bool g_cache_file_build_in_progress;
extern geometry_vertex_buffer_interface const tag_vertex_buffer_interface;
extern tag_block_definition syntax_datum_block;
extern tag_data_definition hs_string_data_definition;

char const *k_tag_memory_names[k_tag_memory_count] =
{
	"tag",
	"string",
	"padding",
	"tag splat",
	"infidel",
	"bitmap",
	"lowdetail",
	"sound",
	"vertices",
	"geometry",
	"shared",
	"duplicate",
	"total"
};

static array_template<tag_memory_group> tag_memory_groups;

static long sound_class_sizes[NUMBER_OF_SOUND_CLASSES];
static long sound_class_permutation_counts[NUMBER_OF_SOUND_CLASSES];
static c_static_array<tag_memory_instance, MAXIMUM_SIMULTANEOUS_TAG_INSTANCES> tag_memory_instances;
static s_file_reference log_file;
static bool log_file_open;
long total_string_size;
static long shared_block_size;
static byte *tags_stream;

static s_cache_file_sharing_globals sharing_globals;
static c_resource_database<unsigned long> shared_block_database;
static bool report_resource_database_size = true;

static char const *shared_resource_database_paths[k_shared_resource_database_type_count] =
{
	"bin\\ui_shared_resource_database.bin",
	"bin\\multiplayer_shared_resource_database.bin",
	"bin\\single_player_shared_resource_database.bin"
};

static char const *shared_resource_header_paths[k_shared_resource_database_type_count] =
{
	"bin\\ui_shared_resource_header.bin",
	"bin\\multiplayer_shared_resource_header.bin",
	"bin\\single_player_shared_resource_header.bin"
};

#define VERIFY_TAG_BLOCK_SIZE(block_name, element_size, cache_file_size) { #element_size, cache_file_size },
static s_cache_file_block_size cache_file_block_sizes[] =
{
#include "tag_files/tag_group_redemption_list.h"
};
#undef VERIFY_TAG_BLOCK_SIZE

long number_of_cache_file_block_sizes = NUMBEROF(cache_file_block_sizes);

c_language_pack *c_language_packer::m_language_packs[k_language_count];
std::map<tag_block_definition const *, long> shared_tag_blocks;
std::map<tag_data_definition const *, long> shared_tag_data;
std::map<tag_block_definition const *, s_block_memory> tag_block_memory;

/* ---------- code */

static unsigned long align_virtual_address(unsigned long address, long alignment_bits)
{
	unsigned long mask = MASK(alignment_bits);

	return (address + mask) & ~mask;
}

static byte *align_stream(byte *stream, short alignment_bits)
{
	unsigned long mask = MASK(alignment_bits);

	if ((unsigned long)stream & mask)
	{
		stream = (byte *)(((unsigned long)stream | mask) + 1);
	}

	return stream;
}

/* Reports the time of a step of the build, and how large the file is now. */
#define BUILD_CACHE_FILE_REPORT_STEP(name, start_time) \
	{ \
		long file_size = build_cache_file_size(); \
		build_cache_file_printf(name " %f seconds %d bytes\n", (real)(system_milliseconds() - (start_time)) * 0.001f, file_size); \
		fflush(stdout); \
	}

#define BUILD_CACHE_FILE_STEP(name, step) \
	{ \
		unsigned long start_time = system_milliseconds(); \
		step; \
		BUILD_CACHE_FILE_REPORT_STEP(name, start_time); \
	}

bool build_cache_file(char const *scenario_name, long minor_version)
{
	unsigned long total_start_time = system_milliseconds();
	char const *name = tag_name_strip_path(scenario_name);
	void *scratch_allocation = debug_malloc(BUILD_CACHE_FILE_SCRATCH_SIZE + 31, 0, THIS_FILE, 476, NULL, NULL, NULL);
	byte *scratch = (byte *)ALIGN_UP((unsigned long)scratch_allocation, 5);
	void *geometry_scratch_allocation = debug_malloc(BUILD_CACHE_FILE_SCRATCH_SIZE + 31, 0, THIS_FILE, 479, NULL, NULL, NULL);
	byte *geometry_scratch = (byte *)ALIGN_UP((unsigned long)geometry_scratch_allocation, 5);
	bool success;

	match_assert(THIS_FILE, 482, !IsBadWritePtr(scratch, BUILD_CACHE_FILE_SCRATCH_SIZE));
	match_assert(THIS_FILE, 483, !IsBadWritePtr(geometry_scratch, BUILD_CACHE_FILE_SCRATCH_SIZE));
	match_assert(THIS_FILE, 484, scratch && geometry_scratch);
	match_assert(THIS_FILE, 485, !((unsigned long)scratch&31));
	match_assert(THIS_FILE, 486, !((unsigned long)geometry_scratch&31));

	g_cache_file_build_in_progress = true;
	runtime_platform_set_building_for_cache_file(true);
	error_specificy_subfolder(name);
	build_cache_file_log_open();
	build_cache_file_printf("starting to build cache file language= %s minor version= %d\n", get_language_display_name(runtime_platform_get_language()), minor_version);
	_mkdir("maps");

	unsigned long verify_start_time = system_milliseconds();

	success = verify_cache_file_block_sizes();

	if (!success)
	{
		error(_error_log, "### FAILED TO VALIDATE CACHE FILE TAG BLOCK SIZES.\n");
	}
	else
	{
		BUILD_CACHE_FILE_REPORT_STEP("verify_cache_file_block_sizes", verify_start_time);
		e_runtime_platform_type old_platform_type;
		geometry_vertex_buffer_interface const *old_vertex_buffer_interface;
		game_options options;

		csmemset(&tag_memory_instances, 0, sizeof(tag_memory_instances));
		old_platform_type = set_runtime_platform_type(_runtime_platform_xbox);
		old_vertex_buffer_interface = geometry_vertex_buffer_interface_set(&tag_vertex_buffer_interface);
		game_options_new(&options);
		options.game_mode = _game_mode_editor;
		csstrnzcpy(options.scenario_path, scenario_name, sizeof(options.scenario_path));

		unsigned long load_start_time = system_milliseconds();

		success = main_game_load_map(&options);

		if (!success)
		{
			error(_error_log, "### FAILED TO LOAD SCENARIO.\n");
		}
		else
		{
			BUILD_CACHE_FILE_REPORT_STEP("scenario_load", load_start_time);
			BUILD_CACHE_FILE_STEP("game_initialize_for_new_map", game_initialize_for_new_map(&options));
			BUILD_CACHE_FILE_STEP("game_create_objects", game_create_objects());

			unsigned long structure_bsps_start_time = system_milliseconds();

			success = build_cache_file_process_all_structure_bsps();

			if (!success)
			{
				error(_error_category_environment, _error_log, "### FAILED TO LOAD SCENARIO BSPS.\n");
			}
			else
			{
				BUILD_CACHE_FILE_REPORT_STEP("build_cache_file_process_all_structure_bsps", structure_bsps_start_time);

				unsigned long scripts_start_time = system_milliseconds();

				success = hs_scenario_postprocess(true);

				if (!success)
				{
					error(_error_category_design, _error_log, "### FAILED TO COMPILE SCRIPTS FOR SCENARIO.\n");
				}
				else
				{
					BUILD_CACHE_FILE_REPORT_STEP("hs_scenario_postprocess", scripts_start_time);
				}
			}

			if (success)
			{
				long tags_header_size;
				long largest_structure_bsp_size;

				BUILD_CACHE_FILE_STEP("game_dispose_from_old_structure_bsp", game_dispose_from_old_structure_bsp());
				BUILD_CACHE_FILE_STEP("game_dispose_from_old_map", game_dispose_from_old_map());
				BUILD_CACHE_FILE_STEP("build_cache_file_cull_tags", success = build_cache_file_cull_tags());

				if (success)
				{
					BUILD_CACHE_FILE_STEP("postprocess_animation_data", success = postprocess_animation_data(name));

					if (success)
					{
						BUILD_CACHE_FILE_STEP("build_object_predicted_resources", success = build_object_predicted_resources());

						if (success)
						{
							BUILD_CACHE_FILE_STEP("build_shader_predicted_resources", success = build_shader_predicted_resources());

							if (success)
							{
								BUILD_CACHE_FILE_STEP("build_first_person_weapon_predicted_resources", success = build_first_person_weapon_predicted_resources());

								if (success)
								{
									BUILD_CACHE_FILE_STEP("build_scenario_predicted_resources", success = build_scenario_predicted_resources());

									if (success)
									{
										BUILD_CACHE_FILE_STEP("build_cache_file_strip_debug_geometry", success = build_cache_file_strip_debug_geometry());

										if (success)
										{
											BUILD_CACHE_FILE_STEP("build_simulation_definition_table", build_simulation_definition_table());
											BUILD_CACHE_FILE_STEP("scenario_write_patch_file", success = scenario_write_patch_file_for_global_scenario());

											if (success)
											{
												BUILD_CACHE_FILE_STEP("build_cache_file_prepare_sound_gestalt", success = cache_file_sound_definitions_create_gestalt());

												if (success)
												{
													s_cache_file_header header;

													csmemset(&header, 0, sizeof(header));
													header.name.set(name);
													header.scenario_type = global_scenario_get()->type;
													header.header_signature = 'head';
													header.version = k_cache_file_version;
													header.footer_signature = 'foot';
													header.language = runtime_platform_get_language();
													header.tag_path.set(scenario_name);
													header.minor_version_number = minor_version;
													get_current_file_time(&header.creation_date);
													header.build_number.set(BUILD_STRING);

													BUILD_CACHE_FILE_STEP("build_cache_file_begin_sharing", success = build_cache_file_begin_sharing(&header));

													if (success)
													{
														BUILD_CACHE_FILE_STEP("build_cache_file_begin", success = build_cache_file_begin(name));

														if (success)
														{
															BUILD_CACHE_FILE_STEP("build_cache_file_add_tags", success = build_cache_file_add_tags(&header, NULL, &tags_header_size, 0));

															if (success)
															{
																BUILD_CACHE_FILE_STEP("build_cache_file_add_sound_samples", success = build_cache_file_add_sound_samples(scratch));

																if (success)
																{
																	BUILD_CACHE_FILE_STEP("build_cache_file_sound_gestalt", success = cache_file_sound_definitions_build_gestalt());

																	if (success)
																	{
																		BUILD_CACHE_FILE_STEP("build_cache_file_add_geometry_blocks", success = build_cache_file_add_geometry_blocks(scratch));

																		if (success)
																		{
																			BUILD_CACHE_FILE_STEP("build_cache_file_add_animation_blocks", success = build_cache_file_add_animation_blocks());

																			if (success)
																			{
																				BUILD_CACHE_FILE_STEP("build_cache_file_add_structure_bsps", success = build_cache_file_add_structure_bsps(scratch, tags_header_size, &largest_structure_bsp_size));

																				if (success)
																				{
																					BUILD_CACHE_FILE_STEP("build_cache_file_add_string_ids", success = build_cache_file_add_string_ids(&header, (char *)scratch));

																					if (success)
																					{
																						BUILD_CACHE_FILE_STEP("build_cache_file_add_debug_tag_names", success = build_cache_file_add_debug_tag_names(&header, (char *)scratch));

																						if (success)
																						{
																							BUILD_CACHE_FILE_STEP("language_packing",
																								success = c_language_packer::pack_languages();

																								if (success)
																								{
																									c_language_packer::write_language_packs();
																								});

																							if (success)
																							{
																								BUILD_CACHE_FILE_STEP("build_cache_file_add_low_detail_bitmap_pixels", success = build_cache_file_add_low_detail_bitmap_pixels(&header, scratch));

																								if (success)
																								{
																									BUILD_CACHE_FILE_STEP("build_cache_file_add_bitmap_pixels", success = build_cache_file_add_bitmap_pixels(scratch));

																									if (success)
																									{
																										BUILD_CACHE_FILE_STEP("build_cache_file_add_tags", success = build_cache_file_add_tags(&header, scratch, &tags_header_size, largest_structure_bsp_size));

																										if (success)
																										{
																											BUILD_CACHE_FILE_STEP("build_cache_file_end_sharing", success = build_cache_file_end_sharing(&header));

																											if (success)
																											{
																												BUILD_CACHE_FILE_STEP("build_cache_file_write_header_and_compress", success = build_cache_file_write_header_and_compress(&header));

																												if (success)
																												{
																													build_cache_file_printf("successfully built cache file.\n");
																													build_cache_file_printf("total time %f\n", (real)(system_milliseconds() - total_start_time) * 0.001f);
																												}
																											}
																										}
																									}
																								}
																							}
																						}
																					}
																				}
																			}
																		}
																	}
																}
															}
														}
													}
												}
											}
										}
									}
								}
							}
						}
					}
				}

				dump_block_memory();
				dump_tag_memory(tag_memory_instances.get_elements());
				dump_group_memory();
				dump_sound_memory();
				dump_scenario_tags();
				tag_memory_groups.clear();

				if (!success)
				{
					build_cache_file_cancel();
					error(_error_log, "### FAILED TO BUILD CACHE FILE.\n");
				}
			}
			else
			{
				if (game_get_active_structure_bsp_index() != NONE)
				{
					game_dispose_from_old_structure_bsp();
				}

				game_dispose_from_old_map();
			}
		}

		file_close(&log_file);
		log_file_open = false;
		scenario_unload();
		geometry_vertex_buffer_interface_set(old_vertex_buffer_interface);
		set_runtime_platform_type(old_platform_type);
	}

	debug_free(geometry_scratch_allocation, THIS_FILE, 778);
	debug_free(scratch_allocation, THIS_FILE, 779);
	g_cache_file_build_in_progress = false;

	return success;
}

c_cache_file_block_size_verifier::c_cache_file_block_size_verifier() :
	m_print_list(false)
{
	for (long index = 0; index < number_of_cache_file_block_sizes; index++)
	{
		std::map<CAtlString, long>::iterator size = m_sizes.find(cache_file_block_sizes[index].element_size_string);

		if (size == m_sizes.end())
		{
			m_sizes[cache_file_block_sizes[index].element_size_string] = cache_file_block_sizes[index].cache_file_element_size;
		}
		else if (size->second != cache_file_block_sizes[index].cache_file_element_size)
		{
			error(_error_log, "two '%s' strings have the same name but different sizes; this will make baby jesus cry", cache_file_block_sizes[index].element_size_string);
			match_vassert(THIS_FILE, 842, false, "see previous error NOW!");
			m_valid = false;
		}
	}
}

bool c_cache_file_block_size_verifier::verify(void)
{
	m_valid = true;
	m_verified_blocks.clear();

	for (tag_group const *group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
	{
		verify_group(group);
	}

	return m_valid;
}

void c_cache_file_block_size_verifier::print_list(void)
{
	bool old_print_list = m_print_list;

	m_print_list = true;
	verify();
	m_print_list = old_print_list;
}

void c_cache_file_block_size_verifier::verify_group(tag_group const *group)
{
	if (!TEST_BIT(group->flags, _tag_group_is_not_in_cache_file_bit))
	{
		if (TEST_BIT(group->header_block_definition->current_field_set->flags, _tag_field_set_shrinks_in_cache_file_bit) && m_verified_blocks.find(group->header_block_definition) == m_verified_blocks.end())
		{
			long cache_file_element_size = group->header_block_definition->current_field_set->cache_file_element_size;

			/* the element of a group without children has the fields of its parents, too */
			if (group->child_count == 0)
			{
				for (unsigned long parent_tag = group->parent_tag; parent_tag != NONE; parent_tag = tag_group_get(parent_tag)->parent_tag)
				{
					cache_file_element_size -= tag_group_get(parent_tag)->header_block_definition->current_field_set->cache_file_element_size;
				}
			}

			verify_block(group->header_block_definition, cache_file_element_size);
			verify_children(group->header_block_definition);
		}
	}
}

void c_cache_file_block_size_verifier::verify_block(tag_block_definition const *definition, long cache_file_element_size)
{
	if (TEST_BIT(definition->current_field_set->flags, _tag_field_set_shrinks_in_cache_file_bit) && m_verified_blocks.find(definition) == m_verified_blocks.end())
	{
		if (!m_print_list)
		{
			std::map<CAtlString, long>::const_iterator size = m_sizes.find(definition->current_field_set->element_size_string);

			if (size == m_sizes.end() || size->second != cache_file_element_size)
			{
				m_valid = false;
				error(_error_silent, "block %s cache file size is not valid (cache file %s!=%d)", definition->block_name, definition->current_field_set->element_size_string, cache_file_element_size);
			}
		}
		else
		{
			error(_error_silent, "VERIFY_TAG_BLOCK_SIZE(%s, %s, %d)", definition->block_name, definition->current_field_set->element_size_string, cache_file_element_size);
		}
	}
}

/* the blocks and structures in the fields of a block */
void c_cache_file_block_size_verifier::verify_children(tag_block_definition const *definition)
{
	if (TEST_BIT(definition->current_field_set->flags, _tag_field_set_shrinks_in_cache_file_bit) && m_verified_blocks.find(definition) == m_verified_blocks.end())
	{
		tag_field_scan_state scan_state;

		m_verified_blocks.insert(definition);
		tag_field_scan_state_new(&scan_state, definition->current_field_set->field_ptr, NULL);
		scan_state.flags = FLAG(_tag_field_scan_structs_bit);
		tag_field_scan_state_add_field_type(&scan_state, _field_block);
		tag_field_scan_state_add_field_type(&scan_state, _field_struct);

		while (tag_field_scan(&scan_state))
		{
			tag_block_definition const *child_definition = NULL;

			switch (scan_state.field->type)
			{
			case _field_block:
				child_definition = (tag_block_definition const *)scan_state.field->definition;
				break;
			case _field_struct:
				child_definition = ((tag_struct_definition const *)scan_state.field->definition)->struct_block_definition;
				break;
			default:
				match_unreachable(THIS_FILE, 930);
				break;
			}

			if (child_definition)
			{
				verify_block(child_definition, child_definition->current_field_set->cache_file_element_size);
				verify_children(child_definition);
			}
		}
	}
}

/* Does the cache file have the structures that the game was compiled with? */
bool verify_cache_file_block_sizes(void)
{
	c_cache_file_block_size_verifier verifier;
	bool valid = verifier.verify();

	if (!valid)
	{
		/* the tab is an escape sequence that nobody noticed */
		error(_error_silent, "copy and paste the following into tag_files\tag_group_redemption_list.h");
		verifier.print_list();
	}

	return valid;
}

bool build_cache_file_cull_tags(void)
{
	tag_block_delete_all_elements(&global_scenario_get()->hs_source_files);
	tag_block_delete_all_elements(&global_scenario_get()->comments);
	tag_block_delete_all_elements(&global_scenario_get()->decorators);

	return true;
}

/* Takes the animations out of the graphs that no seat, weapon or mode of the scenario uses. */
static bool postprocess_animation_data(char const *scenario_name)
{
	s_file_reference file;
	bool success;

	create_report_file_reference(&file, "animation_postprocess.txt");
	success = file_create(&file);

	if (success)
	{
		unsigned long error_code;

		success = file_open(&file, FLAG(_permission_write_bit), &error_code);

		if (success)
		{
			scenario *scenario = global_scenario_get();

			file_printf(&file, "building list of unit seats and weapons...\r\n");

			array_template<string_id> weapon_array;
			array_template<string_id> seat_array;
			array_template<string_id> weapon_class_array;
			tag_iterator iterator;
			long tag_index;

			if (scenario->type == _scenario_type_main_menu)
			{
				ADD_STRING_ID(seat_array, _string_id_ui);
				ADD_STRING_ID(seat_array, _string_id_any);
				ADD_STRING_ID(seat_array, _string_id_combat);
				ADD_STRING_ID(seat_array, _string_id_patrol);
			}
			else
			{
				ADD_STRING_ID(seat_array, _string_id_any);
				ADD_STRING_ID(seat_array, _string_id_combat);
				ADD_STRING_ID(seat_array, _string_id_patrol);
				ADD_STRING_ID(seat_array, _string_id_combat);
				ADD_STRING_ID(seat_array, _string_id_asleep);
				ADD_STRING_ID(seat_array, _string_id_flee);
				ADD_STRING_ID(seat_array, _string_id_airborne);
				ADD_STRING_ID(seat_array, _string_id_crouch);
				ADD_STRING_ID(seat_array, _string_id_climb);
				ADD_STRING_ID(seat_array, _string_id_stunned);
				ADD_STRING_ID(seat_array, _string_id_patrol);
				ADD_STRING_ID(seat_array, _string_id_flaming);
				ADD_STRING_ID(seat_array, _string_id_flight);

				if (scenario->type != _scenario_type_multiplayer)
				{
					ADD_STRING_ID(seat_array, _string_id_perch_wall_left);
					ADD_STRING_ID(seat_array, _string_id_perch_wall_right);
					ADD_STRING_ID(seat_array, _string_id_perch_wall_center);
					ADD_STRING_ID(seat_array, _string_id_perch_wall_ceiling);
					ADD_STRING_ID(seat_array, _string_id_corner_cover_left);
					ADD_STRING_ID(seat_array, _string_id_corner_cover_right);
					ADD_STRING_ID(seat_array, (string_id)0x130001b6); /* corner_cover_center */
					ADD_STRING_ID(seat_array, _string_id_corner_open_left);
					ADD_STRING_ID(seat_array, _string_id_corner_open_right);
					ADD_STRING_ID(seat_array, _string_id_vault);
					ADD_STRING_ID(seat_array, _string_id_hoist);
					ADD_STRING_ID(seat_array, _string_id_berserk);
				}
			}

			weapon_array.new_element() = _string_id_any;
			weapon_class_array.new_element() = _string_id_any;
			weapon_class_array.new_element() = _string_id_dual;
			weapon_class_array.new_element() = _string_id_unarmed;

			tag_iterator_new(&iterator, UNIT_DEFINITION_TAG);

			while ((tag_index = tag_iterator_next(&iterator)) != NONE)
			{
				struct unit_definition *definition = (struct unit_definition *)tag_get(UNIT_DEFINITION_TAG, tag_index);
				tag_block *seats = &definition->unit.seats;
				long seat_count = seats->count;

				for (long seat_index = 0; seat_index < seat_count; seat_index++)
				{
					unit_seat *seat = TAG_BLOCK_GET_ELEMENT(seats, seat_index, unit_seat);

					seat_array.new_element() = seat->label;
					file_printf(&file, "FOUND SEAT: (%s) in %s\r\n", string_id_get_string_const(seat->label), tag_get_name(tag_index));
				}
			}

			tag_iterator_new(&iterator, WEAPON_DEFINITION_TAG);

			while ((tag_index = tag_iterator_next(&iterator)) != NONE)
			{
				struct weapon_definition *definition = (struct weapon_definition *)tag_get(WEAPON_DEFINITION_TAG, tag_index);

				weapon_array.new_element() = definition->weapon.weapon_name;
				weapon_class_array.new_element() = definition->weapon.weapon_class_name;
				file_printf(&file, "FOUND WEAPON: (%s) in %s\r\n", string_id_get_string_const(definition->weapon.weapon_name), tag_get_name(tag_index));
			}

			file_printf(&file, "\nsearching model animation graphs for unused graph entries and animations...\r\n");

			long original_size = 0;
			long cached_size = 0;

			tag_iterator_new(&iterator, MODEL_ANIMATION_GRAPH_TAG);

			do
			{
				tag_index = tag_iterator_next(&iterator);

				if (tag_index != NONE)
				{
					long old_size = tag_size(tag_index);

					file_printf(&file, "PROCESSING %s>>>\r\n", tag_get_name(tag_index));

					c_model_animation_graph *graph = c_model_animation_graph::get_writable(tag_index);

					match_vassert(THIS_FILE, 1195, graph, "failed to locate c_model_animation_graph\n");
					graph->cull_graph_and_parents(tag_index, &file, &seat_array, &weapon_class_array, &weapon_array);

					long new_size = tag_size(tag_index);

					file_printf(&file, " [removed %i bytes]\r\n", old_size - new_size);
					original_size += old_size;
					cached_size += new_size;
				}
			}
			while (tag_index != NONE);

			build_cache_file_printf("done culling animations\n");
			build_cache_file_printf("*** original animation tag data %i bytes\n", original_size);
			build_cache_file_printf("*** cached animation tag data %i bytes\n", cached_size);
			build_cache_file_printf("*** model animation graph tags reduced by %i bytes\n", original_size - cached_size);
			file_close(&file);
		}
	}

	build_cache_file_printf("*** writing animation compression stats...\n");
	animation_compression_write_statistics(false, NONE);
	build_cache_file_printf("*** finished writing animation compression stats..\n");

	return success;
}

static bool __cdecl simulation_definition_sort_proc(void const *a, void const *b, void const *context)
{
	return *(long const *)a > *(long const *)b;
}

/* The table of the definitions that the simulation sends over the network: an index in it is shorter than the index of a tag. */
bool build_simulation_definition_table(void)
{
	bool success = false;
	scenario *scenario = global_scenario_try_and_get();

	if (scenario)
	{
		long table_size = 0;
		long definition_element_count = 0;
		unsigned long k_simulation_definition_tag_list[] = { WEAPON_DEFINITION_TAG, DAMAGE_EFFECT_DEFINITION_TAG, OBJECT_DEFINITION_TAG, PROJECTILE_DEFINITION_TAG, ITEM_DEFINITION_TAG };

		for (long group_index = 0; group_index < NUMBEROF(k_simulation_definition_tag_list); group_index++)
		{
			tag_iterator iterator;

			tag_iterator_new(&iterator, k_simulation_definition_tag_list[group_index]);

			while (tag_iterator_next(&iterator) != NONE)
			{
				table_size++;
			}
		}

		if (table_size < k_maximum_simulation_definition_table_elements)
		{
			tag_block *table = &scenario->simulation_definition_table;

			tag_block_resize(table, table_size);

			for (long group_index = 0; group_index < NUMBEROF(k_simulation_definition_tag_list); group_index++)
			{
				tag_iterator iterator;
				long tag_index;

				tag_iterator_new(&iterator, k_simulation_definition_tag_list[group_index]);

				while ((tag_index = tag_iterator_next(&iterator)) != NONE)
				{
					*TAG_BLOCK_GET_ELEMENT(table, definition_element_count, long) = tag_index;
					definition_element_count++;
				}
			}

			match_assert(THIS_FILE, 1530, definition_element_count == table_size);
			qsort_elements(TAG_BLOCK_GET_ELEMENT(table, 0, long), table_size, sizeof(long), simulation_definition_sort_proc, NULL);
			success = true;
		}
	}

	return success;
}

bool build_object_predicted_resources(void)
{
	tag_iterator iterator;
	long object_definition_index;

	tag_iterator_new(&iterator, OBJECT_DEFINITION_TAG);

	while ((object_definition_index = tag_iterator_next(&iterator)) != NONE)
	{
		struct object_definition *definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_definition_index);

		predicted_resources_clear(&definition->object.predicted_resources);
		predicted_resources_add_resources_from_model_tag(&definition->object.predicted_resources, definition->object.model.index, true, true);
	}

	return true;
}

bool build_shader_predicted_resources(void)
{
	tag_iterator iterator;
	long shader_index;

	tag_iterator_new(&iterator, SHADER_DEFINITION_TAG);

	while ((shader_index = tag_iterator_next(&iterator)) != NONE)
	{
		s_shader_definition *definition = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, shader_index);

		predicted_resources_clear(&definition->predicted_resources);
		predicted_resources_add_resources_from_shader_tag(&definition->predicted_resources, shader_index);
	}

	return true;
}

bool build_first_person_weapon_predicted_resources(void)
{
	tag_iterator iterator;
	long weapon_definition_index;

	tag_iterator_new(&iterator, WEAPON_DEFINITION_TAG);

	while ((weapon_definition_index = tag_iterator_next(&iterator)) != NONE)
	{
		struct weapon_definition *definition = (struct weapon_definition *)tag_get(WEAPON_DEFINITION_TAG, weapon_definition_index);
		tag_block *predicted_resources = &definition->weapon.predicted_resources;

		predicted_resources_clear(predicted_resources);
		predicted_resources_add_resources_from_weapon_tag(predicted_resources, weapon_definition_index);

		for (long character_type = 0; character_type < definition->weapon.interface_definition.first_person.count; character_type++)
		{
			weapon_first_person_interface_definition *first_person = TAG_BLOCK_GET_ELEMENT(&definition->weapon.interface_definition.first_person, character_type, weapon_first_person_interface_definition);

			if (first_person->model.index != NONE)
			{
				predicted_resources_add_resources_from_render_model_tag(predicted_resources, first_person->model.index, true, false);
			}
		}

		predicted_resources_add_resources_from_effect_tag(predicted_resources, definition->weapon.ready_effect.index);
		predicted_resources_add_resources_from_effect_tag(predicted_resources, definition->weapon.overheated_effect.index);

		for (short barrel_index = 0; barrel_index < definition->weapon.barrels.count; barrel_index++)
		{
			weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.barrels, barrel_index, weapon_barrel_definition);

			for (short firing_effect_index = 0; firing_effect_index < barrel_definition->firing_effects.count; firing_effect_index++)
			{
				barrel_firing_effect *firing_effect = TAG_BLOCK_GET_ELEMENT(&barrel_definition->firing_effects, firing_effect_index, barrel_firing_effect);

				predicted_resources_add_resources_from_effect_tag(predicted_resources, firing_effect->effects[_weapon_barrel_effect_firing_effect].index);
				predicted_resources_add_resources_from_effect_tag(predicted_resources, firing_effect->effects[_weapon_barrel_effect_overheated_effect].index);
				predicted_resources_add_resources_from_effect_tag(predicted_resources, firing_effect->effects[_weapon_barrel_effect_empty_effect].index);
			}
		}
	}

	return true;
}

/* the game begins with no hardware format in use */
void build_cache_file_reset_bitmap_hardware_formats(void)
{
	tag_iterator iterator;
	long bitmap_group_index;

	tag_iterator_new(&iterator, BITMAP_GROUP_TAG);

	while ((bitmap_group_index = tag_iterator_next(&iterator)) != NONE)
	{
		bitmap_group *group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, bitmap_group_index);

		for (long bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
		{
			TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data)->hardware_format_lruv_age = 0;
		}
	}
}

/* one table for the tags of the scenario, one for each structure bsp */
void dump_tag_memory(tag_memory_instance *instances)
{
	s_file_reference file;
	unsigned long error_code;

	create_report_file_reference(&file, "tag_memory.txt");

	if (file_create(&file) && file_open(&file, FLAG(_permission_write_bit), &error_code))
	{
		scenario *scenario = global_scenario_try_and_get();
		long pass_count = (scenario ? scenario->structure_bsp_references.count : 0) + 1;

		for (long pass_index = 0; pass_index < pass_count; pass_index++)
		{
			tag_memory_instance overall_memory;
			char headerstring[k_tag_memory_name_length];
			long memory_type;

			csmemset(&overall_memory, 0, sizeof(overall_memory));

			for (tag_group *group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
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

						while ((tag_index = tag_iterator_next(&iterator)) != NONE)
						{
							bool dump_tag = true;

							if (structure_bsp_group)
							{
								scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, pass_index - 1, scenario_structure_bsp_reference);

								dump_tag = tag_index == reference->structure_bsp.index || tag_index == reference->structure_lightmap.index;
							}

							if (dump_tag)
							{
								match_assert(THIS_FILE, 4466, DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)>=0 && DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)<MAXIMUM_SIMULTANEOUS_TAG_INSTANCES);
								tag_memory_instance *instance = &instances[DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)];

								if (tag_count == 0)
								{
									file_printf(&file, "%-100s", group->name);

									for (memory_type = 0; memory_type < k_tag_memory_count; memory_type++)
									{
										file_printf(&file, " % 9s", k_tag_memory_names[memory_type]);
									}

									file_printf(&file, "\r\n");
								}

								file_printf(&file, "% 100s", tag_get_name(tag_index));

								for (memory_type = 0; memory_type < k_tag_memory_count; memory_type++)
								{
									file_printf(&file, " % 9d", instance->memory_usage[memory_type]);
									group_memory.memory_usage[memory_type] += instance->memory_usage[memory_type];
									overall_memory.memory_usage[memory_type] += instance->memory_usage[memory_type];
								}

								file_printf(&file, "\r\n");
								tag_count++;
							}
						}

						if (tag_count > 0)
						{
							char headerstring[k_tag_memory_name_length];

							csnzprintf(headerstring, sizeof(headerstring), "%s totals for %d tags", group->name, tag_count);
							file_printf(&file, "% 100s", headerstring);

							for (memory_type = 0; memory_type < k_tag_memory_count; memory_type++)
							{
								file_printf(&file, " % 9d", group_memory.memory_usage[memory_type]);
							}

							file_printf(&file, "\r\n\r\n");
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

			file_printf(&file, "%-100s", headerstring);

			for (memory_type = 0; memory_type < k_tag_memory_count; memory_type++)
			{
				file_printf(&file, " % 9s", k_tag_memory_names[memory_type]);
			}

			file_printf(&file, "\r\n");
			file_printf(&file, "% 100s", "");

			for (memory_type = 0; memory_type < k_tag_memory_count; memory_type++)
			{
				file_printf(&file, " % 9d", overall_memory.memory_usage[memory_type]);
			}

			file_printf(&file, "\r\n");

			for (long character_index = 0; character_index < k_tag_memory_line_length; character_index++)
			{
				file_printf(&file, "=");
			}

			file_printf(&file, "\r\n\r\n");
		}

		file_close(&file);
	}
}

void dump_sound_memory(void)
{
	s_file_reference file;
	unsigned long error_code;

	create_report_file_reference(&file, "sound_memory.txt");

	if (file_create(&file) && file_open(&file, FLAG(_permission_write_bit), &error_code))
	{
		file_printf(&file, "% 40s: % 9s % 18s\r\n", "sound class", "size", "permutations");

		for (long class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
		{
			if (sound_class_permutation_counts[class_index])
			{
				file_printf(&file, "% 40s: % 9d % 9d\r\n", sound_class_names[class_index], sound_class_sizes[class_index], sound_class_permutation_counts[class_index]);
			}
		}

		file_close(&file);
	}
}

void dump_scenario_tags(void)
{
	s_file_reference file;
	unsigned long error_code = 0;

	create_report_file_reference(&file, "scenario_tags.txt");

	if (file_create(&file) && file_open(&file, FLAG(_permission_write_bit), &error_code))
	{
		tag_iterator iterator;
		long tag_index;

		tag_iterator_new(&iterator, NONE);

		while ((tag_index = tag_iterator_next(&iterator)) != NONE)
		{
			match_assert(THIS_FILE, 4705, IN_RANGE(DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index), 0, MAXIMUM_SIMULTANEOUS_TAG_INSTANCES-1));

			file_printf(&file, "%08x:%s.%s\r\n", tag_index, tag_get_name(tag_index), tag_group_get(tag_get_group_tag(tag_index))->name);
		}

		file_close(&file);
	}
}

void build_cache_file_printf(char const *format, ...)
{
	va_list arguments;

	va_start(arguments, format);
	build_cache_file_vprintf(format, arguments);
	va_end(arguments);
}

/* also into the log of the build, if there is one */
static void build_cache_file_vprintf(char const *format, va_list arguments)
{
	c_static_string<1024> buffer;

	buffer.clear();
	buffer.vprint(format, arguments);
	printf("%s", buffer.get_string());

	if (log_file_open)
	{
		file_printf(&log_file, "%s\r\n", buffer.get_string());
	}
}

bool build_scenario_predicted_resources(void)
{
	scenario *scenario = global_scenario_get();

	if (scenario && scenario->type == _scenario_type_main_menu)
	{
		tag_iterator iterator;
		long bitmap_group_index;

		build_cache_file_printf("adding ui predicted resources...");
		tag_iterator_new(&iterator, BITMAP_GROUP_TAG);
		predicted_resources_clear(&scenario->predicted_ui_resources);

		while ((bitmap_group_index = tag_iterator_next(&iterator)) != NONE)
		{
			bitmap_group *group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, bitmap_group_index);

			for (short bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
			{
				predicted_resources_add_resource(&scenario->predicted_ui_resources, _predicted_resource_bitmap, bitmap_group_index, bitmap_index);
			}
		}

		build_cache_file_printf("done (%d predicted resources)\n", scenario->predicted_ui_resources.count);
	}

	return true;
}

/* what only the tools need: import information, errors, documentation */
bool build_cache_file_strip_debug_geometry(void)
{
	tag_iterator iterator;
	long tag_index;
	long saved_size = 0;

	build_cache_file_printf("stripping debug geometry...");

	tag_iterator_new(&iterator, RENDER_MODEL_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, tag_index);

		saved_size += tag_block_size(&render_model->import_info);
		saved_size += tag_block_size(&render_model->errors);
		tag_block_delete_all_elements(&render_model->import_info);
		tag_block_delete_all_elements(&render_model->errors);
	}

	tag_iterator_new(&iterator, COLLISION_MODEL_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, tag_index);

		saved_size += tag_block_size(&collision_model->import_info);
		saved_size += tag_block_size(&collision_model->errors);
		tag_block_delete_all_elements(&collision_model->import_info);
		tag_block_delete_all_elements(&collision_model->errors);
	}

	tag_iterator_new(&iterator, PHYSICS_MODEL_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, tag_index);

		saved_size += tag_block_size(&physics_model->import_info);
		saved_size += tag_block_size(&physics_model->errors);
		tag_block_delete_all_elements(&physics_model->import_info);
		tag_block_delete_all_elements(&physics_model->errors);
	}

	tag_iterator_new(&iterator, STRUCTURE_BSP_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);

		saved_size += tag_block_size(&structure->import_info);
		saved_size += tag_block_size(&structure->errors);
		tag_block_delete_all_elements(&structure->import_info);
		tag_block_delete_all_elements(&structure->errors);
	}

	tag_iterator_new(&iterator, STRUCTURE_LIGHTMAP_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		structure_lightmap *lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, tag_index);

		saved_size += tag_block_size(&lightmap->errors);
		tag_block_delete_all_elements(&lightmap->errors);
	}

	tag_iterator_new(&iterator, SOUND_EFFECT_TEMPLATE_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		s_sound_effect_template_collection *collection = (s_sound_effect_template_collection *)tag_get(SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, tag_index);

		saved_size += tag_block_size(&collection->templates);
		tag_block_delete_all_elements(&collection->templates);
		collection->input_effect_name = (string_id)NONE;
	}

	tag_iterator_new(&iterator, SHADER_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, tag_index);

		saved_size += tag_block_size(&shader->parameters);
		tag_block_resize(&shader->parameters, 0);
	}

	tag_iterator_new(&iterator, SHADER_TEMPLATE_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		s_shader_template_definition *shader_template = (s_shader_template_definition *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, tag_index);

		saved_size += tag_block_size(&shader_template->categories);
		saved_size += tag_block_size(&shader_template->properties);
		saved_size += tag_block_size(&shader_template->levels_of_detail);
		saved_size += shader_template->documentation.size;
		tag_block_resize(&shader_template->categories, 0);
		tag_block_resize(&shader_template->properties, 0);
		tag_block_resize(&shader_template->levels_of_detail, 0);
		tag_data_resize(&shader_template->documentation, 0);
	}

	tag_iterator_new(&iterator, SHADER_PASS_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		s_shader_pass_definition *shader_pass = (s_shader_pass_definition *)tag_get(SHADER_PASS_DEFINITION_TAG, tag_index);

		if (shader_pass->postprocess_definition.count > 0)
		{
			s_shader_pass_postprocess_definition_new *postprocess_definition = TAG_BLOCK_GET_ELEMENT(&shader_pass->postprocess_definition, 0, s_shader_pass_postprocess_definition_new);

			saved_size += tag_block_size(&shader_pass->parameters);
			saved_size += tag_block_size(&shader_pass->implementations);
			saved_size += shader_pass->documentation.size;
			saved_size += tag_block_size(&postprocess_definition->constants);
			saved_size += tag_block_size(&postprocess_definition->constant_info);
			tag_block_resize(&shader_pass->parameters, 0);
			tag_block_resize(&shader_pass->implementations, 0);
			tag_data_resize(&shader_pass->documentation, 0);
			tag_block_resize(&postprocess_definition->constants, 0);
			tag_block_resize(&postprocess_definition->constant_info, 0);
		}
	}

	build_cache_file_printf("saved %dkb...done\n", saved_size / 1024);

	return true;
}

/* the blocks and data that several tags of the cache file share, and what the blocks of each definition take */
void dump_block_memory(void)
{
	s_file_reference file;

	{
		unsigned long error_code;

		create_report_file_reference(&file, "shared_tag_memory.txt");

		bool success = file_create(&file) && file_open(&file, FLAG(_permission_write_bit), &error_code);

		if (success)
		{
			file_printf(&file, "total shared block size: %.2f kB\r\n", shared_block_size / 1024.0f);

			for (std::map<tag_block_definition const *, long>::iterator block = shared_tag_blocks.begin(), blocks_end = shared_tag_blocks.end(); block != blocks_end; ++block)
			{
				file_printf(&file, "% 40s block: % 9d\r\n", block->first->name, block->second);
			}

			for (std::map<tag_data_definition const *, long>::iterator data = shared_tag_data.begin(), data_end = shared_tag_data.end(); data != data_end; ++data)
			{
				file_printf(&file, "% 40s data: % 9d\r\n", data->first->name, data->second);
			}

			file_close(&file);
		}
	}

	{
		unsigned long error_code;

		create_report_file_reference(&file, "block_memory.txt");

		bool success = file_create(&file) && file_open(&file, FLAG(_permission_write_bit), &error_code);

		if (success)
		{
			file_printf(&file, "block\tcount\tsize\telement size\tactual element size\r\n");

			for (std::map<tag_block_definition const *, s_block_memory>::iterator iter = tag_block_memory.begin(), blocks_end = tag_block_memory.end(); iter != blocks_end; ++iter)
			{
				s_block_memory const &memory = iter->second;

				file_printf(&file, "%s\t%d\t%d\t%d\t%f\r\n", iter->first->name, memory.count, memory.size, iter->first->current_field_set->element_size, memory.size / (real)memory.count);
			}

			file_close(&file);
		}
	}
}

/* Blocks and data with the same contents are in the cache file only once. The syntax and the strings of the scripts are written to at run time. */
static bool can_share_definition(unsigned long group_tag, void const *definition)
{
	bool can_share = cache_file_tag_group_is_read_only(group_tag);

	if (can_share && group_tag == SCENARIO_GROUP_TAG && (definition == &syntax_datum_block || definition == &hs_string_data_definition))
	{
		can_share = false;
	}

	return can_share;
}

static bool find_shared_block(void const *block, long block_size, unsigned long virtual_base_address, unsigned long *in_out_virtual_base_address)
{
	unsigned long block_virtual_address = 0;
	bool found = false;

	if (shared_block_database.find(block, block_size, &block_virtual_address))
	{
		shared_block_size += block_size;
		match_assert(THIS_FILE, 3663, block_virtual_address < virtual_base_address);
		*in_out_virtual_base_address = block_virtual_address;
		found = true;
	}
	else
	{
		bool added = shared_block_database.add(block, block_size, &virtual_base_address, &block_virtual_address);

		match_assert(THIS_FILE, 3698, added || block_virtual_address==*in_out_virtual_base_address);
	}

	return found;
}

/* Writes the elements of a block, and behind them the blocks and data in them. Returns the end of what is written. */
byte *cache_file_builder_stream_tag_block(long tag_index, tag_block *block, unsigned long flags, byte *stream, byte *stream_base_address, unsigned long *in_out_virtual_base_address)
{
	unsigned long group_tag = tag_get_group_tag(tag_index);
	tag_block_definition const *original_tag_block_definition = block->definition;
	byte *original_stream = stream;
	bool attribute_memory = TEST_BIT(flags, _cache_file_builder_stream_attribute_memory_bit);
	bool stream_children = !TEST_BIT(flags, _cache_file_builder_stream_without_children_bit);
	bool fixed_address = !TEST_BIT(flags, _cache_file_builder_stream_for_non_fixed_address_bit);

	match_assert(THIS_FILE, 3756, block && block->definition && block->definition->current_field_set);
	match_assert(THIS_FILE, 3757, stream && stream_base_address);
	match_assert(THIS_FILE, 3760, in_out_virtual_base_address && (TEST_BIT(flags, _cache_file_builder_stream_for_non_fixed_address_bit) || *in_out_virtual_base_address));

	if (block->definition->current_field_set->alignment_bits && !TEST_BIT(flags, _cache_file_builder_stream_for_non_fixed_address_bit))
	{
		unsigned long aligned_address = align_virtual_address(*in_out_virtual_base_address, block->definition->current_field_set->alignment_bits);

		stream += aligned_address - *in_out_virtual_base_address;
		*in_out_virtual_base_address = aligned_address;
	}

	unsigned long virtual_base_address = *in_out_virtual_base_address;
	byte *stream_start = stream;
	long padding_size = 0;
	long useless_padding_size = 0;
	long string_size = 0;
	tag_field_scan_state state;

	tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr, NULL);
	tag_field_scan_state_add_field_type(&state, _field_pad);
	tag_field_scan_state_add_field_type(&state, _field_useless_pad);
	tag_field_scan_state_add_field_type(&state, _field_string);
	tag_field_scan_state_add_field_type(&state, _field_long_string);

	while (tag_field_scan(&state))
	{
		switch (state.field->type)
		{
		case _field_pad:
		case _field_useless_pad:
			if (attribute_memory)
			{
				padding_size += tag_field_size(state.field);

				if (state.field->type == _field_useless_pad)
				{
					useless_padding_size += tag_field_size(state.field);
				}
			}
			break;

		case _field_string:
			string_size += tag_field_size(state.field) - sizeof(string_id);
			break;

		case _field_long_string:
			string_size += 256;
			break;
		}
	}

	padding_size *= block->count;
	useless_padding_size *= block->count;
	string_size *= block->count;
	total_string_size += string_size;

	stream = align_stream(stream + block->definition->current_field_set->cache_file_element_size * block->count, 2);
	long elements_size = (stream - stream_start + 3) & ~3;

	for (long element_index = 0; element_index < block->count; element_index++)
	{
		byte *destination_element = stream_start + element_index * block->definition->current_field_set->cache_file_element_size;
		void *element = tag_block_get_element(block, element_index);
		long copy_size = 0;

		tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr, element);
		tag_field_scan_state_add_all_field_types(&state);

		while (tag_field_scan(&state))
		{
			void const *source = state.address;
			void *destination = destination_element + state.field_cache_file_offset;

			switch (state.field->type)
			{
			case _field_data:
				{
					tag_data *source_data = (tag_data *)source;
					s_cache_file_tag_data *dest_data = (s_cache_file_tag_data *)destination;

					if (source_data->definition)
					{
						if (!TEST_BIT(source_data->definition->flags, 2))
						{
							bool has_data = stream_children && source_data->size > 0 && source_data->address;

							if (has_data)
							{
								bool shared = false;
								byte *data_stream = stream;
								unsigned long virtual_address = virtual_base_address - (unsigned long)stream_base_address + (unsigned long)stream;

								if (source_data->definition->alignment_bits)
								{
									unsigned long aligned_address = align_virtual_address(virtual_address, source_data->definition->alignment_bits);

									stream += aligned_address - virtual_address;
									virtual_address = aligned_address;
								}

								if (source_data->definition->copy_data)
								{
									source_data->definition->copy_data(destination_element, source_data->address, (void const *)virtual_address, source_data->size, true);
								}
								else
								{
									csmemcpy(stream, source_data->address, source_data->size);
								}

								if (can_share_definition(group_tag, source_data->definition))
								{
									shared = find_shared_block(stream, source_data->size, virtual_address, &virtual_address);
								}

								if (shared)
								{
									shared_tag_data[source_data->definition] += source_data->size;
								}
								else
								{
									stream = align_stream(stream + source_data->size, 2);
								}

								dest_data->address = virtual_address;
								dest_data->size = source_data->size;

								if (!shared && attribute_memory)
								{
									tag_memory_block *block_memory = find_tag_memory_data(tag_index, source_data->definition);

									attribute_tag_memory(tag_index, _tag_memory_tag_field, stream - data_stream);
									attribute_data_memory(block_memory, stream - data_stream);
								}
							}
							else
							{
								dest_data->size = source_data->size;
								dest_data->address = NULL;
							}

							match_assert(THIS_FILE, 3932, dest_data->address==NULL || (dword)dest_data->address>=(dword)k_tag_cache_base_address);
						}
						else
						{
							dest_data->size = 0;
							dest_data->address = NULL;
						}
					}
					else
					{
						source_data->address = NULL;
					}

					copy_size += sizeof(s_cache_file_tag_data);
				}
				break;

			case _field_block:
				{
					tag_block *source_block = (tag_block *)source;
					s_cache_file_tag_block *dest_block = (s_cache_file_tag_block *)destination;

					if (stream_children && source_block->count > 0)
					{
						unsigned long virtual_address = virtual_base_address - (unsigned long)stream_base_address + (unsigned long)stream;

						stream = cache_file_builder_stream_tag_block(tag_index, source_block, flags, stream, stream, &virtual_address);
						dest_block->address = virtual_address;
						dest_block->count = source_block->count;
					}
					else
					{
						dest_block->address = NULL;
						dest_block->count = source_block->count;
					}

					copy_size += sizeof(s_cache_file_tag_block);
				}
				break;

			case _field_tag_reference:
				{
					tag_reference const *source_reference = (tag_reference const *)source;
					s_cache_file_tag_reference *dest_reference = (s_cache_file_tag_reference *)destination;

					match_assert(THIS_FILE, 4001, source_reference->index==NONE || ( DATUM_INDEX_TO_ABSOLUTE_INDEX(source_reference->index)>=0 && DATUM_INDEX_TO_ABSOLUTE_INDEX(source_reference->index)<MAXIMUM_SIMULTANEOUS_TAG_INSTANCES));

					dest_reference->group_tag = source_reference->group_tag;
					dest_reference->index = source_reference->index;
					copy_size += sizeof(s_cache_file_tag_reference);
				}
				break;

			case _field_vertex_buffer:
				{
					rasterizer_vertex_buffer *dest_vertex_buffer = (rasterizer_vertex_buffer *)destination;

					*dest_vertex_buffer = *(rasterizer_vertex_buffer const *)state.address;
					dest_vertex_buffer->count = 0;
					dest_vertex_buffer->hardware_format = NULL;
					dest_vertex_buffer->base_address = NULL;
					csmemset(&dest_vertex_buffer->local_d3d_vertex_buffer, 0, sizeof(dest_vertex_buffer->local_d3d_vertex_buffer));
					copy_size += sizeof(rasterizer_vertex_buffer);
				}
				break;

			default:
				{
					long cached_file_size = block->definition->current_field_set->cache_file_element_size - state.field_cache_file_offset;
					long actual_field_size = tag_field_size(state.field);
					long field_copy_size = MIN(cached_file_size, actual_field_size);

					if (state.field->type == _field_pad && state.field->id == 'algn')
					{
						match_assert(THIS_FILE, 4036, cached_file_size<=actual_field_size);
					}
					else
					{
						match_assert(THIS_FILE, 4040, field_copy_size==actual_field_size);
					}

					copy_size += field_copy_size;
					csmemcpy(destination, source, field_copy_size);
				}
				break;
			}
		}

		match_assert(THIS_FILE, 4054, copy_size==block->definition->current_field_set->cache_file_element_size);
	}

	if (fixed_address)
	{
		if (can_share_definition(group_tag, block->definition))
		{
			long block_size = stream - stream_start;
			unsigned long block_virtual_address = 0;

			if (find_shared_block(stream_start, block_size, virtual_base_address, &block_virtual_address))
			{
				shared_tag_blocks[original_tag_block_definition] += block_size;
				match_assert(THIS_FILE, 4069, block_virtual_address < virtual_base_address);
				*in_out_virtual_base_address = block_virtual_address;

				return original_stream;
			}
		}

		if (attribute_memory)
		{
			tag_memory_block *block_memory = find_tag_memory_block(tag_index, original_tag_block_definition);

			attribute_tag_memory(tag_index, _tag_memory_tag_field, elements_size);
			attribute_block_memory(block_memory, block->count, elements_size);
			attribute_tag_memory(tag_index, _tag_memory_padding, padding_size);
			attribute_tag_memory(tag_index, _tag_memory_infidel, useless_padding_size);
			attribute_tag_memory(tag_index, _tag_memory_tag_splat, 0);
			attribute_tag_memory(tag_index, _tag_memory_string, string_size);
			attribute_block_padding(block_memory, padding_size);

			tag_block_memory[original_tag_block_definition].count += block->count;
			tag_block_memory[original_tag_block_definition].size += elements_size;
		}

		return stream;
	}

	return stream;
}

static tag_memory_group *find_tag_memory_group(unsigned long group_tag)
{
	for (long group_index = 0; group_index < tag_memory_groups.count; group_index++)
	{
		tag_memory_group *group = tag_memory_groups.get_element(group_index);

		if (group->group_tag == group_tag)
		{
			return group;
		}
	}

	tag_memory_group *group = tag_memory_groups.get_new_element();
	group->group_tag = group_tag;

	return group;
}

static tag_memory_block *find_tag_memory_block(long tag_index, tag_block_definition const *block_definition)
{
	tag_memory_group *group = find_tag_memory_group(tag_get_group_tag(tag_index));

	match_assert(THIS_FILE, 4175, block_definition);

	for (long block_index = 0; block_index < group->blocks.count; block_index++)
	{
		tag_memory_block *block = group->blocks.get_element(block_index);

		if (block->block_definition == block_definition)
		{
			return block;
		}
	}

	tag_memory_block *block = group->blocks.get_new_element();
	block->block_definition = block_definition;

	return block;
}

static tag_memory_block *find_tag_memory_data(long tag_index, tag_data_definition const *data_definition)
{
	tag_memory_group *group = find_tag_memory_group(tag_get_group_tag(tag_index));

	match_assert(THIS_FILE, 4206, data_definition);

	for (long block_index = 0; block_index < group->blocks.count; block_index++)
	{
		tag_memory_block *block = group->blocks.get_element(block_index);

		if (block->data_definition == data_definition)
		{
			return block;
		}
	}

	tag_memory_block *block = group->blocks.get_new_element();
	block->data_definition = data_definition;

	return block;
}

static void attribute_tag_memory(long tag_index, long memory_type, long memory_size)
{
	tag_memory_instance *instance = &tag_memory_instances.get_elements()[DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)];

	match_assert(THIS_FILE, 4263, DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)>=0 && DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)<MAXIMUM_SIMULTANEOUS_TAG_INSTANCES);
	match_assert(THIS_FILE, 4267, memory_type>=0 && memory_type<k_tag_memory_count);
	match_assert(THIS_FILE, 4268, memory_size>=0 || memory_type==_tag_memory_tag_field || memory_type==_tag_memory_total);
	match_assert(THIS_FILE, 4269, instance->memory_usage[memory_type]>=0);

	instance->memory_usage[memory_type] += memory_size;
	match_assert(THIS_FILE, 4274, instance->memory_usage[memory_type]>=0);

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
	match_assert(THIS_FILE, 4296, block_memory);

	block_memory->tag_block_count++;
	block_memory->tag_block_element_count += element_count;
	block_memory->tag_block_field_size += field_size;
}

static void attribute_block_padding(tag_memory_block *block_memory, long padding_size)
{
	match_assert(THIS_FILE, 4309, block_memory);
	match_assert(THIS_FILE, 4310, block_memory->tag_block_count>0);
	match_assert(THIS_FILE, 4311, block_memory->tag_block_field_size>=padding_size);

	block_memory->tag_block_padding_size += padding_size;
	block_memory->tag_block_field_size -= padding_size;
}

static void attribute_data_memory(tag_memory_block *block_memory, long data_size)
{
	match_assert(THIS_FILE, 4323, block_memory);

	block_memory->tag_data_count++;
	block_memory->tag_data_size += data_size;
}

/* one table for each group: its blocks and data */
void dump_group_memory(void)
{
	s_file_reference file;
	unsigned long error_code;

	create_report_file_reference(&file, "group_memory.txt");

	if (file_create(&file) && file_open(&file, FLAG(_permission_write_bit), &error_code))
	{
		for (tag_group *group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
		{
			tag_memory_group *group_memory = find_tag_memory_group(group->group_tag);

			if (group_memory && group_memory->blocks.count > 0)
			{
				long total_count = 0;
				long total_element_count = 0;
				long total_size = 0;
				long total_padding_size = 0;

				file_printf(&file, "%-100s % 9s % 9s % 9s % 9s\r\n", group->name, "count", "elements", "size", "padding");

				for (long block_index = 0; block_index < group_memory->blocks.count; block_index++)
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

					file_printf(&file, "% 100s % 9d % 9d % 9d % 9d\r\n", name, count, element_count, size, padding_size);

					total_count += count;
					total_element_count += element_count;
					total_size += size;
					total_padding_size += padding_size;
				}

				file_printf(&file, "% 100s % 9d % 9d % 9d % 9d\r\n", "totals:", total_count, total_element_count, total_size, total_padding_size);
				file_printf(&file, "\r\n");
			}
		}

		file_close(&file);
	}
}

/* The shared cache file that a scenario of this type becomes itself. */
/* of the shared cache file that is built, if it is one */
static e_shared_resource_database_type get_own_shared_resource_database_type(void)
{
	e_shared_resource_database_type shared_type = _shared_resource_database_type_none;

	switch (sharing_globals.scenario_type)
	{
	case _scenario_type_main_menu:
		shared_type = _shared_resource_database_type_ui;
		break;
	case _scenario_type_multiplayer_shared:
		shared_type = _shared_resource_database_type_multiplayer;
		break;
	case _scenario_type_single_player_shared:
		shared_type = _shared_resource_database_type_single_player;
		break;
	}

	return shared_type;
}

static void build_cache_file_log_open(void)
{
	unsigned long error_code;

	create_report_file_reference(&log_file, "cache_file_build_results.txt");

	if (file_exists(&log_file))
	{
		file_delete(&log_file);
	}

	file_create(&log_file);

	if (file_open(&log_file, FLAG(_permission_write_bit), &error_code))
	{
		log_file_open = true;
	}
}

static bool __cdecl tag_group_sort_proc(void const *a, void const *b, void const *context)
{
	return ((s_cache_file_tag_group const *)a)->group_tag > ((s_cache_file_tag_group const *)b)->group_tag;
}

static bool shared_resource_database_read(e_shared_resource_database_type database_type, s_cache_file_header *header)
{
	char const *header_path = shared_resource_header_paths[database_type];
	char const *database_path = shared_resource_database_paths[database_type];
	s_file_reference file;
	unsigned long error_code;
	bool success;

	csmemset(header, 0, sizeof(*header));
	file_reference_create_from_path(&file, header_path, false);
	success = file_open(&file, FLAG(_permission_read_bit), &error_code);

	if (success)
	{
		success = file_read(&file, sizeof(*header), true, header);

		if (success)
		{
			success = header->version == k_cache_file_version
				&& header->header_signature == 'head'
				&& header->footer_signature == 'foot';
		}
	}

	file_close(&file);

	if (success)
	{
		file_reference_create_from_path(&file, database_path, false);

		if (file_exists(&file))
		{
			success = sharing_globals.databases[database_type].load(database_path);
		}
		else
		{
			success = false;
		}
	}

	return success;
}

static bool shared_resource_database_write(e_shared_resource_database_type database_type, s_cache_file_header const *header)
{
	char const *database_path = shared_resource_database_paths[database_type];
	char const *header_path = shared_resource_header_paths[database_type];
	s_file_reference file;
	unsigned long ignored_error_code;
	bool success = sharing_globals.databases[database_type].save(database_path);

	if (success)
	{
		file_reference_create_from_path(&file, header_path, false);
		success = file_create(&file);

		if (success)
		{
			success = file_open(&file, FLAG(_permission_write_bit), &ignored_error_code);

			if (success)
			{
				success = file_write(&file, sizeof(*header), header);
			}

			file_close(&file);
		}
	}

	if (!success)
	{
		error(_error_log, "failed to create the shared files");
		file_reference_create_from_path(&file, database_path, false);
		file_delete(&file);
		file_reference_create_from_path(&file, header_path, false);
		file_delete(&file);
	}

	return success;
}

/* May a scenario of the present type use the resources of a shared cache file? */
static bool scenario_uses_shared_resource_database(e_shared_resource_database_type database_type)
{
	scenario *scenario = global_scenario_get();
	bool result = false;

	switch (sharing_globals.scenario_type)
	{
	case _scenario_type_solo:
		if (TEST_FLAG(scenario->flags, 4))
		{
			result = database_type == _shared_resource_database_type_ui
				|| database_type == _shared_resource_database_type_multiplayer;
		}
		else
		{
			result = database_type == _shared_resource_database_type_ui
				|| database_type == _shared_resource_database_type_multiplayer
				|| database_type == _shared_resource_database_type_single_player;
		}
		break;
	case _scenario_type_multiplayer_shared:
		result = database_type == _shared_resource_database_type_ui;
		break;
	case _scenario_type_multiplayer:
	case _scenario_type_single_player_shared:
		result = database_type == _shared_resource_database_type_ui
			|| database_type == _shared_resource_database_type_multiplayer;
		break;
	case _scenario_type_main_menu:
		result = false;
		break;
	default:
		match_unreachable(THIS_FILE, 1784);
		break;
	}

	return result;
}

static bool build_cache_file_begin_sharing(s_cache_file_header *header)
{
	s_cache_file_header shared_header[k_shared_resource_database_type_count];

	scenario *scenario = global_scenario_get();

	sharing_globals.scenario_type = scenario->type;

	for (e_shared_resource_database_type database_type = _shared_resource_database_type_ui; database_type < k_shared_resource_database_type_count; database_type++)
	{
		sharing_globals.databases[database_type].create("shared resource database", 32000, THIS_FILE, 1836, g_normal_allocation);

		if (scenario_uses_shared_resource_database(database_type))
		{
			sharing_globals.database_valid[database_type] = shared_resource_database_read(database_type, &shared_header[database_type]);
		}
		else
		{
			sharing_globals.database_valid[database_type] = false;
		}

		match_assert(THIS_FILE, 1847, !header->uses_shared_map[database_type]);
		csmemset(&header->shared_creation_dates[database_type], 0, sizeof(header->shared_creation_dates[database_type]));

		if (sharing_globals.database_valid[database_type])
		{
			header->uses_shared_map[database_type] = true;
			csmemcpy(&header->shared_creation_dates[database_type], &shared_header[database_type].creation_date, sizeof(header->shared_creation_dates[database_type]));
		}
	}

	sharing_globals.duplicate_database.create("duplicate resource database", 32000, THIS_FILE, 1857, g_normal_allocation);
	shared_block_database.create("shared tag blocks", 192000, THIS_FILE, 1858, g_normal_allocation);

	return true;
}

static bool build_cache_file_end_sharing(s_cache_file_header const *header)
{
	for (e_shared_resource_database_type database_type = _shared_resource_database_type_ui; database_type < k_shared_resource_database_type_count; database_type++)
	{
		if (get_own_shared_resource_database_type() == database_type)
		{
			shared_resource_database_write(database_type, header);
		}

		sharing_globals.databases[database_type].dispose(THIS_FILE, 3601);
	}

	sharing_globals.duplicate_database.dispose(THIS_FILE, 3603);
	shared_block_database.dispose(THIS_FILE, 3604);

	return true;
}

static bool build_cache_file_process_all_structure_bsps(void)
{
	scenario *scenario = global_scenario_get();
	bool success = true;

	for (short structure_bsp_index = 0; success && structure_bsp_index < scenario->structure_bsp_references.count; structure_bsp_index++)
	{
		success = scenario_prepare_structure_bsp(structure_bsp_index);

		if (success)
		{
			if ((scenario->type == _scenario_type_solo || TEST_FLAG(scenario->flags, _scenario_dont_strip_pathfinding_bit))
				&& pathfinding_data_valid(global_scenario_index, structure_bsp_index))
			{
				scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference);
				structure_bsp *bsp = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, reference->structure_bsp.index);

				if (!tag_block_resize(&bsp->pathfinding_data, 1)
					|| !duplicate_recursive_tag_block(&scenario->ai_pathfinding_data, structure_bsp_index, &bsp->pathfinding_data, 0))
				{
					error(_error_silent, "### unable to transfer pathfinding data to structure %i ###", structure_bsp_index);
				}

				tag_block_resize(&bsp->debug_info, 0);
			}

			c_decorator_placement_definition::build_for_structure_bsp();
		}
	}

	if (success)
	{
		tag_block_delete_all_elements(&scenario->ai_pathfinding_data);
	}

	return success;
}

static bool build_cache_file_add_string_ids(s_cache_file_header *header, char *scratch)
{
	bool success;

	{
		char **string_pointers;
		long pointer_count;

		string_id_get_pointers(&string_pointers, &pointer_count);

		for (long string_index = 0; string_index < pointer_count; string_index++)
		{
			csstrnzcpy(scratch + string_index * 128, string_pointers[string_index], 128);
		}

		build_cache_file_add_resource(scratch, pointer_count * 128, &header->string_id_buffers_offset);
		header->string_id_count = pointer_count;
	}

	{
		long string_id_index_buffer[24576];
		char string_id_storage[k_maximum_string_id_storage];
		long storage_count = 0;
		char **string_pointers;
		long string_count;

		string_id_get_pointers(&string_pointers, &string_count);

		for (long string_index = 0; string_index < string_count; string_index++)
		{
			char const *string = string_pointers[string_index];
			char *destination = &string_id_storage[storage_count];
			long length = strlen_debug(string);
			long size = MIN(length + 1, k_maximum_string_id_storage - storage_count);

			string_id_index_buffer[string_index] = storage_count;
			storage_count += length + 1;
			match_assert(THIS_FILE, 2906, storage_count < k_maximum_string_id_storage);
			csstrnzcpy(destination, string, size);
		}

		header->string_id_data_count = storage_count;
		build_cache_file_add_resource(string_id_index_buffer, string_count * sizeof(long), &header->string_id_index_offset);
		success = build_cache_file_add_resource(string_id_storage, storage_count, &header->string_id_data_offset);
	}

	return success;
}

static bool build_cache_file_add_debug_tag_names(s_cache_file_header *header, char *scratch)
{
	c_static_array<long, MAXIMUM_SIMULTANEOUS_TAG_INSTANCES> name_offsets;
	tag_iterator iterator;

	name_offsets.set_all(NONE);

	long storage_count = 0;

	tag_iterator_new(&iterator, NONE);

	for (long tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		char const *name = tag_get_name(tag_index);
		long length = strlen_debug(name);
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);

		header->debug_tag_name_count = MAX(absolute_index + 1, header->debug_tag_name_count);
		name_offsets[absolute_index] = storage_count;
		csstrnzcpy(scratch + storage_count, name, MIN(length + 1, 256));
		storage_count += length + 1;
	}

	bool success = build_cache_file_add_resource(scratch, storage_count, &header->debug_tag_name_data_offset);

	header->debug_tag_name_data_size = storage_count;

	if (success)
	{
		success = build_cache_file_add_resource(&name_offsets, header->debug_tag_name_count * sizeof(long), &header->debug_tag_name_index_offset);
	}

	return success;
}

static void stream_tag(long tag_index, bool for_cache_file, byte *stream, unsigned long *in_out_virtual_base_address, long *out_size)
{
	*out_size = cache_file_builder_stream_tag_block(tag_index, tag_get_root_block(tag_index), for_cache_file ? 1 : 0, stream, stream, in_out_virtual_base_address) - stream;
}

static unsigned long build_cache_file_stream_structure_bsp(s_cache_file_structure_bsp_header *header, scenario_structure_bsp_reference const *reference, bool for_cache_file, unsigned long virtual_base_address)
{
	match_assert(THIS_FILE, 2801, reference->structure_bsp.index!=NONE);

	byte *stream = align_stream((byte *)(header + 1), 2);

	csmemset(header, 0, sizeof(*header));
	header->signature = STRUCTURE_BSP_TAG;
	shared_block_database.reset();

	unsigned long address = virtual_base_address + (stream - (byte *)header);
	long size;

	stream_tag(reference->structure_bsp.index, for_cache_file, stream, &address, &size);
	stream = align_stream(stream + size, 2);
	header->structure_bsp_address = address;

	if (reference->structure_lightmap.index != NONE)
	{
		unsigned long lightmap_address = virtual_base_address + (stream - (byte *)header);

		stream_tag(reference->structure_lightmap.index, for_cache_file, stream, &lightmap_address, &size);
		stream = align_stream(stream + size, 2);
		header->structure_lightmap_address = lightmap_address;
	}

	shared_block_database.reset();

	unsigned long total_size = ALIGN_UP(stream - (byte *)header, 12);

	shared_block_size = 0;
	header->size = total_size;

	return total_size;
}

static bool build_cache_file_add_structure_bsps(void *scratch, long tags_header_size, long *out_maximum_structure_bsp_size)
{
	scenario *scenario = global_scenario_get();
	bool success = true;

	*out_maximum_structure_bsp_size = 0;

	for (short reference_index = 0; reference_index < scenario->structure_bsp_references.count; reference_index++)
	{
		scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, reference_index, scenario_structure_bsp_reference);
		unsigned long virtual_base_address = k_tag_cache_base_address + tags_header_size;
		long size = build_cache_file_stream_structure_bsp((s_cache_file_structure_bsp_header *)scratch, reference, true, virtual_base_address);
		long offset;

		if (build_cache_file_add_resource(scratch, size, &offset))
		{
			reference->size = size;
			reference->offset = offset;
			reference->address = (void *)virtual_base_address;

			if (size > *out_maximum_structure_bsp_size)
			{
				*out_maximum_structure_bsp_size = size;
			}

			build_cache_file_printf("structure bsp '%s' is %3.2fM\n", tag_get_name(reference->structure_bsp.index), BYTES_TO_MEGABYTES(size));
		}
		else
		{
			build_cache_file_printf("failed to write the structure-bsp '%s' to the cache file\n", tag_get_name(reference->structure_bsp.index));
			success = false;
		}
	}

	return success;
}

/* Without a scratch buffer only the size of the headers is computed. The structure bsps lie between the headers and the tags. */
bool build_cache_file_add_tags(s_cache_file_header *header, byte *scratch, long *in_out_tags_header_size, long maximum_structure_bsp_size)
{
	long tag_group_count = 0;
	bool success = true;
	cache_file_tags_header *tags_header = (cache_file_tags_header *)scratch;
	s_cache_file_tag_group *tag_groups = (s_cache_file_tag_group *)align_stream(scratch + sizeof(cache_file_tags_header), 2);
	cache_file_tag_instance *tag_instances;
	tag_iterator iterator;
	long tag_index;
	byte *stream;

	for (tag_group *group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
	{
		if (scratch)
		{
			s_cache_file_tag_group *cache_file_group = &tag_groups[tag_group_count];

			cache_file_group->group_tag = group->group_tag;
			cache_file_group->parent_group_tags[0] = group->parent_tag;
			cache_file_group->parent_group_tags[1] = group->parent_tag != NONE ? tag_group_get(group->parent_tag)->parent_tag : NONE;
		}

		tag_group_count++;
	}

	if (scratch)
	{
		qsort_elements(tag_groups, tag_group_count, sizeof(s_cache_file_tag_group), tag_group_sort_proc, NULL);
	}

	tag_instances = (cache_file_tag_instance *)align_stream((byte *)&tag_groups[tag_group_count], 2);

	long tag_count = 0;

	tag_iterator_new(&iterator, NONE);

	for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		while (DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index) > tag_count)
		{
			if (scratch)
			{
				csmemset(&tag_instances[tag_count], 0, sizeof(cache_file_tag_instance));
				tag_instances[tag_count].group_tag = NONE;
				tag_instances[tag_count].tag_index = NONE;
			}

			tag_count++;
		}

		match_assert(THIS_FILE, 1950, DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)==tag_count);

		if (scratch)
		{
			csmemset(&tag_instances[tag_count], 0, sizeof(cache_file_tag_instance));
		}

		tag_count++;
	}

	stream = align_stream((byte *)&tag_instances[tag_count], 2);
	tag_iterator_new(&iterator, NONE);

	for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		long index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);
		long name_length = strlen_debug(tag_get_name(tag_index));

		match_assert(THIS_FILE, 1972, index<tag_count);

		if (scratch)
		{
			cache_file_tag_instance *instance = &tag_instances[index];

			instance->group_tag = tag_get_group_tag(tag_index);
			instance->tag_index = tag_index;
		}
		else
		{
			match_assert(THIS_FILE, 1985, DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)>=0 && DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)<MAXIMUM_SIMULTANEOUS_TAG_INSTANCES);
		}

		/* room for the names is left, but they are not written here */
		stream += name_length + 1;
	}

	stream = align_stream(stream, 2);
	*in_out_tags_header_size = ALIGN_UP(stream - scratch, 12);
	stream = scratch + *in_out_tags_header_size;

	if (scratch)
	{
		csmemset(tags_header, 0, sizeof(*tags_header));
		tags_header->tag_groups = (s_cache_file_tag_group *)((byte *)tag_groups - scratch + k_tag_cache_base_address);
		tags_header->tag_group_count = tag_group_count;
		tags_header->tag_instances = (cache_file_tag_instance *)((byte *)tag_instances - scratch + k_tag_cache_base_address);
		tags_header->tag_count = tag_count;
		tags_header->tags_checksum = tag_groups_checksum();
		tags_header->signature = 'tags';
		tags_header->scenario_tag_index = global_scenario_index;
		tags_header->game_globals_tag_index = tag_loaded(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals");
		match_assert(THIS_FILE, 2014, tags_header->game_globals_tag_index!=NONE);

		build_cache_file_printf("tag headers and names are %3.2fM\n", BYTES_TO_MEGABYTES(*in_out_tags_header_size));
		build_cache_file_printf("streaming tags");
		tag_iterator_new(&iterator, NONE);
		tags_stream = stream;

		long streamed_tag_count = 0;

		for (long instance_index = 0; instance_index < tag_count; instance_index++)
		{
			cache_file_tag_instance *instance = &tag_instances[instance_index];

			if (instance->tag_index != NONE)
			{
				if (instance->group_tag == STRUCTURE_BSP_TAG || instance->group_tag == STRUCTURE_LIGHTMAP_TAG)
				{
					instance->base_address = NULL;
					instance->size = 0;
				}
				else
				{
					streamed_tag_count++;
					match_assert(THIS_FILE, 2054, instance->base_address==NULL);

					long stream_offset = stream - scratch;
					unsigned long virtual_address;

					if (streamed_tag_count % 100 == 0)
					{
						build_cache_file_printf(".");
					}

					virtual_address = k_tag_cache_base_address + maximum_structure_bsp_size + stream_offset;

					if (instance->group_tag == PHYSICS_MODEL_DEFINITION_TAG)
					{
						physics_model_breakdown_hack(instance->tag_index);
					}

					long instance_tag_index = instance->tag_index;

					stream = align_stream(cache_file_builder_stream_tag_block(instance_tag_index, tag_get_root_block(instance_tag_index), 1, stream, stream, &virtual_address), 2);
					instance->base_address = (void *)virtual_address;
					instance->size = stream - stream_offset - scratch;

					if (instance->group_tag == PHYSICS_MODEL_DEFINITION_TAG)
					{
						physics_model_fixup(instance->tag_index, false);
					}
				}
			}
		}

		long size = ALIGN_UP(stream - scratch, 12);

		build_cache_file_printf("done\n");
		build_cache_file_printf("writing tags...");

		{
			long offset;

			if (build_cache_file_add_resource(scratch, size, &offset))
			{
				build_cache_file_printf("done (%d tags for %3.2fM)\n", tag_count, BYTES_TO_MEGABYTES(size));
				header->tags_offset = offset;
				header->tags_header_size = *in_out_tags_header_size;
				header->tag_data_size = size - *in_out_tags_header_size;
				header->total_tags_size = size + maximum_structure_bsp_size;
			}
			else
			{
				build_cache_file_printf("FAILED!\n");
				success = false;
			}
		}

		build_cache_file_printf("total tag size is %3.2fM\n", BYTES_TO_MEGABYTES(maximum_structure_bsp_size + size));
	}

	return success;
}

static bool build_cache_file_write_header_and_compress(s_cache_file_header *header)
{
	bool success = true;
	long maximum_size;

	header->size = build_cache_file_size();
	header->checksum = build_cache_file_checksum();
	maximum_size = cache_file_get_maximum_size((e_scenario_type)header->scenario_type);

	if (header->size > maximum_size)
	{
		build_cache_file_printf("cache file %.2fM too large (should be %.2fM but was %.2fM)\n",
			BYTES_TO_MEGABYTES((header->size - maximum_size)),
			BYTES_TO_MEGABYTES(maximum_size),
			BYTES_TO_MEGABYTES(header->size));
		success = false;
	}
	else
	{
		build_cache_file_printf("compressing %.2fM...", BYTES_TO_MEGABYTES(header->size));
		header->compressed[0] = true;

		if (build_cache_file_end(header))
		{
			build_cache_file_printf("done\n");
		}
		else
		{
			build_cache_file_printf("FAILED!\n");
			success = false;
		}
	}

	return success;
}

/* where the memory of a resource is counted */
static long add_resource_result_get_memory_type(long result, long memory_type)
{
	switch (result)
	{
	case _add_shared_resource_failed:
	case _add_shared_resource_added:
		break;
	case _add_shared_resource_duplicate:
		memory_type = _tag_memory_duplicate;
		break;
	case _add_shared_resource_shared:
		memory_type = _tag_memory_shared;
		break;
	default:
		match_unreachable(THIS_FILE, 4250);
		break;
	}

	return memory_type;
}

/* Writes a resource, unless a shared cache file or this one has it already. */
static e_add_resource_result build_cache_file_add_shared_resource(void *context, void const *data, long data_size, long *out_offset)
{
	long result_offset = NONE;
	long found_database_type = NONE;
	bool success = true;
	e_shared_resource_database_type own_type = get_own_shared_resource_database_type();
	long result;

	for (e_shared_resource_database_type database_type = _shared_resource_database_type_ui; database_type < k_shared_resource_database_type_count; database_type++)
	{
		if ((own_type == database_type || sharing_globals.database_valid[database_type]) && result_offset == NONE)
		{
			sharing_globals.databases[database_type].find(data, data_size, &result_offset);

			if (result_offset != NONE)
			{
				found_database_type = database_type;
				break;
			}
		}
	}

	if (result_offset == NONE && own_type == _shared_resource_database_type_none)
	{
		sharing_globals.duplicate_database.find(data, data_size, &result_offset);
	}

	if (result_offset != NONE)
	{
		if (found_database_type != NONE && found_database_type != own_type)
		{
			result = _add_shared_resource_shared;
		}
		else
		{
			result = _add_shared_resource_duplicate;
		}
	}
	else
	{
		result = _add_shared_resource_added;
		success = build_cache_file_add_resource(data, data_size, &result_offset);

		if (success)
		{
			c_resource_database<long> *database = own_type != _shared_resource_database_type_none
				? &sharing_globals.databases[own_type]
				: &sharing_globals.duplicate_database;

			if (own_type != _shared_resource_database_type_none)
			{
				result_offset = cache_file_offset_set_shared_type(result_offset, own_type);
			}

			long offset_from_find_or_add = NONE;

			if (database->add(data, data_size, &result_offset, &offset_from_find_or_add))
			{
				long verify_offset;
				bool found = database->find(data, data_size, &verify_offset);

				match_assert(THIS_FILE, 4801, offset_from_find_or_add == result_offset);
				match_assert(THIS_FILE, 4803, found);
				match_assert(THIS_FILE, 4804, verify_offset == result_offset);
			}
			else if (report_resource_database_size)
			{
				error(_error_silent, "resource database size exceeded");
				report_resource_database_size = false;
			}
		}
	}

	/* what lies in the file itself is not marked as shared */
	if (get_own_shared_resource_database_type() != _shared_resource_database_type_none
		&& get_own_shared_resource_database_type() == cache_file_offset_get_shared_type(result_offset))
	{
		result_offset = cache_file_offset_set_shared_type(result_offset, _shared_resource_database_type_none);
	}

	if (success)
	{
		*out_offset = result_offset;
	}

	return (e_add_resource_result)result;
}

class c_animation_graph_cache_writer : public c_tag_file_cache_writer
{
public:
	virtual long round_up_read_size(long size)
	{
		return 0;
	}

	virtual void *get_scratch_space(long size, long *actual_size)
	{
		return NULL;
	}

	virtual bool write(long cache_file_type, void const *data, long size, long *offset)
	{
		if (build_cache_file_add_shared_resource(NULL, data, size, offset))
		{
			return true;
		}

		build_cache_file_printf("failed to add animation graph to cache file.\n");

		return false;
	}
};

/* Writes what the geometry cache loads for a section; out_block_size is 0 when it has nothing. */
static bool build_cache_file_add_geometry_block(void *scratch, long owner_tag_index, void *owner_structure, long owner_structure_size, tag_block_definition const *owner_block_definition, tag_block *tag_section, geometry_block_info *geometry_block, long *out_block_size)
{
	bool success = false;
	long result = _add_shared_resource_failed;
	long block_size = 0;

	match_assert(THIS_FILE, 2582, owner_tag_index!=NONE);
	match_assert(THIS_FILE, 2583, owner_structure);
	match_assert(THIS_FILE, 2584, owner_structure_size>=sizeof(struct tag_block));
	match_assert(THIS_FILE, 2585, tag_section);
	match_assert(THIS_FILE, 2586, geometry_block);
	match_assert(THIS_FILE, 2587, out_block_size);

	if (geometry_block_info_valid(geometry_block))
	{
		long block_offset;

		match_assert(THIS_FILE, 2592, geometry_block->geometry_block_offset==NONE);
		block_size = geometry_section_stream_to_block(owner_tag_index, tag_section, geometry_block, (byte *)scratch);

		if (block_size > k_maximum_safe_geometry_block_size)
		{
			error(_error_category_geometry, _error_silent, "### WARNING [%s.%s] has a geometry block that is %.2fk; this will likely stab in game: (%s)",
				tag_get_name(owner_tag_index),
				tag_group_get(tag_get_group_tag(owner_tag_index))->name,
				block_size / 1024.0f,
				tag_section->definition->block_name);
		}

		result = build_cache_file_add_shared_resource(NULL, scratch, block_size, &block_offset);

		if (result != _add_shared_resource_failed)
		{
			geometry_block->geometry_block_offset = block_offset;
			geometry_block->geometry_block_size = block_size;
			geometry_block->flags.set(_geometry_block_cached_bit, true);
			geometry_block_link(owner_tag_index, owner_structure, owner_structure_size, owner_block_definition, tag_section, geometry_block);
			success = true;
		}
	}
	else
	{
		success = true;
	}

	*out_block_size = block_size;

	if (success)
	{
		long memory_type = add_resource_result_get_memory_type(result, _tag_memory_geometry);

		attribute_tag_memory(owner_tag_index, memory_type, block_size);
	}

	return success;
}

bool build_cache_file_add_geometry_blocks(void *scratch)
{
	scenario *scenario = global_scenario_get();
	bool success = true;
	long geometry_block_count = 0;
	long geometry_block_size = 0;
	tag_iterator iterator;
	long tag_index;

	build_cache_file_printf("adding geometry...");
	tag_iterator_new(&iterator, RENDER_MODEL_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		render_model_definition *definition = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, tag_index);

		for (long section_index = 0; section_index < definition->sections.count; section_index++)
		{
			render_model_section *section = TAG_BLOCK_GET_ELEMENT(&definition->sections, section_index, render_model_section);

			long block_size;

			section->pad02 = 0;

			if (!build_cache_file_add_geometry_block(scratch, tag_index, section, sizeof(*section), definition->sections.definition, &section->section_data, &section->block_info, &block_size))
			{
				build_cache_file_printf("failed to add model geometry to cache file.\n");
				success = false;
				break;
			}

			if (block_size > 0)
			{
				geometry_block_count++;
				geometry_block_size += block_size;
			}
		}

		if (definition->prt_info.count > 0)
		{
			struct prt_info *prt = TAG_BLOCK_GET_ELEMENT(&definition->prt_info, 0, struct prt_info);
			long block_size;

			if (!build_cache_file_add_geometry_block(scratch, tag_index, prt, sizeof(*prt), definition->prt_info.definition, &prt->vertex_buffers, &prt->block_info, &block_size))
			{
				build_cache_file_printf("failed to add prt info to cache file.\n");
				success = false;
				break;
			}

			if (block_size > 0)
			{
				geometry_block_count++;
				geometry_block_size += block_size;
			}
		}
	}

	for (long structure_bsp_index = 0; success && structure_bsp_index < scenario->structure_bsp_references.count; structure_bsp_index++)
	{
		scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference);

		{
			structure_bsp *structure_bsp = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, reference->structure_bsp.index);

			for (long cluster_index = 0; success && cluster_index < structure_bsp->clusters.count; cluster_index++)
			{
				structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, structure_cluster);
				long block_size;

				if (!build_cache_file_add_geometry_block(scratch, reference->structure_bsp.index, cluster, sizeof(*cluster), structure_bsp->clusters.definition, &cluster->cluster_data, &cluster->block_info, &block_size))
				{
					build_cache_file_printf("failed to add structure geometry to cache file.\n");
					success = false;
					break;
				}

				if (block_size > 0)
				{
					geometry_block_count++;
					geometry_block_size += block_size;
				}
			}

		}

		{
			structure_bsp *structure_bsp = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, reference->structure_bsp.index);

			for (long definition_index = 0; definition_index < structure_bsp->instanced_geometry_definitions.count; definition_index++)
			{
				structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_definitions, definition_index, structure_instanced_geometry_definition);
				long block_size;

				if (!build_cache_file_add_geometry_block(scratch, reference->structure_bsp.index, definition, offsetof(structure_instanced_geometry_definition, geometry_checksum), structure_bsp->instanced_geometry_definitions.definition, &definition->render_data, &definition->block_info, &block_size))
				{
					build_cache_file_printf("failed to add instanced geometry %d to cache file.\n", definition_index);
					success = false;
					break;
				}

				if (block_size > 0)
				{
					geometry_block_count++;
					geometry_block_size += block_size;
				}
			}

		}

		if (reference->structure_lightmap.index != NONE)
		{
			structure_lightmap *lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, reference->structure_lightmap.index);

			for (long group_index = 0; success && group_index < lightmap->groups.count; group_index++)
			{
				structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, group_index, structure_lightmap_group);

				for (long bucket_index = 0; bucket_index < group->geometry_buckets.count; bucket_index++)
				{
					lightmap_vertex_buffer_bucket *bucket = TAG_BLOCK_GET_ELEMENT(&group->geometry_buckets, bucket_index, lightmap_vertex_buffer_bucket);
					long block_size;

					if (!build_cache_file_add_geometry_block(scratch, reference->structure_lightmap.index, bucket, sizeof(*bucket), group->geometry_buckets.definition, &bucket->bucket_data, &bucket->block_info, &block_size))
					{
						build_cache_file_printf("failed to add lightmap geometry bucket to cache file.\n");
						success = false;
						break;
					}

					if (block_size > 0)
					{
						geometry_block_count++;
						geometry_block_size += block_size;
					}
				}
			}
		}

		{
			structure_bsp *structure_bsp = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, reference->structure_bsp.index);
			c_decorator_placement_definition *placement = TAG_BLOCK_GET_ELEMENT(&structure_bsp->decorator_placement, 0, c_decorator_placement_definition);

			for (long cache_block_index = 0; cache_block_index < placement->get_cache_block_count(); cache_block_index++)
			{
				c_decorator_cache_block *cache_block = &placement->get_decorator_cache_block(cache_block_index);
				long block_size;

				if (!build_cache_file_add_geometry_block(scratch, reference->structure_bsp.index, cache_block, sizeof(*cache_block), placement->get_cache_block_definition(), &cache_block->get_cache_data_block(), &cache_block->get_geometry_block_info(), &block_size))
				{
					build_cache_file_printf("failed to add decorator cache block to cache file for bsp %d\n", structure_bsp_index);
					success = false;
					break;
				}

				if (block_size > 0)
				{
					geometry_block_count++;
					geometry_block_size += block_size;
				}
			}

		}

		{
			structure_bsp *structure_bsp = (struct structure_bsp *)tag_get(STRUCTURE_BSP_TAG, reference->structure_bsp.index);

			if (structure_bsp->water_definitions.count > 0)
			{
				s_water_definition *water = TAG_BLOCK_GET_ELEMENT(&structure_bsp->water_definitions, 0, s_water_definition);
				long block_size;

				if (build_cache_file_add_geometry_block(scratch, reference->structure_bsp.index, water, sizeof(*water), structure_bsp->water_definitions.definition, &water->section, &water->block_info, &block_size))
				{
					if (block_size > 0)
					{
						geometry_block_count++;
						geometry_block_size += block_size;
					}
				}
				else
				{
					build_cache_file_printf("failed to add water to cache file.\n");
					success = false;
				}
			}
		}
	}

	tag_iterator_new(&iterator, WEATHER_SYSTEM_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		c_weather_system *weather_system = (c_weather_system *)tag_get(WEATHER_SYSTEM_DEFINITION_TAG, tag_index);

		if (weather_system->get_particle_systems().count > 0)
		{
			c_particle_system_lite *particle_system = TAG_BLOCK_GET_ELEMENT(&weather_system->get_particle_systems(), 0, c_particle_system_lite);
			long block_size;

			if (!build_cache_file_add_geometry_block(scratch, tag_index, particle_system, sizeof(*particle_system), weather_system->get_particle_systems().definition, &particle_system->get_cache_data_block(), &particle_system->get_geometry_block_info(), &block_size))
			{
				build_cache_file_printf("failed to add weather system to cache file\n");
				success = false;
				break;
			}

			if (block_size > 0)
			{
				geometry_block_count++;
				geometry_block_size += block_size;
			}
		}
	}

	tag_iterator_new(&iterator, DECORATOR_SET_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		c_decorator_set_definition *decorator_set = (c_decorator_set_definition *)tag_get(DECORATOR_SET_DEFINITION_TAG, tag_index);
		long block_size;

		if (!build_cache_file_add_geometry_block(scratch, tag_index, decorator_set, sizeof(*decorator_set), (*tag_get_root_block(tag_index)).definition, &decorator_set->get_cache_data_block(), &decorator_set->get_geometry_block_info(), &block_size))
		{
			build_cache_file_printf("failed to add decorator set to cache file\n");
			success = false;
			break;
		}

		if (block_size > 0)
		{
			geometry_block_count++;
			geometry_block_size += block_size;
		}
	}

	tag_iterator_new(&iterator, PARTICLE_MODEL_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		c_particle_model_definition *particle_model = c_particle_model_definition::get_writable(tag_index);
		long block_size;

		if (!build_cache_file_add_geometry_block(scratch, tag_index, particle_model, sizeof(*particle_model), (*tag_get_root_block(tag_index)).definition, &particle_model->get_cache_data_block(), &particle_model->get_geometry_block_info(), &block_size))
		{
			build_cache_file_printf("failed to add particle_model to cache file\n");
			success = false;
			break;
		}

		if (block_size > 0)
		{
			geometry_block_count++;
			geometry_block_size += block_size;
		}
	}

	s_sound_globals_definition *sound_globals = scenario_get_game_globals()->sound_globals.count
		? TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->sound_globals, 0, s_sound_globals_definition)
		: NULL;

	match_assert(THIS_FILE, 2521, sound_globals);

	if (sound_globals && sound_globals->runtime_gestalt_sound_definition_index != NONE)
	{
		s_sound_cache_file_gestalt_definition *gestalt = (s_sound_cache_file_gestalt_definition *)tag_get(SOUND_CACHE_FILE_GESTALT_TAG, sound_globals->runtime_gestalt_sound_definition_index);

		for (long extra_info_index = 0; extra_info_index < gestalt->extra_infos.count; extra_info_index++)
		{
			s_cache_file_sound_definition_extra_info *extra_info = TAG_BLOCK_GET_ELEMENT(&gestalt->extra_infos, extra_info_index, s_cache_file_sound_definition_extra_info);
			long block_size;

			if (!build_cache_file_add_geometry_block(scratch, sound_globals->runtime_gestalt_sound_definition_index, extra_info, sizeof(*extra_info), gestalt->extra_infos.definition, &extra_info->encoded_dialogue_section, &extra_info->block_info, &block_size))
			{
				build_cache_file_printf("failed to add sound encoded dialogue set to cache file\n");
				success = false;
				break;
			}

			if (block_size > 0)
			{
				geometry_block_count++;
				geometry_block_size += block_size;
			}
		}
	}

	build_cache_file_printf("added %d for %3.2fM\n", geometry_block_count, BYTES_TO_MEGABYTES(geometry_block_size));

	return success;
}

static bool build_cache_file_add_animation_blocks(void)
{
	build_cache_file_printf("adding animations...");

	c_animation_graph_cache_writer cache_writer;
	tag_iterator iterator;
	long tag_index;

	tag_iterator_new(&iterator, MODEL_ANIMATION_GRAPH_TAG);

	do
	{
		tag_index = tag_iterator_next(&iterator);

		if (tag_index != NONE)
		{
			c_model_animation_graph *graph = c_model_animation_graph::get_writable(tag_index);

			match_vassert(THIS_FILE, 2735, graph, "failed to locate c_model_animation_graph\n");
			graph->write_to_cache(tag_index, &cache_writer);
		}
	}
	while (tag_index != NONE);

	return true;
}

/* While the low detail pixels are made, a bitmap of a lightmap has its palette in hardware_format_lruv_age. */
static void lightmap_bitmaps_attach_palettes(void)
{
	tag_iterator iterator;

	tag_iterator_new(&iterator, STRUCTURE_LIGHTMAP_TAG);

	for (long tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		structure_lightmap *lightmap = (structure_lightmap *)tag_get(STRUCTURE_LIGHTMAP_TAG, tag_index);

		for (long group_index = 0; group_index < lightmap->groups.count; group_index++)
		{
			structure_lightmap_group *group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, group_index, structure_lightmap_group);

			if (group->bitmap_group.index != NONE)
			{
				bitmap_group *bitmaps = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, group->bitmap_group.index);

				for (long render_info_index = 0; render_info_index < group->clusters.count; render_info_index++)
				{
					lightmap_geometry_render_info *render_info = TAG_BLOCK_GET_ELEMENT(&group->cluster_render_infos, render_info_index, lightmap_geometry_render_info);

					if (render_info->bitmap_index != NONE
						&& render_info->palette_index != NONE
						&& render_info->bitmap_index < bitmaps->bitmaps.count
						&& render_info->palette_index < group->section_palettes.count)
					{
						bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmaps->bitmaps, render_info->bitmap_index, bitmap_data);

						bitmap->hardware_format_lruv_age = (long)tag_block_get_element(&group->section_palettes, render_info->palette_index);
					}
				}

				for (long render_info_index = 0; render_info_index < group->instance_render_infos.count; render_info_index++)
				{
					lightmap_geometry_render_info *render_info = TAG_BLOCK_GET_ELEMENT(&group->instance_render_infos, render_info_index, lightmap_geometry_render_info);

					if (render_info->bitmap_index != NONE
						&& render_info->palette_index != NONE
						&& render_info->bitmap_index < bitmaps->bitmaps.count
						&& render_info->palette_index < group->section_palettes.count)
					{
						bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmaps->bitmaps, render_info->bitmap_index, bitmap_data);

						bitmap->hardware_format_lruv_age = (long)tag_block_get_element(&group->section_palettes, render_info->palette_index);
					}
				}
			}
		}
	}
}

/* replaces the palette indices in a bitmap by the colors */
static void bitmap_apply_palette(bitmap_data *bitmap, unsigned long const *palette)
{
	if (bitmap->format == _bitmap_format_a8r8g8b8 && palette)
	{
		long *pixel = (long *)bitmap->base_address;

		for (long y = 0; y < bitmap->height; y++)
		{
			for (long x = 0; x < bitmap->width; x++)
			{
				long index = *pixel;

				match_assert(THIS_FILE, 3297, (index >= 0) && (index <= 255));
				*pixel++ = palette[index];
			}
		}
	}
}

static bool bitmap_write_low_detail_pixels(bitmap_data *bitmap, void *buffer)
{
	bool success = false;
	unsigned long transparent_color = 0;
	short format = _bitmap_format_dxt1;

	switch (bitmap->format)
	{
	case _bitmap_format_a8:
	case _bitmap_format_ay8:
	case _bitmap_format_a8y8:
	case _bitmap_format_a4r4g4b4:
	case _bitmap_format_x8r8g8b8:
	case _bitmap_format_a8r8g8b8:
	case _bitmap_format_dxt3:
		format = _bitmap_format_dxt3;
		break;
	case _bitmap_format_dxt5:
		format = _bitmap_format_dxt5;
		break;
	case _bitmap_format_p8_bump:
	case _bitmap_format_p8:
		format = _bitmap_format_dxt1;
		break;
	}

	lightmap_bitmaps_attach_palettes();

	if (bitmap->width >= 4 && bitmap->height >= 4)
	{
		long low_detail_size = bitmap->type == _bitmap_type_2d ? 8 : 4;
		long maximum_dimension = MAX(bitmap->width, MAX(bitmap->height, bitmap->depth));
		real scale = (real)(maximum_dimension / low_detail_size);
		bitmap_data *source_bitmap;
		bitmap_data *low_detail_bitmap;

		scale = MAX(1.0f, scale);

		source_bitmap = bitmap_convert_to_a8r8g8b8(bitmap, 0);

		if (bitmap->format == _bitmap_format_p8 && bitmap->hardware_format_lruv_age)
		{
			bitmap_apply_palette(source_bitmap, (unsigned long const *)bitmap->hardware_format_lruv_age);
		}

		low_detail_bitmap = bitmap_shrink(source_bitmap, (short)scale, 0, 1.0f, false, bitmap->format == _bitmap_format_v8u8);
		bitmap_delete(source_bitmap);

		if (low_detail_bitmap && low_detail_bitmap->type == _bitmap_type_2d)
		{
			bitmap_data *compressed_bitmap = bitmap_2d_new(low_detail_bitmap->width, low_detail_bitmap->height, 0, format, 0);
			bitmap_data *mipmap = bitmap_extract_mipmap(low_detail_bitmap, 0);

			bitmap_compress_to_mipmap(mipmap, compressed_bitmap, 0, &transparent_color);
			bitmap_delete(mipmap);
			bitmap_delete(low_detail_bitmap);
			low_detail_bitmap = compressed_bitmap;
		}

		if (low_detail_bitmap)
		{
			long pixels_size;

			success = bitmap_write_pixels_to_buffer(low_detail_bitmap, 0, 0x200000, buffer, &pixels_size);

			if (success)
			{
				bitmap->low_detail_format.format = low_detail_bitmap->format;
				bitmap->low_detail_format.width = low_detail_bitmap->width;
				bitmap->low_detail_format.height = low_detail_bitmap->height;
				bitmap->low_detail_format.depth = low_detail_bitmap->depth;
				bitmap->low_detail_format.pixels_size = pixels_size;
				bitmap->low_detail_format.pixels_offset = 0;

				long lod = 0;
				long width = bitmap->width;
				long height = bitmap->height;

				while (width > low_detail_bitmap->width || height > low_detail_bitmap->height)
				{
					width >>= 1;
					height >>= 1;
					lod++;
				}

				lod = MAX(lod, 2);
				bitmap->low_detail_lod = (real)lod;
			}

			if (low_detail_bitmap != bitmap)
			{
				bitmap_delete(low_detail_bitmap);
			}
		}
	}

	build_cache_file_reset_bitmap_hardware_formats();

	return success;
}

static void verify_low_detail_formats(void)
{
	tag_iterator iterator;

	tag_iterator_new(&iterator, BITMAP_GROUP_TAG);

	for (long tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		bitmap_group *group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, tag_index);

		for (short bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

			match_assert(THIS_FILE, 3325, bitmap->low_detail_format.initialized == 0);
		}
	}
}

static bool build_cache_file_add_low_detail_bitmap_pixels(s_cache_file_header *header, void *scratch)
{
	bool success = true;
	long interface_bitmap_count = 0;
	char path[1024] = "";
	byte *base_address = (byte *)ALIGN_UP((unsigned long)scratch, 7);
	byte *pixels = base_address + 512;
	tag_iterator iterator;

	header->low_detail_texture_number = 1;
	header->low_detail_texture_offset = 0;
	header->low_detail_texture_byte_count = 0;
	tag_iterator_new(&iterator, BITMAP_GROUP_TAG);

	for (long tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		bitmap_group *group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, tag_index);

		tag_get_name(tag_index);
		tag_get_path(tag_index, path);

		for (short bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

			csmemset(&bitmap->low_detail_format, 0, sizeof(bitmap->low_detail_format));

			if (!TEST_FLAG(bitmap->flags, 0))
			{
				interface_bitmap_count++;
			}
			else
			{
				success = bitmap_write_low_detail_pixels(bitmap, pixels);

				if (success)
				{
					header->low_detail_texture_number++;
					bitmap->low_detail_format.pixels_offset = pixels - base_address;
					attribute_tag_memory(tag_index, _tag_memory_low_detail_bitmap, bitmap->low_detail_format.pixels_size);
					pixels += ALIGN_UP(bitmap->low_detail_format.pixels_size, 7);
				}
				else
				{
					csmemset(&bitmap->low_detail_format, 0, sizeof(bitmap->low_detail_format));
				}
			}

			if (bitmap->low_detail_format.pixels_offset > 0)
			{
				header->low_detail_texture_byte_count = bitmap->low_detail_format.pixels_offset + bitmap->low_detail_format.pixels_size;
			}

			match_assert(THIS_FILE, 3045, bitmap->low_detail_format.width <= k_low_detail_texture_max_size);
			match_assert(THIS_FILE, 3046, bitmap->low_detail_format.height <= k_low_detail_texture_max_size);
			match_assert(THIS_FILE, 3047, bitmap->low_detail_format.depth <= k_low_detail_texture_max_size);
		}
	}

	header->low_detail_texture_byte_count = ALIGN_UP(header->low_detail_texture_byte_count, 9);
	build_cache_file_add_resource(base_address, header->low_detail_texture_byte_count, &header->low_detail_texture_offset);
	verify_low_detail_formats();
	build_cache_file_printf("created(%ld) transparent/shared(%ld) UI(%ld) lightmap(%ld) skipped(%ld) for %3.2fM\n",
		header->low_detail_texture_number, 0, interface_bitmap_count, 0, 0, BYTES_TO_MEGABYTES(header->low_detail_texture_byte_count));

	return success;
}

static bool build_cache_file_add_bitmap_pixels(void *scratch)
{
	bool success = true;
	long bitmap_count = 0;
	long total_size = 0;
	long specific_count[k_texture_size_count] = {0};
	long specific_size[k_texture_size_count] = {0};
	tag_iterator iterator;

	build_cache_file_printf("adding bitmaps...");
	tag_iterator_new(&iterator, BITMAP_GROUP_TAG);

	for (long tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		bitmap_group *bitmap_group = (struct bitmap_group *)tag_get(BITMAP_GROUP_TAG, tag_index);

		tag_get_name(tag_index);

		for (long bitmap_index = 0; bitmap_index < bitmap_group->bitmaps.count; bitmap_index++)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
			long bitmap_size = 0;
			long result;

			SET_FLAG(bitmap->flags, 9, true);
			result = bitmap_write_to_cache(bitmap, NULL, scratch, BUILD_CACHE_FILE_SCRATCH_SIZE, build_cache_file_add_shared_resource);

			success = success && result != _add_shared_resource_failed;

			if (!success)
			{
				build_cache_file_printf("failed to add bitmap to cache file.\n");
				success = false;
				break;
			}

			bitmap->base_address = NULL;

			long memory_type = add_resource_result_get_memory_type(result, _tag_memory_bitmap);

			bitmap_count++;

			for (long texture_size = 0; texture_size < k_texture_size_count; texture_size++)
			{
				long pixels_size = bitmap->pixels_size[texture_size];

				if (pixels_size > 0)
				{
					bitmap_size += pixels_size;
					total_size += pixels_size;
					specific_count[texture_size]++;
					specific_size[texture_size] += pixels_size;
				}
			}

			attribute_tag_memory(tag_index, memory_type, bitmap_size);
		}

		if (bitmap_group->pixel_data.address)
		{
			debug_free(bitmap_group->pixel_data.address, THIS_FILE, 3404);
		}

		bitmap_group->pixel_data.address = NULL;
		bitmap_group->pixel_data.size = 0;
	}

	build_cache_file_printf("added %d for %3.2fM. standard:%ld (%3.2fM) medium:%ld (%3.2fM)\n",
		bitmap_count, BYTES_TO_MEGABYTES(total_size),
		specific_count[0], BYTES_TO_MEGABYTES(specific_size[0]),
		specific_count[1], BYTES_TO_MEGABYTES(specific_size[1]));

	return success;
}

bool build_cache_file_add_sound_samples(void *scratch)
{
	bool success = true;
	long permutation_count = 0;
	long total_size = 0;
	unsigned long error_code = 0;
	s_file_reference file;
	bool file_opened;
	tag_iterator iterator;
	long tag_index;

	create_report_file_reference(&file, "sound_tags.txt");
	file_opened = file_create(&file);

	if (file_opened)
	{
		file_opened = file_open(&file, FLAG(_permission_write_bit), &error_code);
	}

	if (!file_opened)
	{
		error(_error_silent, "failed to create scenario tags report file");
	}

	build_cache_file_printf("adding sounds...");
	tag_iterator_new(&iterator, SOUND_DEFINITION_TAG);

	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		sound_definition *sound = (sound_definition *)tag_get(SOUND_DEFINITION_TAG, tag_index);
		char const *name = tag_get_name(tag_index);
		long sound_size = 0;
		long sound_permutation_count = 0;

		if (tag_file_open(SOUND_DEFINITION_TAG, name, NULL, NULL, true, NULL))
		{
			for (short pitch_range_index = 0; pitch_range_index < sound->pitch_ranges.count; pitch_range_index++)
			{
				s_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(sound, pitch_range_index);

				for (short permutation_index = 0; permutation_index < pitch_range->permutations.count; permutation_index++)
				{
					s_sound_permutation *permutation = sound_pitch_range_get_permutation(pitch_range, permutation_index);
					bool added = false;

					for (long chunk_index = 0; chunk_index < permutation->chunks.count; chunk_index++)
					{
						s_sound_permutation_chunk *chunk = sound_permutation_get_chunk(permutation, chunk_index);

						if (tag_file_read(chunk->file_offset, chunk->get_sample_size(), false, scratch))
						{
							long result = build_cache_file_add_shared_resource(NULL, scratch, chunk->get_sample_size(), (long *)&chunk->file_offset);

							if (result != _add_shared_resource_failed)
							{
								added = true;

								long memory_type = add_resource_result_get_memory_type(result, _tag_memory_sound);

								total_size += chunk->get_sample_size();
								sound_size += cache_file_round_up_read_size(chunk->get_sample_size());
								attribute_tag_memory(tag_index, memory_type, chunk->get_sample_size());
							}
							else
							{
								build_cache_file_printf("failed to add sound to cache file.\n");
								success = false;
							}
						}
						else
						{
							build_cache_file_printf("failed to load sound for adding to cache file.\n");
							success = false;
						}
					}

					if (file_opened && added)
					{
						file_printf(&file, "%s:%s:%s\r\n", name, string_id_get_string_const(pitch_range->name), string_id_get_string_const(permutation->import_name));
					}

					sound_permutation_count++;
					permutation_count++;
				}
			}
		}
		else
		{
			build_cache_file_printf("failed to load sound tag for adding to cache file.\n");
			success = false;
		}

		sound_class_permutation_counts[sound->class_index] += sound_permutation_count;
		sound_class_sizes[sound->class_index] += sound_size;
	}

	if (file_opened)
	{
		file_close(&file);
	}

	build_cache_file_printf("done (%d sound permutations for %3.2fM)\n", permutation_count, BYTES_TO_MEGABYTES(total_size));

	return success;
}

bool c_language_packer::pack_languages(void)
{
	tag_iterator iterator;

	build_cache_file_printf("...packing languages...\n");

	for (long language = 0; language < k_language_count; language++)
	{
		m_language_packs[language] = new c_language_pack();

		s_string_reference **string_references = m_language_packs[language]->get_string_references_address();
		utf8 **string_data = m_language_packs[language]->get_string_data_address();

		*string_references = (s_string_reference *)new byte[k_language_pack_buffer_size];
		*string_data = (utf8 *)new byte[k_language_pack_buffer_size];

		if (!*string_references || !*string_data)
		{
			error(_error_log, "### FAILED TO ALLOCATE MEMORY FOR LANGUAGE PACKING.\n");

			return false;
		}
	}

	tag_iterator_new(&iterator, MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG);

	for (long tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		s_multilingual_unicode_string_list_group_header *list = (s_multilingual_unicode_string_list_group_header *)tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index);
		long li;

		for (li = 0; li < k_language_count; li++)
		{
			list->language_pack_offsets[li].start_index = (short)m_language_packs[li]->get_num_of_strings();
		}

		for (long string_index = 0; string_index < list->string_references.count; string_index++)
		{
			s_multilingual_unicode_string_reference *reference = &((s_multilingual_unicode_string_reference *)list->string_references.address)[string_index];

			for (li = 0; li < k_language_count; li++)
			{
				long offset = reference->offsets[li];

				if (offset >= 0 && offset < list->text_data.size)
				{
					m_language_packs[li]->add_string(reference->id, (utf8 const *)((byte *)list->text_data.address + offset));
					match_assert(THIS_FILE, 4966, m_language_packs[li]->get_num_of_strings() < k_max_strings_per_language);
				}
			}
		}

		for (li = 0; li < k_language_count; li++)
		{
			list->language_pack_offsets[li].string_count = (short)(m_language_packs[li]->get_num_of_strings() - list->language_pack_offsets[li].start_index);
		}

		tag_block_resize(&list->string_references, 0);
		tag_data_resize(&list->text_data, 0);
	}

	return true;
}

void c_language_packer::write_language_packs(void)
{
	build_cache_file_printf("...writing language packs to cache...\n");

	for (long language = 0; language < k_language_count; language++)
	{
		if (m_language_packs[language] && m_language_packs[language]->get_string_data() && m_language_packs[language]->get_string_references())
		{
			long string_ref_offset = 0;

			if (!build_cache_file_add_resource(m_language_packs[language]->get_string_references(), m_language_packs[language]->get_num_of_strings() * sizeof(s_string_reference), &string_ref_offset))
			{
				error(_error_log, "### FAILED TO WRITE LANGUAGE PACK TO CACHE FILE.\n");
				break;
			}

			m_language_packs[language]->set_string_reference_cache_offset(string_ref_offset);

			s_string_reference **string_references = m_language_packs[language]->get_string_references_address();

			delete [] *string_references;
			*string_references = NULL;

			long string_data_offset = 0;

			if (!build_cache_file_add_resource(m_language_packs[language]->get_string_data(), m_language_packs[language]->get_string_data_size(), &string_data_offset))
			{
				error(_error_log, "### FAILED TO WRITE LANGUAGE PACK TO CACHE FILE.\n");
				break;
			}

			m_language_packs[language]->set_string_data_cache_offset(string_data_offset);

			utf8 **string_data = m_language_packs[language]->get_string_data_address();

			delete [] *string_data;
			*string_data = NULL;

			s_game_globals *game_globals = scenario_get_game_globals();

			game_globals->language_packs[language] = *m_language_packs[language];
			build_cache_file_printf("%s: #of strings: %ld string data size: %ld\n", get_language_display_name((e_language)language),
				m_language_packs[language]->get_num_of_strings(), m_language_packs[language]->get_string_data_size());
			delete m_language_packs[language];
			m_language_packs[language] = NULL;
		}
	}
}

void build_cache_file_for_scenario(char **arguments)
{
	build_cache_file(arguments[0], 0);
}

void build_cache_file_for_scenario_and_sync(char **arguments)
{
	if (build_cache_file(arguments[0], 0))
	{
		char const *map_name = tag_name_strip_path(arguments[0]);
		char cache_file_path[256];
		s_xbox_sync_file file;

		cache_file_get_path(map_name, cache_file_path, sizeof(cache_file_path));
		file.type = _sync_copy_file;
		file.source_path = cache_file_path;
		file.destination_path = cache_file_path;
		file.optional = false;
		xbox_sync_files(&file, 1, true);
	}
}

/* builds the cache file, copies it with a launch file to the xbox and starts it there */
void build_cache_file_for_scenario_and_run(char **arguments)
{
	if (build_cache_file(arguments[0], 0))
	{
		char const *map_name = tag_name_strip_path(arguments[0]);
		char cache_file_path[256];
		s_file_reference launch_file;

		cache_file_get_path(map_name, cache_file_path, sizeof(cache_file_path));

		if (file_reference_create_temporary(&launch_file))
		{
			char launch_file_path[256];

			file_reference_get_fullpath(&launch_file, launch_file_path);

			if (game_launch_file_write(map_name, 3, NULL, launch_file_path))
			{
				s_xbox_sync_file files[2];

				files[0].type = _sync_copy_file;
				files[0].source_path = cache_file_path;
				files[0].destination_path = cache_file_path;
				files[0].optional = false;
				files[1].type = _sync_copy_file;
				files[1].source_path = launch_file_path;
				files[1].destination_path = "launch.txt";
				files[1].optional = false;

				if (xbox_sync_files(files, NUMBEROF(files), true))
				{
					xbox_reboot_to_cache_build();
				}
			}

			file_delete(&launch_file);
		}
	}
}

void build_cache_file_language_version(char **arguments)
{
	char const *language_name = arguments[0];
	char const *minor_version_string = arguments[1];
	char const *scenario_name = arguments[2];
	long minor_version = atoi(minor_version_string);

	if (runtime_platform_set_language_by_name(language_name))
	{
		build_cache_file(scenario_name, minor_version);
	}
	else
	{
		error(_error_silent, "'%s' is not a supported language", language_name);
	}
}

void build_cache_file_language(char **arguments)
{
	char const *language_name = arguments[0];
	char const *scenario_name = arguments[1];

	if (runtime_platform_set_language_by_name(language_name))
	{
		build_cache_file(scenario_name, 0);
	}
	else
	{
		error(_error_silent, "'%s' is not a supported language", language_name);
	}
}
