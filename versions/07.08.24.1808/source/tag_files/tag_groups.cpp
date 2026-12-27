/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cseries/cseries_errors.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD
#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
#include "cache/cache_file_dynamic.h"
#include "cseries/allocation.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "editor/editor_stubs.h"
#include "memory/constant_pool.h"
#include "memory/crc.h"
#include "memory/data.h"
#include "memory/hashtable.h"
#include "scenario/scenario.h"
#include "tag_files/string_id_constants.h"
#include "tag_files/tag_field_scan.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_files_sync.h"
#include "tag_files/tag_group_dependencies.h"
#include "tag_files/tag_group_list.h"
#include "tag_files/tag_group_loading.h"
#include "toolbox/tag_helpers.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#endif

/* ---------- constants */

#define THIS_FILE "..\\tag_files\\tag_groups.cpp"

#define STRING_ID_INDEX(id) ((id) & MASK(STRING_ID_INDEX_BITS))
#define STRING_ID_BUILD(length, index) ((string_id)(((length) << STRING_ID_INDEX_BITS) | (index)))

enum
{
	STRING_ID_INDEX_BITS = 24,

	k_string_id_length = 128,
	k_maximum_string_ids = 24576,
	k_maximum_string_id_storage = 393216
};

#ifdef TAG_BUILD

enum
{
	MAXIMUM_TAG_INSTANCES = 10000,

	/* while the tags of the shared maps are loaded too: they have the second half */
	MAXIMUM_TAG_INSTANCES_WITH_SHARED = 2 * MAXIMUM_TAG_INSTANCES,
	MAXIMUM_TAG_NAME_STORAGE = MAXIMUM_TAG_INSTANCES * TAG_FILE_NAME_LENGTH / 2,
	MAXIMUM_FIELD_BYTE_SWAP_CODES = 1024,
	MAXIMUM_TAGS_PER_TAG_CHAIN = 4,
	MISSING_TAG_BUFFER_SIZE = 50 * TAG_FILE_NAME_LENGTH,

	TAG_BLOCK_FIELD_SET_SIGNATURE = 'tbfd'
};

/* flags of a tag instance */
enum
{
	_tag_instance_reloaded_bit = 0,
	_tag_instance_suppress_errors_bit,
	NUMBER_OF_TAG_INSTANCE_FLAGS
};

/* tag_reload() guards its copy of an instance with a stack cookie, so these bytes are an array and not single members */
enum
{
	_tag_instance_for_editing = 0,
	_tag_instance_read_only,
	_tag_instance_orphan,
	_tag_instance_loading,
	_tag_instance_failed_to_load,
	_tag_instance_postprocessed,
	_tag_instance_marked_for_reload,
	NUMBER_OF_TAG_INSTANCE_STATES
};

/* ---------- macros */

#define TAG_INSTANCE_GET(tag_index) DATUM_GET(tag_instances, tag_index, tag_instance_datum)


/* ---------- types */

struct tag_instance_datum :
	s_datum_header
{
	word flags;
	char *name;
	unsigned long group_tag;
	unsigned long parent_group_tags[2];
	bool states[NUMBER_OF_TAG_INSTANCE_STATES];
	unsigned long checksum;
	tag_block root_block;

	/* the next tag with the same name */
	long next;
};

struct tag_field_type_definition
{
	short size;
	byte_swap_code *byte_swap_codes;
};

struct tag_chain_element
{
	tag_group *group;
	long field_count;
	long field_set_index;
};

struct tag_group_default_directory
{
	tag_group *group;
	char const *directory;
};

/* what bsearch_s() looks for in the list of the shared tags */
struct s_shared_tag_key
{
	unsigned long group_tag;
	char const *name;
};

struct s_tag_group_globals
{
	c_hash_table<long, char> tag_instance_hash_table;
	s_constant_pool *tag_names;
	e_tag_reload_stage reload_stage;
	bool tag_groups_sorted;
	bool all_your_base_are_belong_to_shared;
	s_shared_tag_list const *shared_tags;
};

struct s_string_id_globals
{
	char *ascii_storage;
	unsigned long ascii_storage_index;
	char **ascii_strings;
	long count;
	c_hash_table<string_id, char> hash_table;
};

#endif // TAG_BUILD

/* ---------- prototypes */

#ifdef TAG_BUILD
static void sort_tag_groups(void);
static void verify_tag_instance_names(void);
static void dump_all_loaded_tags(void);
static void reset_missing_tags(void);
static void record_missing_tag(tag_group const *group, char const *name);
static void report_missing_tags(void);
static void tag_instance_set_failed_to_load(tag_instance_datum *instance);
static void remove_invalid_tags(void);
static long tag_load_internal(unsigned long parent_group_tag, char const *parent_name, unsigned long group_tag, char const *name, unsigned long flags);
static bool tag_load_into_instance(long tag_index, unsigned long parent_group_tag, char const *parent_name, unsigned long group_tag, char const *name, unsigned long flags);
static void tag_block_delete_all_elements_internal(tag_block *block, bool call_delete_procedure);
static void tag_block_delete_element_range_internal(tag_block *block, long first_index, long count, bool call_delete_procedure);
static bool tag_block_initialize_element(tag_block *block, long index);
static void tag_fields_construct(tag_field const *fields, void *address);
static bool resolve_tag_reference_internal(unsigned long parent_group_tag, char const *parent_name, tag_reference *reference, unsigned long flags);
static void tag_load_children_recursive(unsigned long parent_group_tag, char const *parent_name, tag_block *block, unsigned long flags);
static void tag_on_fatal_error(void);
static long find_first_tag_instance(char const *name);
static long tag_instance_get_next(long tag_index);
static bool tag_instance_is_accessible(tag_instance_datum const *instance);
static long find_tag_instance(unsigned long group_tag, char const *name, long *out_failed_tag_index);
static bool group_postprocess_tag(long tag_index, bool for_editing);
static void verify_recursive_tag_block_useless_padding(tag_block const *block);
static bool resolve_recursive_tag_references(unsigned long parent_group_tag, char const *parent_name, tag_block_definition const *definition, tag_block *block, unsigned long flags);
static bool verify_recursive_tag_block(tag_block_definition const *definition, tag_block *block, bool report_errors);
static bool write_recursive_tag_block_children(tag_block *block, long *file_offset);
bool tag_valid_for_reload_stage(long tag_index);
static bool resolve_recursive_tag_reference(unsigned long parent_group_tag, char const *parent_name, tag_reference_definition const *definition, tag_reference *reference, unsigned long flags);
static bool write_recursive_tag_struct(tag_struct_definition const *definition, void *address, long *file_offset);
static bool write_recursive_tag_block(tag_block *block, long *file_offset);
static void generate_default_tag_block_element(tag_block_definition const *definition, void *element);
static bool write_string_id(string_id *id, long *file_offset);
static bool write_recursive_tag_reference(tag_reference *reference, long *file_offset);
static bool write_recursive_tag_data(void *block_element, tag_data *data, long *file_offset);
static void build_byte_swap_codes_for_block_definition(tag_block_definition *block_definition);
static void destroy_group_parents(void);

static void build_group_parents(void);
static void build_group_byte_swap_codes(void);
static void destroy_group_byte_swap_codes(void);
static void destroy_byte_swap_codes_for_block_definition(tag_block_definition *block_definition);
static void verify_group_field_definitions(void);
static void verify_block_field_definitions(tag_block_definition const *block);
static void tag_instance_hash_table_remove(long tag_index);
static void tag_instance_hash_table_add(long index);
static void tag_instance_set_name(long tag_index, char const *name);
long tag_instance_new(char const *name, unsigned long group_tag);
static void tag_instance_delete(long tag_index);
static long find_tag_block_parent_tag(tag_block const *block);
static void string_id_initialize(void);
void string_id_reset(void);
static void string_id_dispose(void);
static void make_constant_strings(void);
#endif

static char const *tag_block_get_name(tag_block const *block);
#ifndef TAG_BUILD
static void string_id_read_from_cache_file(unsigned long index, char *string);
static char const *string_id_get_from_cache_file(unsigned long index);
#endif

/* ---------- globals */

#ifdef TAG_BUILD

static tag_group *tag_groups[NUMBER_OF_TAG_GROUPS] =
{
	&model_group,
	&render_model_group,
	&collision_model_group,
	&physics_model_group,
	&bitmap_group,
	&color_table_group,
	&multilingual_unicode_string_list_group,
	&unit_group,
	&biped_group,
	&vehicle_group,
	&scenery_group,
	&crate_group,
	&creature_group,
	&physics_group,
	&object_group,
	&contrail_group,
	&weapon_group,
	&light_group,
	&effect_group,
	&particle_group,
	&particle_model_group,
	&particle_physics_group,
	&globals_group,
	&sound_group,
	&sound_looping_group,
	&item_group,
	&equipment_group,
	&antenna_group,
	&light_volume_group,
	&liquid_group,
	&cellular_automata_group,
	&cellular_automata2d_group,
	&stereo_system_group,
	&camera_track_group,
	&projectile_group,
	&device_group,
	&device_machine_group,
	&device_control_group,
	&device_light_fixture_group,
	&point_physics_group,
	&scenario_structure_lightmap_group,
	&scenario_structure_bsp_group,
	&scenario_group,
	&shader_group,
	&shader_template_group,
	&shader_light_response_group,
	&shader_pass_group,
	&vertex_shader_group,
	&pixel_shader_group,
	&decorator_set_group,
	&decorators_group,
	&sky_group,
	&wind_group,
	&sound_environment_group,
	&lens_flare_group,
	&planar_fog_group,
	&patchy_fog_group,
	&meter_group,
	&decal_group,
	&colony_group,
	&damage_effect_group,
	&dialogue_group,
	&item_collection_group,
	&vehicle_collection_group,
	&weapon_hud_interface_group,
	&grenade_hud_interface_group,
	&unit_hud_interface_group,
	&new_hud_definition_group,
	&hud_number_group,
	&hud_globals_group,
	&multiplayer_scenario_description_group,
	&detail_object_collection_group,
	&sound_scenery_group,
	&hud_message_text_group,
	&user_interface_screen_widget_definition_group,
	&user_interface_list_skin_definition_group,
	&user_interface_globals_definition_group,
	&user_interface_shared_globals_definition_group,
	&text_value_pair_definition_group,
	&multiplayer_variant_settings_interface_definition_group,
	&material_effects_group,
	&garbage_group,
	&style_group,
	&character_group,
	&ai_dialogue_globals_group,
	&ai_mission_dialogue_group,
	&scenario_scenery_resource_group,
	&scenario_bipeds_resource_group,
	&scenario_vehicles_resource_group,
	&scenario_equipment_resource_group,
	&scenario_weapons_resource_group,
	&scenario_sound_scenery_resource_group,
	&scenario_lights_resource_group,
	&scenario_devices_resource_group,
	&scenario_decals_resource_group,
	&scenario_cinematics_resource_group,
	&scenario_trigger_volumes_resource_group,
	&scenario_cluster_data_resource_group,
	&scenario_creature_resource_group,
	&scenario_decorators_resource_group,
	&scenario_structure_lighting_resource_group,
	&scenario_hs_source_file_group,
	&scenario_ai_resource_group,
	&scenario_comments_resource_group,
	&breakable_surface_group,
	&material_physics_group,
	&sound_classes_group,
	&multiplayer_globals_group,
	&sound_effect_template_group,
	&sound_effect_collection_group,
	&chocolate_mountain_group,
	&model_animation_graph_group,
	&cloth_group,
	&screen_effect_group,
	&weather_system_group,
	&sound_mix_group,
	&sound_dialogue_constants_group,
	&sound_cache_file_gestalt_group,
	&cache_file_sound_group,
	&mouse_cursor_definition_group
};

static byte_swap_code string_byte_swap_codes[] = { 32, 0 };
static byte_swap_code long_string_byte_swap_codes[] = { 256, 0 };
static byte_swap_code byte_byte_swap_codes[] = { _1byte, 0 };
static byte_swap_code short_byte_swap_codes[] = { _2byte, 0 };
static byte_swap_code long_byte_swap_codes[] = { _4byte, 0 };
static byte_swap_code two_shorts_byte_swap_codes[] = { _2byte, _2byte, 0 };
static byte_swap_code rectangle2d_byte_swap_codes[] = { _2byte, _2byte, _2byte, _2byte, 0 };
static byte_swap_code two_reals_byte_swap_codes[] = { _4byte, _4byte, 0 };
static byte_swap_code three_reals_byte_swap_codes[] = { _4byte, _4byte, _4byte, 0 };
static byte_swap_code real_rgb_color_byte_swap_codes[] = { _4byte, _4byte, _4byte, 0 };
static byte_swap_code real_argb_color_byte_swap_codes[] = { _4byte, _4byte, _4byte, _4byte, 0 };
static byte_swap_code real_quaternion_byte_swap_codes[] = { _4byte, _4byte, _4byte, _4byte, 0 };
static byte_swap_code real_plane3d_byte_swap_codes[] = { _4byte, _4byte, _4byte, _4byte, 0 };
static byte_swap_code tag_reference_byte_swap_codes[] = { _4byte, 4, _4byte, 4, 0 };
static byte_swap_code tag_block_byte_swap_codes[] = { _4byte, 8, 0 };
static byte_swap_code tag_data_byte_swap_codes[] = { _4byte, 8, 8, 0 };
static byte_swap_code array_start_byte_swap_codes[] = { _begin_bs_array, 0 };
static byte_swap_code array_end_byte_swap_codes[] = { _end_bs_array, 0 };
static byte_swap_code vertex_buffer_byte_swap_codes[] = { 32, 0 };
static byte_swap_code terminator_byte_swap_codes[] = { _end_bs_array, 0 };
static byte_swap_code pad_byte_swap_codes[] = { 0 };
static byte_swap_code explanation_byte_swap_codes[] = { 0 };
static byte_swap_code custom_byte_swap_codes[] = { 0 };
static byte_swap_code struct_byte_swap_codes[] = { 0 };

static tag_field_type_definition tag_field_type_definitions[NUMBER_OF_TAG_FIELD_TYPES] =
{
	{ 32, string_byte_swap_codes },
	{ 256, long_string_byte_swap_codes },
	{ 4, long_byte_swap_codes },
	{ 4, long_byte_swap_codes },
	{ 1, byte_byte_swap_codes },
	{ 2, short_byte_swap_codes },
	{ 4, long_byte_swap_codes },
	{ 4, long_byte_swap_codes },
	{ 4, long_byte_swap_codes },
	{ 1, byte_byte_swap_codes },
	{ 2, short_byte_swap_codes },
	{ 4, long_byte_swap_codes },
	{ 4, long_byte_swap_codes },
	{ 2, short_byte_swap_codes },
	{ 1, byte_byte_swap_codes },
	{ 4, two_shorts_byte_swap_codes },
	{ 8, rectangle2d_byte_swap_codes },
	{ 4, long_byte_swap_codes },
	{ 4, long_byte_swap_codes },
	{ 4, long_byte_swap_codes },
	{ 4, long_byte_swap_codes },
	{ 8, two_reals_byte_swap_codes },
	{ 12, three_reals_byte_swap_codes },
	{ 8, two_reals_byte_swap_codes },
	{ 12, three_reals_byte_swap_codes },
	{ 16, real_quaternion_byte_swap_codes },
	{ 8, two_reals_byte_swap_codes },
	{ 12, three_reals_byte_swap_codes },
	{ 12, three_reals_byte_swap_codes },
	{ 16, real_plane3d_byte_swap_codes },
	{ 12, real_rgb_color_byte_swap_codes },
	{ 16, real_argb_color_byte_swap_codes },
	{ 12, real_rgb_color_byte_swap_codes },
	{ 16, real_argb_color_byte_swap_codes },
	{ 4, two_shorts_byte_swap_codes },
	{ 8, two_reals_byte_swap_codes },
	{ 8, two_reals_byte_swap_codes },
	{ 8, two_reals_byte_swap_codes },
	{ 16, tag_reference_byte_swap_codes },
	{ 12, tag_block_byte_swap_codes },
	{ 4, long_byte_swap_codes },
	{ 2, short_byte_swap_codes },
	{ 1, byte_byte_swap_codes },
	{ 1, byte_byte_swap_codes },
	{ 1, byte_byte_swap_codes },
	{ 2, short_byte_swap_codes },
	{ 2, short_byte_swap_codes },
	{ 4, long_byte_swap_codes },
	{ 4, long_byte_swap_codes },
	{ 20, tag_data_byte_swap_codes },
	{ 32, vertex_buffer_byte_swap_codes },
	{ 0, array_start_byte_swap_codes },
	{ 0, array_end_byte_swap_codes },
	{ 0, pad_byte_swap_codes },
	{ 0, pad_byte_swap_codes },
	{ 0, pad_byte_swap_codes },
	{ 0, explanation_byte_swap_codes },
	{ 0, custom_byte_swap_codes },
	{ 0, struct_byte_swap_codes },
	{ 0, terminator_byte_swap_codes }
};

static char const *tag_field_type_names[NUMBER_OF_TAG_FIELD_TYPES] =
{
	"string",
	"long string",
	"string id",
	"old string id",
	"char integer",
	"short integer",
	"long integer",
	"angle",
	"tag",
	"char enum",
	"enum",
	"long enum",
	"long flags",
	"word flags",
	"byte flags",
	"point 2d",
	"rectangle 2d",
	"rgb color",
	"argb color",
	"real",
	"real fraction",
	"real point 2d",
	"real point 3d",
	"real vector 2d",
	"real vector 3d",
	"real quaternion",
	"real euler angles 2d",
	"real euler angles 3d",
	"real plane 2d",
	"real plane 3d",
	"real rgb color",
	"real argb color",
	"real hsv color",
	"real ahsv color",
	"short integer bounds",
	"angle bounds",
	"real bounds",
	"fraction bounds",
	"tag reference",
	"block",
	"long block flags",
	"word block flags",
	"byte block flags",
	"char block index",
	"char block index",
	"short block index",
	"short block index",
	"long block index",
	"long block index",
	"data",
	"vertex buffer",
	"array start",
	"array end",
	"pad",
	"useless pad",
	"skip",
	"explanation",
	"custom",
	"struct",
	"terminator X"
};

GLOBAL_TAG_BLOCK(g_null_block, 0, 0, NULL, NULL, NULL)
{
	FIELD_CUSTOM(NONE),
	FIELD_TERMINATOR
};

/* where the editors look for the tags of a group first */
static tag_group_default_directory const g_default_directories[] =
{
	{ &effect_group, "effects" },
	{ &particle_group, "effects\\particles" },
	{ &sound_group, "sound" },
	{ &sound_looping_group, "sound" },
	{ &shader_template_group, "shaders\\shader_templates" },
	{ &shader_pass_group, "shaders\\shader_passes" },
	{ &shader_light_response_group, "shaders\\light_responses" },
	{ &style_group, "ai" },
	{ &character_group, "objects\\characters" },
	{ &vehicle_group, "objects\\vehicles" },
	{ &weapon_group, "objects\\weapons" },
	{ &particle_physics_group, "effects\\particle_physics" },
	{ &sound_effect_template_group, "sound\\dsp_effects\\sound_effect_templates" },
	{ &bitmap_group, "shaders\\default_bitmaps" }
};

static s_tag_group_globals tag_group_globals;
static s_string_id_globals string_id_globals;


static bool g_invalid_tags_loaded;
static bool g_debug_tag_instances;
static long g_tag_load_depth = NONE;

static tag_group **temporary_tag_groups;
static long temporary_tag_group_count;
static tag_load_progress_callback global_tag_load_progress_callback;

char *missing_tag_ptr;
long missing_tag_offset;
char missing_tag_buffer[MISSING_TAG_BUFFER_SIZE + 1];

s_data_array *tag_instances;
unsigned int g_tag_base_address;
static long g_tag_base_size;
char const *g_tag_load_group_name;
char const *g_tag_load_tag_name;

#else

static char g_string_id_storage[k_maximum_string_id_storage];
static long g_string_id_index_buffer[k_maximum_string_ids];
static long g_string_id_count;
static long g_string_id_buffers_offset;
unsigned int g_tag_base_address;
long g_tag_base_size;

#endif

#ifdef TAG_BUILD

/* ---------- classes */

/* Takes the useless padding out of the elements of a block. */
class c_tag_block_stripper
{
public:
	c_tag_block_stripper(tag_block const *source_block) :
		m_source_block(source_block),
		m_stripped_data(NULL),
		m_stripped_element_size(0)
	{
		calculate_stripped_fields();
	}

	~c_tag_block_stripper()
	{
		if (m_stripped_data != tag_block_get_address(m_source_block))
		{
			match_free(THIS_FILE, 315, m_stripped_data);
		}

		m_stripped_data = NULL;
	}

	void strip_fields(void);

private:
	void calculate_stripped_fields(void);

	tag_block const *m_source_block;
	void *m_stripped_data;
	long m_stripped_element_size;
};

/* ---------- code */

void c_tag_block_stripper::strip_fields(void)
{
	if (m_stripped_data != tag_block_get_address(m_source_block))
	{
		long element_size = m_source_block->definition->current_field_set->element_size;
		byte *stripped_data_start = (byte *)m_stripped_data;
		byte *stripped_data_output = stripped_data_start;

		for (long element_index = 0; element_index < m_source_block->count; element_index++)
		{
			void *element = tag_block_get_element(m_source_block, element_index);
			c_tag_field_scanner scanner(m_source_block->definition->current_field_set->field_ptr, element);

			scanner.add_all_scan_types();
			while (scanner.next())
			{
				long field_size = tag_field_size(scanner.field());

				if (scanner.type() != _field_useless_pad)
				{
					if (field_size)
					{
						csmemcpy(stripped_data_output, scanner.address(), field_size);
						stripped_data_output += field_size;
					}
				}
				else
				{
					byte const *field_memory = (byte const *)scanner.address();

					for (long byte_index = 0; byte_index < field_size; byte_index++)
					{
						match_assert(THIS_FILE, 371, field_memory[byte_index]==0);
					}
				}
			}

			match_assert(THIS_FILE, 376, stripped_data_output-stripped_data_start==(element_index+1)*m_stripped_element_size);
		}

		{
			void *expanded_block_memory = match_malloc(THIS_FILE, 384, element_size * m_source_block->count);
			byte *stripped_data_start = (byte *)m_stripped_data;
			byte *stripped_data_output = stripped_data_start;
			c_tag_field_scanner scanner(m_source_block->definition->current_field_set->field_ptr, expanded_block_memory);

			scanner.add_all_scan_types();
			while (scanner.next())
			{
				long field_size = tag_field_size(scanner.field());

				for (long element_index = 0; element_index < m_source_block->count; element_index++)
				{
					byte *expanded_field = (byte *)scanner.address() + element_index * element_size;
					byte *stripped_field = stripped_data_output + element_index * m_stripped_element_size;

					if (field_size)
					{
						if (scanner.type() != _field_useless_pad)
						{
							csmemcpy(expanded_field, stripped_field, field_size);
						}
						else
						{
							csmemset(expanded_field, 0, field_size);
						}
					}
				}

				if (scanner.type() != _field_useless_pad)
				{
					stripped_data_output += field_size;
				}
			}

			match_assert(THIS_FILE, 420, stripped_data_output-stripped_data_start==m_stripped_element_size);
			match_assert(THIS_FILE, 422, memcmp(expanded_block_memory, tag_block_get_address(m_source_block), element_size*m_source_block->count)==0);
			match_free(THIS_FILE, 424, expanded_block_memory);
		}
	}
}

void c_tag_block_stripper::calculate_stripped_fields(void)
{
	c_tag_field_scanner scanner(m_source_block->definition->current_field_set->field_ptr, NULL);

	scanner.add_all_scan_types();
	while (scanner.next())
	{
		if (scanner.type() != _field_useless_pad)
		{
			m_stripped_element_size += tag_field_size(scanner.field());
		}
	}

	match_assert(THIS_FILE, 445, address_is_aligned(m_stripped_element_size, m_source_block->definition->current_field_set->alignment_bits));

	if (m_source_block->count && m_stripped_element_size != m_source_block->definition->current_field_set->element_size)
	{
		m_stripped_data = match_malloc(THIS_FILE, 451, MAX(m_stripped_element_size * m_source_block->count, 1));
	}
	else
	{
		m_stripped_data = tag_block_get_address(m_source_block);
	}
}

static int __cdecl tag_group_sort_compare(void const *element0, void const *element1)
{
	return (*(tag_group const **)element0)->group_tag - (*(tag_group const **)element1)->group_tag;
}

static int __cdecl tag_group_search_compare(void const *key, void const *element)
{
	return (unsigned long)key - (*(tag_group const **)element)->group_tag;
}

static void sort_tag_groups(void)
{
	if (!tag_group_globals.tag_groups_sorted)
	{
		qsort(tag_groups, NUMBER_OF_TAG_GROUPS, sizeof(tag_group *), tag_group_sort_compare);
		tag_group_globals.tag_groups_sorted = true;
	}
}

static int __cdecl shared_tag_search_compare(void *context, void const *key, void const *element)
{
	s_shared_tag_key const *shared_tag_key = (s_shared_tag_key const *)key;
	s_shared_tag const *shared_tag = (s_shared_tag const *)element;

	if (shared_tag_key->group_tag < shared_tag->group_tag)
	{
		return -1;
	}
	else if (shared_tag_key->group_tag > shared_tag->group_tag)
	{
		return 1;
	}

	return csstricmp(shared_tag_key->name, shared_tag->name);
}

static void tag_name_simplify(void *name)
{
	char *string = (char *)name;

	csstrnlwr(string, TAG_FILE_NAME_LENGTH + 1);
}

void tag_groups_initialize(void)
{
	tag_group *group;
	long directory_index;

	string_id_initialize();

	for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
	{
		match_vassert(THIS_FILE, 487, tag_group_get(group->group_tag) == group,
			csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "there are two groups using the tag '%s'.", tag_to_string(group->group_tag, temporary)));
	}

	verify_group_field_definitions();
	build_group_parents();
	build_group_byte_swap_codes();

	sort_tag_groups();

	for (directory_index = 0; directory_index < NUMBEROF(g_default_directories); directory_index++)
	{
		tag_group_default_directory const *default_directory = &g_default_directories[directory_index];

		match_assert(THIS_FILE, 502, default_directory->group);
		default_directory->group->default_directory = default_directory->directory;
	}

	tag_instances = data_new("tag instance", MAXIMUM_TAG_INSTANCES, sizeof(tag_instance_datum), 0, THIS_FILE, 507, g_normal_allocation);
	if (tag_instances)
	{
		data_make_valid(tag_instances);
	}
	else
	{
		tag_groups_dispose();
		match_vassert(THIS_FILE, 516, false, "couldn't allocate tag group globals");
	}

	tag_group_globals.all_your_base_are_belong_to_shared = false;
	tag_group_globals.shared_tags = NULL;
	reset_missing_tags();
	errors_add_fatal_error_callback(tag_on_fatal_error);

	tag_group_globals.tag_instance_hash_table.create("tag instance", 2 * MAXIMUM_TAG_INSTANCES, MAXIMUM_TAG_INSTANCES,
		string_hash_table_hash_function, string_hash_table_compare_function, THIS_FILE, 535, g_normal_allocation);
	match_vassert(THIS_FILE, 536, tag_group_globals.tag_instance_hash_table.created(), "failed to create tag instance hashtable");

	tag_group_globals.tag_names = constant_pool_new("tag names", MAXIMUM_TAG_INSTANCES, MAXIMUM_TAG_NAME_STORAGE,
		constant_pool_string_size_function, string_hash_table_hash_function, tag_name_simplify, string_hash_table_compare_function, NULL, g_normal_allocation);
	match_vassert(THIS_FILE, 548, tag_group_globals.tag_names, "failed to create tag name constant pool");

	tag_group_dependencies_initialize();
}

/* With NULL all tags that are loaded from now on are shared ones; with a list only those that are in it. */
void tag_groups_initialize_for_shared_tags(s_shared_tag_list const *shared_tags)
{
	tag_group_globals.shared_tags = shared_tags;
	tag_group_globals.all_your_base_are_belong_to_shared = shared_tags == NULL;

	if (tag_instances)
	{
		long tag_index;

		for (tag_index = data_next_index(tag_instances, NONE); tag_index != NONE; tag_index = data_next_index(tag_instances, tag_index))
		{
			tag_unload(tag_index);
		}

		data_make_invalid(tag_instances);
		data_dispose(tag_instances, THIS_FILE, 579);
		tag_instances = NULL;
	}

	constant_pool_dispose(tag_group_globals.tag_names);
	tag_group_globals.tag_instance_hash_table.dispose(THIS_FILE, 584);

	tag_instances = data_new("tag instance", MAXIMUM_TAG_INSTANCES_WITH_SHARED, sizeof(tag_instance_datum), 0, THIS_FILE, 587, g_normal_allocation);
	if (tag_instances)
	{
		data_make_valid(tag_instances);
	}
	else
	{
		tag_groups_dispose();
		match_vassert(THIS_FILE, 596, false, "couldn't allocate tag group globals");
	}

	tag_group_globals.tag_instance_hash_table.create("tag instance", 2 * MAXIMUM_TAG_INSTANCES_WITH_SHARED, MAXIMUM_TAG_INSTANCES_WITH_SHARED,
		string_hash_table_hash_function, string_hash_table_compare_function, THIS_FILE, 606, g_normal_allocation);
	match_vassert(THIS_FILE, 607, tag_group_globals.tag_instance_hash_table.created(), "failed to create tag instance hashtable");

	tag_group_globals.tag_names = constant_pool_new("tag names", MAXIMUM_TAG_INSTANCES_WITH_SHARED, MAXIMUM_TAG_INSTANCES_WITH_SHARED * TAG_FILE_NAME_LENGTH / 2,
		constant_pool_string_size_function, string_hash_table_hash_function, tag_name_simplify, string_hash_table_compare_function, NULL, g_normal_allocation);
	match_vassert(THIS_FILE, 619, tag_group_globals.tag_names, "failed to create tag name constant pool");
}

void tag_groups_dispose_shared_tags(void)
{
	tag_group_globals.shared_tags = NULL;
}

char *tag_name_new(char const *name)
{
	char *result = (char *)constant_pool_add(tag_group_globals.tag_names, name);

	match_assert(THIS_FILE, 632, name && result);
	match_assert(THIS_FILE, 633, stricmp(name, result) == 0);

	return result;
}

void tag_name_delete(char *name)
{
}

void tag_groups_dispose(void)
{
	tag_group_dependencies_dispose();
	string_id_dispose();

	if (tag_instances)
	{
		long tag_index;

		for (tag_index = data_next_index(tag_instances, NONE); tag_index != NONE; tag_index = data_next_index(tag_instances, tag_index))
		{
			tag_unload(tag_index);
		}

		data_make_invalid(tag_instances);
		data_dispose(tag_instances, THIS_FILE, 663);
		tag_instances = NULL;
	}

	destroy_group_byte_swap_codes();
	destroy_group_parents();
	constant_pool_dispose(tag_group_globals.tag_names);
	tag_group_globals.tag_instance_hash_table.dispose(THIS_FILE, 671);
}

void tag_groups_initialize_for_new_map(void)
{
}

static void verify_tag_instance_names(void)
{
	c_data_iterator<tag_instance_datum> iterator;

	iterator.begin(tag_instances);
	while (iterator.next())
	{
		tag_instance_datum *instance = iterator.m_datum;

		if (instance->name)
		{
			long index;
			char const *name = tag_group_globals.tag_instance_hash_table.find(instance->name, &index);

			match_assert(THIS_FILE, 698, name != NULL);
			match_assert(THIS_FILE, 699, strcmp(name, instance->name) == 0);

			bool found = false;
			for (long list_index = find_first_tag_instance(name); list_index != NONE; list_index = tag_instance_get_next(list_index))
			{
				tag_instance_datum *list_instance = TAG_INSTANCE_GET(list_index);

				match_assert(THIS_FILE, 706, list_instance->name != NULL);
				match_assert(THIS_FILE, 707, strcmp(name, list_instance->name) == 0);
				if (list_index == index)
				{
					found = true;
				}
			}

			match_assert(THIS_FILE, 715, found);
		}
	}
}

void tag_groups_unload_all(void)
{
	c_data_iterator<tag_instance_datum> iterator;

	verify_tag_instance_names();
	tag_group_dependencies_reset();

	iterator.begin(tag_instances);
	while (iterator.next())
	{
		tag_unload(iterator.get_index());
	}

	constant_pool_reset(tag_group_globals.tag_names);
	tag_group_globals.tag_instance_hash_table.reset();
}

void tag_groups_dispose_from_old_map(void)
{
	tag_groups_unload_all();
}

void tag_groups_temporary_register(long group_count, tag_group const **group_list)
{
	match_assert(THIS_FILE, 756, (group_count == 0) || (group_list != NULL));

	temporary_tag_group_count = group_count;
	temporary_tag_groups = (tag_group **)group_list;
	build_group_byte_swap_codes();
}

void *tag_get(unsigned long expected_group_tag, long tag_index)
{
	tag_instance_datum *instance;

	if (tag_index != NONE)
	{
		instance = TAG_INSTANCE_GET(tag_index);
	}
	else
	{
		instance = NULL;
	}

	if (!instance || instance->states[_tag_instance_failed_to_load] || instance->states[_tag_instance_loading])
	{
		tag_group *group = tag_group_get(instance ? instance->group_tag : expected_group_tag);
		char instance_tag_string[5];

		match_vassert(THIS_FILE, 791, false,
			csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "tag_get(0x%x) %s group '%s' is invalid (%s)",
				tag_index,
				instance ? instance->name : "NULL instance",
				group ? group->name : tag_to_string(instance ? instance->group_tag : expected_group_tag, instance_tag_string),
				!instance ? "" : instance->states[_tag_instance_failed_to_load] ? "failed to load" : "inaccessible while loading"));
	}
	else if (instance->group_tag != expected_group_tag && instance->parent_group_tags[0] != expected_group_tag &&
		instance->parent_group_tags[1] != expected_group_tag && expected_group_tag != NONE)
	{
		tag_group *expected_group = tag_group_get(expected_group_tag);
		tag_group *actual_group = tag_group_get(instance->group_tag);
		char group_tag_string[5];
		char instance_tag_string[5];

		match_vassert(THIS_FILE, 805, false,
			csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "tag_get(0x%x) expected group '%s' but got group '%s'",
				tag_index,
				expected_group ? expected_group->name : tag_to_string(expected_group_tag, group_tag_string),
				actual_group ? actual_group->name : tag_to_string(instance->group_tag, instance_tag_string)));
	}

	if (instance)
	{
		tag_group_dependencies_register_tag_get(tag_index);
	}

	return instance ? tag_block_get_address(&instance->root_block) : NULL;
}

void *tag_try_and_get(unsigned long expected_group_tag, long tag_index)
{
	tag_instance_datum *instance = (tag_instance_datum *)datum_try_and_get(tag_instances, tag_index);
	void *result = NULL;

	if (instance && !instance->states[_tag_instance_failed_to_load] && !instance->states[_tag_instance_loading] &&
		(instance->group_tag == expected_group_tag || instance->parent_group_tags[0] == expected_group_tag ||
		instance->parent_group_tags[1] == expected_group_tag || expected_group_tag == NONE))
	{
		result = tag_block_get_address(&instance->root_block);
	}

	return result;
}

void *tag_try_and_get_unsafe(unsigned long expected_group_tag, long tag_index)
{
	tag_instance_datum *instance = (tag_instance_datum *)datum_try_and_get_unsafe(tag_instances, tag_index);
	void *result = NULL;

	if (instance && !instance->states[_tag_instance_failed_to_load] && !instance->states[_tag_instance_loading] &&
		(instance->group_tag == expected_group_tag || instance->parent_group_tags[0] == expected_group_tag ||
		instance->parent_group_tags[1] == expected_group_tag || expected_group_tag == NONE))
	{
		result = tag_block_get_address(&instance->root_block);
	}

	return result;
}

unsigned long tag_get_group_tag(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	return instance->group_tag;
}

tag_block *tag_get_root_block(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	return &instance->root_block;
}

char const *tag_get_name(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	return instance->name;
}

char const *tag_get_name_safe(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	return instance->name;
}

long tag_new(unsigned long group_tag, char const *name)
{
	tag_group *group = tag_group_get(group_tag);
	long result = NONE;
	long tag_index;

	match_assert(THIS_FILE, 901, name);
	match_assert(THIS_FILE, 902, group);
	match_assert(THIS_FILE, 903, group->child_count==0);

	tag_index = find_tag_instance(group_tag, name, NULL);
	if (tag_index != NONE)
	{
		tag_instance_datum *instance;

		match_assert(THIS_FILE, 909, !tag_group_globals.all_your_base_are_belong_to_shared || DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index)>=FIRST_SHARED_TAG_INSTANCE_INDEX);

		instance = TAG_INSTANCE_GET(tag_index);
		if (instance->states[_tag_instance_failed_to_load])
		{
			tag_instance_delete(tag_index);
			tag_index = NONE;
		}
		else
		{
			/* the comments behind the numbers of the texts are the texts of 2004 */
			error(_error_category_tags, _error_silent, c_string_resource(0x1056).c_str(), c_string_converter(name).get_wide(), c_string_converter(group->name).get_wide()); // "there is already a tag named '%s.%s' loaded."
		}
	}

	if (tag_index == NONE)
	{
		tag_index = tag_instance_new(name, group_tag);
		if (tag_index != NONE)
		{
			tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

			tag_block_initialize(&instance->root_block, group->header_block_definition);
			if (tag_block_realloc(&instance->root_block, 1))
			{
				unsigned long flags = FLAG(_tag_load_for_editing_bit);
				c_tag_group_loader tag_loader(group_tag, name, tag_index, flags);

				instance->group_tag = group_tag;
				instance->parent_group_tags[0] = group->parent_tag;
				instance->parent_group_tags[1] = group->parent_tag == NONE ? NONE : tag_group_get(group->parent_tag)->parent_tag;
				instance->states[_tag_instance_for_editing] = true;
				instance->states[_tag_instance_read_only] = tag_file_read_only(group_tag, name);
				instance->states[_tag_instance_marked_for_reload] = false;

				generate_default_tag_block_element(group->header_block_definition, tag_block_get_address(&instance->root_block));
				if (tag_loader.create_block_element(&instance->root_block, tag_block_get_address(&instance->root_block)))
				{
					if (TEST_FLAG(group->header_block_definition->current_field_set->flags, _tag_field_set_needs_construction_bit))
					{
						tag_fields_construct(group->header_block_definition->current_field_set->field_ptr, tag_block_get_address(&instance->root_block));
					}

					if (group->header_block_definition->construct_element)
					{
						group->header_block_definition->construct_element(tag_block_get_address(&instance->root_block));
					}

					if (group_postprocess_tag(tag_index, true))
					{
						result = tag_index;
					}
					else
					{
						error(_error_category_tags, _error_silent, c_string_resource(0x1057).c_str(), c_string_converter(name).get_wide(), c_string_converter(group->name).get_wide()); // "couldn't postprocess new tag file '%s.%s'."
					}
				}
				else
				{
					switch (tag_loader.read_status())
					{
						case _tag_read_success:
							match_vassert(THIS_FILE, 985, false, "create_block_element failed but returned _tag_read_success");
							break;
						case _tag_read_out_of_memory:
							error(_error_category_tags, _error_silent, c_string_resource(0x1058).c_str(), c_string_converter(name).get_wide()); // "out of memory creating new tag '%s'."
							break;
						case _tag_read_convert_failed:
							error(_error_category_tags, _error_silent, c_string_resource(0x1059).c_str(), c_string_converter(name).get_wide()); // "unable to convert old to new tag '%s'."
							break;
						default:
							error(_error_category_tags, _error_silent, c_string_resource(0x105a).c_str(), c_string_converter(name).get_wide()); // "couldn't create new tag '%s'."
							break;
					}
				}
			}
			else
			{
				error(_error_category_tags, _error_silent, c_string_resource(0x105b).c_str(), c_string_converter(name).get_wide(), c_string_converter(group->name).get_wide()); // "couldn't allocate memory for new tag file '%s.%s'."
			}

			if (result == NONE)
			{
				tag_block_free(&TAG_INSTANCE_GET(tag_index)->root_block);
				tag_instance_delete(tag_index);
			}
		}
		else
		{
			error(_error_category_tags, _error_silent, c_string_resource(0x105c).c_str(), c_string_converter(name).get_wide(), c_string_converter(group->name).get_wide()); // "there are no more free tag slots for new tag file '%s.%s'."
		}
	}

	return result;
}

void tag_set_reload_stage(e_tag_reload_stage reload_stage)
{
	tag_group_globals.reload_stage = reload_stage;
}

e_tag_reload_stage tag_get_reload_stage(void)
{
	return tag_group_globals.reload_stage;
}

/* Has the tag been loaded again, so that what was made from its old blocks is out of date? */
bool tag_is_orphan(long tag_index)
{
	bool result = false;

	if (tag_index != NONE)
	{
		tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

		if (TEST_FLAG(instance->flags, _tag_instance_reloaded_bit))
		{
			result = true;
		}
	}

	return result;
}

void tags_clear_reloaded_flags(void)
{
	c_data_iterator<tag_instance_datum> iterator;

	iterator.begin(tag_instances);
	while (iterator.next())
	{
		SET_FLAG(iterator.get_datum()->flags, _tag_instance_reloaded_bit, false);
	}
}

tag_load_progress_callback tag_set_progress_callback(tag_load_progress_callback callback)
{
	tag_load_progress_callback old_callback = global_tag_load_progress_callback;

	global_tag_load_progress_callback = callback;

	return old_callback;
}

static void dump_all_loaded_tags(void)
{
	c_data_iterator<tag_instance_datum> iterator;

	error(_error_silent, c_string_resource(0x1061).c_str()); // "out of tag instances, dumping all tags"

	iterator.begin(tag_instances);
	while (iterator.next())
	{
		long tag_index = iterator.get_index();
		tag_instance_datum *instance = iterator.get_datum();
		tag_group *group = tag_group_get(instance->group_tag);

		error(_error_silent, c_string_resource(0x1062).c_str(), DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index), c_string_converter(group->name).get_wide(), c_string_converter(instance->name).get_wide(), // "\t%d\t%s\t%s%s"
			instance->states[_tag_instance_failed_to_load] ? c_string_resource(0x1063).c_str() : L""); // "\t(failed to load)"
	}
}

static void reset_missing_tags(void)
{
	csstrnzcpy(missing_tag_buffer, "", MISSING_TAG_BUFFER_SIZE + 1);
	missing_tag_ptr = missing_tag_buffer;
	missing_tag_offset = 0;
}

static void record_missing_tag(tag_group const *group, char const *name)
{
	match_assert(THIS_FILE, 1155, group);
	match_assert(THIS_FILE, 1156, name);

	if (*name && missing_tag_offset < MISSING_TAG_BUFFER_SIZE)
	{
		long length = _snprintf_s(missing_tag_ptr, MISSING_TAG_BUFFER_SIZE - missing_tag_offset, _TRUNCATE, "\t%s.%s\n", name, group->name);

		missing_tag_offset += length;
		missing_tag_ptr += length;
		match_assert(THIS_FILE, 1166, missing_tag_offset<=MISSING_TAG_BUFFER_SIZE);
	}
}

static void report_missing_tags(void)
{
	if (missing_tag_offset > 0)
	{
		char *line = missing_tag_buffer;

		error(_error_category_tags, _error_silent, L"");
		error(_error_category_tags, _error_silent, c_string_resource(0x105d).c_str()); // "the following tags were missing:"

		while (line)
		{
			char *line_end = strchr(line, '\n');

			if (line_end)
			{
				*line_end = '\0';
			}

#ifdef TAG_BUILD
			error(_error_category_tags, _error_silent, c_string_resource(0x105e).c_str(), c_string_converter(line).get_wide()); // "%s"
#else
			error(_error_category_tags, _error_silent, "%s", line);
#endif

			line = line_end;
			if (line)
			{
				*line = '\n';
				line++;
			}
		}

		reset_missing_tags();
	}
}

static void tag_instance_set_failed_to_load(tag_instance_datum *instance)
{
	instance->states[_tag_instance_failed_to_load] = true;
	g_invalid_tags_loaded = true;
}

/* A tag that fails to load is not reported, for example because its postprocessing has already done it. */
void tag_suppress_load_errors(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	SET_FLAG(instance->flags, _tag_instance_suppress_errors_bit, true);
}

static void remove_invalid_tags(void)
{
	if (g_invalid_tags_loaded)
	{
		c_data_iterator<tag_instance_datum> iterator;

		iterator.begin(tag_instances);
		while (iterator.next())
		{
			tag_instance_datum *instance;

			if (tag_group_globals.shared_tags && iterator.get_absolute_index() >= FIRST_SHARED_TAG_INSTANCE_INDEX)
			{
				break;
			}

			instance = iterator.get_datum();
			if (!instance->states[_tag_instance_orphan] && instance->states[_tag_instance_failed_to_load])
			{
				if (!TEST_FLAG(instance->flags, _tag_instance_suppress_errors_bit))
				{
					// the texts are given as objects, not as pointers: a mistake of the original without effect
					error(_error_category_tags, _error_silent, c_string_resource(0x105f).c_str(), // "TAG_LOAD: removing invalid tag %s"
						instance ? c_string_resource(instance->name) : c_string_resource(0x1060));
				}

				tag_unload(iterator.get_index());
			}
		}
	}

	g_invalid_tags_loaded = false;
}

static long tag_load_internal(unsigned long parent_group_tag, char const *parent_name, unsigned long group_tag, char const *name, unsigned long flags)
{
	long tag_index = NONE;
	tag_group *group = tag_group_get(group_tag);

	match_assert(THIS_FILE, 1290, name);

	if (group)
	{
		long last_failed_index;

		tag_index = TEST_FLAG(flags, _tag_load_orphan_bit) ? NONE : find_tag_instance(group_tag, name, &last_failed_index);

		if (tag_index == NONE)
		{
			if (tag_group_globals.shared_tags && last_failed_index != NONE)
			{
				/* it has failed to load before */
			}
			else if (tag_file_exists(group_tag, name))
			{
				tag_index = tag_instance_new(name, group_tag);
				if (tag_index == NONE)
				{
					dump_all_loaded_tags();
					match_vassert(THIS_FILE, 1312, false, "there are no free tag instance slots");
				}
				else
				{
					bool success = tag_load_into_instance(tag_index, parent_group_tag, parent_name, group_tag, name, flags);

					if (!success)
					{
						tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

						tag_instance_set_failed_to_load(instance);
						tag_index = NONE;
					}
				}
			}
			else
			{
				record_missing_tag(group, name);
			}

			if (tag_index == NONE && !TEST_FLAG(flags, _tag_load_without_default_bit) && !TEST_FLAG(flags, _tag_load_for_editing_bit))
			{
				if (group->header_block_definition->handle_missing_tag)
				{
					group->header_block_definition->handle_missing_tag(parent_group_tag, parent_name, flags, group_tag, name, &tag_index);
				}
			}
		}
	}
	else
	{
		char group_tag_string[5];

		error(_error_category_tags, _error_silent, c_string_resource(0x1064).c_str(), // "the group tag '%s' does not exist (can't load '%s') (referenced by %s)."
			c_string_converter(tag_to_string(group_tag, group_tag_string)).get_wide(), c_string_converter(name).get_wide(), parent_name);
	}

	return tag_index;
}

long tag_load(unsigned long group_tag, char const *name, unsigned long flags)
{
	long tag_index = tag_load_internal(NONE, NULL, group_tag, name, flags);

	remove_invalid_tags();

	return tag_index;
}

static bool tag_load_into_instance(long tag_index, unsigned long parent_group_tag, char const *parent_name, unsigned long group_tag, char const *name, unsigned long flags)
{
	tag_instance_datum *instance;
	bool success;
	tag_group *group;

	match_assert(THIS_FILE, 1381, name);
	match_assert(THIS_FILE, 1382, tag_index!=NONE);

	instance = TAG_INSTANCE_GET(tag_index);
	success = false;
	group = tag_group_get(group_tag);

	instance->group_tag = NONE;
	instance->parent_group_tags[0] = NONE;
	instance->parent_group_tags[1] = NONE;
	csmemset(&instance->root_block, 0, sizeof(tag_block));

	if (group)
	{
		bool report_errors;
		bool read_only;
		long file_open_status;
		unsigned long checksum;

		g_tag_load_depth++;
		report_errors = false;
		g_tag_load_group_name = group->name;

		if (global_tag_load_progress_callback)
		{
			global_tag_load_progress_callback(group_tag, name);
		}

		tag_block_initialize(&instance->root_block, group->header_block_definition);

		if (tag_file_open(group_tag, name, &read_only, &checksum, true, &file_open_status))
		{
			c_tag_group_loader tag_loader(group_tag, name, tag_index, flags);
			long previous_tracked_tag_index = tag_group_dependencies_get_tracked_tag_index();

			tag_group_dependencies_set_tracked_tag_index(tag_index);

			instance->group_tag = group_tag;
			instance->parent_group_tags[0] = group->parent_tag;
			instance->parent_group_tags[1] = group->parent_tag == NONE ? NONE : tag_group_get(group->parent_tag)->parent_tag;
			instance->states[_tag_instance_for_editing] = TEST_FLAG(flags, _tag_load_for_editing_bit);
			instance->states[_tag_instance_orphan] = TEST_FLAG(flags, _tag_load_orphan_bit);
			instance->states[_tag_instance_postprocessed] = !TEST_FLAG(flags, _tag_load_without_postprocess_bit);
			instance->states[_tag_instance_read_only] = read_only;
			instance->checksum = checksum;
			instance->root_block.count = 1;
			instance->states[_tag_instance_loading] = true;
			instance->states[_tag_instance_marked_for_reload] = false;

			g_tag_load_tag_name = instance->name;

			if (tag_loader.load(&instance->root_block))
			{
				instance->states[_tag_instance_loading] = false;

				if (resolve_recursive_tag_references(group_tag, name, group->header_block_definition, &instance->root_block, flags))
				{
					success = true;

					if (TEST_FLAG(flags, _tag_load_for_editing_bit) && !verify_recursive_tag_block(group->header_block_definition, &instance->root_block, report_errors))
					{
						error(_error_category_tags, _error_silent, c_string_resource(0x1066).c_str(), c_string_converter(instance->name).get_wide(), c_string_converter(group->name).get_wide()); // "TAG_LOAD: WARNING fixed some invalid fields: '%s.%s'."
					}

					g_tag_load_group_name = group->name;
					g_tag_load_tag_name = instance->name;

					if (!TEST_FLAG(flags, _tag_load_without_postprocess_bit) && !group_postprocess_tag(tag_index, TEST_FLAG(flags, _tag_load_for_editing_bit)))
					{
						if (!TEST_FLAG(instance->flags, _tag_instance_suppress_errors_bit))
						{
							error(_error_category_tags, _error_silent, c_string_resource(0x1067).c_str(), c_string_converter(instance->name).get_wide(), c_string_converter(group->name).get_wide()); // "TAG_LOAD: failed to postprocess: '%s.%s'"
						}

						success = false;
					}
				}
				else
				{
					error(_error_category_tags, _error_silent, c_string_resource(0x1068).c_str(), c_string_converter(instance->name).get_wide(), c_string_converter(group->name).get_wide()); // "TAG_LOAD: corrupt tag references: '%s.%s'"
				}
			}
			else
			{
				switch (tag_loader.read_status())
				{
					case _tag_read_success:
						match_vassert(THIS_FILE, 1496, false, "read_recursive_tag_block_children failed but returned _tag_read_success");
						break;
					case _tag_read_file_error:
						error(_error_category_tags, _error_silent, c_string_resource(0x1069).c_str(), c_string_converter(instance->name).get_wide(), c_string_converter(group->name).get_wide()); // "TAG_LOAD: unexpected end of file: '%s.%s'."
						break;
					case _tag_read_field_set_mismatch:
					case _tag_read_corrupt:
						error(_error_category_tags, _error_silent, c_string_resource(0x106a).c_str(), c_string_converter(instance->name).get_wide(), c_string_converter(group->name).get_wide()); // "TAG_LOAD: invalid format or corrupt file: '%s.%s'."
						break;
					case _tag_read_out_of_memory:
						error(_error_category_tags, _error_silent, c_string_resource(0x106b).c_str(), c_string_converter(instance->name).get_wide(), c_string_converter(group->name).get_wide()); // "TAG_LOAD: out of memory loading: '%s.%s'."
						break;
					case _tag_read_postprocess_failed:
						error(_error_category_tags, _error_silent, c_string_resource(0x106c).c_str(), c_string_converter(instance->name).get_wide(), c_string_converter(group->name).get_wide()); // "TAG_LOAD: postprocess failed loading: '%s.%s'."
						break;
					case _tag_read_convert_failed:
						error(_error_category_tags, _error_silent, c_string_resource(0x106d).c_str(), c_string_converter(instance->name).get_wide(), c_string_converter(group->name).get_wide()); // "TAG_LOAD: convert old to new field set failed: '%s.%s'."
						break;
					default:
						match_unreachable(THIS_FILE, 1523);
						break;
				}
			}

			tag_group_dependencies_set_tracked_tag_index(previous_tracked_tag_index);
		}
		else
		{
			char error_message[256] = { 0 };

			switch (file_open_status)
			{
				case 1:
				case 3:
					if (!TEST_FLAG(flags, _tag_load_fail_silently_bit))
					{
						if (parent_name)
						{
							tag_group *parent_group = tag_group_get(parent_group_tag);
							char const *parent_group_name = parent_group ? parent_group->name : "unknown";

							csnzprintf(error_message, sizeof(error_message), sizeof(error_message), "TAG_LOAD: couldn't find file: '%s.%s' (child of '%s.%s').",
								name, group->name, parent_name, parent_group_name);
						}
						else
						{
							csnzprintf(error_message, sizeof(error_message), sizeof(error_message), "TAG_LOAD: couldn't find file: '%s.%s'.", name, group->name);
						}
					}
					record_missing_tag(group, name);
					break;
				case 4:
					csnzprintf(error_message, sizeof(error_message), sizeof(error_message), "TAG_LOAD: tag was the wrong version: '%s.%s'.", name, group->name);
					break;
				case 5:
					csnzprintf(error_message, sizeof(error_message), sizeof(error_message), "TAG_LOAD: invalid header or corrupt file: '%s.%s'.", name, group->name);
					break;
				default:
					match_unreachable(THIS_FILE, 1567);
					break;
			}

			if (error_message[0])
			{
				error(_error_category_tags, _error_silent, error_message);
			}
		}

		g_tag_load_group_name = NULL;
		g_tag_load_tag_name = NULL;
		tag_files_flush();
		g_tag_load_depth--;
	}

	return success;
}

bool tag_exists(unsigned long group_tag, char const *name)
{
	return tag_file_exists(group_tag, name);
}

bool tag_save(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);
	tag_group *group = tag_group_get(instance->group_tag);
	bool success = false;

	match_vassert(THIS_FILE, 1611, !instance->states[_tag_instance_failed_to_load], "!instance->failed_to_load");
	match_assert(THIS_FILE, 1612, group);

	instance->states[_tag_instance_read_only] = tag_file_read_only(instance->group_tag, instance->name);
	if (!instance->states[_tag_instance_read_only])
	{
		if (tag_file_new(group->group_tag, instance->name))
		{
			long file_offset = 0;

			if (group->prepare_to_save_tag)
			{
				group->prepare_to_save_tag(tag_index);
			}

			if (write_recursive_tag_block(&instance->root_block, &file_offset))
			{
				if (tag_file_current_checksum(&instance->checksum))
				{
				}
				else
				{
					error(_error_category_tags, _error_silent, c_string_resource(0x106e).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(group->name).get_wide()); // "failed to retrieve new checksum for '%s.%s'"
				}

				success = true;
			}
			else
			{
				error(_error_category_tags, _error_silent, c_string_resource(0x106f).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(group->name).get_wide()); // "failed to save '%s.%s'"
			}
		}
		else
		{
			error(_error_category_tags, _error_silent, c_string_resource(0x1070).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(group->name).get_wide()); // "failed to create new tag '%s.%s'"
		}
	}
	else
	{
		error(_error_category_tags, _error_silent, c_string_resource(0x1071).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide(), c_string_converter(group->name).get_wide()); // "cannot save the read-only tag '%s.%s'"
	}

	tag_files_flush();

	return success;
}

bool tag_rename(long tag_index, char const *new_name)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);
	bool success = false;

	if (find_tag_instance(instance->group_tag, new_name, NULL) == NONE)
	{
		tag_instance_set_name(tag_index, new_name);
		instance->states[_tag_instance_read_only] = false;
		success = true;
	}
	else
	{
		error(_error_category_tags, _error_silent, c_string_resource(0x1074).c_str(), c_string_converter(instance->name).get_wide(), c_string_converter(new_name).get_wide()); // "can't rename '%s' to '%s' because a tag with that name is already open."
	}

	return success;
}

void tag_unload(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	bool postprocessed = instance->states[_tag_instance_postprocessed];

	tag_group_dependencies_register_tag_unload(tag_index);
	tag_block_delete_all_elements_internal(&instance->root_block, postprocessed);
	tag_instance_delete(tag_index);
}

/* The tag keeps its index: it is loaded into the same instance, and the old blocks are only deleted if that worked. */
long tag_reload(unsigned long group_tag, char const *name)
{
	tag_group *group = tag_group_get(group_tag);
	long result = NONE;
	long tag_index = find_tag_instance(group_tag, name, NULL);

	if (tag_index != NONE)
	{
		tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

		if (TEST_FLAG(group->flags, _tag_group_can_be_reloaded_bit) || (!game_in_editor() && instance->states[_tag_instance_for_editing]))
		{
			tag_instance_datum old_instance = *instance;
			unsigned long flags = instance->states[_tag_instance_for_editing] ? FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit) : 0;
			bool success = tag_load_into_instance(tag_index, NONE, NULL, group_tag, name, flags);
			bool orphan = instance->states[_tag_instance_orphan];

			instance->states[_tag_instance_orphan] = true;

			if (success)
			{
				tag_block_delete_all_elements(&old_instance.root_block);
				SET_FLAG(instance->flags, _tag_instance_reloaded_bit, true);
				result = tag_index;
			}
			else
			{
				tag_block_delete_all_elements(&instance->root_block);
				*instance = old_instance;
				result = NONE;
			}

			instance->states[_tag_instance_orphan] = orphan;
			instance->states[_tag_instance_marked_for_reload] = false;
		}
	}
	else
	{
		result = tag_load(group_tag, name, 0);
	}

	return result;
}

bool tag_reprocess(unsigned long group_tag, char const *name)
{
	long tag_index = tag_load(group_tag, name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

	if (tag_index == NONE)
	{
		tag_group *group = tag_group_get(group_tag);

		error(_error_category_tags, _error_silent, c_string_resource(0x1072).c_str(), c_string_converter(name).get_wide(), c_string_converter(group ? group->name : "(null tag_group)").get_wide()); // "### BAD TAG: %s.%s"
		return true;
	}

	tag_verify(tag_index);

	bool success = tag_save(tag_index);

	tag_unload(tag_index);

	return success;
}

long tag_copy(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);
	long new_tag_index = tag_instance_new(instance->name, instance->group_tag);

	if (new_tag_index != NONE)
	{
		tag_instance_datum *new_instance = TAG_INSTANCE_GET(new_tag_index);

		tag_instance_set_name(new_tag_index, NULL);
		csmemcpy(offset_pointer(new_instance, sizeof(s_datum_header)), offset_pointer(instance, sizeof(s_datum_header)), sizeof(tag_instance_datum) - sizeof(s_datum_header));
		new_instance->name = NULL;
		new_instance->next = NONE;
		new_instance->root_block.offset_from_base_address = NONE;
		new_instance->root_block.count = 0;
		duplicate_recursive_tag_block_elements(&instance->root_block, &new_instance->root_block);
		tag_orphan(new_tag_index);
	}

	return new_tag_index;
}

void tag_orphan(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	tag_instance_set_name(tag_index, NULL);
	instance->states[_tag_instance_orphan] = true;
}

long tag_loaded(unsigned long group_tag, char const *name)
{
	long tag_index = find_tag_instance(group_tag, name, NULL);

	return tag_index;
}

long tag_loaded_exact(unsigned long group_tag, char const *name)
{
	return tag_loaded(group_tag, name);
}

bool tag_data_load(void *block_element, tag_data *data, bool fail_silently, void *address)
{
	bool success = false;

	match_assert(THIS_FILE, 1809, block_element);
	match_assert(THIS_FILE, 1810, data && data->definition);

	if (data->size > 0)
	{
		if (!address)
		{
			address = match_malloc(THIS_FILE, 1817, data->size);
		}

		if (address && tag_file_read(data->stream_position, data->size, fail_silently, address))
		{
			tag_data_definition *definition = data->definition;

			match_assert(THIS_FILE, 1824, data->offset_from_base_address==NONE || tag_data_get_address(data)==address);
			data->offset_from_base_address = tag_address_to_offset(address);

			if (tag_file_needs_byteswapping() && definition->byte_swap_data)
			{
				definition->byte_swap_data(block_element, tag_data_get_address(data), data->size);
			}

			if (definition->copy_data)
			{
				definition->copy_data(block_element, tag_data_get_address(data), tag_data_get_address(data), data->size, 0);
			}

			success = true;
		}
	}
	else
	{
		success = true;
	}

	match_assert(THIS_FILE, 1847, (data->size>0)==(data->offset_from_base_address!=NONE) || !success);

	return success;
}

void tag_data_unload(void *block_element, tag_data *data, bool free_data)
{
	match_assert(THIS_FILE, 1857, data && data->definition);
	match_assert(THIS_FILE, 1858, (data->size>0)==(data->offset_from_base_address!=NONE));

	if (free_data)
	{
		tag_data_free(data);
	}

	data->offset_from_base_address = NONE;
}

bool tag_data_resize(tag_data *data, long size)
{
	bool success = false;

	match_assert(THIS_FILE, 1874, data && data->definition);
	match_assert(THIS_FILE, 1875, (data->size>0)==(data->offset_from_base_address!=NONE));

	if (size >= 0 && size <= data->definition->maximum_size && tag_data_realloc(data, size))
	{
		success = true;
	}

	return success;
}

bool tag_data_realloc(tag_data *data, long size)
{
	bool success = false;
	void *address;

	match_assert(THIS_FILE, 1894, data);
	match_assert(THIS_FILE, 1895, data->definition);

	if (data->definition->alignment_bits)
	{
		address = debug_realloc(tag_data_get_address(data), size, data->definition->alignment_bits, THIS_FILE, 1901, "tag", g_tag_load_group_name, data->definition->name);
	}
	else
	{
		address = debug_realloc(tag_data_get_address(data), size, 0, THIS_FILE, 1905, "tag", g_tag_load_group_name, data->definition->name);
	}

	if ((size != 0) == (address != NULL))
	{
		data->size = size;
		data->offset_from_base_address = tag_address_to_offset(address);
		success = true;
	}

	return success;
}

void tag_data_free(tag_data *data)
{
	bool success;

	if (data->size <= 0)
	{
		success = true;
	}
	else
	{
		success = tag_data_realloc(data, 0);
	}

	match_assert(THIS_FILE, 1935, success);
}

void reassign_tag_data_and_memory(tag_data *dest, tag_data *src)
{
	match_assert(THIS_FILE, 1942, dest);
	match_assert(THIS_FILE, 1943, src);
	match_assert(THIS_FILE, 1944, dest != src);

	if (tag_data_get_address(dest))
	{
		match_free(THIS_FILE, 1947, tag_data_get_address(dest));
	}

	csmemcpy(dest, src, sizeof(tag_data));
	src->offset_from_base_address = NONE;
}

void tag_block_initialize(tag_block *block, tag_block_definition const *definition)
{
	match_assert(THIS_FILE, 1958, block);
	match_assert(THIS_FILE, 1959, definition);

	csmemset(block, 0, sizeof(tag_block));
	block->offset_from_base_address = NONE;
	block->definition = definition;
}

/* Deletes the elements whose bits are set. */
void tag_block_delete_elements(tag_block *block, unsigned long const *deleted_items_bit_vector)
{
	long element_index;

	match_assert(THIS_FILE, 1979, block);
	match_assert(THIS_FILE, 1980, deleted_items_bit_vector || block->count==0);

	for (element_index = block->count - 1; element_index >= 0; element_index--)
	{
		if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1985, deleted_items_bit_vector), element_index))
		{
			tag_block_delete_element(block, element_index);
		}
	}
}

void tag_block_delete_all_elements(tag_block *block)
{
	tag_block_delete_all_elements_internal(block, true);
}

static void tag_block_delete_all_elements_internal(tag_block *block, bool call_delete_procedure)
{
	match_assert(THIS_FILE, 2004, block);

	if (block->count > 0)
	{
		tag_block_delete_element_range_internal(block, 0, block->count, call_delete_procedure);
	}
}

void tag_block_delete_element_range(tag_block *block, long first_index, long count)
{
	tag_block_delete_element_range_internal(block, first_index, count, true);
}

static void tag_block_delete_element_range_internal(tag_block *block, long first_index, long count, bool call_delete_procedure)
{
	match_assert(THIS_FILE, 2030, block && block->definition);
	match_assert(THIS_FILE, 2031, block->count>=0);
	match_assert(THIS_FILE, 2032, first_index>=0 && first_index<block->count);
	match_assert(THIS_FILE, 2033, count>=0 && first_index+count<=block->count);
	match_assert(THIS_FILE, 2036, block->definition->current_field_set);
	match_assert(THIS_FILE, 2037, block->definition->field_set_count < 1024);
	match_vassert(THIS_FILE, 2040, block->definition->current_field_set->field_ptr,
		csnzprintf(temporary, sizeof(temporary), "'%s' block has NULL fields", block->definition->name));

	if (block->definition->delete_block && call_delete_procedure)
	{
		for (long element_index = first_index; element_index < first_index + count; element_index++)
		{
			block->definition->delete_block(block, element_index);
		}
	}

	for (long element_index = first_index; element_index < first_index + count; element_index++)
	{
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr, tag_block_get_element(block, element_index));
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_data);
		tag_field_scan_state_add_field_type(&state, _field_tag_reference);

		while (tag_field_scan(&state))
		{
			switch (state.field->type)
			{
				case _field_block:
				{
					tag_block *child_block = (tag_block *)state.address;

					tag_block_delete_all_elements_internal(child_block, call_delete_procedure);
					break;
				}
				case _field_data:
				{
					tag_data *data = (tag_data *)state.address;

					tag_data_free(data);
					break;
				}
				case _field_tag_reference:
				{
					tag_reference *reference = (tag_reference *)state.address;

					if (reference->name)
					{
						destroy_tag_reference(reference);
					}
					break;
				}
				default:
					match_halt(THIS_FILE, 2101);
					break;
			}
		}
	}

	if (first_index + count < block->count)
	{
		csmemmove(tag_block_get_element(block, first_index), tag_block_get_element(block, first_index + count),
			(block->count - (first_index + count)) * block->definition->current_field_set->element_size);
	}

	tag_block_realloc(block, block->count - count);
}

void tag_block_delete_element(tag_block *block, long index)
{
	tag_block_delete_element_range(block, index, 1);
}

bool tag_block_resize(tag_block *block, long element_count)
{
	bool success = true;

	match_assert(THIS_FILE, 2126, block && block->definition);
	match_assert(THIS_FILE, 2127, block->count>=0);
	match_assert(THIS_FILE, 2128, element_count>=0);

	if (block->count > element_count)
	{
		tag_block_delete_element_range(block, element_count, block->count - element_count);
	}
	else if (element_count > block->definition->maximum_element_count)
	{
		error(_error_category_tags, _error_silent, c_string_resource(0x1075).c_str(), // "tag_block_resize failed %d larger then %d ('%s')"
			element_count, block->definition->maximum_element_count, c_string_converter(block->definition->maximum_element_count_string).get_wide());
		success = false;
	}
	else
	{
		long old_count = block->count;
		long element_index;

		tag_block_realloc(block, element_count);

		for (element_index = old_count; element_index < element_count; element_index++)
		{
			success = tag_block_initialize_element(block, element_index);
			if (!success)
			{
				tag_block_realloc(block, element_index);
				break;
			}
		}
	}

	return success;
}

bool tag_block_swap_elements(tag_block *block, long index0, long index1)
{
	void *temporary_element = match_malloc(THIS_FILE, 2180, block->definition->current_field_set->element_size);
	bool success = false;

	match_assert(THIS_FILE, 2183, block && block->definition);

	if (temporary_element)
	{
		void *element0 = tag_block_get_element(block, index0);
		void *element1 = tag_block_get_element(block, index1);

		csmemcpy(temporary_element, element0, block->definition->current_field_set->element_size);
		csmemcpy(element0, element1, block->definition->current_field_set->element_size);
		csmemcpy(element1, temporary_element, block->definition->current_field_set->element_size);
		match_free(THIS_FILE, 2194, temporary_element);
		success = true;
	}

	return success;
}

long tag_block_insert_element(tag_block *block, long index)
{
	void *temporary_element = match_malloc(THIS_FILE, 2206, block->definition->current_field_set->element_size);
	long new_index = NONE;

	match_assert(THIS_FILE, 2209, block && block->definition);

	if (temporary_element)
	{
		match_assert(THIS_FILE, 2213, index>=0 && index<=block->count);

		new_index = tag_block_add_element(block);
		if (new_index != NONE)
		{
			csmemcpy(temporary_element, tag_block_get_element(block, new_index), block->definition->current_field_set->element_size);
			csmemmove(
				(byte *)tag_block_get_address(block) + block->definition->current_field_set->element_size * (index + 1),
				(byte *)tag_block_get_address(block) + block->definition->current_field_set->element_size * index,
				block->definition->current_field_set->element_size * (block->count - index - 1));
			csmemcpy(tag_block_get_element(block, index), temporary_element, block->definition->current_field_set->element_size);
			new_index = index;
		}

		match_free(THIS_FILE, 2227, temporary_element);
	}

	return new_index;
}

static bool tag_block_initialize_element(tag_block *block, long index)
{
	bool success = true;
	c_tag_group_loader tag_loader(NONE, NULL, NONE, FLAG(_tag_load_for_editing_bit));

	generate_default_tag_block_element(block->definition, tag_block_get_element(block, index));
	if (tag_loader.create_block_element(block, tag_block_get_element(block, index)))
	{
		if (TEST_FLAG(block->definition->current_field_set->flags, _tag_field_set_needs_construction_bit))
		{
			tag_fields_construct(block->definition->current_field_set->field_ptr, tag_block_get_element(block, index));
		}

		if (block->definition->construct_element)
		{
			block->definition->construct_element(tag_block_get_element(block, index));
		}
	}
	else
	{
		success = false;
	}

	return success;
}

void tag_struct_construct(tag_struct_definition const *definition, void *address)
{
	if (TEST_FLAG(definition->struct_block_definition->current_field_set->flags, _tag_field_set_needs_construction_bit))
	{
		tag_fields_construct(definition->struct_block_definition->current_field_set->field_ptr, address);
	}

	if (definition->struct_block_definition->construct_element)
	{
		definition->struct_block_definition->construct_element(address);
	}
}

/* Calls the constructors of the structures in an element. */
static void tag_fields_construct(tag_field const *fields, void *address)
{
	tag_field_scan_state placement_new_scan;

	tag_field_scan_state_new(&placement_new_scan, fields, address);
	placement_new_scan.flags = FLAG(_tag_field_scan_structs_bit);
	tag_field_scan_state_add_field_type(&placement_new_scan, _field_block);
	tag_field_scan_state_add_field_type(&placement_new_scan, _field_struct);

	while (tag_field_scan(&placement_new_scan))
	{
		switch (placement_new_scan.field->type)
		{
			case _field_struct:
				tag_struct_construct((tag_struct_definition const *)placement_new_scan.field->definition, placement_new_scan.address);
				break;
			case _field_block:
				match_assert(THIS_FILE, 2299, ((const struct tag_block *)placement_new_scan.address)->count==0);
				break;
		}
	}
}

long tag_block_add_element(tag_block *block)
{
	tag_block_definition const *definition = block->definition;
	long element_index = NONE;

	match_assert(THIS_FILE, 2313, block && block->definition);

	if (block->count < definition->maximum_element_count && tag_block_realloc(block, block->count + 1))
	{
		bool success;

		element_index = block->count - 1;
		success = tag_block_initialize_element(block, element_index);
		if (!success)
		{
			block->count--;
			element_index = NONE;
		}
	}

	return element_index;
}

long tag_block_duplicate_element(tag_block *block, long index)
{
	long new_index = tag_block_add_element(block);

	if (new_index != NONE)
	{
		duplicate_recursive_tag_block(block, index, block, new_index);
	}

	return new_index;
}

/* Gives the slave block the same elements as the master block. They are told apart by their names. */
void tag_blocks_synchronize(tag_block *master_block, tag_block *slave_block)
{
	long element_index;

	match_assert(THIS_FILE, 2342, master_block->definition->current_field_set->field_ptr[0].type==_field_string);
	match_assert(THIS_FILE, 2343, slave_block->definition->current_field_set->field_ptr[0].type==_field_string);

	for (element_index = 0; element_index < master_block->count; element_index++)
	{
		char const *name = (char const *)tag_block_get_element(master_block, element_index);
		long first_index = element_index;
		long last_index = element_index;
		bool add_element = false;
		bool found = false;

		if (element_index >= slave_block->count)
		{
			add_element = true;
		}
		else
		{
			long slave_index;

			for (slave_index = element_index; slave_index < slave_block->count; slave_index++)
			{
				char const *slave_name = (char const *)tag_block_get_element(slave_block, element_index);

				if (strcmp(slave_name, name) == 0)
				{
					found = true;
					break;
				}
			}

			if (found)
			{
				last_index = slave_index;
			}
			else
			{
				add_element = true;
			}
		}

		if (element_index == master_block->count - 1)
		{
			if (found)
			{
				first_index++;
			}
			last_index = slave_block->count;
		}

		while (first_index != last_index)
		{
			tag_block_delete_element(slave_block, first_index);
			last_index--;
		}

		if (add_element)
		{
			char *slave_name;

			tag_block_insert_element(slave_block, element_index);
			slave_name = (char *)tag_block_get_element(slave_block, element_index);
			csstrnzcpy(slave_name, name, TAG_STRING_LENGTH + 1);
		}
	}
}

wchar_t *format_tag_block_element(long tag_index, tag_block *block, long element_index, wchar_t *buffer, long buffer_size)
{
	match_assert(THIS_FILE, 2420, block && buffer);

	buffer[0] = L'\0';

	if (element_index >= 0 && element_index < block->count)
	{
		tag_block_definition const *definition = block->definition;

		if (definition && definition->format_block)
		{
			definition->format_block(tag_index, block, element_index, buffer, buffer_size);
		}

		if (!buffer[0])
		{
			csnzprintf(buffer, buffer_size, L"%d. %s", element_index, c_string_converter(definition->name).get_wide());
		}
	}
	else
	{
		csnzprintf(buffer, buffer_size, L"<bad element #%d>", element_index);
	}

	return buffer;
}

bool tag_block_realloc(tag_block *block, long element_count)
{
	bool success = false;
	tag_block_definition const *definition;
	tag_field_set const *field_set;
	void *address;

	match_assert(THIS_FILE, 2451, block);
	match_assert(THIS_FILE, 2452, block->definition);
	match_assert(THIS_FILE, 2453, block->definition->current_field_set);

	definition = block->definition;
	field_set = definition->current_field_set;
	address = NULL;

	if (field_set->alignment_bits)
	{
		address = debug_realloc(tag_block_get_address(block), element_count * field_set->element_size, field_set->alignment_bits, THIS_FILE, 2462, "tag", g_tag_load_group_name, block->definition->name);
	}
	else
	{
		address = debug_realloc(tag_block_get_address(block), element_count * field_set->element_size, 0, THIS_FILE, 2466, "tag", g_tag_load_group_name, definition->name);
	}

	if ((element_count != 0) == (address != NULL))
	{
		block->count = element_count;
		block->offset_from_base_address = tag_address_to_offset(address);
		success = true;
	}

	return success;
}

void tag_block_free(tag_block *block)
{
	bool success = tag_block_realloc(block, 0);

	match_assert(THIS_FILE, 2486, success);
}

void create_tag_reference(tag_reference *reference)
{
	match_assert(THIS_FILE, 2494, reference->name==NULL);

	reference->name = tag_name_new("");
	reference->name_length = 0;
	reference->group_tag = NONE;
	reference->index = NONE;
}

/* The name belongs to the pool of names. */
void destroy_tag_reference(tag_reference *reference)
{
	if (reference->name)
	{
		tag_name_delete(reference->name);
	}

	csmemset(reference, 0, sizeof(tag_reference));
}

void reassign_tag_reference_and_memory(tag_reference *dest, tag_reference *src)
{
	match_assert(THIS_FILE, 2521, dest);
	match_assert(THIS_FILE, 2522, src);
	match_assert(THIS_FILE, 2523, dest != src);

	destroy_tag_reference(dest);
	csmemcpy(dest, src, sizeof(tag_reference));
	destroy_tag_reference(src);
}

bool reference_is_valid(tag_reference const *reference)
{
	bool valid = false;

	if (reference)
	{
		valid = tag_file_exists(reference->group_tag, reference->name);
	}

	return valid;
}

bool resolve_tag_reference(tag_reference *reference)
{
	bool success = resolve_tag_reference_internal(NONE, NULL, reference, 0);

	remove_invalid_tags();

	return success;
}

bool tag_references_match(tag_reference const *lhs, tag_reference const *rhs)
{
	bool result = false;

	match_assert(THIS_FILE, 2561, lhs);
	match_assert(THIS_FILE, 2562, rhs);

	if (lhs->group_tag == rhs->group_tag && lhs->name_length == rhs->name_length)
	{
		result = strcmp(lhs->name, rhs->name) == 0;
		match_assert(THIS_FILE, 2570, stricmp(lhs->name, rhs->name) == strcmp(lhs->name, rhs->name));
	}

	return result;
}

static bool resolve_tag_reference_internal(unsigned long parent_group_tag, char const *parent_name, tag_reference *reference, unsigned long flags)
{
	bool result = false;

	match_assert(THIS_FILE, 2585, reference);

	reference->index = NONE;

	if (reference->group_tag == NONE)
	{
		result = true;
	}
	else if (reference->name_length == 0)
	{
		match_assert(THIS_FILE, 2595, (long)strlen(reference->name) == reference->name_length);
		result = true;
	}
	else
	{
		reference->index = tag_load_internal(parent_group_tag, parent_name, reference->group_tag, reference->name, flags);
		result = reference->index != NONE;
	}

	return result;
}

void tag_field_scan_state_new(tag_field_scan_state *state, tag_field const *fields, void const *address)
{
	match_assert(THIS_FILE, 2612, fields);

	state->fields = fields;
	state->base_address = address;
	state->flags = 0;
	state->next_field_index = 0;
	state->stack_index = 0;
	state->next_offset = 0;
	state->next_cache_file_offset = 0;
	state->done = false;
	state->type_masks[0] = 0;
	state->type_masks[1] = 0;
}

void tag_field_scan_state_add_field_type(tag_field_scan_state *state, short field_type)
{
	BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2638, state->type_masks), field_type, true);
}

void tag_field_scan_state_add_all_field_types(tag_field_scan_state *state)
{
	csmemset(state->type_masks, NONE, sizeof(state->type_masks));
}

bool tag_field_scan(tag_field_scan_state *state)
{
	bool result = false;

	match_assert(THIS_FILE, 2656, !state->done);

	do
	{
		tag_field const *field = &state->fields[state->next_field_index++];
		long size;

		switch (field->type)
		{
			case _field_array_start:
				match_vassert(THIS_FILE, 2667, state->stack_index<TAG_FIELD_SCAN_STACK_SIZE, "increase TAG_FIELD_SCAN_STACK_SIZE in tag_field_scan.h");
				state->stack[state->stack_index].fields = NULL;
				state->stack[state->stack_index].field_index = (short)state->next_field_index;
				state->stack[state->stack_index].count = (short)field->definition;
				match_assert(THIS_FILE, 2671, state->stack[state->stack_index].count>0);
				state->stack_index += 1;
				break;
			case _field_array_end:
				match_assert(THIS_FILE, 2676, state->stack_index>0);
				state->stack[state->stack_index - 1].count -= 1;
				if (state->stack[state->stack_index - 1].count <= 0)
				{
					state->stack_index -= 1;
				}
				else
				{
					state->next_field_index = state->stack[state->stack_index - 1].field_index;
				}
				break;
			case _field_struct:
				if (!TEST_FLAG(state->flags, _tag_field_scan_structs_bit))
				{
					while (field->type == _field_struct)
					{
						match_vassert(THIS_FILE, 2694, state->stack_index<TAG_FIELD_SCAN_STACK_SIZE, "increase TAG_FIELD_SCAN_STACK_SIZE in tag_field_scan.h");
						state->stack[state->stack_index].fields = state->fields;
						state->stack[state->stack_index].field_index = (short)state->next_field_index;
						state->stack[state->stack_index].count = 1;
						state->stack_index += 1;

						state->fields = ((tag_struct_definition const *)field->definition)->struct_block_definition->current_field_set->field_ptr;
						state->next_field_index = 1;
						field = state->fields;
					}
				}
				break;
			case _field_terminator:
				if (state->stack_index > 0)
				{
					match_assert(THIS_FILE, 2712, state->stack[state->stack_index-1].fields!=NULL);
					match_assert(THIS_FILE, 2713, state->stack[state->stack_index-1].fields!=state->fields);
					state->fields = state->stack[state->stack_index - 1].fields;
					state->next_field_index = state->stack[state->stack_index - 1].field_index;
					state->stack_index -= 1;
					continue;
				}
				break;
		}

		state->field = field;
		state->address = state->base_address ? (byte *)state->base_address + state->next_offset : NULL;
		state->base_address_offset = state->next_offset;
		state->field_cache_file_offset = state->next_cache_file_offset;
		size = tag_field_size(field);
		state->size = size;
		state->next_offset += size;
		state->next_cache_file_offset += tag_field_cache_file_size(field);

		if (field->type == _field_terminator)
		{
			state->done = true;
			break;
		}

		if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2742, state->type_masks), field->type))
		{
			result = true;
		}
	} while (!result);

	return result;
}

long tag_block_size(tag_block const *block)
{
	tag_field_scan_state state;
	long element_index;
	long size = block->count * block->definition->current_field_set->element_size;

	match_assert(THIS_FILE, 2803, block && block->definition);

	for (element_index = 0; element_index < block->count; element_index++)
	{
		tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr, tag_block_get_element(block, element_index));
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_data);

		while (tag_field_scan(&state))
		{
			switch (state.field->type)
			{
				case _field_block:
					size += tag_block_size((tag_block const *)state.address);
					break;
				case _field_data:
					if (((tag_data const *)state.address)->offset_from_base_address != NONE)
					{
						size += ((tag_data const *)state.address)->size;
					}
					break;
			}
		}
	}

	return size;
}

long tag_size(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	return tag_block_size(&instance->root_block);
}

unsigned long tag_checksum(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	return instance->checksum;
}

bool tag_postprocess(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	if (!instance->states[_tag_instance_postprocessed])
	{
		instance->states[_tag_instance_postprocessed] = group_postprocess_tag(tag_index, false);
	}

	return instance->states[_tag_instance_postprocessed];
}

void tag_mark_for_reload(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	instance->states[_tag_instance_marked_for_reload] = true;
}

bool tag_needs_reloading(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	return instance->states[_tag_instance_marked_for_reload];
}

bool tag_read_only(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	return instance->states[_tag_instance_read_only];
}

void tag_get_path(long tag_index, char *path)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	tag_file_get_path(instance->group_tag, instance->name, path);
}

unsigned long tag_group_get_base_class(unsigned long group_tag)
{
	while (true)
	{
		tag_group *group = tag_group_get(group_tag);

		if (group)
		{
			if (group->parent_tag == NONE)
			{
				break;
			}
			else
			{
				group_tag = group->parent_tag;
			}
		}
		else
		{
			break;
		}
	}

	return group_tag;
}

unsigned long tag_groups_checksum(void)
{
	c_data_iterator<tag_instance_datum> instance_iterator;
	unsigned long result;

	crc_new(&result);

	instance_iterator.begin(tag_instances);
	while (instance_iterator.next())
	{
		tag_instance_datum *instance = instance_iterator.get_datum();

		if (!instance->states[_tag_instance_orphan])
		{
			tag_group *group = tag_group_get(instance->group_tag);

			if (TEST_FLAG(group->flags, _tag_group_is_game_critical_bit))
			{
				crc_checksum_buffer(&result, &instance->checksum, sizeof(instance->checksum));
			}
		}
	}

	return result;
}

void tag_iterator_new(tag_iterator *iterator, unsigned long key_group_tag)
{
	iterator->data_iterator.begin(tag_instances);
	iterator->key_group_tag = key_group_tag;
}

long tag_iterator_next(tag_iterator *iterator)
{
	long tag_index = NONE;

	while (iterator->data_iterator.next())
	{
		tag_instance_datum *instance = iterator->data_iterator.get_datum();

		if (tag_instance_is_accessible(instance) &&
			(iterator->key_group_tag == NONE || iterator->key_group_tag == instance->group_tag ||
			iterator->key_group_tag == instance->parent_group_tags[0] || iterator->key_group_tag == instance->parent_group_tags[1]))
		{
			tag_index = iterator->data_iterator.get_index();
			break;
		}
	}

	return tag_index;
}

void tag_groups_dump_memory(void)
{
	char file_name[512];
	FILE *dump;
	wchar_t const *directory = architect_root_directory();

	csnzprintf(file_name, sizeof(file_name), sizeof(file_name), "%S%s_tag_dump.txt", directory, scenario_get_name());
	if (fopen_s(&dump, file_name, "w") == 0)
	{
		tag_group *group;

		for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
		{
			c_data_iterator<tag_instance_datum> instance_iterator;
			long group_size = 0;
			bool found_tag = false;

			instance_iterator.begin(tag_instances);
			while (instance_iterator.next())
			{
				tag_instance_datum *instance = instance_iterator.get_datum();

				if (!instance->states[_tag_instance_orphan] && instance->group_tag == group->group_tag)
				{
					long size = tag_size(instance_iterator.get_index());

					if (!found_tag)
					{
						fprintf(dump, "\n%s\n", group->name);
						found_tag = true;
					}

					fprintf(dump, "% 80s % 12d\n", instance->name, size);
					group_size += size;
				}
			}

			if (found_tag)
			{
				fprintf(dump, "% 80s % 12d\n", "", group_size);
			}
		}

		fclose(dump);
	}
}

static void tag_load_children_recursive(unsigned long parent_group_tag, char const *parent_name, tag_block *block, unsigned long flags)
{
	tag_field_scan_state state;
	long element_index;

	for (element_index = 0; element_index < block->count; element_index++)
	{
		tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr,
			tag_block_get_element(block, element_index));
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_tag_reference);

		while (tag_field_scan(&state))
		{
			switch (state.field->type)
			{
				case _field_block:
					tag_load_children_recursive(parent_group_tag, parent_name, (tag_block *)state.address, flags);
					break;
				case _field_tag_reference:
				{
					tag_reference_definition const *definition = (tag_reference_definition const *)state.field->definition;

					if (!TEST_FLAG(definition->flags, _tag_reference_non_resolving_bit))
					{
						resolve_tag_reference_internal(parent_group_tag, parent_name, (tag_reference *)state.address, flags);
					}
					break;
				}
			}
		}
	}
}

void tag_load_children(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	tag_load_children_recursive(instance->group_tag, instance->name, &instance->root_block, 0);
}

/* ---------- private code */

static void tag_on_fatal_error(void)
{
	if (g_tag_load_tag_name && g_tag_load_group_name)
	{
		error(_error_category_tags, _error_silent, c_string_resource(0x1076).c_str(), c_string_converter(g_tag_load_tag_name).get_wide(), c_string_converter(g_tag_load_group_name).get_wide()); // "TAG_LOAD: fatal error while loading '%s.%s'"
	}
}

/* The tags with the same name are a list; the hash table knows the first one. */
static long find_first_tag_instance(char const *name)
{
	long tag_index = NONE;
	char const *search_name = (char const *)constant_pool_find(tag_group_globals.tag_names, name);

	if (search_name)
	{
		char const *instance_name = tag_group_globals.tag_instance_hash_table.find(search_name, &tag_index);

		if (instance_name)
		{
			tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

			match_assert(THIS_FILE, 2999, strcmp(instance_name, search_name) == 0);
		}
	}

	return tag_index;
}

static long tag_instance_get_next(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);
	long next = instance->next;

	return next;
}

static bool tag_instance_is_accessible(tag_instance_datum const *instance)
{
	return !instance->states[_tag_instance_failed_to_load] && !instance->states[_tag_instance_orphan];
}

static long find_tag_instance(unsigned long group_tag, char const *name, long *out_failed_tag_index)
{
	long loop_count = 0;
	long k_max_loop_count = 1024;
	long result = NONE;
	long failed_tag_index = NONE;
	long tag_index;

	for (tag_index = find_first_tag_instance(name); tag_index != NONE; tag_index = tag_instance_get_next(tag_index))
	{
		tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

		if (instance->group_tag == group_tag)
		{
			if (tag_instance_is_accessible(instance))
			{
				result = tag_index;
				break;
			}
			else
			{
				failed_tag_index = tag_index;
			}
		}

		loop_count++;
		match_assert(THIS_FILE, 3049, loop_count < k_max_loop_count);
	}

	if (out_failed_tag_index)
	{
		*out_failed_tag_index = failed_tag_index;
	}

	return result;
}

static bool group_postprocess_tag(long tag_index, bool for_editing)
{
	tag_group *group = tag_group_get(tag_get_group_tag(tag_index));
	bool success = true;

	while (group && success)
	{
		/* the loader has postprocessed the header block of the tag's own group */
		if (group->child_count > 0 && group->header_block_definition->postprocess_block)
		{
			success = success && group->header_block_definition->postprocess_block(tag_index, tag_get(NONE, tag_index), for_editing);
		}

		if (group->postprocess_tag)
		{
			success = success && group->postprocess_tag(tag_index, for_editing);
		}

		group = tag_group_get(group->parent_tag);
	}

	return success;
}

long tag_field_size(tag_field const *field)
{
	long size = 0;

	switch (field->type)
	{
		case _field_pad:
		case _field_skip:
			size = (long)field->definition;
			break;
		case _field_useless_pad:
			size = 0;
			break;
		case _field_struct:
			size = ((tag_struct_definition const *)field->definition)->struct_block_definition->current_field_set->element_size;
			break;
		default:
			size = tag_field_type_definitions[field->type].size;
			break;
	}

	return size;
}

/* The size of the padding that is only in the file. */
long tag_field_useless_padding_size(tag_field const *field)
{
	long size = 0;

	switch (field->type)
	{
		case _field_useless_pad:
			size = (long)field->definition;
			break;
	}

	return size;
}

/* Blocks, references and data are smaller in the game. */
long tag_field_cache_file_size(tag_field const *field)
{
	long size = 0;

	switch (field->type)
	{
		case _field_block:
			size = 2 * sizeof(long);
			break;
		case _field_data:
			size = 2 * sizeof(long);
			break;
		case _field_tag_reference:
			size = 2 * sizeof(long);
			break;
		default:
			size = tag_field_size(field);
			break;
	}

	return size;
}

char const *tag_field_type_name(long field_type)
{
	match_assert(THIS_FILE, 3202, IN_RANGE(field_type, 0, NUMBER_OF_TAG_FIELD_TYPES-1));

	return tag_field_type_names[field_type];
}

void const *tag_field_type_byte_swap_codes(long field_type)
{
	match_assert(THIS_FILE, 3209, IN_RANGE(field_type, 0, NUMBER_OF_TAG_FIELD_TYPES-1));

	return tag_field_type_definitions[field_type].byte_swap_codes;
}

bool duplicate_recursive_tag_block_elements(tag_block const *source_block, tag_block *destination_block)
{
	long first_destination_index = destination_block->count;
	bool success;

	match_assert(THIS_FILE, 3251, source_block);

	success = tag_block_resize(destination_block, first_destination_index + source_block->count);
	if (success)
	{
		long element_index;

		for (element_index = 0; element_index < source_block->count; element_index++)
		{
			if (!duplicate_recursive_tag_block(source_block, element_index, destination_block, first_destination_index + element_index))
			{
				success = false;
				break;
			}
		}
	}

	return success;
}

bool duplicate_recursive_tag_block(tag_block const *source_block, long source_index, tag_block *destination_block, long destination_index)
{
	tag_block_definition const *definition = source_block->definition;
	bool success = true;
	void const *source_element = tag_block_get_element(source_block, source_index);
	void *destination_element = tag_block_get_element(destination_block, destination_index);
	tag_field_scan_state source;
	tag_field_scan_state destination;

	match_assert(THIS_FILE, 3227, source_block->definition==destination_block->definition);

	tag_field_scan_state_new(&source, definition->current_field_set->field_ptr, source_element);
	tag_field_scan_state_add_all_field_types(&source);
	tag_field_scan_state_new(&destination, definition->current_field_set->field_ptr, destination_element);
	tag_field_scan_state_add_all_field_types(&destination);

	while (tag_field_scan(&source))
	{
		tag_field_scan(&destination);
		match_assert(THIS_FILE, 3236, source.field->type==destination.field->type);
		tag_field_copy(source.field, destination.address, source.address);
	}

	return success;
}

void tag_block_move(tag_block *destination_block, tag_block *source_block)
{
	match_assert(THIS_FILE, 3276, destination_block->count==0);
	match_assert(THIS_FILE, 3277, destination_block->offset_from_base_address==NONE);

	csmemcpy(destination_block, source_block, sizeof(tag_block));
	source_block->offset_from_base_address = NONE;
	source_block->count = 0;
}

static void verify_recursive_tag_block_useless_padding(tag_block const *block)
{
	c_tag_block_stripper stripper(block);
	long element_index;

	stripper.strip_fields();

	for (element_index = 0; element_index < block->count; element_index++)
	{
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr,
			(byte *)tag_block_get_address(block) + element_index * block->definition->current_field_set->element_size);
		tag_field_scan_state_add_field_type(&state, _field_block);

		while (tag_field_scan(&state))
		{
			switch (state.field->type)
			{
				case _field_block:
					verify_recursive_tag_block_useless_padding((tag_block const *)state.address);
					break;
			}
		}
	}
}

bool tag_verify(long tag_index)
{
	tag_block *block = tag_get_root_block(tag_index);

	verify_recursive_tag_block_useless_padding(block);

	return true;
}

void tags_verify_all(void)
{
	tag_iterator iterator;
	long tag_index = NONE;

	tag_iterator_new(&iterator, NONE);
	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		tag_verify(tag_index);
	}
}

static bool resolve_recursive_tag_references(unsigned long parent_group_tag, char const *parent_name, tag_block_definition const *definition, tag_block *block, unsigned long flags)
{
	bool success = true;

	if (!TEST_FLAG(flags, _tag_load_without_children_bit))
	{
		long element_index;

		for (element_index = 0; element_index < block->count; element_index++)
		{
			tag_field_scan_state state;

			tag_field_scan_state_new(&state, definition->current_field_set->field_ptr,
				(byte *)tag_block_get_address(block) + element_index * definition->current_field_set->element_size);
			tag_field_scan_state_add_field_type(&state, _field_block);
			tag_field_scan_state_add_field_type(&state, _field_tag_reference);

			while (tag_field_scan(&state))
			{
				match_assert(THIS_FILE, 3309, state.field);

				switch (state.field->type)
				{
					case _field_block:
						if (editor_should_resolve_block_references(state.field))
						{
							if (resolve_recursive_tag_references(parent_group_tag, parent_name, (tag_block_definition const *)state.field->definition, (tag_block *)state.address, flags))
							{
							}
							else
							{
								success = false;
							}
						}
						break;
					case _field_tag_reference:
						if (editor_should_resolve_tag_reference(state.field))
						{
							if (resolve_recursive_tag_reference(parent_group_tag, parent_name, (tag_reference_definition const *)state.field->definition, (tag_reference *)state.address, flags))
							{
							}
							else
							{
								success = false;
							}
						}
						break;
					default:
						match_halt(THIS_FILE, 3343);
						break;
				}
			}
		}
	}

	return success;
}

/* A part of a colour is a number from 0 to 1. */
static bool verify_color_component(real *value, char const *field_name, long component_string_id)
{
	bool valid = true;

	if (!valid_real(*value))
	{
		valid = false;
	}

	if (valid)
	{
		if (*value < 0.0f)
		{
			valid = false;
			*value = 0.0f;
		}
		else if (*value > 1.0f)
		{
			valid = false;
			*value = 1.0f;
		}
	}

	if (!valid)
	{
		*value = 1.0f;
		error(_error_category_tags, _error_silent, c_string_resource(0x143f).c_str(), c_string_resource(component_string_id).c_str(), c_string_converter(field_name).get_wide());
	}

	return valid;
}

static bool verify_recursive_tag_block(tag_block_definition const *definition, tag_block *block, bool report_errors)
{
	bool success = true;
	long element_index;

	for (element_index = 0; element_index < block->count; element_index++)
	{
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, definition->current_field_set->field_ptr,
			(byte *)tag_block_get_address(block) + element_index * definition->current_field_set->element_size);
		tag_field_scan_state_add_all_field_types(&state);

		while (tag_field_scan(&state))
		{
			switch (state.field->type)
			{
				case _field_string:
				case _field_long_string:
				{
					char *string = (char *)state.address;
					unsigned long maximum_length = state.field->type == _field_long_string ? TAG_FILE_NAME_LENGTH : TAG_STRING_LENGTH;

					if (csstrnlen(string, maximum_length) == maximum_length && string[maximum_length])
					{
						if (report_errors)
						{
							error(_error_category_tags, _error_silent, c_string_resource(0x1077).c_str(), c_string_converter(state.field->name).get_wide()); // "fixed corrupt tag string field (%s)."
						}
						string[maximum_length] = '\0';
						success = false;
					}

					bool found_character = false;
					for (short character_index = strlen(string) - 1; character_index >= 0; character_index--)
					{
						if (string[character_index] < 0 || !isprint((byte)string[character_index]))
						{
							string[character_index] = '_';
						}

						if (isspace((byte)string[character_index]))
						{
							if (!found_character)
							{
								string[character_index] = '\0';
							}
						}
						else
						{
							found_character = true;
						}
					}
					break;
				}
				case _field_char_enum:
				case _field_enum:
				case _field_long_enum:
				{
					enum_definition const *enumeration = (enum_definition const *)state.field->definition;
					long value = tag_field_get_enum(state.field, state.address);

					if (value < 0 || value >= enumeration->count)
					{
						if (report_errors)
						{
							error(_error_category_tags, _error_silent, c_string_resource(0x1078).c_str(), c_string_converter(state.field->name).get_wide()); // "fixed corrupt tag enum field (%s)."
						}
						tag_field_set_enum(state.field, state.address, 0);
						success = false;
					}
					break;
				}
				case _field_long_flags:
				case _field_word_flags:
				case _field_byte_flags:
				{
					flags_definition const *flags = (flags_definition const *)state.field->definition;
					unsigned long value = tag_field_get_flags(state.field, state.address);

					if (!VALID_BITS(value, flags->count))
					{
						if (report_errors)
						{
							error(_error_category_tags, _error_silent, c_string_resource(0x1079).c_str(), c_string_converter(state.field->name).get_wide()); // "fixed corrupt tag flags field (%s)."
						}
						value &= MASK(flags->count);
						tag_field_set_flags(state.field, state.address, value);
						success = false;
					}
					break;
				}
				case _field_long_block_flags:
				case _field_word_block_flags:
				case _field_byte_block_flags:
				{
					tag_block_definition const *flags = (tag_block_definition const *)state.field->definition;
					unsigned long value = tag_field_get_flags(state.field, state.address);

					if (!VALID_BITS(value, flags->maximum_element_count))
					{
						if (report_errors)
						{
							error(_error_category_tags, _error_silent, c_string_resource(0x1079).c_str(), c_string_converter(state.field->name).get_wide()); // "fixed corrupt tag flags field (%s)."
						}
						value &= MASK(flags->maximum_element_count);
						tag_field_set_flags(state.field, state.address, value);
						success = false;
					}
					break;
				}
				case _field_real:
				case _field_real_fraction:
				{
					real *value = (real *)state.address;

					if (!valid_real(*value))
					{
						success = false;
					}
					break;
				}
				case _field_real_point2d:
				{
					real_point2d *point = (real_point2d *)state.address;

					if (!valid_real(point->x) || !valid_real(point->y))
					{
						success = false;
					}
					break;
				}
				case _field_real_point3d:
				{
					real_point3d *point = (real_point3d *)state.address;

					if (!valid_real(point->x) || !valid_real(point->y) || !valid_real(point->z))
					{
						success = false;
					}
					break;
				}
				case _field_real_vector2d:
				{
					real_vector2d *vector = (real_vector2d *)state.address;

					if (!valid_real(vector->i) || !valid_real(vector->j))
					{
						success = false;
					}
					break;
				}
				case _field_real_vector3d:
				{
					real_vector3d *vector = (real_vector3d *)state.address;

					if (!valid_real(vector->i) || !valid_real(vector->j) || !valid_real(vector->k))
					{
						success = false;
					}
					break;
				}
				case _field_real_quaternion:
				{
					real_quaternion *quaternion = (real_quaternion *)state.address;

					if (!valid_real(quaternion->v.i) || !valid_real(quaternion->v.j) || !valid_real(quaternion->v.k) || !valid_real(quaternion->w))
					{
						success = false;
					}
					break;
				}
				case _field_real_euler_angles2d:
				{
					real_euler_angles2d *angles = (real_euler_angles2d *)state.address;

					if (!valid_real(angles->yaw) || !valid_real(angles->pitch))
					{
						success = false;
					}
					break;
				}
				case _field_real_euler_angles3d:
				{
					real_euler_angles3d *angles = (real_euler_angles3d *)state.address;

					if (!valid_real(angles->yaw) || !valid_real(angles->pitch) || !valid_real(angles->roll))
					{
						success = false;
					}
					break;
				}
				case _field_real_plane2d:
				{
					real_plane2d *plane = (real_plane2d *)state.address;

					if (!valid_real(plane->n.i) || !valid_real(plane->n.j) || !valid_real(plane->d))
					{
						success = false;
					}
					break;
				}
				case _field_real_plane3d:
				{
					real_plane3d *plane = (real_plane3d *)state.address;

					if (!valid_real(plane->n.i) || !valid_real(plane->n.j) || !valid_real(plane->n.k) || !valid_real(plane->d))
					{
						success = false;
					}
					break;
				}
				case _field_real_rgb_color:
				{
					real_rgb_color *color = (real_rgb_color *)state.address;

					success = verify_color_component(&color->red, state.field->name, 543) && success;
					success = verify_color_component(&color->green, state.field->name, 544) && success;
					success = verify_color_component(&color->blue, state.field->name, 545) && success;
					break;
				}
				case _field_real_argb_color:
				{
					real_argb_color *color = (real_argb_color *)state.address;

					success = verify_color_component(&color->alpha, state.field->name, 0x143e) && success;
					success = verify_color_component(&color->red, state.field->name, 543) && success;
					success = verify_color_component(&color->green, state.field->name, 544) && success;
					success = verify_color_component(&color->blue, state.field->name, 545) && success;
					break;
				}
				case _field_real_hsv_color:
				{
					real_hsv_color *color = (real_hsv_color *)state.address;

					success = verify_color_component(&color->hue, state.field->name, 0x1440) && success;
					success = verify_color_component(&color->saturation, state.field->name, 0x1441) && success;
					success = verify_color_component(&color->value, state.field->name, 1804) && success;
					break;
				}
				case _field_real_ahsv_color:
				{
					real_ahsv_color *color = (real_ahsv_color *)state.address;

					success = verify_color_component(&color->alpha, state.field->name, 0x143e) && success;
					success = verify_color_component(&color->hue, state.field->name, 0x1440) && success;
					success = verify_color_component(&color->saturation, state.field->name, 0x1441) && success;
					success = verify_color_component(&color->value, state.field->name, 1804) && success;
					break;
				}
				case _field_pad:
					csmemset(state.address, 0, state.size);
					break;
				case _field_block:
					if (verify_recursive_tag_block((tag_block_definition const *)state.field->definition, (tag_block *)state.address, report_errors))
					{
					}
					else
					{
						success = false;
					}
					break;
			}
		}
	}

	return success;
}

static bool write_recursive_tag_block_children(tag_block *block, long *file_offset)
{
	tag_block_definition const *definition = block->definition;
	bool success = true;
	long element_index;

	for (element_index = 0; element_index < block->count; element_index++)
	{
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, definition->current_field_set->field_ptr,
			(byte *)tag_block_get_address(block) + element_index * definition->current_field_set->element_size);
		state.flags = FLAG(_tag_field_scan_structs_bit);
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_tag_reference);
		tag_field_scan_state_add_field_type(&state, _field_data);
		tag_field_scan_state_add_field_type(&state, _field_string_id);
		tag_field_scan_state_add_field_type(&state, _field_old_string_id);
		tag_field_scan_state_add_field_type(&state, _field_struct);

		while (tag_field_scan(&state))
		{
			switch (state.field->type)
			{
				case _field_block:
					if (write_recursive_tag_block((tag_block *)state.address, file_offset))
					{
					}
					else
					{
						success = false;
					}
					break;
				case _field_tag_reference:
					if (write_recursive_tag_reference((tag_reference *)state.address, file_offset))
					{
					}
					else
					{
						success = false;
					}
					break;
				case _field_data:
					if (write_recursive_tag_data((void *)state.base_address, (tag_data *)state.address, file_offset))
					{
					}
					else
					{
						success = false;
					}
					break;
				case _field_string_id:
				case _field_old_string_id:
					if (write_string_id((string_id *)state.address, file_offset))
					{
					}
					else
					{
						success = false;
					}
					break;
				case _field_struct:
					if (write_recursive_tag_struct((tag_struct_definition const *)state.field->definition, state.address, file_offset))
					{
					}
					else
					{
						success = false;
					}
					break;
				default:
					match_halt(THIS_FILE, 3820);
					break;
			}
		}
	}

	return success;
}

bool tag_valid_for_reload_stage(long tag_index)
{
	bool valid = false;

	switch (tag_get_reload_stage())
	{
		// not reached, but it is in the code
		break;
		case _tag_reload_stage_reloadable_groups:
		{
			tag_group *group = tag_group_get(tag_get_group_tag(tag_index));

			valid = group && TEST_FLAG(group->flags, _tag_group_can_be_reloaded_bit);
			break;
		}
		case _tag_reload_stage_all_groups:
			valid = true;
			break;
	}

	return valid;
}

static bool resolve_recursive_tag_reference(unsigned long parent_group_tag, char const *parent_name, tag_reference_definition const *definition, tag_reference *reference, unsigned long flags)
{
	bool success = false;
	long index = NONE;

	if (reference->group_tag == NONE || !reference->name_length || TEST_FLAG(flags, _tag_load_without_children_bit) || TEST_FLAG(definition->flags, _tag_reference_non_resolving_bit))
	{
		success = true;
	}
	else if (!VALID_INDEX(reference->name_length, k_tag_file_name_length) || reference->name[reference->name_length] != '\0')
	{
	}
	else
	{
		index = tag_load_internal(parent_group_tag, parent_name, reference->group_tag, reference->name, flags);
		if (index != NONE && tag_needs_reloading(index))
		{
			long new_index;

			match_warn(THIS_FILE, 3892, tag_valid_for_reload_stage(index));
			new_index = tag_group_dependencies_reload_tag(index);
			if (new_index != NONE)
			{
				index = new_index;
			}
		}

		success = true;
	}

	reference->index = index;

	return success;
}

static bool write_recursive_tag_struct(tag_struct_definition const *definition, void *address, long *file_offset)
{
	bool success = true;
	tag_block fake_struct_block;
	field_set_definition fsd;

	tag_block_initialize(&fake_struct_block, definition->struct_block_definition);
	fake_struct_block.offset_from_base_address = tag_address_to_offset(address);
	fake_struct_block.count = 1;

	fsd.signature = definition->tag;
	fsd.version = definition->struct_block_definition->field_set_count - 1;
	fsd.count = 1;
	fsd.element_size = definition->struct_block_definition->current_field_set->element_size;

	success = tag_file_write(*file_offset, sizeof(fsd), &fsd);
	*file_offset += sizeof(fsd);

	if (success)
	{
		if (TEST_FLAG(definition->struct_block_definition->current_field_set->flags, _tag_field_set_has_children_bit))
		{
			success = write_recursive_tag_block_children(&fake_struct_block, file_offset);
		}
	}
	else
	{
		error(_error_category_tags, _error_silent, c_string_resource(0x107c).c_str(), c_string_converter(definition->name).get_wide()); // "couldn't write field set header for %s inlined struct"
	}

	return success;
}

static bool write_recursive_tag_block(tag_block *block, long *file_offset)
{
	bool success = true;

	if (block->count > 0)
	{
		field_set_definition fsd;

		fsd.signature = TAG_BLOCK_FIELD_SET_SIGNATURE;
		fsd.version = block->definition->field_set_count - 1;
		fsd.count = block->count;
		fsd.element_size = block->definition->current_field_set->element_size;

		success = tag_file_write(*file_offset, sizeof(fsd), &fsd);
		*file_offset += sizeof(fsd);

		if (success)
		{
			tag_block_definition const *definition = block->definition;
			long size = block->count * definition->current_field_set->element_size;

			if (tag_file_needs_byteswapping())
			{
				byte_swap_data_explicit(definition->name, definition->current_field_set->element_size, definition->current_field_set->bsd.codes, block->count, tag_block_get_address(block));
			}

			success = tag_file_write(*file_offset, size, tag_block_get_address(block));

			if (tag_file_needs_byteswapping())
			{
				byte_swap_data_explicit(definition->name, definition->current_field_set->element_size, definition->current_field_set->bsd.codes, block->count, tag_block_get_address(block));
			}

			if (success)
			{
				*file_offset += size;

				if (!TEST_FLAG(definition->current_field_set->flags, _tag_field_set_has_children_bit) || write_recursive_tag_block_children(block, file_offset))
				{
					success = true;
				}
			}
			else
			{
				error(_error_category_tags, _error_silent, c_string_resource(0x107d).c_str(), c_string_converter(block->definition->name).get_wide()); // "couldn't write elements for %s block"
			}
		}
		else
		{
			error(_error_category_tags, _error_silent, c_string_resource(0x107e).c_str(), c_string_converter(block->definition->name).get_wide()); // "couldn't write field set header for %s block"
		}
	}

	return success;
}

static void generate_default_tag_block_element(tag_block_definition const *definition, void *element)
{
	tag_field_scan_state state;

	csmemset(element, 0, definition->current_field_set->element_size);

	tag_field_scan_state_new(&state, definition->current_field_set->field_ptr, element);
	tag_field_scan_state_add_field_type(&state, _field_char_block_index);
	tag_field_scan_state_add_field_type(&state, _field_char_block_index_custom_search);
	tag_field_scan_state_add_field_type(&state, _field_short_block_index);
	tag_field_scan_state_add_field_type(&state, _field_short_block_index_custom_search);
	tag_field_scan_state_add_field_type(&state, _field_long_block_index);
	tag_field_scan_state_add_field_type(&state, _field_long_block_index_custom_search);

	while (tag_field_scan(&state))
	{
		switch (state.field->type)
		{
			case _field_char_block_index:
			case _field_char_block_index_custom_search:
			case _field_short_block_index:
			case _field_short_block_index_custom_search:
			case _field_long_block_index:
			case _field_long_block_index_custom_search:
				tag_field_set_block_index(state.field, state.address, NONE);
				break;
		}
	}
}

void tag_reference_set(tag_reference *reference, unsigned long group_tag, char const *name)
{
	match_assert(THIS_FILE, 4127, group_tag==NONE || tag_group_get(group_tag));
	match_assert(THIS_FILE, 4128, strlen(name)<k_tag_file_name_length);
	match_assert(THIS_FILE, 4129, reference->name);

	reference->group_tag = group_tag;
	reference->name_length = strlen(name);
	if (reference->name != name)
	{
		reference->name = tag_name_new(name);
	}
}

void tag_reference_copy(tag_reference const *src, tag_reference *dst)
{
	tag_reference_set(dst, src->group_tag, src->name);
	dst->index = src->index;

	match_assert(THIS_FILE, 4147, src->group_tag == dst->group_tag);
	match_assert(THIS_FILE, 4148, src->index == dst->index);
	match_assert(THIS_FILE, 4149, src->name_length == dst->name_length);
}

static bool write_string_id(string_id *id, long *file_offset)
{
	bool success;
	char buffer[k_string_id_length];
	char *string = string_id_get_string(*id, buffer);

	match_assert(THIS_FILE, 4164, string != NULL);
	match_assert(THIS_FILE, 4165, 0 == strlen(""));

	if (string && strlen(string) > 0)
	{
		success = tag_file_write(*file_offset, strlen(string), string);
		*file_offset += strlen(string);
	}
	else
	{
		success = true;
	}

	return success;
}

static bool write_recursive_tag_reference(tag_reference *reference, long *file_offset)
{
	bool success;

	match_assert(THIS_FILE, 4186, reference->name);
	match_assert(THIS_FILE, 4187, reference->name_length<k_tag_file_name_length);
	match_vassert(THIS_FILE, 4189, reference->name_length==strlen(reference->name),
		csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "can't change a tag reference name or group without calling tag_reference_set()"));

	if (reference->name_length > 0)
	{
		success = tag_file_write(*file_offset, reference->name_length + 1, reference->name);
		*file_offset += reference->name_length + 1;
	}
	else
	{
		success = true;
	}

	return success;
}

static bool write_recursive_tag_data(void *block_element, tag_data *data, long *file_offset)
{
	bool success = true;

	if (data->size > 0)
	{
		tag_data_definition *data_definition = data->definition;

		match_assert(THIS_FILE, 4215, data_definition);
		match_vassert(THIS_FILE, 4217, data->offset_from_base_address != NONE, csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "can't write data that hasn't been loaded"));

		if (tag_file_needs_byteswapping() && data_definition->byte_swap_data)
		{
			data_definition->byte_swap_data(block_element, tag_data_get_address(data), data->size);
		}

		success = tag_file_write(*file_offset, data->size, tag_data_get_address(data));

		if (tag_file_needs_byteswapping() && data_definition->byte_swap_data)
		{
			data_definition->byte_swap_data(block_element, tag_data_get_address(data), data->size);
		}

		*file_offset += data->size;
	}

	return success;
}

/* Finds out how to swap the bytes of the elements, and what is special about them. */
static void build_byte_swap_codes_for_block_definition(tag_block_definition *block_definition)
{
	unsigned long field_set_index;

	for (field_set_index = 0; field_set_index < block_definition->field_set_count; field_set_index++)
	{
		tag_field_set *field_set = &block_definition->field_sets[field_set_index];

		match_assert(THIS_FILE, 4334, field_set->field_ptr==field_set->original_fields || field_set->field_ptr==field_set->runtime_combined_fields);

		if (!field_set->bsd.codes)
		{
			bool has_children = false;
			bool has_structs = false;
			bool needs_construction = false;
			bool has_old_string_ids = false;
			bool has_useless_padding = false;
			long useless_padding_size = 0;
			bool shrinks_in_cache_file = false;
			byte_swap_code temporary_codes[MAXIMUM_FIELD_BYTE_SWAP_CODES];
			short code_index = 0;
			tag_field const *fields = field_set->field_ptr;
			short field_index = 0;

			temporary_codes[code_index] = _begin_bs_array;
			code_index++;
			temporary_codes[code_index] = 1;
			code_index++;

			do
			{
				byte_swap_code const *field_codes;
				short field_code_index;

				match_assert(THIS_FILE, 4357, fields[field_index].type>=0 && fields[field_index].type<NUMBER_OF_TAG_FIELD_TYPES);

				field_codes = tag_field_type_definitions[fields[field_index].type].byte_swap_codes;
				for (field_code_index = 0; field_codes[field_code_index]; field_code_index++)
				{
					match_assert(THIS_FILE, 4366, code_index<MAXIMUM_FIELD_BYTE_SWAP_CODES);
					temporary_codes[code_index] = field_codes[field_code_index];
					code_index++;
				}

				switch (fields[field_index].type)
				{
					case _field_useless_pad:
						has_useless_padding = true;
						useless_padding_size += tag_field_useless_padding_size(&fields[field_index]);
						break;
					case _field_array_start:
					case _field_pad:
					case _field_skip:
						match_assert(THIS_FILE, 4386, code_index<MAXIMUM_FIELD_BYTE_SWAP_CODES);
						temporary_codes[code_index] = (byte_swap_code)fields[field_index].definition;
						code_index++;
						break;
					case _field_old_string_id:
						has_old_string_ids = true;
						// something that the build of 2007 leaves empty; and now like the new ones
						do
						{
						} while (0);
					case _field_string_id:
						has_children = true;
						break;
					case _field_tag_reference:
						has_children = true;
						shrinks_in_cache_file = true;
						break;
					case _field_data:
						has_children = true;
						shrinks_in_cache_file = true;
						break;
					case _field_block:
						match_vassert(THIS_FILE, 4410, fields[field_index].definition,
							csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "definition '%s' of block field '%s' is NULL", fields[field_index].name, block_definition->name));
						match_assert(THIS_FILE, 4411, fields[field_index].definition != block_definition);
						build_byte_swap_codes_for_block_definition((tag_block_definition *)fields[field_index].definition);
						has_children = true;
						has_useless_padding = has_useless_padding || TEST_FLAG(((tag_block_definition const *)fields[field_index].definition)->current_field_set->flags, _tag_field_set_has_useless_padding_bit);
						shrinks_in_cache_file = true;
						break;
					case _field_struct:
					{
						tag_block_definition *struct_block_definition;

						match_vassert(THIS_FILE, 4423, fields[field_index].definition,
							csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "definition '%s' of struct field '%s' is NULL", fields[field_index].name, block_definition->name));
						struct_block_definition = ((tag_struct_definition const *)fields[field_index].definition)->struct_block_definition;
						match_assert(THIS_FILE, 4427, struct_block_definition != block_definition);
						build_byte_swap_codes_for_block_definition(struct_block_definition);
						match_assert(THIS_FILE, 4430, struct_block_definition->current_field_set->bsd.codes);
						temporary_codes[code_index] = _extern_bs_definition;
						code_index++;
						temporary_codes[code_index] = (byte_swap_code)&struct_block_definition->current_field_set->bsd;
						code_index++;
						has_children = true;
						has_structs = true;
						needs_construction = needs_construction || struct_block_definition->construct_element ||
							TEST_FLAG(struct_block_definition->current_field_set->flags, _tag_field_set_needs_construction_bit);
						has_useless_padding = has_useless_padding || TEST_FLAG(struct_block_definition->current_field_set->flags, _tag_field_set_has_useless_padding_bit);
						shrinks_in_cache_file = shrinks_in_cache_file || TEST_FLAG(struct_block_definition->current_field_set->flags, _tag_field_set_shrinks_in_cache_file_bit);
						if (TEST_FLAG(struct_block_definition->current_field_set->flags, _tag_field_set_has_useless_padding_bit))
						{
							useless_padding_size += struct_block_definition->current_field_set->useless_padding_size;
						}
						break;
					}
				}
			} while (fields[field_index++].type != _field_terminator);

			if (has_children)
			{
				field_set->flags |= FLAG(_tag_field_set_has_children_bit);
			}

			if (has_structs)
			{
				field_set->flags |= FLAG(_tag_field_set_has_structs_bit);
			}

			if (needs_construction)
			{
				field_set->flags |= FLAG(_tag_field_set_needs_construction_bit);
			}

			if (has_old_string_ids)
			{
				field_set->flags |= FLAG(_tag_field_set_has_old_string_ids_bit);
			}

			if (has_useless_padding)
			{
				field_set->flags |= FLAG(_tag_field_set_has_useless_padding_bit);
			}

			field_set->useless_padding_size = useless_padding_size;

			{
				byte_swap_code *allocated_codes = (byte_swap_code *)match_malloc(THIS_FILE, 4463, code_index * sizeof(byte_swap_code));

				if (allocated_codes)
				{
					csmemcpy(allocated_codes, temporary_codes, code_index * sizeof(byte_swap_code));
					field_set->bsd.codes = allocated_codes;
					byte_swap_data_explicit(block_definition->name, field_set->element_size, field_set->bsd.codes, 1, NULL);
					field_set->bsd.verified = true;
				}
				else
				{
					error(_error_category_tags, _error_silent, c_string_resource(0x1082).c_str()); // "couldn't allocate memory for tag block definition byte swapping codes"
				}
			}

			if (field_set_index == block_definition->field_set_count - 1 && shrinks_in_cache_file)
			{
				long saved_size;
				tag_field_scan_state scan_state;

				SET_FLAG(field_set->flags, _tag_field_set_shrinks_in_cache_file_bit, true);

				saved_size = 0;
				tag_field_scan_state_new(&scan_state, field_set->field_ptr, NULL);
				tag_field_scan_state_add_field_type(&scan_state, _field_block);
				tag_field_scan_state_add_field_type(&scan_state, _field_data);
				tag_field_scan_state_add_field_type(&scan_state, _field_tag_reference);
				tag_field_scan_state_add_field_type(&scan_state, _field_pad);

				while (tag_field_scan(&scan_state))
				{
					switch (scan_state.field->type)
					{
						case _field_block:
							saved_size += sizeof(tag_block) - 2 * sizeof(long);
							break;
						case _field_data:
							saved_size += sizeof(tag_data) - 2 * sizeof(long);
							break;
						case _field_tag_reference:
							saved_size += sizeof(tag_reference) - 2 * sizeof(long);
							break;
						case _field_pad:
							if (scan_state.field->id == 'algn')
							{
								saved_size += tag_field_size(scan_state.field);
							}
							break;
					}
				}

				field_set->cache_file_element_size = align_up(field_set->element_size - saved_size, field_set->alignment_bits);
			}
			else
			{
				field_set->cache_file_element_size = field_set->element_size;
			}
		}
	}
}

static void destroy_group_parents(void)
{
	tag_group *group;

	for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
	{
		if (group->parent_tag != NONE && group->child_count == 0)
		{
			unsigned long field_set_index;

			for (field_set_index = 0; field_set_index < group->header_block_definition->field_set_count; field_set_index++)
			{
				if (group->header_block_definition->field_sets[field_set_index].runtime_combined_fields)
				{
					match_free(THIS_FILE, 4544, group->header_block_definition->field_sets[field_set_index].runtime_combined_fields);
					group->header_block_definition->field_sets[field_set_index].runtime_combined_fields = NULL;
					group->header_block_definition->field_sets[field_set_index].field_ptr = group->header_block_definition->field_sets[field_set_index].original_fields;
				}
			}
		}
	}
}


/* A tag begins with the fields of its parents: give the groups without children the fields of the whole chain. */
static void build_group_parents(void)
{
	for (tag_group *group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
	{
		tag_group *parent_group = tag_group_get(group->parent_tag);

		while (parent_group)
		{
			match_assert(THIS_FILE, 4575, parent_group->child_count<MAXIMUM_CHILDREN_PER_TAG);
			parent_group->child_tags[parent_group->child_count] = group->group_tag;
			parent_group->child_count++;
			parent_group = tag_group_get(parent_group->parent_tag);
		}
	}

	for (tag_group *group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
	{
		unsigned long field_set_index;

		for (field_set_index = 0; field_set_index < group->header_block_definition->field_set_count; field_set_index++)
		{
			if (group->parent_tag != NONE && group->child_count == 0)
			{
				tag_chain_element tag_chain[MAXIMUM_TAGS_PER_TAG_CHAIN];
				short tag_chain_size = 0;
				long total_field_count = 0;
				long total_element_size = 0;
				long parent_field_set_index = field_set_index;
				tag_group *parent_group = group;
				tag_field_set *field_set = &group->header_block_definition->field_sets[field_set_index];
				while (parent_group)
				{
					tag_field_scan_state state;

					match_assert(THIS_FILE, 4610, parent_group->header_block_definition);

					tag_field_scan_state_new(&state, field_set->field_ptr, NULL);
					while (tag_field_scan(&state))
					{
					}

					tag_chain[tag_chain_size].field_count = state.next_field_index - 1;
					total_field_count += tag_chain[tag_chain_size].field_count;
					total_element_size += field_set->element_size;
					tag_chain[tag_chain_size].group = parent_group;
					if (parent_field_set_index == NONE)
					{
						parent_field_set_index = 0;
					}
					tag_chain[tag_chain_size].field_set_index = parent_field_set_index;
					tag_chain_size += 1;
					match_assert(THIS_FILE, 4637, tag_chain_size<=MAXIMUM_TAGS_PER_TAG_CHAIN);

					parent_group = tag_group_get(parent_group->parent_tag);
					parent_field_set_index = field_set->parent_version;
					if (parent_group)
					{
						if (!VALID_INDEX(parent_field_set_index, parent_group->header_block_definition->field_set_count))
						{
							match_vassert(THIS_FILE, 4647, false, "parent tag version outside valid range");
							parent_field_set_index = parent_group->header_block_definition->field_set_count - 1;
						}
						field_set = &parent_group->header_block_definition->field_sets[parent_field_set_index];
					}
				}

				byte *combined_fields = (byte *)match_malloc(THIS_FILE, 4658, (total_field_count + 1) * sizeof(tag_field));
				if (combined_fields)
				{
					byte *next_combined_field = combined_fields;
					unsigned long flags = 0;
					short tag_chain_index;

					for (tag_chain_index = tag_chain_size - 1; tag_chain_index >= 0; tag_chain_index--)
					{
						tag_chain_element const *element = &tag_chain[tag_chain_index];
						long size = element->field_count * sizeof(tag_field);
						tag_field_set const *element_field_set = &element->group->header_block_definition->field_sets[element->field_set_index];

						csmemcpy(next_combined_field, element_field_set->field_ptr, size);
						next_combined_field += size;
						flags |= element_field_set->flags;
					}

					match_assert(THIS_FILE, 4682, (struct tag_field *)next_combined_field-(struct tag_field *)combined_fields==total_field_count);

					tag_field *terminator = (tag_field *)next_combined_field;
					csmemset(terminator, 0, sizeof(tag_field));
					terminator->type = _field_terminator;

					tag_field_set *combined_field_set = &group->header_block_definition->field_sets[field_set_index];

					combined_field_set->flags |= flags;
					combined_field_set->runtime_combined_fields = (tag_field *)combined_fields;
					combined_field_set->field_ptr = combined_field_set->runtime_combined_fields;
					combined_field_set->element_size = total_element_size;
				}
			}
		}
	}
}

static void build_group_byte_swap_codes(void)
{
	tag_group *group;

	for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
	{
		if (group->header_block_definition && !group->byte_swap_codes_built)
		{
			build_byte_swap_codes_for_block_definition(group->header_block_definition);
			group->byte_swap_codes_built = true;
		}
	}
}

static void destroy_group_byte_swap_codes(void)
{
	tag_group *group;

	for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
	{
		if (group->header_block_definition)
		{
			destroy_byte_swap_codes_for_block_definition(group->header_block_definition);
		}
	}
}

static void destroy_byte_swap_codes_for_block_definition(tag_block_definition *block_definition)
{
	unsigned long field_set_index;

	for (field_set_index = 0; field_set_index < block_definition->field_set_count; field_set_index++)
	{
		tag_field_set *field_set = &block_definition->field_sets[field_set_index];
		tag_field const *fields = field_set->field_ptr;
		long field_index = 0;

		for (field_index = 0; fields[field_index].type != _field_terminator; field_index++)
		{
			match_assert(THIS_FILE, 4745, fields[field_index].type>=0 && fields[field_index].type<NUMBER_OF_TAG_FIELD_TYPES);

			switch (fields[field_index].type)
			{
				case _field_block:
					match_assert(THIS_FILE, 4750, fields[field_index].definition != block_definition);
					destroy_byte_swap_codes_for_block_definition((tag_block_definition *)fields[field_index].definition);
					break;
				case _field_struct:
					match_assert(THIS_FILE, 4755, ((const struct tag_struct_definition *)fields[field_index].definition)->struct_block_definition != block_definition);
					destroy_byte_swap_codes_for_block_definition(((tag_struct_definition const *)fields[field_index].definition)->struct_block_definition);
					break;
			}
		}

		if (field_set->bsd.codes)
		{
			match_free(THIS_FILE, 4764, (void *)field_set->bsd.codes);
			field_set->bsd.codes = NULL;
		}
	}
}

static void verify_group_field_definitions(void)
{
	tag_group *group;

	for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
	{
		if (group->header_block_definition)
		{
			verify_block_field_definitions(group->header_block_definition);
		}
	}
}

static void verify_block_field_definitions(tag_block_definition const *block)
{
	unsigned long field_set_index;

	match_assert(THIS_FILE, 4789, block);
	match_assert(THIS_FILE, 4790, block->name);
	match_assert(THIS_FILE, 4791, block->maximum_element_count>=0);
	match_assert(THIS_FILE, 4792, block->current_field_set>=block->field_sets && block->current_field_set<block->field_sets+block->field_set_count);

	for (field_set_index = 0; field_set_index < block->field_set_count; field_set_index++)
	{
		tag_field_set const *field_set = &block->field_sets[field_set_index];
		tag_field const *field;

		match_assert(THIS_FILE, 4799, field_set->element_size>=0);
		match_assert(THIS_FILE, 4800, field_set->alignment_bits>=0 && field_set->alignment_bits<=CHAR_BITS);
		match_assert(THIS_FILE, 4801, address_is_aligned(field_set->element_size, field_set->alignment_bits));
		match_assert(THIS_FILE, 4802, field_set->field_ptr);

		for (field = block->current_field_set->field_ptr; field->type != _field_terminator; field++)
		{
			switch (field->type)
			{
				case _field_char_enum:
				case _field_enum:
				case _field_long_enum:
				{
					enum_definition const *definition = (enum_definition const *)field->definition;
					short string_index;

					match_vassert(THIS_FILE, 4816, definition, "no definition specified for enum field.");
					match_assert(THIS_FILE, 4817, definition->count>=0);

					for (string_index = 0; string_index < definition->count; string_index++)
					{
						if (!definition->strings[string_index])
						{
							error(_error_category_tags, _error_silent, c_string_resource(0x1083).c_str(), c_string_converter(field->name).get_wide(), c_string_converter(block->name).get_wide()); // "enum field '%s' in block '%s' doesn't have enough strings"
						}
					}
					break;
				}
				case _field_long_flags:
				case _field_word_flags:
				case _field_byte_flags:
				{
					flags_definition const *definition = (flags_definition const *)field->definition;
					short string_index;

					match_vassert(THIS_FILE, 4840, definition, "no definition specified for flags field.");

					switch (field->type)
					{
						case _field_long_flags: match_assert(THIS_FILE, 4844, definition->count>=0 && definition->count<=LONG_BITS); break;
						case _field_word_flags: match_assert(THIS_FILE, 4845, definition->count>=0 && definition->count<=SHORT_BITS); break;
						case _field_byte_flags: match_assert(THIS_FILE, 4846, definition->count>=0 && definition->count<=CHAR_BITS); break;
					}

					for (string_index = 0; string_index < definition->count; string_index++)
					{
						if (!definition->strings[string_index])
						{
							error(_error_category_tags, _error_silent, c_string_resource(0x1084).c_str(), c_string_converter(field->name).get_wide(), c_string_converter(block->name).get_wide()); // "flags field '%s' in block '%s' doesn't have enough strings"
						}
					}
					break;
				}
				case _field_long_block_flags:
				case _field_word_block_flags:
				case _field_byte_block_flags:
				{
					tag_block_definition const *definition = (tag_block_definition const *)field->definition;

					match_vassert(THIS_FILE, 4868, definition, "no definition specified for flags field.");

					switch (field->type)
					{
						case _field_long_block_flags: match_assert(THIS_FILE, 4872, definition->maximum_element_count>=0 && definition->maximum_element_count<=LONG_BITS); break;
						case _field_word_block_flags: match_assert(THIS_FILE, 4873, definition->maximum_element_count>=0 && definition->maximum_element_count<=SHORT_BITS); break;
						case _field_byte_block_flags: match_assert(THIS_FILE, 4874, definition->maximum_element_count>=0 && definition->maximum_element_count<=CHAR_BITS); break;
					}
					break;
				}
				case _field_tag_reference:
				{
					tag_reference_definition const *definition = (tag_reference_definition const *)field->definition;

					match_vassert(THIS_FILE, 4884, definition, "no definition specified for tag reference field.");
					match_assert(THIS_FILE, 4885, VALID_BITS(definition->flags, NUMBER_OF_TAG_GROUP_TAG_REFERENCE_FLAGS));

					if (definition->group_tag != NONE)
					{
						match_vassert(THIS_FILE, 4889, tag_group_get(definition->group_tag), "this tag likely needs to get added to tag_group_list.h");
						match_assert(THIS_FILE, 4890, definition->group_tags==NULL);
					}
					else if (definition->group_tags)
					{
						unsigned long const *group_tag;

						for (group_tag = definition->group_tags; *group_tag != NONE; group_tag++)
						{
							match_assert(THIS_FILE, 4898, tag_group_get(*group_tag));
						}
					}
					break;
				}
				case _field_block:
					match_vassert(THIS_FILE, 4911, field->definition, "no definition specified for block field.");
					verify_block_field_definitions((tag_block_definition const *)field->definition);
					break;
				case _field_data:
				{
					tag_data_definition const *definition = (tag_data_definition const *)field->definition;

					match_vassert(THIS_FILE, 4920, definition, "no definition specified for tag_data field.");
					match_assert(THIS_FILE, 4921, definition->name);
					match_assert(THIS_FILE, 4922, VALID_BITS(definition->flags, NUMBER_OF_TAG_DATA_DEFINITION_FLAGS));
					match_assert(THIS_FILE, 4923, definition->alignment_bits>=0 && definition->alignment_bits<=CHAR_BITS);
					match_assert(THIS_FILE, 4924, definition->maximum_size>0);
					break;
				}
				case _field_char_block_index:
				case _field_char_block_index_custom_search:
				case _field_short_block_index:
				case _field_short_block_index_custom_search:
				case _field_long_block_index:
				case _field_long_block_index_custom_search:
					match_vassert(THIS_FILE, 4936, field->definition, "no definition specified for block index field.");
					break;
				case _field_array_start:
				case _field_pad:
				case _field_skip:
					match_assert(THIS_FILE, 4944, (long)field->definition>0);
					break;
				case _field_explanation:
					match_vassert(THIS_FILE, 4950, field->definition, "no definition specified for explanation field.");
					break;
				default:
					match_vassert(THIS_FILE, 4956, field->type>=0 && field->type<NUMBER_OF_TAG_FIELD_TYPES, "possibly missing _field_terminator");
					break;
			}
		}
	}
}

tag_group *tag_group_get_next(tag_group const *group)
{
	tag_group *next_group = NULL;

	if (temporary_tag_group_count > 0)
	{
		if (group)
		{
			long group_index;

			for (group_index = 0; group_index < temporary_tag_group_count; group_index++)
			{
				if (temporary_tag_groups[group_index] == group)
				{
					if (group_index + 1 < temporary_tag_group_count)
					{
						next_group = temporary_tag_groups[group_index + 1];
					}
					else
					{
						group = NULL;
					}
					break;
				}
			}
		}
		else
		{
			next_group = temporary_tag_groups[0];
		}
	}

	if (!next_group)
	{
		if (group)
		{
			short group_index;

			for (group_index = 0; group_index < NUMBEROF(tag_groups) - 1; group_index++)
			{
				if (tag_groups[group_index] == group)
				{
					bool replaced;

					do
					{
						long temporary_group_index;

						group_index = group_index + 1;
						next_group = tag_groups[group_index];
						replaced = false;
						for (temporary_group_index = 0; temporary_group_index < temporary_tag_group_count; temporary_group_index++)
						{
							if (temporary_tag_groups[temporary_group_index] && next_group && temporary_tag_groups[temporary_group_index]->group_tag == next_group->group_tag)
							{
								replaced = true;
								break;
							}
						}
					} while (replaced);
					break;
				}
			}
		}
		else
		{
			next_group = tag_groups[0];
		}
	}

	return next_group;
}

tag_group *tag_group_get(unsigned long group_tag)
{
	tag_group *result = NULL;

	if (group_tag != NONE)
	{
		tag_group *group;

		if (tag_group_globals.tag_groups_sorted && temporary_tag_group_count == 0)
		{
			tag_group **found_group = (tag_group **)bsearch((void const *)group_tag, tag_groups, NUMBER_OF_TAG_GROUPS, sizeof(tag_group *), tag_group_search_compare);

			if (found_group)
			{
				result = *found_group;
			}
		}
		else
		{
			for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
			{
				if (group->group_tag == group_tag)
				{
					result = group;
					break;
				}
			}
		}
	}

	return result;
}

static void tag_instance_hash_table_remove(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);
	bool found = false;
	tag_instance_datum *previous_instance = NULL;
	long list_index;

	match_assert(THIS_FILE, 5978, instance->name != NULL);

	for (list_index = find_first_tag_instance(instance->name); list_index != NONE; list_index = tag_instance_get_next(list_index))
	{
		if (tag_index == list_index)
		{
			if (previous_instance)
			{
				previous_instance->next = instance->next;
			}
			else if (instance->next == NONE)
			{
				bool remove_success = tag_group_globals.tag_instance_hash_table.remove(instance->name);

				match_assert(THIS_FILE, 5998, remove_success);
			}
			else
			{
				bool set_data_success = tag_group_globals.tag_instance_hash_table.set_data(instance->name, &instance->next);

				match_assert(THIS_FILE, 6005, set_data_success);
			}

			found = true;
			break;
		}

		previous_instance = TAG_INSTANCE_GET(list_index);
	}

	match_assert(THIS_FILE, 6015, found);
}

static void tag_instance_hash_table_add(long index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(index);
	bool success;

	match_assert(THIS_FILE, 6030, instance);
	match_assert(THIS_FILE, 6031, instance->name);

	instance->next = find_first_tag_instance(instance->name);
	match_assert(THIS_FILE, 6034, index != instance->next);

	if (instance->next != NONE)
	{
		success = tag_group_globals.tag_instance_hash_table.set_data(instance->name, &index);
	}
	else
	{
		match_assert(THIS_FILE, 6042, NULL == tag_group_globals.tag_instance_hash_table.find(instance->name, NULL));
		success = tag_group_globals.tag_instance_hash_table.add(instance->name, &index);
	}

	match_vassert(THIS_FILE, 6046, success, "failed to add a new instance, perhaps hash table is out of memory");
}

static void tag_instance_set_name(long tag_index, char const *name)
{
	char buffer[1024];
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	if (instance->name)
	{
		csstrnzcpy(buffer, instance->name, sizeof(buffer));
		tag_instance_hash_table_remove(tag_index);
		tag_name_delete(instance->name);
		instance->name = NULL;
	}

	if (name)
	{
		instance->name = tag_name_new(name);
		tag_instance_hash_table_add(tag_index);
	}
	else
	{
		instance->next = NONE;
		instance->name = NULL;
	}
}

long tag_instance_new(char const *name, unsigned long group_tag)
{
	long tag_index;
	bool shared = false;
	long shared_index = NONE;

	if (g_debug_tag_instances)
	{
		error(_error_category_tags, _error_silent, c_string_resource(0x108b).c_str(), tag_instances->actual_count, c_string_converter(name).get_wide(), c_string_converter(tag_group_get(group_tag)->name).get_wide()); // "creating (% 5d) %s.%s"
	}

	if (tag_group_globals.all_your_base_are_belong_to_shared)
	{
		shared = true;
	}
	else if (tag_group_globals.shared_tags)
	{
		s_shared_tag_key key;
		s_shared_tag const *shared_tag;

		key.group_tag = group_tag;
		key.name = name;
		shared_tag = (s_shared_tag const *)bsearch_s(&key, tag_group_globals.shared_tags->tags, tag_group_globals.shared_tags->count, sizeof(s_shared_tag), shared_tag_search_compare, NULL);
		if (shared_tag)
		{
			shared = true;
			shared_index = shared_tag->tag_index;
			match_assert(THIS_FILE, 6149, shared_index!=NONE);
		}
	}

	if (shared)
	{
		if (shared_index != NONE)
		{
			tag_index = datum_new_at_index(tag_instances, shared_index);
			match_assert(THIS_FILE, 6158, tag_index==shared_index);
		}
		else
		{
			long index;

			tag_index = NONE;
			for (index = 0; index < MAXIMUM_TAG_INSTANCES && tag_index == NONE; index++)
			{
				tag_index = datum_new_at_absolute_index(tag_instances, DATUM_INDEX_TO_ABSOLUTE_INDEX(index + FIRST_SHARED_TAG_INSTANCE_INDEX));
			}
		}
	}
	else
	{
		tag_index = datum_new(tag_instances);
	}

	if (tag_index != NONE)
	{
		tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

		datum_clear(instance, sizeof(tag_instance_datum));
		tag_instance_set_name(tag_index, name);
	}

	return tag_index;
}

static void tag_instance_delete(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	if (g_debug_tag_instances)
	{
		tag_group *group = tag_group_get(instance->group_tag);

		// the first text is given as an object, not as a pointer, as in remove_invalid_tags()
		error(_error_category_tags, _error_silent, c_string_resource(0x108c).c_str(), tag_instances->actual_count, // "deleting (% 5d) %s.%s"
			instance->name ? c_string_resource(instance->name) : c_string_resource(0x108d), // "<NULL>"
			group ? c_string_converter(group->name).get_wide() : c_string_resource(0x108d).c_str());
	}

	if (instance->name)
	{
		tag_instance_set_name(tag_index, NULL);
	}

	datum_delete(tag_instances, tag_index);
}

#else

/* ---------- code */

#endif // TAG_BUILD

void tag_load_missing_tags_reset(void)
{
#ifdef TAG_BUILD
	reset_missing_tags();
#endif
}

void tag_load_missing_tags_report(void)
{
#ifdef TAG_BUILD
	report_missing_tags();
#endif
}

#ifdef TAG_BUILD

void *tag_block_get_element(tag_block const *block, long index)
{
	match_assert(THIS_FILE, 5110, block);

	return tag_block_get_element_with_size(block, index, block->definition->current_field_set->element_size);
}

#endif

void *tag_data_get_pointer(tag_data const *data, long offset, long size)
{
	match_assert(THIS_FILE, 5138, size>=0);
	match_assert(THIS_FILE, 5139, offset>=0 && offset+size<=data->size);

	return (byte *)tag_data_get_address(data) + offset;
}

#ifdef TAG_BUILD

/* Goes through all loaded tags to tell to which one a block belongs. */
static long find_tag_block_parent_tag(tag_block const *block)
{
	class c_block_in_tag_finder
	{
	public:
		c_block_in_tag_finder(tag_block const *block) :
			m_block(block)
		{
		}

		bool find(long tag_index) const
		{
			return block_has_tag_block(tag_get_root_block(tag_index));
		}

	private:
		bool block_has_tag_block(tag_block *block) const
		{
			bool found = block == m_block;

			if (!found && block->offset_from_base_address != NONE)
			{
				tag_field_scan_state state;
				long count;

				tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr, tag_block_get_address(block));
				tag_field_scan_state_add_field_type(&state, _field_block);
				count = block->count;

				while (!found && tag_field_scan(&state))
				{
					if (state.field->type == _field_block)
					{
						long element_index;

						for (element_index = 0; !found && element_index < count; element_index++)
						{
							long offset = element_index * block->definition->current_field_set->element_size;
							tag_block *child_block = (tag_block *)offset_pointer(state.address, offset);

							if (child_block == m_block)
							{
								found = true;
							}
							else
							{
								found = block_has_tag_block(child_block);
							}
						}
					}
				}
			}

			return found;
		}

		tag_block const *m_block;
	};

	c_block_in_tag_finder tag_block_finder(block);
	tag_iterator iterator;
	long tag_index = NONE;

	tag_iterator_new(&iterator, NONE);
	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		if (tag_block_finder.find(tag_index))
		{
			break;
		}
	}

	return tag_index;
}

#endif

void tag_address_set_base(void *address, long size)
{
	match_assert(THIS_FILE, 5228, address);
	match_assert(THIS_FILE, 5229, size>=0);

	g_tag_base_address = address_from_pointer(address);
	g_tag_base_size = size;
}

long tag_address_to_offset(void const *address)
{
	long offset = NONE;

	if (address)
	{
		offset = address_from_pointer(address) - g_tag_base_address;
	}

	return offset;
}

void *tag_block_get_element_with_size(tag_block const *block, long index, long element_size)
{
	match_assert(THIS_FILE, 5281, block);
	match_assert(THIS_FILE, 5282, block->count>=0);
#ifdef TAG_BUILD
	match_assert(THIS_FILE, 5287, block->definition && block->definition->current_field_set && block->definition->current_field_set->element_size==element_size);
#endif

	if (index == 0 && block->count == 0)
	{
#ifdef TAG_BUILD
		error(_error_silent, c_string_resource(0x1085).c_str());
#else
		error(_error_silent, "asked for index=0 with block->count=0");
#endif
		return NULL;
	}

#ifdef TAG_BUILD
	if (index < 0 || index >= block->count)
	{
		if (!is_debugger_present())
		{
			long tag_index = find_tag_block_parent_tag(block);
			tag_instance_datum *result = NULL;

			if (tag_index != NONE)
			{
				result = TAG_INSTANCE_GET(tag_index);
			}

			match_vassert(THIS_FILE, 5318, false,
				csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "#%d is not a valid %s index in [#0, #%d) in tag '%s.%s'",
					index, block->definition ? block->definition->name : "<unknown>", block->count,
					result ? result->name : "<unknown>", result ? tag_group_get(result->group_tag)->name : ""));
			return NULL;
		}
		else
		{
			match_vassert(THIS_FILE, 5331, false,
				csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "#%d is not a valid %s index in [#0, #%d)",
					index, tag_block_get_name(block), block->count));
			return NULL;
		}
	}
#else
	match_vassert(THIS_FILE, 5331, index >= 0 && index < block->count,
		csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "#%d is not a valid %s index in [#0, #%d)",
			index, tag_block_get_name(block), block->count));
#endif

	match_assert(THIS_FILE, 5339, tag_block_get_address(block));

	void *result = (byte *)tag_block_get_address(block) + index * element_size;

	match_assert(THIS_FILE, 5344, result);

	return result;
}

static char const *tag_block_get_name(tag_block const *block)
{
	char const *block_name = "";

#ifdef TAG_BUILD
	block_name = block->definition->name;
#else
	block_name = "<unknown>";
#endif

	return block_name;
}

#ifdef DEBUG
void *tag_block_get_range_with_size(tag_block const *block, long index, long count, long element_size)
{
	void *address = tag_block_get_element_with_size(block, index, element_size);

	if (count > 1 && index + count > block->count)
	{
#ifdef TAG_BUILD
		if (!is_debugger_present())
		{
			long tag_index = find_tag_block_parent_tag(block);
			tag_instance_datum *instance = NULL;

			if (tag_index != NONE)
			{
				instance = TAG_INSTANCE_GET(tag_index);
			}

			match_vassert(THIS_FILE, 5379, false,
				csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "[#%d, #%d) is not a valid %s index in [#0, #%d) in tag '%s.%s'",
					index, index + count, block->definition ? block->definition->name : "<unknown>", block->count,
					instance ? instance->name : "<unknown>", instance ? tag_group_get(instance->group_tag)->name : ""));
		}
		else
#endif
		{
			match_vassert(THIS_FILE, 5389, false,
				csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "[#%d, #%d) is not a valid %s range in [#0, #%d)",
					index, index + count, tag_block_get_name(block), block->count));
		}
	}

	return address;
}
#endif

void *tag_block_get_element_within_range_with_size(tag_block const *block, long offset_index, long base_index, long count, long element_size)
{
	char const *block_definition_name = "<unknown>";

	match_assert(THIS_FILE, 5407, block);
	match_assert(THIS_FILE, 5408, block->count>=0);
#ifdef TAG_BUILD
	match_assert(THIS_FILE, 5411, block->definition && block->definition->current_field_set->element_size==element_size);

	if (block->definition)
	{
		block_definition_name = block->definition->name;
	}
#endif

	match_vassert(THIS_FILE, 5428, offset_index >= 0 && offset_index < count,
		csnzprintf(temporary, sizeof(temporary), sizeof(temporary), "#%d is not a valid index in range [#0, #%d) embedded at #%d in [#0, #%d) block '%s'",
			offset_index, count, base_index, block->count, block_definition_name));

	return tag_block_get_element_with_size(block, base_index + offset_index, element_size);
}

void string_id_convert_string(char *string)
{
	for (char *character = string; *character; character++)
	{
		if (*character >= 'A' && *character <= 'Z')
		{
			*character -= 'A';
			*character += 'a';
		}

		if (*character == ' ' || *character == '-')
		{
			*character = '_';
		}
	}
}

#ifdef TAG_BUILD

void string_id_get_pointers(char ***strings, long *count)
{
	*strings = string_id_globals.ascii_strings;
	*count = string_id_globals.count;
}

static void string_id_initialize(void)
{
	string_id_globals.ascii_strings = (char **)match_malloc(THIS_FILE, 5487, k_maximum_string_ids * sizeof(char *));
	match_malloc_assert(THIS_FILE, 5488, string_id_globals.ascii_strings != NULL);
	string_id_globals.ascii_storage = (char *)match_malloc(THIS_FILE, 5490, k_maximum_string_id_storage);
	match_malloc_assert(THIS_FILE, 5491, string_id_globals.ascii_storage != NULL);
	string_id_globals.hash_table.create("string id globals", 2 * k_maximum_string_ids, k_maximum_string_ids,
		string_hash_table_hash_function, string_hash_table_compare_function, THIS_FILE, 5500, g_normal_allocation);

	string_id_reset();
}

static void string_id_dispose(void)
{
	if (string_id_globals.ascii_strings)
	{
		match_free(THIS_FILE, 5512, string_id_globals.ascii_strings);
	}

	if (string_id_globals.ascii_storage)
	{
		match_free(THIS_FILE, 5517, string_id_globals.ascii_storage);
	}

	if (string_id_globals.hash_table.created())
	{
		string_id_globals.hash_table.dispose(THIS_FILE, 5522);
	}
}

void string_id_reset(void)
{
	csmemset(string_id_globals.ascii_strings, 0, k_maximum_string_ids * sizeof(char *));
	string_id_globals.count = 0;
	csmemset(string_id_globals.ascii_storage, 0, k_maximum_string_id_storage);
	string_id_globals.ascii_storage_index = 0;
	string_id_globals.hash_table.reset();

	make_constant_strings();
}

char *string_id_get_string(string_id id, char *buffer)
{
	unsigned long index = STRING_ID_INDEX(id);
	char *result = NULL;

	match_assert(THIS_FILE, 5549, buffer != NULL);

	csmemset(buffer, 0, k_string_id_length);
	buffer[0] = '\0';

	if (index > 0 && index < string_id_globals.count)
	{
		csstrnzcpy(buffer, string_id_globals.ascii_strings[index], k_string_id_length);
		result = buffer;
	}
	else if (index == 0)
	{
		result = buffer;
	}

	return result;
}

char const *string_id_get_string_const(string_id id)
{
	unsigned long index = STRING_ID_INDEX(id);
	char const *text = NULL;

	if (index >= 0 && index < string_id_globals.count)
	{
		text = string_id_globals.ascii_strings[index];
	}

	return text;
}

string_id string_id_exists(char const *in_string)
{
	char string[k_string_id_length];
	string_id result;
	char const *found_string;

	csstrnzcpy(string, in_string, sizeof(string));
	string_id_convert_string(string);

	result = _string_id_invalid;
	found_string = string_id_globals.hash_table.find(string, &result);
	if (!found_string)
	{
		match_assert(THIS_FILE, 5600, _string_id_invalid == result);
	}

	return result;
}

/* The numbers of the constant strings are known to the code. */
static void make_constant_strings(void)
{
	long constant_index;

	string_id_new("");

	for (constant_index = 0; constant_index < NUMBEROF(g_constant_string_id_table); constant_index++)
	{
		string_id id = string_id_new(g_constant_string_id_table[constant_index].string);

		match_assert(THIS_FILE, 5618, id==g_constant_string_id_table[constant_index].id);
	}
}

string_id string_id_new(char const *in_string)
{
	char string[k_string_id_length];
	string_id result;

	csstrnzcpy(string, in_string, sizeof(string));
	string_id_convert_string(string);

	result = string_id_exists(string);
	if (result == _string_id_invalid)
	{
		unsigned long new_length;

		if (string_id_globals.count >= k_maximum_string_ids)
		{
			match_vassert(THIS_FILE, 5640, false, "maximum string ids exceeded");
			goto finish;
		}

		if (string_id_globals.count < 0)
		{
			match_vassert(THIS_FILE, 5646, false, "invalid string count");
			goto finish;
		}

		match_assert(THIS_FILE, 5650, 0 == strlen(""));

		new_length = strlen(string);
		match_vassert(THIS_FILE, 5655, new_length + 1 > new_length && string_id_globals.ascii_storage_index + new_length + 1 > string_id_globals.ascii_storage_index,
			"s_length + 1 > s_length && string_id_globals.ascii_storage_index + s_length + 1 > string_id_globals.ascii_storage_index");

		if (string_id_globals.ascii_storage_index + strlen(string) + 1 > k_maximum_string_id_storage)
		{
			match_vassert(THIS_FILE, 5659, false, "maximum string storage exceeded");
			goto finish;
		}

		{
			unsigned long s_length;
			char *stored_string;
			unsigned long copy_length;
			bool success;

			result = (string_id)string_id_globals.count;
			string_id_globals.ascii_strings[string_id_globals.count] = string_id_globals.ascii_storage + string_id_globals.ascii_storage_index;
			string_id_globals.count++;
			s_length = strlen(string);
			stored_string = string_id_globals.ascii_storage + string_id_globals.ascii_storage_index;
			copy_length = MIN(s_length + 1, k_maximum_string_id_storage - string_id_globals.ascii_storage_index);
			csstrnzcpy(string_id_globals.ascii_storage + string_id_globals.ascii_storage_index, string, copy_length);
			string_id_globals.ascii_storage_index += s_length + 1;

			result = STRING_ID_BUILD(s_length, result);
			success = string_id_globals.hash_table.add(stored_string, &result);
			match_assert(THIS_FILE, 5680, success);
		}
	}

finish:
	return result;
}

bool string_id_is_string(string_id id, char const *string)
{
	bool result = false;

	if (id != _string_id_invalid)
	{
		string_id other_id = string_id_exists(string);

		result = id == other_id;
	}

	return result;
}

unsigned int string_id_length(string_id id)
{
	unsigned int length = (unsigned long)id >> STRING_ID_INDEX_BITS;

	return length;
}

#else

bool string_id_load_strings(s_cache_file_header *header)
{
	bool success = true;

	g_string_id_buffers_offset = header->string_id_buffers_offset;
	g_string_id_count = header->string_id_count;

	if (success)
	{
		long offset = header->string_id_index_offset;
		long read_count = cache_file_round_up_read_size(header->string_id_count * sizeof(long));

		match_assert(THIS_FILE, 5742, read_count < sizeof(g_string_id_index_buffer));
		success = cache_file_blocking_read(NONE, offset, read_count, g_string_id_index_buffer);
	}

	if (success)
	{
		long offset = header->string_id_data_offset;
		long read_count = cache_file_round_up_read_size(header->string_id_data_count);

		match_assert(THIS_FILE, 5757, read_count < sizeof(g_string_id_storage));
		cache_file_blocking_read(NONE, offset, read_count, g_string_id_storage);
	}

	return success;
}

string_id string_id_exists(char const *string)
{
	string_id id = _string_id_invalid;
	long count = g_string_id_count;
	long index;
	char local_string[k_string_id_length];
	char cache_file_string[k_string_id_length];

	csstrnzcpy(local_string, string, sizeof(local_string));
	string_id_convert_string(local_string);

	for (index = 0; index < count; index++)
	{
		string_id_read_from_cache_file(index, cache_file_string);
		if (strcmp(local_string, cache_file_string) == 0)
		{
			id = STRING_ID_BUILD(strlen_debug(local_string), index);
			break;
		}
	}

	return id;
}

static void string_id_read_from_cache_file(unsigned long index, char *string)
{
	long storage_index;

	match_assert(THIS_FILE, 5803, index >= 0);
	match_assert(THIS_FILE, 5804, index < g_string_id_count);

#ifdef DEBUG
	csmemset(string, 0, k_string_id_length);
#endif
	storage_index = g_string_id_index_buffer[index];
	match_assert(THIS_FILE, 5815, (storage_index >= 0)&& (storage_index < k_maximum_string_id_storage));
	csstrnzcpy(string, &g_string_id_storage[storage_index], k_string_id_length);
}

char *string_id_get_string(string_id id, char *buffer)
{
	unsigned long index = STRING_ID_INDEX(id);

	csmemset(buffer, 0, k_string_id_length);
	match_vwarn(THIS_FILE, 5888, index < g_string_id_count, "string id out of range");
	if (index < g_string_id_count)
	{
		string_id_read_from_cache_file(index, buffer);
	}

	return buffer;
}

char const *string_id_get_string_const(string_id id)
{
	unsigned long index = STRING_ID_INDEX(id);
	char const *text = NULL;

	if (index >= 0 && index < g_string_id_count)
	{
		text = string_id_get_from_cache_file(index);
	}

	return text;
}

static char const *string_id_get_from_cache_file(unsigned long index)
{
	long storage_index;
	char const *text;

	match_assert(THIS_FILE, 5775, index >= 0);
	match_assert(THIS_FILE, 5776, index < g_string_id_count);

	storage_index = g_string_id_index_buffer[index];
	match_assert(THIS_FILE, 5782, (storage_index >= 0)&& (storage_index < k_maximum_string_id_storage));
	text = &g_string_id_storage[storage_index];

	return text;
}

#endif

bool c_old_string_id::is_string(char const *string) const
{
	return m_id != _string_id_invalid && m_id == string_id_exists(string);
}

char const *c_old_string_id::get_string() const
{
	return string_id_get_string_const(m_id);
}

#ifdef TAG_BUILD

void c_old_string_id::set_string(char const *string)
{
	m_id = string_id_new(string);
}

#endif
