/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/animation_id.h"
#include "animations/animation_search_path_iterator.h"
#ifdef TAG_BUILD
#include "animations/animation_compute_orientations.h"
#include "animations/codecs/animation_codecs.h"
#include "animations/codecs/compression_tools.h"
#endif
#include "animations/codecs/quantized_data_types.h"
#include "cache/animation_cache.h"
#include "cache/cache_files.h"
#ifdef TAG_BUILD
#include "geometry/geometry_block.h"
#endif
#include "cseries/cseries_errors.h"
#ifdef TAG_BUILD
#include "cseries/debug_memory.h"
#endif
#include "cseries/profile.h"
#ifdef TAG_BUILD
#include "math/integer_math.h"
#endif
#include "math/random_math.h"
#include "math/real_math.h"
#ifdef TAG_BUILD
#include "memory/array.h"
#include "memory/static_arrays.h"
#endif
#include "models/render_model_definitions.h"
#ifdef TAG_BUILD
#include "networking/tools/remote_command.h"
#include "tag_files/files.h"
#endif
#include "tag_files/string_ids.h"
#ifdef TAG_BUILD
#include "tag_files/tag_field_scan.h"
#endif
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef TAG_BUILD
#include "toolbox/tag_helpers.h"
#endif

#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\animations\\animation_definitions.cpp"

#ifdef TAG_BUILD

enum
{
	k_current_animation_codec_pack = 6,
	k_animation_alignment = 16,
	k_animation_alignment_mask = k_animation_alignment - 1,
	k_maximum_shared_animation_block_size = 0x8000,
	k_max_error_string_length = 131072
};

#endif // TAG_BUILD

/* ---------- macros */

#define NODE_FLAGS_SIZE_IN_BYTES(node_count) (BIT_VECTOR_SIZE_IN_LONGS(node_count) * sizeof(unsigned long) * k_total_orientation_components)

/* ---------- types */

#ifdef TAG_BUILD

struct string_list
{
	long count;
	char const **strings;
};

struct animation_graph_node_v0
{
	c_old_string_id name;
	short next_sibling_node_index;
	short first_child_node_index;
	short parent_node_index;
	short pad;
	unsigned long flags;
	real_vector3d base_vector;
	real range;
	real z_pos;
};

struct s_effect_event_v0
{
	short effect_index;
	short frame_index;
	string_id marker_name;
};

struct s_object_space_node_data_v0
{
	short node_index;
	word component_flags;
	real_orientation orientation;
};

struct model_animation_v0
{
	string_id name;
	char animation_type;
	char frame_info_type;
	char blend_screen_index;
	byte node_count;
	short frame_count;
	short frame_size;
	unsigned long node_list_checksum;
	word pad;
	word playback_flags;
	byte internal_flags;
	byte production_flags;
	byte static_node_flags_data_size;
	byte animated_node_flags_data_size;
	real weight;
	short loop_frame_index;
	short maximum_random_start_frame_index;
	short next_animation_index;
	char desired_compression_setting;
	char current_compression_setting;
	long unused_a[3];
	long unused_b[3];
	long unused_c[3];
	short movement_data_size;
	short default_data_size;
	long uncompressed_data_size;
	long compressed_data_size;
	tag_data animation_tag_data;
	tag_block frame_events; /* s_frame_event */
	tag_block sound_events; /* s_sound_event */
	unsigned long production_checksum;
};

struct model_animation_v1
{
	string_id name;
	unsigned long node_list_checksum;
	unsigned long production_checksum;
	char animation_type;
	char frame_info_type;
	char blend_screen_index;
	byte node_count;
	short frame_count;
	byte internal_flags;
	byte production_flags;
	word playback_flags;
	char desired_compression_setting;
	char current_compression_setting;
	real weight;
	short loop_frame_index;
	short maximum_random_start_frame_index;
	short runtime_parent_animation_index;
	short next_animation_index;
	tag_data animation_tag_data;
	tag_block frame_events; /* s_frame_event */
	tag_block sound_events; /* s_sound_event */
	c_animation_data_sizes data_sizes;
	unsigned long import_checksum;
};

struct model_animation_v2
{
	string_id name;
	unsigned long node_list_checksum;
	unsigned long production_checksum;
	unsigned long import_checksum;
	char animation_type;
	char frame_info_type;
	char blend_screen_index;
	byte node_count;
	short frame_count;
	byte internal_flags;
	byte production_flags;
	word playback_flags;
	char desired_compression_setting;
	char current_compression_setting;
	real weight;
	short loop_frame_index;
	short maximum_random_start_frame_index;
	short runtime_parent_animation_index;
	short next_animation_index;
	tag_data animation_tag_data;
	c_animation_data_sizes data_sizes;
	tag_block frame_events; /* s_frame_event */
	tag_block sound_events; /* s_sound_event */
	tag_block effect_events; /* s_effect_event */
	tag_block object_space_nodes; /* s_object_space_node_data_v0 */
};

struct model_animation_v3
{
	string_id name;
	unsigned long node_list_checksum;
	unsigned long production_checksum;
	unsigned long import_checksum;
	char animation_type;
	char frame_info_type;
	char blend_screen_index;
	byte node_count;
	short frame_count;
	byte internal_flags;
	byte production_flags;
	word playback_flags;
	char desired_compression_setting;
	char current_compression_setting;
	real weight;
	long parent_graph_index;
	short parent_graph_block_index;
	word parent_graph_block_offset;
	short parent_graph_starting_index;
	short private_loop_frame_index;
	short runtime_parent_animation_index;
	short next_animation_index;
	tag_data animation_tag_data;
	c_animation_data_sizes data_sizes;
	tag_block frame_events; /* s_frame_event */
	tag_block sound_events; /* s_sound_event */
	tag_block effect_events; /* s_effect_event */
	tag_block object_space_nodes; /* s_object_space_node_data */
};

class c_animation_graph_resources_v0
{
public:
	tag_reference parent_tag_reference;
	tag_block node_list; /* animation_graph_node */
	long pad;
	tag_block sound_references; /* animation_graph_sound_reference */
	tag_block blend_screens; /* s_animation_blend_screen */
	tag_block animations; /* c_model_animation */
	word flags;
	short compression_codec_version;
	long unused[8];
};

class c_animation_graph_resources_v1
{
public:
	tag_reference parent_tag_reference;
	byte inheritance_flags;
	byte flags;
	short compression_codec_version;
	tag_block node_list; /* animation_graph_node */
	tag_block sound_references; /* animation_graph_sound_reference */
	tag_block blend_screens; /* s_animation_blend_screen */
	tag_block animations; /* c_model_animation */
};

#endif // TAG_BUILD

/* ---------- prototypes */

static void set_left_arm_node_flags_recursive(c_model_animation_graph *graph, long node_index);

#ifdef TAG_BUILD
static bool convert_animation_graph_node_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool convert_effect_event_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool convert_model_animation_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool convert_model_animation_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool convert_model_animation_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool convert_model_animation_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool convert_animation_graph_resources_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool convert_animation_graph_resources_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static long align_animation_data_offset(long offset);
char const *string_list_get_string(string_list const *list, short index);
static void animation_cache_block_construct(void *element);
static void animation_cache_block_delete_element(tag_block *block, long element_index);
static char *damage_region_block_format(long tag_index, tag_block *block, long element_index, char *string, long string_size);
static char *damage_direction_block_format(long tag_index, tag_block *block, long element_index, char *string, long string_size);
static long play_animation_on_player(long tag_index, __int64 field_offset);
static bool model_animation_graph_postprocess(long tag_index, bool for_editing);
static bool model_animation_graph_prepare_to_save(long tag_index);
static bool model_animation_graph_postprocess_for_sync(long tag_index, c_tag_file_cache_writer *tag_file_cache_writer);
static void append_animation_data(byte **destination, void const *source, long size);
static void sort_named_block(tag_block *block);
static void increment_animation_subgraphs(tag_block *block, long element_index);
static void inherit_named_block(tag_block const *src, tag_block *dest);
static void mark_animation_unused(c_model_animation_graph *graph, c_model_animation *animation, c_animation_id *animation_id, long data);
static void adjust_animation_id_for_removal(c_model_animation_graph *graph, c_model_animation *animation, c_animation_id *animation_id, long data);
static bool string_id_in_array(string_id name, array_template<string_id> *names);
#endif

/* ---------- globals */

string_id damage_type_string_id_list[NUMBER_OF_ANIMATION_DAMAGE_TYPES] =
{
	_string_id_s_ping,
	_string_id_h_ping,
	_string_id_s_kill,
	_string_id_h_kill
};

static profile_section profile_section_find_named_block_entry_with_size = { "find_named_block_entry_with_size", NONE, true };
#ifdef TAG_BUILD
static profile_section profile_section_get_local_animation_data = { "get_animation_data", NONE, true };
#endif
static profile_section profile_section_precache_animation = { "precache_animation", NONE, true };
static profile_section profile_section_get_animation_data = { "get_animation_data", NONE, true };

#ifdef TAG_BUILD

static char const *variation_suffix = ":var";
static char const *reversed_variation_suffix = "rav:";

extern bool g_cache_file_build_in_progress;
extern tag_reference_definition global_effect_reference;
extern tag_reference_definition global_sound_reference;

static char const *animation_damage_region_names[k_total_damage_regions] =
{
	"gut",
	"chest",
	"head",
	"l_arm",
	"l_hand",
	"l_leg",
	"l_foot",
	"r_arm",
	"r_hand",
	"r_leg",
	"r_foot"
};
static string_list animation_damage_region_list = { k_total_damage_regions, animation_damage_region_names };

static char const *animation_damage_direction_names[k_total_damage_directions] =
{
	"front",
	"left",
	"right",
	"back"
};
static string_list animation_damage_direction_list = { k_total_damage_directions, animation_damage_direction_names };

/* ---------- tag definitions */

extern tag_block_definition animation_graph_node_block;
extern tag_block_definition animation_pool_block;

static TAG_DATA_DEFINITION(animation_data_definition, 0, 0, k_max_animation_data_size, NULL, NULL);

static TAG_DATA_DEFINITION(aligned_animation_data_definition, 0, 4, k_max_animation_data_size, NULL, NULL);

TAG_REFERENCE_DEFINITION(global_animation_graph_reference, MODEL_ANIMATION_GRAPH_TAG);

TAG_FLAGS(animation_graph_node_joint_flags, 3)
{
	"ball-socket",
	"hinge",
	"no movement"
};

TAG_FLAGS(animation_graph_node_model_flags, 6)
{
	"primary model",
	"secondary model",
	"local root",
	"left hand",
	"right hand",
	"left arm member"
};

static tag_field animation_graph_node_v0_fields[] =
{
	{ _field_old_string_id, "name^" },
	{ _field_short_block_index, "next sibling node index*", &animation_graph_node_block },
	{ _field_short_block_index, "first child node index*", &animation_graph_node_block },
	{ _field_short_block_index, "parent node index*", &animation_graph_node_block },
	FIELD_PAD(2),
	{ _field_long_flags, "Node joint flags", &animation_graph_node_joint_flags },
	{ _field_real_vector3d, "base vector*" },
	{ _field_real, "vector range*" },
	{ _field_real, "z_pos*" },
	FIELD_TERMINATOR
};

static tag_field animation_graph_node_fields[] =
{
	{ _field_string_id, "name^" },
	{ _field_short_block_index, "next sibling node index*", &animation_graph_node_block },
	{ _field_short_block_index, "first child node index*", &animation_graph_node_block },
	{ _field_short_block_index, "parent node index*", &animation_graph_node_block },
	{ _field_byte_flags, "model flags*", &animation_graph_node_model_flags },
	{ _field_byte_flags, "node joint flags", &animation_graph_node_joint_flags },
	{ _field_real_vector3d, "base vector*" },
	{ _field_real, "vector range*" },
	{ _field_real, "z_pos*" },
	FIELD_TERMINATOR
};

static tag_field_set animation_graph_node_block_field_sets[] =
{
	TAG_FIELD_SET(animation_graph_node_v0_fields, 0, convert_animation_graph_node_v0, sizeof(struct animation_graph_node_v0)),
	TAG_FIELD_SET(animation_graph_node_fields, 1, NULL, sizeof(struct animation_graph_node))
};

static TAG_BLOCK_WITH_FIELD_SETS(animation_graph_node_block, "animation_graph_node_block", k_max_nodes_per_animation, animation_graph_node_block_field_sets, NULL, NULL, NULL, NULL);

TAG_STRUCT(animation_aiming_screen_struct, 'aaim', "", sizeof(struct animation_aiming_screen_bounds))
{
	{ _field_angle, "right yaw per frame" },
	{ _field_angle, "left yaw per frame" },
	{ _field_short_integer, "right frame count" },
	{ _field_short_integer, "left frame count" },
	{ _field_angle, "down pitch per frame" },
	{ _field_angle, "up pitch per frame" },
	{ _field_short_integer, "down pitch frame count" },
	{ _field_short_integer, "up pitch frame count" },
	FIELD_TERMINATOR
};

TAG_FLAGS(animation_key_event_flags, 6)
{
	"allow on player",
	"left arm only",
	"right arm only",
	"first-person only",
	"forward only",
	"reverse only"
};

TAG_BLOCK(animation_graph_sound_reference_block, k_max_sound_references_per_graph, sizeof(struct animation_graph_sound_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "sound^", &global_sound_reference },
	{ _field_word_flags, "flags", &animation_key_event_flags },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_BLOCK(animation_graph_effect_reference_block, k_max_effect_references_per_graph, sizeof(struct animation_graph_effect_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "effect^", &global_effect_reference },
	{ _field_word_flags, "flags", &animation_key_event_flags },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_ENUM(animation_pool_type_enum, 3)
{
	"base",
	"overlay",
	"replacement"
};

TAG_ENUM(animation_pool_frame_info_type_enum, 4)
{
	"none",
	"dx,dy",
	"dx,dy,dyaw",
	"dx,dy,dz,dyaw"
};

TAG_FLAGS(animation_pool_internal_flags, 8)
{
	"<unused>",
	"world relative",
	"<unused>",
	"<unused>",
	"cached successfully",
	"compression disabled",
	"old production checksum",
	"valid production checksum"
};

TAG_ENUM(animation_frame_event_type_enum, 11)
{
	"primary_keyframe",
	"secondary_keyframe",
	"left_foot",
	"right_foot",
	"allow_interruption",
	"transition A",
	"transition B",
	"transition C",
	"transition D",
	"both-feet shuffle",
	"body impact"
};

TAG_ENUM(animation_compression_setting_enum, 6)
{
	"best score",
	"best compression",
	"best accuracy",
	"best fullframe",
	"best small keyframe",
	"best large keyframe"
};

TAG_BLOCK(animation_frame_event_block, k_max_frame_events, sizeof(struct s_frame_event), NULL, NULL, NULL)
{
	{ _field_enum, "type", &animation_frame_event_type_enum },
	{ _field_short_integer, "frame" },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation_sound_event_block, k_max_frame_events, sizeof(struct s_sound_event), NULL, NULL, NULL)
{
	{ _field_short_block_index, "sound", &animation_graph_sound_reference_block },
	{ _field_short_integer, "frame" },
	{ _field_string_id, "marker name" },
	FIELD_TERMINATOR
};

static tag_field s_effect_event_v0_fields[] =
{
	{ _field_short_block_index, "effect", &animation_graph_effect_reference_block },
	{ _field_short_integer, "frame" },
	{ _field_string_id, "marker name" },
	FIELD_TERMINATOR
};

static tag_field s_effect_event_fields[] =
{
	{ _field_short_block_index, "effect", &animation_graph_effect_reference_block },
	{ _field_short_integer, "frame" },
	FIELD_TERMINATOR
};

static tag_field_set animation_effect_event_block_field_sets[] =
{
	TAG_FIELD_SET(s_effect_event_v0_fields, 0, convert_effect_event_v0, sizeof(struct s_effect_event_v0)),
	TAG_FIELD_SET(s_effect_event_fields, 1, NULL, sizeof(struct s_effect_event))
};

static TAG_BLOCK_WITH_FIELD_SETS(animation_effect_event_block, "animation_effect_event_block", k_max_frame_events, animation_effect_event_block_field_sets, NULL, NULL, NULL, NULL);

TAG_FLAGS(animation_pool_playback_flags, 7)
{
	"disable interpolation_in",
	"disable interpolation_out",
	"disable mode ik",
	"disable weapon ik",
	"disable weapon aim/1st person",
	"disable look screen",
	"disable transition adjustment"
};

TAG_FLAGS(animation_pool_production_flags, 3)
{
	"do not monitor changes",
	"verify sound events",
	"do not inherit for player graphs"
};

TAG_BLOCK(animation_blend_screen_block, k_max_blend_screens_per_block, sizeof(struct s_animation_blend_screen), NULL, NULL, NULL)
{
	{ _field_string_id, "label^" },
	{ _field_struct, "aiming screen*", &animation_aiming_screen_struct },
	FIELD_TERMINATOR
};

TAG_STRUCT(packed_data_sizes_struct, 'apds', "", sizeof(c_animation_data_sizes))
{
	{ _field_char_integer, "" },
	{ _field_char_integer, "" },
	{ _field_short_integer, "" },
	{ _field_short_integer, "" },
	{ _field_short_integer, "" },
	{ _field_long_integer, "" },
	{ _field_long_integer, "" },
	FIELD_TERMINATOR
};

TAG_FLAGS(object_space_node_component_flags, 3)
{
	"rotation",
	"translation",
	"scale"
};

TAG_STRUCT(quantized_orientation_struct, 'qoSS', "", sizeof(c_quantized_orientation))
{
	{ _field_short_integer, "rotation x*" },
	{ _field_short_integer, "rotation y*" },
	{ _field_short_integer, "rotation z*" },
	{ _field_short_integer, "rotation w*" },
	{ _field_real_point3d, "default translation*" },
	{ _field_real, "default scale*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(quantized_orientation_block, 1024, sizeof(c_quantized_orientation), NULL, NULL, NULL)
{
	{ _field_struct, "orientation*", &quantized_orientation_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(object_space_node_data_block_v0, k_max_nodes_per_animation, sizeof(struct s_object_space_node_data_v0), NULL, NULL, NULL)
{
	{ _field_short_integer, "node_index*" },
	{ _field_word_flags, "component flags", &object_space_node_component_flags },
	{ _field_real_quaternion, "default rotation*" },
	{ _field_real_point3d, "default translation*" },
	{ _field_real, "default scale*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(object_space_node_data_block, k_max_nodes_per_animation, sizeof(struct s_object_space_node_data), NULL, NULL, NULL)
{
	{ _field_short_integer, "node_index*" },
	{ _field_word_flags, "component flags", &object_space_node_component_flags },
	{ _field_struct, "orientation*", &quantized_orientation_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK_CONSTRUCTED(static, animation_cache_block, "animation_cache_block", 1024, sizeof(struct s_animation_block_info), NULL, NULL, animation_cache_block_construct, animation_cache_block_delete_element)
{
	{ _field_long_integer, "owner_tag_index" },
	{ _field_long_integer, "animation_block_size" },
	{ _field_long_integer, "animation_block_offset" },
	{ _field_long_integer, "runtime_cache_block_index" },
	{ _field_long_integer, "written to cache" },
	FIELD_TERMINATOR
};

static tag_field animation_pool_v0_fields[] =
{
	{ _field_string_id, "name*^" },
	{ _field_char_enum, "type*", &animation_pool_type_enum },
	{ _field_char_enum, "frame info type*", &animation_pool_frame_info_type_enum },
	{ _field_char_integer, "blend screen" },
	{ _field_char_integer, "node count*" },
	{ _field_short_integer, "frame count*" },
	{ _field_short_integer, "frame size*" },
	{ _field_long_integer, "node list checksum*" },
	FIELD_PAD(2),
	{ _field_word_flags, "playback flags", &animation_pool_playback_flags },
	{ _field_byte_flags, "internal flags*", &animation_pool_internal_flags },
	{ _field_byte_flags, "production flags", &animation_pool_production_flags },
	{ _field_char_integer, "static node flag data size" },
	{ _field_char_integer, "animated node flag data size" },
	{ _field_real, "weight" },
	{ _field_short_integer, "loop frame index" },
	{ _field_short_integer, "max random start frame index" },
	{ _field_short_integer, "next animation*" },
	{ _field_char_enum, "desired compression", &animation_compression_setting_enum },
	{ _field_char_enum, "current compression*", &animation_compression_setting_enum },
	{ _field_array_start, "node trans. flag data*", (void *)3 },
	{ _field_long_integer, "" },
	FIELD_ARRAY_END,
	{ _field_array_start, "node rotation flag data*", (void *)3 },
	{ _field_long_integer, "" },
	FIELD_ARRAY_END,
	{ _field_array_start, "node scale flag data*", (void *)3 },
	{ _field_long_integer, "" },
	FIELD_ARRAY_END,
	{ _field_short_integer, "movement_data size*" },
	{ _field_short_integer, "default_data size*" },
	{ _field_long_integer, "uncompressed_data size*" },
	{ _field_long_integer, "compressed_data size*" },
	{ _field_data, "animation data*", &animation_data_definition },
	{ _field_block, "frame events|ABCDCC", &animation_frame_event_block },
	{ _field_block, "sound events|ABCDCC", &animation_sound_event_block },
	{ _field_long_integer, "production checksum*" },
	FIELD_TERMINATOR
};

static tag_field animation_pool_v1_fields[] =
{
	{ _field_string_id, "name*^" },
	{ _field_long_integer, "node list checksum*" },
	{ _field_long_integer, "production checksum*" },
	{ _field_char_enum, "type*", &animation_pool_type_enum },
	{ _field_char_enum, "frame info type*", &animation_pool_frame_info_type_enum },
	{ _field_char_block_index, "blend screen", &animation_blend_screen_block },
	{ _field_char_integer, "node count*" },
	{ _field_short_integer, "frame count*" },
	{ _field_byte_flags, "internal flags*", &animation_pool_internal_flags },
	{ _field_byte_flags, "production flags", &animation_pool_production_flags },
	{ _field_word_flags, "playback flags", &animation_pool_playback_flags },
	{ _field_char_enum, "desired compression", &animation_compression_setting_enum },
	{ _field_char_enum, "current compression*", &animation_compression_setting_enum },
	{ _field_real, "weight" },
	{ _field_short_integer, "loop frame index" },
	{ _field_short_integer, "max random start frame index" },
	{ _field_short_block_index, "parent animation*", &animation_pool_block },
	{ _field_short_block_index, "next animation*", &animation_pool_block },
	{ _field_data, "animation data*", &animation_data_definition },
	{ _field_block, "frame events|ABCDCC", &animation_frame_event_block },
	{ _field_block, "sound events|ABCDCC", &animation_sound_event_block },
	{ _field_struct, "data sizes*", &packed_data_sizes_struct },
	{ _field_long_integer, "import_checksum*" },
	FIELD_TERMINATOR
};

static tag_field animation_pool_v2_fields[] =
{
	{ _field_string_id, "name*^" },
	{ _field_long_integer, "node list checksum*" },
	{ _field_long_integer, "production checksum*" },
	{ _field_long_integer, "import_checksum*" },
	{ _field_char_enum, "type*", &animation_pool_type_enum },
	{ _field_char_enum, "frame info type*", &animation_pool_frame_info_type_enum },
	{ _field_char_block_index, "blend screen", &animation_blend_screen_block },
	{ _field_char_integer, "node count*" },
	{ _field_short_integer, "frame count*" },
	{ _field_byte_flags, "internal flags*", &animation_pool_internal_flags },
	{ _field_byte_flags, "production flags", &animation_pool_production_flags },
	{ _field_word_flags, "playback flags", &animation_pool_playback_flags },
	{ _field_char_enum, "desired compression", &animation_compression_setting_enum },
	{ _field_char_enum, "current compression*", &animation_compression_setting_enum },
	{ _field_real, "weight" },
	{ _field_short_integer, "loop frame index" },
	{ _field_short_integer, "max random start frame index" },
	{ _field_short_block_index, "parent animation*", &animation_pool_block },
	{ _field_short_block_index, "next animation*", &animation_pool_block },
	{ _field_data, "animation data*", &animation_data_definition },
	{ _field_struct, "data sizes*", &packed_data_sizes_struct },
	{ _field_block, "frame events|ABCDCC", &animation_frame_event_block },
	{ _field_block, "sound events|ABCDCC", &animation_sound_event_block },
	{ _field_block, "effect events|ABCDCC", &animation_effect_event_block },
	{ _field_block, "object-space parent nodes|ABCDCC", &object_space_node_data_block_v0 },
	FIELD_TERMINATOR
};

static tag_field animation_pool_v3_fields[] =
{
	{ _field_string_id, "name*^" },
	{ _field_long_integer, "node list checksum*" },
	{ _field_long_integer, "production checksum*" },
	{ _field_long_integer, "import_checksum*" },
	{ _field_char_enum, "type*", &animation_pool_type_enum },
	{ _field_char_enum, "frame info type*", &animation_pool_frame_info_type_enum },
	{ _field_char_block_index, "blend screen", &animation_blend_screen_block },
	{ _field_char_integer, "node count*" },
	{ _field_short_integer, "frame count*" },
	{ _field_byte_flags, "internal flags*", &animation_pool_internal_flags },
	{ _field_byte_flags, "production flags", &animation_pool_production_flags },
	{ _field_word_flags, "playback flags", &animation_pool_playback_flags },
	{ _field_char_enum, "desired compression", &animation_compression_setting_enum },
	{ _field_char_enum, "current compression*", &animation_compression_setting_enum },
	{ _field_real, "weight" },
	{ _field_long_integer, "" },
	{ _field_short_integer, "" },
	{ _field_short_integer, "" },
	{ _field_short_integer, "" },
	{ _field_short_integer, "loop frame index" },
	{ _field_short_block_index, "parent animation*", &animation_pool_block },
	{ _field_short_block_index, "next animation*", &animation_pool_block },
	{ _field_data, "animation data*", &animation_data_definition },
	{ _field_struct, "data sizes*", &packed_data_sizes_struct },
	{ _field_block, "frame events|ABCDCC", &animation_frame_event_block },
	{ _field_block, "sound events|ABCDCC", &animation_sound_event_block },
	{ _field_block, "effect events|ABCDCC", &animation_effect_event_block },
	{ _field_block, "object-space parent nodes|ABCDCC", &object_space_node_data_block },
	FIELD_TERMINATOR
};

static tag_field animation_pool_fields[] =
{
	{ _field_string_id, "name*^" },
	{ _field_custom, "Play on player", (void *)play_animation_on_player, 'edit' },
	{ _field_long_integer, "node list checksum*" },
	{ _field_long_integer, "production checksum*" },
	{ _field_long_integer, "import_checksum*" },
	{ _field_char_enum, "type*", &animation_pool_type_enum },
	{ _field_char_enum, "frame info type*", &animation_pool_frame_info_type_enum },
	{ _field_char_block_index, "blend screen", &animation_blend_screen_block },
	{ _field_char_integer, "node count*" },
	{ _field_short_integer, "frame count*" },
	{ _field_byte_flags, "internal flags*", &animation_pool_internal_flags },
	{ _field_byte_flags, "production flags", &animation_pool_production_flags },
	{ _field_word_flags, "playback flags", &animation_pool_playback_flags },
	{ _field_char_enum, "desired compression", &animation_compression_setting_enum },
	{ _field_char_enum, "current compression*", &animation_compression_setting_enum },
	{ _field_real, "weight" },
	{ _field_long_integer, "" },
	{ _field_long_integer, "" },
	{ _field_long_integer, "" },
	{ _field_short_integer, "" },
	{ _field_short_integer, "loop frame index" },
	{ _field_short_block_index, "", &animation_pool_block },
	{ _field_short_block_index, "", &animation_pool_block },
	{ _field_data, "", &aligned_animation_data_definition },
	{ _field_struct, "", &packed_data_sizes_struct },
	{ _field_block, "frame events|ABCDCC", &animation_frame_event_block },
	{ _field_block, "sound events|ABCDCC", &animation_sound_event_block },
	{ _field_block, "effect events|ABCDCC", &animation_effect_event_block },
	{ _field_block, "object-space parent nodes|ABCDCC", &object_space_node_data_block },
	FIELD_TERMINATOR
};

static tag_field_set animation_pool_block_field_sets[] =
{
	TAG_FIELD_SET(animation_pool_v0_fields, 0, convert_model_animation_v0, sizeof(struct model_animation_v0)),
	TAG_FIELD_SET(animation_pool_v1_fields, 1, convert_model_animation_v1, sizeof(struct model_animation_v1)),
	TAG_FIELD_SET(animation_pool_v2_fields, 2, convert_model_animation_v2, sizeof(struct model_animation_v2)),
	TAG_FIELD_SET(animation_pool_v3_fields, 3, convert_model_animation_v3, sizeof(struct model_animation_v3)),
	TAG_FIELD_SET(animation_pool_fields, 4, NULL, sizeof(c_model_animation))
};

static TAG_BLOCK_WITH_FIELD_SETS(animation_pool_block, "animation_pool_block", k_max_animations_per_graph, animation_pool_block_field_sets, NULL, NULL, NULL, NULL);

TAG_STRUCT(animation_index_struct, 'ANII', "", sizeof(c_animation_id))
{
	{ _field_short_integer, "graph index*" },
	{ _field_short_block_index, "animation*", &animation_pool_block },
	FIELD_TERMINATOR
};

TAG_ENUM(animation_destination_state_frame_event_link_enum, 5)
{
	"NO KEYFRAME",
	"KEYFRAME TYPE A",
	"KEYFRAME TYPE B",
	"KEYFRAME TYPE C",
	"KEYFRAME TYPE D"
};

TAG_STRUCT(animation_transition_state_struct, 'ATSS', "", sizeof(s_animation_transition_state))
{
	{ _field_string_id, "state name*#name of the state" },
	FIELD_PAD(2),
	{ _field_char_integer, "index a*#first level sub-index into state" },
	{ _field_char_integer, "index b*#second level sub-index into state" },
	FIELD_TERMINATOR
};

TAG_STRUCT(animation_destination_state_struct, 'ATSS', "", sizeof(s_animation_transition_state))
{
	{ _field_string_id, "state name*#name of the state" },
	{ _field_char_enum, "frame event link*#which frame event to link to", &animation_destination_state_frame_event_link_enum },
	FIELD_PAD(1),
	{ _field_char_integer, "index a*#first level sub-index into state" },
	{ _field_char_integer, "index b*#second level sub-index into state" },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation_transition_destination_block, k_max_transition_animations, sizeof(struct s_animation_transition_destination), NULL, NULL, NULL)
{
	{ _field_string_id, "full name^#name of the mode & state this transitions to" },
	{ _field_string_id, "mode*#name of the mode" },
	{ _field_struct, "state info", &animation_destination_state_struct },
	{ _field_struct, "animation*", &animation_index_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation_transition_block, k_max_animations_per_block, sizeof(struct s_animation_transition_source), NULL, NULL, NULL)
{
	{ _field_string_id, "full name^#name of the mode & state of the source" },
	{ _field_struct, "state info", &animation_transition_state_struct },
	{ _field_block, "destinations|AABBCC", &animation_transition_destination_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation_ik_block, k_max_ik_points, sizeof(struct s_animation_ik_point), NULL, NULL, NULL)
{
	{ _field_string_id, "marker#the marker name on the object being attached" },
	{ _field_string_id, "attach to marker#the marker name object (weapon, vehicle, etc.) the above marker is being attached to" },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation_entry_block, k_max_animations_per_block, sizeof(struct s_animation_entry), NULL, NULL, NULL)
{
	{ _field_string_id, "label^" },
	{ _field_struct, "animation*", &animation_index_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(damage_region_block, k_total_damage_regions, sizeof(c_animation_id), NULL, damage_region_block_format, NULL)
{
	{ _field_struct, "animation*", &animation_index_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(damage_direction_block, k_total_damage_directions, sizeof(struct s_animation_damage_direction), NULL, damage_direction_block_format, NULL)
{
	{ _field_block, "regions*|AABBCC", &damage_region_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(damage_animation_block, k_max_death_and_damage_actions, sizeof(struct s_animation_damage_actions), NULL, NULL, NULL)
{
	{ _field_string_id, "label^" },
	{ _field_block, "directions*|AABBCC", &damage_direction_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(vehicle_suspension_block, k_max_vehicle_suspensions, sizeof(c_vehicle_suspension), NULL, NULL, NULL)
{
	{ _field_string_id, "label^" },
	{ _field_struct, "animation*", &animation_index_struct },
	{ _field_string_id, "marker name" },
	{ _field_real, "mass point offset" },
	{ _field_real, "full extension ground_depth" },
	{ _field_real, "full compression ground_depth" },
	FIELD_EXPLANATION("Destroyed Suspension", "Only Necessary for suspensions with a destroyed state"),
	{ _field_string_id, "region name" },
	{ _field_real, "destroyed mass point offset" },
	{ _field_real, "destroyed full extension ground_depth" },
	{ _field_real, "destroyed full compression ground_depth" },
	FIELD_TERMINATOR
};

TAG_BLOCK(precache_list_block, 1024, sizeof(long), NULL, NULL, NULL)
{
	{ _field_long_integer, "cache block index" },
	FIELD_TERMINATOR
};

TAG_BLOCK(weapon_type_block, k_max_weapon_types, sizeof(c_weapon_type), NULL, NULL, NULL)
{
	{ _field_string_id, "label^" },
	{ _field_block, "actions|AABBCC", &animation_entry_block },
	{ _field_block, "overlays|AABBCC", &animation_entry_block },
	{ _field_block, "death and damage|AABBCC", &damage_animation_block },
	{ _field_block, "transitions|AABBCC", &animation_transition_block },
	{ _field_block, "high precache|CCCCC", &precache_list_block },
	{ _field_block, "low precache|CCCCC", &precache_list_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(weapon_class_block, k_max_weapon_classes, sizeof(c_weapon_class), NULL, NULL, NULL)
{
	{ _field_string_id, "label^" },
	{ _field_block, "weapon type|AABBCC", &weapon_type_block },
	{ _field_block, "weapon ik|AABBCC", &animation_ik_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation_mode_block, k_max_modes_per_graph, sizeof(c_animation_mode), NULL, NULL, NULL)
{
	{ _field_string_id, "label^" },
	{ _field_block, "weapon class|AABBCC", &weapon_class_block },
	{ _field_block, "mode ik|AABBCC", &animation_ik_block },
	FIELD_TERMINATOR
};

TAG_ENUM(object_animation_function_controls_enum, 2)
{
	"frame",
	"scale"
};

TAG_BLOCK(object_animation_block, k_max_object_overlays_per_graph, sizeof(s_object_overlay), NULL, NULL, NULL)
{
	{ _field_string_id, "label^" },
	{ _field_struct, "animation*", &animation_index_struct },
	FIELD_PAD(2),
	{ _field_enum, "function controls", &object_animation_function_controls_enum },
	{ _field_string_id, "function" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(parent_animation_graph_reference, MODEL_ANIMATION_GRAPH_TAG);

TAG_FLAGS(animation_graph_private_flags, 6)
{
	"prepared for cache",
	"unused",
	"imported with codec compressors",
	"unused smelly flag",
	"written to cache",
	"animation data reordered"
};

TAG_FLAGS(animation_graph_inheritance_flags, 2)
{
	"inherit root trans scale only",
	"inherit for use on player"
};

static tag_field animation_resources_fields_v0[] =
{
	FIELD_EXPLANATION("GRAPH DATA", ""),
	{ _field_tag_reference, "parent animation graph", &parent_animation_graph_reference },
	{ _field_block, "skeleton nodes*|ABCDCC", &animation_graph_node_block },
	FIELD_PAD(4),
	{ _field_block, "sound references|ABCDCC", &animation_graph_sound_reference_block },
	{ _field_block, "blend screens|ABCDCC", &animation_blend_screen_block },
	{ _field_block, "animations*|ABCDCC", &animation_pool_block, 'wide' },
	{ _field_word_flags, "animation graph flags*", &animation_graph_private_flags },
	{ _field_short_integer, "animation codec pack*" },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

static tag_field animation_resources_fields_v1[] =
{
	FIELD_EXPLANATION("GRAPH DATA", ""),
	{ _field_tag_reference, "parent animation graph", &parent_animation_graph_reference },
	{ _field_byte_flags, "inheritance flags", &animation_graph_inheritance_flags },
	{ _field_byte_flags, "private flags*", &animation_graph_private_flags },
	{ _field_short_integer, "animation codec pack*" },
	{ _field_block, "skeleton nodes*|ABCDCC", &animation_graph_node_block },
	{ _field_block, "sound references|ABCDCC", &animation_graph_sound_reference_block },
	{ _field_block, "blend screens|ABCDCC", &animation_blend_screen_block },
	{ _field_block, "animations*|ABCDCC", &animation_pool_block, 'wide' },
	FIELD_TERMINATOR
};

static tag_field animation_resources_fields[] =
{
	FIELD_EXPLANATION("GRAPH DATA", ""),
	{ _field_tag_reference, "parent animation graph", &parent_animation_graph_reference },
	{ _field_byte_flags, "inheritance flags", &animation_graph_inheritance_flags },
	{ _field_byte_flags, "private flags*", &animation_graph_private_flags },
	{ _field_short_integer, "animation codec pack*" },
	{ _field_block, "skeleton nodes*|ABCDCC", &animation_graph_node_block },
	{ _field_block, "sound references|ABCDCC", &animation_graph_sound_reference_block },
	{ _field_block, "effect references|ABCDCC", &animation_graph_effect_reference_block },
	{ _field_block, "blend screens|ABCDCC", &animation_blend_screen_block },
	{ _field_block, "animations*|ABCDCC", &animation_pool_block, 'wide' },
	FIELD_TERMINATOR
};

static tag_field_set animation_graph_resources_struct_block_field_sets[] =
{
	TAG_FIELD_SET(animation_resources_fields_v0, 0, convert_animation_graph_resources_v0, sizeof(c_animation_graph_resources_v0)),
	TAG_FIELD_SET(animation_resources_fields_v1, 0, convert_animation_graph_resources_v1, sizeof(c_animation_graph_resources_v1)),
	TAG_FIELD_SET(animation_resources_fields, 0, NULL, sizeof(c_animation_graph_resources))
};

static TAG_BLOCK_WITH_FIELD_SETS(animation_graph_resources_struct_block, "animation_graph_resources_struct", 1, animation_graph_resources_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition animation_graph_resources_struct = { "animation_graph_resources_struct", 'MAgr', "", &animation_graph_resources_struct_block };

TAG_STRUCT(animation_graph_contents_struct, 'MAgc', "", sizeof(c_model_animation_graph_contents))
{
	FIELD_EXPLANATION("MODE-n-STATE GRAPH", ""),
	{ _field_block, "modes|AABBCC", &animation_mode_block },
	FIELD_EXPLANATION("SPECIAL CASE ANIMS", ""),
	{ _field_block, "vehicle suspension|CCAABB", &vehicle_suspension_block },
	{ _field_block, "object overlays|CCAABB", &object_animation_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(inherited_animation_node_map_block, k_max_nodes_per_animation, sizeof(short), NULL, NULL, NULL)
{
	{ _field_short_integer, "local node" },
	FIELD_TERMINATOR
};

TAG_BLOCK(inherited_animation_node_map_flag_block, k_max_nodes_per_animation, sizeof(unsigned long), NULL, NULL, NULL)
{
	{ _field_long_integer, "local node flags" },
	FIELD_TERMINATOR
};

TAG_BLOCK(inherited_animation_block, k_max_animation_inheritence_levels, sizeof(struct s_animation_inheritence), NULL, NULL, NULL)
{
	{ _field_tag_reference, "inherited graph*", &parent_animation_graph_reference },
	{ _field_block, "node map*", &inherited_animation_node_map_block },
	{ _field_block, "node map flags*", &inherited_animation_node_map_flag_block },
	{ _field_real, "root z offset*" },
	{ _field_long_integer, "inheritance_flags*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(weapon_class_lookup_block, k_max_weapon_types, sizeof(struct s_weapon_class_listing), NULL, NULL, NULL)
{
	{ _field_string_id, "weapon name^" },
	{ _field_string_id, "weapon class" },
	FIELD_TERMINATOR
};

TAG_BLOCK(additional_node_data_block, k_max_nodes_per_animation, sizeof(struct s_additional_node_data), NULL, NULL, NULL)
{
	{ _field_string_id, "node name^" },
	{ _field_real_quaternion, "default rotation*" },
	{ _field_real_point3d, "default translation*" },
	{ _field_real, "default scale*" },
	{ _field_real_point3d, "min bounds" },
	{ _field_real_point3d, "max bounds" },
	FIELD_TERMINATOR
};

TAG_STRUCT(model_animation_runtime_data_struct, 'MArt', "", sizeof(c_model_animation_runtime_data))
{
	FIELD_EXPLANATION("RUN-TIME DATA", ""),
	{ _field_block, "inheritence list*|BBAAAA", &inherited_animation_block },
	{ _field_block, "weapon list*|BBAAAA", &weapon_class_lookup_block },
	FIELD_PAD(32),
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

static TAG_DATA_DEFINITION(error_report_string_data, 2, 0, k_max_error_string_length, NULL, NULL);

TAG_BLOCK_WITH_FIELDS(static, model_animation_graph_block, "model_animation_graph", model_animation_graph_block_fields, 1, sizeof(c_model_animation_graph), 0, NULL, NULL, NULL, NULL);
TAG_GROUP_DEFINITION(model_animation_graph, MODEL_ANIMATION_GRAPH_TAG, 1, FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, model_animation_graph_postprocess, model_animation_graph_prepare_to_save, model_animation_graph_postprocess_for_sync, 64, model_animation_graph_block);
static tag_field model_animation_graph_block_fields[] =
{
	{ _field_struct, "resources", &animation_graph_resources_struct },
	{ _field_struct, "content", &animation_graph_contents_struct },
	{ _field_struct, "run time data", &model_animation_runtime_data_struct },
	FIELD_EXPLANATION("RESULTS OF THE LAST IMPORT", ""),
	{ _field_data, "last import results*", &error_report_string_data },
	{ _field_block, "additional node data", &additional_node_data_block },
	{ _field_block, "animation_cache_block", &animation_cache_block },
	{ _field_block, "animation_starting_point_block", &quantized_orientation_block },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- code */

#ifdef TAG_BUILD

static long align_animation_data_offset(long offset)
{
	long result = (offset + k_animation_alignment_mask) & ~k_animation_alignment_mask;

	match_assert(THIS_FILE, 42, result>=offset);

	return result;
}

char const *string_list_get_string(string_list const *list, short index)
{
	match_assert(THIS_FILE, 110, list);
	match_assert(THIS_FILE, 111, index >= 0);
	match_assert(THIS_FILE, 112, index < list->count);

	char const *string = list->strings[index];

	return string ? string : "#<invalid>";
}

static bool convert_animation_graph_node_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	animation_graph_node_v0 *old_element = (animation_graph_node_v0 *)old_elements;
	animation_graph_node *new_element = (animation_graph_node *)new_elements;

	match_assert(THIS_FILE, 201, version==0);
	match_assert(THIS_FILE, 202, old_fields==animation_graph_node_v0_fields);
	match_assert(THIS_FILE, 203, old_element_size==sizeof(struct animation_graph_node_v0));
	match_assert(THIS_FILE, 204, new_fields==animation_graph_node_fields);
	match_assert(THIS_FILE, 205, new_element_size==sizeof(struct animation_graph_node));
	match_assert(THIS_FILE, 206, old_count==new_count);

	new_element->name = old_element->name.m_id;
	new_element->next_sibling_node_index = old_element->next_sibling_node_index;
	new_element->first_child_node_index = old_element->first_child_node_index;
	new_element->parent_node_index = old_element->parent_node_index;
	new_element->flags = (byte)old_element->flags;
	new_element->base_vector = old_element->base_vector;
	new_element->range = old_element->range;
	new_element->z_pos = old_element->z_pos;

	return true;
}

static bool convert_effect_event_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	s_effect_event_v0 *old_element = (s_effect_event_v0 *)old_elements;
	s_effect_event *new_element = (s_effect_event *)new_elements;

	match_assert(THIS_FILE, 402, version==0);
	match_assert(THIS_FILE, 403, old_fields==s_effect_event_v0_fields);
	match_assert(THIS_FILE, 404, old_element_size==sizeof(struct s_effect_event_v0));
	match_assert(THIS_FILE, 405, new_fields==s_effect_event_fields);
	match_assert(THIS_FILE, 406, new_element_size==sizeof(s_effect_event));
	match_assert(THIS_FILE, 407, old_count==new_count);

	new_element->effect_index = old_element->effect_index;
	new_element->frame_index = old_element->frame_index;

	return true;
}

template<typename t_type>
void move_block_elements(tag_block *destination_block, tag_block *source_block)
{
	tag_block_resize(destination_block, source_block->count);

	for (long element_index = 0; element_index < source_block->count; element_index++)
	{
		t_type const *source = TAG_BLOCK_GET_ELEMENT(source_block, element_index, t_type);
		t_type *destination = TAG_BLOCK_GET_ELEMENT(destination_block, element_index, t_type);

		csmemcpy(destination, source, sizeof(t_type));
	}

	tag_block_resize(source_block, 0);
}

static bool convert_model_animation_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	model_animation_v0 *old_element = (model_animation_v0 *)old_elements;
	c_model_animation *new_element = (c_model_animation *)new_elements;

	match_assert(THIS_FILE, 979, version==0);
	match_assert(THIS_FILE, 980, old_fields==animation_pool_v0_fields);
	match_assert(THIS_FILE, 981, old_element_size==sizeof(struct model_animation_v0));
	match_assert(THIS_FILE, 982, new_fields==animation_pool_fields);
	match_assert(THIS_FILE, 983, new_element_size==sizeof(c_model_animation));
	match_assert(THIS_FILE, 984, old_count==new_count);

	new_element->name = old_element->name;
	new_element->node_list_checksum = old_element->node_list_checksum;
	new_element->production_checksum = old_element->production_checksum;
	new_element->import_checksum = 0;
	new_element->animation_type = old_element->animation_type;
	new_element->frame_info_type = old_element->frame_info_type;
	new_element->blend_screen_index = old_element->blend_screen_index;
	new_element->node_count = old_element->node_count;
	new_element->frame_count = old_element->frame_count;
	new_element->internal_flags = old_element->internal_flags & ~FLAG(_animation_written_to_cache_bit);
	new_element->production_flags = old_element->production_flags;
	new_element->playback_flags = old_element->playback_flags;
	new_element->desired_compression_setting = old_element->desired_compression_setting;
	new_element->current_compression_setting = old_element->current_compression_setting;
	new_element->weight = old_element->weight;
	new_element->private_loop_frame_index = old_element->loop_frame_index;
	new_element->runtime_parent_animation_index = NONE;
	new_element->next_animation_index = old_element->next_animation_index;
	new_element->data_sizes.set_static_node_flags_data_size(old_element->static_node_flags_data_size);
	new_element->data_sizes.set_animated_node_flags_data_size(old_element->animated_node_flags_data_size);
	new_element->data_sizes.set_movement_data_size(old_element->movement_data_size);
	new_element->data_sizes.set_pill_offset_data_size(0);
	new_element->data_sizes.set_default_data_size(old_element->default_data_size);
	new_element->data_sizes.set_uncompressed_data_size(old_element->uncompressed_data_size);
	new_element->data_sizes.set_compressed_data_size(old_element->compressed_data_size);
	tag_data_resize(&new_element->animation_tag_data, old_element->animation_tag_data.size);

	if (old_element->animation_tag_data.size)
	{
		csmemcpy(new_element->animation_tag_data.address, old_element->animation_tag_data.address, old_element->animation_tag_data.size);
	}

	tag_data_resize(&old_element->animation_tag_data, 0);
	move_block_elements<s_frame_event>(&new_element->frame_events, &old_element->frame_events);
	move_block_elements<s_sound_event>(&new_element->sound_events, &old_element->sound_events);
	new_element->parent_graph_block_index = NONE;
	new_element->parent_graph_starting_index = NONE;
	new_element->parent_graph_block_offset = 0;

	return true;
}

static bool convert_model_animation_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	model_animation_v1 *old_element = (model_animation_v1 *)old_elements;
	c_model_animation *new_element = (c_model_animation *)new_elements;

	match_assert(THIS_FILE, 1048, version==1);
	match_assert(THIS_FILE, 1049, old_fields==animation_pool_v1_fields);
	match_assert(THIS_FILE, 1050, old_element_size==sizeof(struct model_animation_v1));
	match_assert(THIS_FILE, 1051, new_fields==animation_pool_fields);
	match_assert(THIS_FILE, 1052, new_element_size==sizeof(c_model_animation));
	match_assert(THIS_FILE, 1053, old_count==new_count);

	new_element->name = old_element->name;
	new_element->node_list_checksum = old_element->node_list_checksum;
	new_element->production_checksum = old_element->production_checksum;
	new_element->import_checksum = old_element->import_checksum;
	new_element->animation_type = old_element->animation_type;
	new_element->frame_info_type = old_element->frame_info_type;
	new_element->blend_screen_index = old_element->blend_screen_index;
	new_element->node_count = old_element->node_count;
	new_element->frame_count = old_element->frame_count;
	new_element->internal_flags = old_element->internal_flags & ~FLAG(_animation_written_to_cache_bit);
	new_element->production_flags = old_element->production_flags;
	new_element->playback_flags = old_element->playback_flags;
	new_element->desired_compression_setting = old_element->desired_compression_setting;
	new_element->current_compression_setting = old_element->current_compression_setting;
	new_element->weight = old_element->weight;
	new_element->private_loop_frame_index = old_element->loop_frame_index;
	new_element->runtime_parent_animation_index = NONE;
	new_element->next_animation_index = old_element->next_animation_index;
	csmemcpy(&new_element->data_sizes, &old_element->data_sizes, sizeof(new_element->data_sizes));
	tag_data_resize(&new_element->animation_tag_data, old_element->animation_tag_data.size);

	if (old_element->animation_tag_data.size)
	{
		csmemcpy(new_element->animation_tag_data.address, old_element->animation_tag_data.address, old_element->animation_tag_data.size);
	}

	tag_data_resize(&old_element->animation_tag_data, 0);
	move_block_elements<s_frame_event>(&new_element->frame_events, &old_element->frame_events);
	move_block_elements<s_sound_event>(&new_element->sound_events, &old_element->sound_events);
	new_element->parent_graph_block_index = NONE;
	new_element->parent_graph_starting_index = NONE;
	new_element->parent_graph_block_offset = 0;

	return true;
}

static bool convert_model_animation_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	model_animation_v2 *old_element = (model_animation_v2 *)old_elements;
	c_model_animation *new_element = (c_model_animation *)new_elements;

	match_assert(THIS_FILE, 1110, version==2);
	match_assert(THIS_FILE, 1111, old_fields==animation_pool_v2_fields);
	match_assert(THIS_FILE, 1112, old_element_size==sizeof(struct model_animation_v2));
	match_assert(THIS_FILE, 1113, new_fields==animation_pool_fields);
	match_assert(THIS_FILE, 1114, new_element_size==sizeof(c_model_animation));
	match_assert(THIS_FILE, 1115, old_count==new_count);

	new_element->name = old_element->name;
	new_element->node_list_checksum = old_element->node_list_checksum;
	new_element->production_checksum = old_element->production_checksum;
	new_element->import_checksum = old_element->import_checksum;
	new_element->animation_type = old_element->animation_type;
	new_element->frame_info_type = old_element->frame_info_type;
	new_element->blend_screen_index = old_element->blend_screen_index;
	new_element->node_count = old_element->node_count;
	new_element->frame_count = old_element->frame_count;
	new_element->internal_flags = old_element->internal_flags & ~FLAG(_animation_written_to_cache_bit);
	new_element->production_flags = old_element->production_flags;
	new_element->playback_flags = old_element->playback_flags;
	new_element->desired_compression_setting = old_element->desired_compression_setting;
	new_element->current_compression_setting = old_element->current_compression_setting;
	new_element->weight = old_element->weight;
	new_element->parent_graph_block_index = NONE;
	new_element->parent_graph_block_offset = 0;
	new_element->parent_graph_starting_index = NONE;
	new_element->private_loop_frame_index = old_element->loop_frame_index;
	new_element->runtime_parent_animation_index = old_element->runtime_parent_animation_index;
	new_element->next_animation_index = old_element->next_animation_index;
	csmemcpy(&new_element->data_sizes, &old_element->data_sizes, sizeof(new_element->data_sizes));
	tag_data_resize(&new_element->animation_tag_data, old_element->animation_tag_data.size);

	if (old_element->animation_tag_data.size)
	{
		csmemcpy(new_element->animation_tag_data.address, old_element->animation_tag_data.address, old_element->animation_tag_data.size);
	}

	tag_data_resize(&old_element->animation_tag_data, 0);
	move_block_elements<s_frame_event>(&new_element->frame_events, &old_element->frame_events);
	move_block_elements<s_sound_event>(&new_element->sound_events, &old_element->sound_events);
	move_block_elements<s_effect_event>(&new_element->effect_events, &old_element->effect_events);
	tag_block_resize(&new_element->object_space_nodes, 0);

	long node_index = 0;

	if (old_element->object_space_nodes.count > 0)
	{
		for (; node_index < old_element->object_space_nodes.count; node_index++)
		{
			s_object_space_node_data_v0 const *old_node = TAG_BLOCK_GET_ELEMENT(&old_element->object_space_nodes, node_index, s_object_space_node_data_v0);

			if (old_node->node_index >= 0 && old_node->node_index < old_element->node_count &&
				old_node->component_flags < FLAG(k_total_orientation_components) && valid_real_orientation(&old_node->orientation))
			{
				tag_block_resize(&new_element->object_space_nodes, new_element->object_space_nodes.count + 1);

				s_object_space_node_data *new_node = TAG_BLOCK_GET_ELEMENT(&new_element->object_space_nodes, new_element->object_space_nodes.count - 1, s_object_space_node_data);

				new_node->node_index = old_node->node_index;
				new_node->component_flags = old_node->component_flags;

				real_orientation orientation = *global_identity_orientation;

				if (TEST_FLAG(old_node->component_flags, _orientation_component_rotation))
				{
					orientation.rotation = old_node->orientation.rotation;
				}

				if (TEST_FLAG(old_node->component_flags, _orientation_component_translation))
				{
					orientation.translation = old_node->orientation.translation;
				}

				if (TEST_FLAG(old_node->component_flags, _orientation_component_scale))
				{
					orientation.scale = old_node->orientation.scale;
				}

				new_node->orientation.compress(&orientation);
			}
			else
			{
				error(_error_category_animation, _error_silent, "discounted object-space node orientation for %s", string_id_get_string_const(new_element->name));
			}
		}
	}


	tag_block_resize(&old_element->object_space_nodes, 0);

	return true;
}

static bool convert_model_animation_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	model_animation_v3 *old_element = (model_animation_v3 *)old_elements;
	c_model_animation *new_element = (c_model_animation *)new_elements;

	match_assert(THIS_FILE, 1218, version==3);
	match_assert(THIS_FILE, 1219, old_fields==animation_pool_v3_fields);
	match_assert(THIS_FILE, 1220, old_element_size==sizeof(struct model_animation_v3));
	match_assert(THIS_FILE, 1221, new_fields==animation_pool_fields);
	match_assert(THIS_FILE, 1222, new_element_size==sizeof(c_model_animation));
	match_assert(THIS_FILE, 1223, old_count==new_count);

	new_element->name = old_element->name;
	new_element->node_list_checksum = old_element->node_list_checksum;
	new_element->production_checksum = old_element->production_checksum;
	new_element->import_checksum = old_element->import_checksum;
	new_element->animation_type = old_element->animation_type;
	new_element->frame_info_type = old_element->frame_info_type;
	new_element->blend_screen_index = old_element->blend_screen_index;
	new_element->node_count = old_element->node_count;
	new_element->frame_count = old_element->frame_count;
	new_element->internal_flags = old_element->internal_flags & ~FLAG(_animation_written_to_cache_bit);
	new_element->production_flags = old_element->production_flags;
	new_element->playback_flags = old_element->playback_flags;
	new_element->desired_compression_setting = old_element->desired_compression_setting;
	new_element->current_compression_setting = old_element->current_compression_setting;
	new_element->weight = old_element->weight;
	new_element->parent_graph_block_index = old_element->parent_graph_block_index;
	new_element->parent_graph_block_offset = old_element->parent_graph_block_offset;
	new_element->parent_graph_starting_index = old_element->parent_graph_starting_index;
	new_element->private_loop_frame_index = old_element->private_loop_frame_index;
	new_element->runtime_parent_animation_index = old_element->runtime_parent_animation_index;
	new_element->next_animation_index = old_element->next_animation_index;
	csmemcpy(&new_element->data_sizes, &old_element->data_sizes, sizeof(new_element->data_sizes));
	tag_data_resize(&new_element->animation_tag_data, old_element->animation_tag_data.size);

	if (old_element->animation_tag_data.size)
	{
		csmemcpy(new_element->animation_tag_data.address, old_element->animation_tag_data.address, old_element->animation_tag_data.size);
	}

	tag_data_resize(&old_element->animation_tag_data, 0);
	move_block_elements<s_frame_event>(&new_element->frame_events, &old_element->frame_events);
	move_block_elements<s_sound_event>(&new_element->sound_events, &old_element->sound_events);
	move_block_elements<s_effect_event>(&new_element->effect_events, &old_element->effect_events);
	move_block_elements<s_object_space_node_data>(&new_element->object_space_nodes, &old_element->object_space_nodes);

	return true;
}

static void animation_cache_block_construct(void *element)
{
	animation_cache_block_new((s_animation_block_info *)element);
}

static void animation_cache_block_delete_element(tag_block *block, long element_index)
{
	animation_cache_block_delete(TAG_BLOCK_GET_ELEMENT(block, element_index, s_animation_block_info));
}

static char *damage_region_block_format(long tag_index, tag_block *block, long element_index, char *string, long string_size)
{
	csstrnzcpy(string, string_list_get_string(&animation_damage_region_list, (short)element_index), string_size);

	return string;
}

static char *damage_direction_block_format(long tag_index, tag_block *block, long element_index, char *string, long string_size)
{
	csstrnzcpy(string, string_list_get_string(&animation_damage_direction_list, (short)element_index), string_size);

	return string;
}

static bool convert_animation_graph_resources_v0(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	c_animation_graph_resources_v0 *old_element = (c_animation_graph_resources_v0 *)old_elements;
	c_animation_graph_resources *new_element = (c_animation_graph_resources *)new_elements;

	match_assert(THIS_FILE, 1899, version==0);
	match_assert(THIS_FILE, 1900, old_fields==animation_resources_fields_v0);
	match_assert(THIS_FILE, 1901, old_element_size==sizeof(c_animation_graph_resources_v0));
	match_assert(THIS_FILE, 1902, new_fields==animation_resources_fields);
	match_assert(THIS_FILE, 1903, new_element_size==sizeof(c_animation_graph_resources));
	match_assert(THIS_FILE, 1904, old_count==new_count);

	new_element->inheritance_flags = 0;
	new_element->flags = (byte)old_element->flags;
	new_element->compression_codec_version = old_element->compression_codec_version;
	reassign_tag_reference_and_memory(&new_element->parent_tag_reference, &old_element->parent_tag_reference);
	tag_block_move(&new_element->node_list, &old_element->node_list);
	tag_block_move(&new_element->sound_references, &old_element->sound_references);
	tag_block_move(&new_element->blend_screens, &old_element->blend_screens);
	tag_block_move(&new_element->animations, &old_element->animations);

	return true;
}

static bool convert_animation_graph_resources_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	c_animation_graph_resources_v1 *old_element = (c_animation_graph_resources_v1 *)old_elements;
	c_animation_graph_resources *new_element = (c_animation_graph_resources *)new_elements;

	match_assert(THIS_FILE, 1934, version==1);
	match_assert(THIS_FILE, 1935, old_fields==animation_resources_fields_v1);
	match_assert(THIS_FILE, 1936, old_element_size==sizeof(c_animation_graph_resources_v1));
	match_assert(THIS_FILE, 1937, new_fields==animation_resources_fields);
	match_assert(THIS_FILE, 1938, new_element_size==sizeof(c_animation_graph_resources));
	match_assert(THIS_FILE, 1939, old_count==new_count);

	new_element->inheritance_flags = old_element->inheritance_flags;
	new_element->flags = old_element->flags;
	new_element->compression_codec_version = old_element->compression_codec_version;
	reassign_tag_reference_and_memory(&new_element->parent_tag_reference, &old_element->parent_tag_reference);
	tag_block_move(&new_element->node_list, &old_element->node_list);
	tag_block_move(&new_element->sound_references, &old_element->sound_references);
	tag_block_move(&new_element->blend_screens, &old_element->blend_screens);
	tag_block_move(&new_element->animations, &old_element->animations);

	return true;
}

/* the button beside an animation in guerilla: the game that is connected plays the animation */
static long play_animation_on_player(long tag_index, __int64 field_offset)
{
	long result = 0;

	if (remote_command_connected())
	{
		s_tag_block_offset_result offset_result;

		if (tag_find_block_from_offset(tag_index, field_offset, &offset_result) && offset_result.block)
		{
			if (PIN(offset_result.element_index, 0, offset_result.block->count - 1) == offset_result.element_index)
			{
				c_model_animation const *animation = TAG_BLOCK_GET_ELEMENT(offset_result.block, offset_result.element_index, c_model_animation);
				c_static_string<1024> expression;

				expression.print("custom_animation (unit (list_get (players) 0)) \"%s\" \"%s\" false", tag_get_name(tag_index), animation->get_name());
				remote_hs_expression_send(expression.get_string());
			}
		}
	}
	else
	{
		result = 4;
	}

	return result;
}

static bool model_animation_graph_postprocess(long tag_index, bool for_editing)
{
	c_model_animation_graph *animation_graph = c_model_animation_graph::get_writable(tag_index);

	match_assert(THIS_FILE, 2035, animation_graph);

	return animation_graph->postprocess(tag_index, for_editing);
}

static bool model_animation_graph_prepare_to_save(long tag_index)
{
	c_model_animation_graph *animation_graph = c_model_animation_graph::get_writable(tag_index);

	match_assert(THIS_FILE, 2043, animation_graph);

	return animation_graph->prepare_to_save(tag_index);
}

static bool model_animation_graph_postprocess_for_sync(long tag_index, c_tag_file_cache_writer *tag_file_cache_writer)
{
	bool success = false;
	c_model_animation_graph *animation_graph = c_model_animation_graph::get_writable(tag_index);

	match_vassert(THIS_FILE, 2057, animation_graph, "failed to locate c_model_animation_graph\n");

	if (animation_graph->prepare_for_cache(tag_index, true) && animation_graph->write_to_cache(tag_index, tag_file_cache_writer))
	{
		success = true;
	}

	return success;
}

string_id *find_or_add_named_block_entry(tag_block *block, string_id label)
{
	match_assert(THIS_FILE, 2126, block);
	match_assert(THIS_FILE, 2127, block->definition->field_sets->field_ptr->type == _field_string_id);

	string_id *entry = NULL;
	long index = find_named_block_entry_index(block, label);

	if (index == NONE)
	{
		index = tag_block_add_element(block);
	}

	if (index != NONE)
	{
		entry = (string_id *)tag_block_get_element(block, index);
		*entry = label;
	}

	match_assert(THIS_FILE, 2147, entry);

	return entry;
}

bool add_transition_destination(tag_block *block, string_id label, s_animation_transition_destination const *destination)
{
	bool success = false;

	match_assert(THIS_FILE, 2154, block);
	match_assert(THIS_FILE, 2155, block->definition->field_sets->field_ptr->type == _field_string_id);

	long index = find_named_block_entry_index(block, label);
	bool found = false;

	while (index != NONE && !found)
	{
		s_animation_transition_destination const *entry = (s_animation_transition_destination const *)tag_block_get_element(block, index);

		if (entry->state.transition_type == destination->state.transition_type &&
			entry->state.index_a == destination->state.index_a &&
			entry->state.index_b == destination->state.index_b)
		{
			found = true;
		}
		else
		{
			index = find_next_named_block_entry_index(block, label, index);
		}
	}

	if (index == NONE)
	{
		index = tag_block_add_element(block);
	}

	if (index != NONE)
	{
		void *entry = tag_block_get_element(block, index);

		csmemcpy(entry, destination, sizeof(*destination));
		success = true;
	}

	return success;
}

bool set_animation_id_in_block(tag_block const *block, long index, short subgraph, short animation_index)
{
	bool success = false;

	if (index >= 0 && index < block->count)
	{
		c_animation_id *animation_id = (c_animation_id *)tag_block_get_element(block, index);

		animation_id->set_subgraph(subgraph);
		animation_id->set_index(animation_index);
		success = true;
	}

	return success;
}

bool set_animation_entry_in_block(tag_block const *block, long index, string_id name, short subgraph, short animation_index)
{
	bool success = false;

	if (index >= 0 && index < block->count)
	{
		s_animation_entry *entry = (s_animation_entry *)tag_block_get_element(block, index);

		entry->name = name;
		entry->animation.set_subgraph(subgraph);
		entry->animation.set_index(animation_index);
		success = true;
	}

	return success;
}

bool c_model_animation::clear()
{
	bool success;

	name = (string_id)NONE;
	animation_type = NONE;
	frame_info_type = NONE;
	blend_screen_index = NONE;
	frame_count = 0;
	node_list_checksum = 0;
	node_count = (byte)NONE;
	playback_flags = 0;
	internal_flags = 0;
	production_flags = 0;
	runtime_parent_animation_index = NONE;
	weight = 0.0f;
	next_animation_index = NONE;
	private_loop_frame_index = 0;
	desired_compression_setting = _animation_compression_best_score;
	current_compression_setting = _animation_compression_best_score;
	csmemset(&data_sizes, 0, sizeof(data_sizes));
	tag_data_resize(&animation_tag_data, 0);
	tag_block_resize(&frame_events, 0);
	tag_block_resize(&sound_events, 0);
	tag_block_resize(&effect_events, 0);
	success = tag_block_resize(&object_space_nodes, 0);
	parent_graph_block_index = NONE;
	parent_graph_starting_index = NONE;
	import_checksum = 0;
	parent_graph_block_offset = 0;

	return success;
}

static void append_animation_data(byte **destination, void const *source, long size)
{
	if (size)
	{
		csmemcpy(*destination, source, size);
		*destination += size;
	}
}

bool c_model_animation::insert_animation_data(dynamic_array const *data, char data_type)
{
	match_assert(THIS_FILE, 2299, data);

	long copy_size = dynamic_array_get_size_in_bytes(data);
	bool result = true;

	if (copy_size)
	{
		void const *new_data = dynamic_array_get_element(data, 0, data->element_size);

		if (data_sizes.total_size() == 0)
		{
			if (tag_data_resize(&animation_tag_data, copy_size))
			{
				csmemcpy(animation_tag_data.address, new_data, copy_size);

				switch (data_type)
				{
				case _animation_static_node_flags_data:
					match_assert(THIS_FILE, 2320, copy_size==(int)NODE_FLAGS_SIZE_IN_BYTES(node_count));
					data_sizes.set_static_node_flags_data_size(copy_size);
					break;
				case _animation_animated_node_flags_data:
					match_assert(THIS_FILE, 2326, copy_size==(int)NODE_FLAGS_SIZE_IN_BYTES(node_count));
					data_sizes.set_animated_node_flags_data_size(copy_size);
					break;
				case _animation_movement_data:
					match_assert(THIS_FILE, 2332, copy_size<SHORT_MAX);
					data_sizes.set_movement_data_size(copy_size);
					break;
				case _animation_pill_offset_data:
					match_assert(THIS_FILE, 2338, copy_size<SHORT_MAX);
					data_sizes.set_pill_offset_data_size(copy_size);
					break;
				case _animation_default_data:
					match_assert(THIS_FILE, 2344, copy_size<SHORT_MAX);
					data_sizes.set_default_data_size(copy_size);
					break;
				case _animation_uncompressed_data:
					match_assert(THIS_FILE, 2350, copy_size<LONG_MAX);
					data_sizes.set_uncompressed_data_size(copy_size);
					break;
				case _animation_compressed_data:
					match_assert(THIS_FILE, 2356, copy_size<LONG_MAX);
					data_sizes.set_compressed_data_size(copy_size);
					break;
				}
			}
			else
			{
				result = false;
			}
		}
		else
		{
			c_animation_data animation_data;

			get_local_animation_data(&animation_data);

			byte *static_node_flags = new byte[data_sizes.get_static_node_flags_data_size() + 1];
			byte *animated_node_flags = new byte[data_sizes.get_animated_node_flags_data_size() + 1];
			byte *movement_data = new byte[data_sizes.get_movement_data_size() + 1];
			byte *pill_offset_data = new byte[data_sizes.get_pill_offset_data_size() + 1];
			byte *default_data = new byte[data_sizes.get_default_data_size() + 1];
			byte *uncompressed_data = new byte[data_sizes.get_uncompressed_data_size() + 1];
			byte *compressed_data = new byte[data_sizes.get_compressed_data_size() + 1];

			if (animation_data.contains_static_node_flags_data())
			{
				csmemcpy(static_node_flags, animation_data.get_static_node_flags_data(), animation_data.get_static_node_flags_data_size());
			}

			if (animation_data.contains_animated_node_flags_data())
			{
				csmemcpy(animated_node_flags, animation_data.get_animated_node_flags_data(), animation_data.get_animated_node_flags_data_size());
			}

			if (animation_data.contains_movement_data())
			{
				csmemcpy(movement_data, animation_data.get_movement_data(), animation_data.get_movement_data_size());
			}

			if (animation_data.contains_pill_offset_data())
			{
				csmemcpy(pill_offset_data, animation_data.get_pill_offset_data(), animation_data.get_pill_offset_data_size());
			}

			if (animation_data.contains_default_data())
			{
				csmemcpy(default_data, animation_data.get_default_data(), animation_data.get_default_data_size());
			}

			if (animation_data.contains_uncompressed_data())
			{
				csmemcpy(uncompressed_data, animation_data.get_uncompressed_data(), animation_data.get_uncompressed_data_size());
			}

			if (animation_data.contains_compressed_data())
			{
				csmemcpy(compressed_data, animation_data.get_compressed_data(), animation_data.get_compressed_data_size());
			}

			long new_size = animation_tag_data.size;

			switch (data_type)
			{
			case _animation_static_node_flags_data:
				new_size -= animation_data.get_static_node_flags_data_size();
				break;
			case _animation_animated_node_flags_data:
				new_size -= animation_data.get_animated_node_flags_data_size();
				break;
			case _animation_movement_data:
				new_size -= animation_data.get_movement_data_size();
				break;
			case _animation_pill_offset_data:
				new_size -= animation_data.get_pill_offset_data_size();
				break;
			case _animation_default_data:
				new_size -= animation_data.get_default_data_size();
				break;
			case _animation_uncompressed_data:
				new_size -= animation_data.get_uncompressed_data_size();
				break;
			case _animation_compressed_data:
				new_size -= animation_data.get_compressed_data_size();
				break;
			}

			if (tag_data_resize(&animation_tag_data, new_size + copy_size))
			{
				byte *dest_address = (byte *)animation_tag_data.address;

				switch (data_type)
				{
				case _animation_static_node_flags_data:
					match_assert(THIS_FILE, 2447, copy_size==(int)NODE_FLAGS_SIZE_IN_BYTES(node_count));
					append_animation_data(&dest_address, default_data, animation_data.get_default_data_size());
					append_animation_data(&dest_address, compressed_data, animation_data.get_compressed_data_size());
					append_animation_data(&dest_address, new_data, copy_size);
					append_animation_data(&dest_address, animated_node_flags, animation_data.get_animated_node_flags_data_size());
					append_animation_data(&dest_address, movement_data, animation_data.get_movement_data_size());
					append_animation_data(&dest_address, pill_offset_data, animation_data.get_pill_offset_data_size());
					append_animation_data(&dest_address, uncompressed_data, animation_data.get_uncompressed_data_size());
					data_sizes.set_static_node_flags_data_size(copy_size);
					break;
				case _animation_animated_node_flags_data:
					match_assert(THIS_FILE, 2460, copy_size==(int)NODE_FLAGS_SIZE_IN_BYTES(node_count));
					append_animation_data(&dest_address, default_data, animation_data.get_default_data_size());
					append_animation_data(&dest_address, compressed_data, animation_data.get_compressed_data_size());
					append_animation_data(&dest_address, static_node_flags, animation_data.get_static_node_flags_data_size());
					append_animation_data(&dest_address, new_data, copy_size);
					append_animation_data(&dest_address, movement_data, animation_data.get_movement_data_size());
					append_animation_data(&dest_address, pill_offset_data, animation_data.get_pill_offset_data_size());
					append_animation_data(&dest_address, uncompressed_data, animation_data.get_uncompressed_data_size());
					data_sizes.set_animated_node_flags_data_size(copy_size);
					break;
				case _animation_movement_data:
					match_assert(THIS_FILE, 2473, copy_size<SHORT_MAX);
					append_animation_data(&dest_address, default_data, animation_data.get_default_data_size());
					append_animation_data(&dest_address, compressed_data, animation_data.get_compressed_data_size());
					append_animation_data(&dest_address, static_node_flags, animation_data.get_static_node_flags_data_size());
					append_animation_data(&dest_address, animated_node_flags, animation_data.get_animated_node_flags_data_size());
					append_animation_data(&dest_address, new_data, copy_size);
					append_animation_data(&dest_address, pill_offset_data, animation_data.get_pill_offset_data_size());
					append_animation_data(&dest_address, uncompressed_data, animation_data.get_uncompressed_data_size());
					data_sizes.set_movement_data_size(copy_size);
					break;
				case _animation_pill_offset_data:
					match_assert(THIS_FILE, 2486, copy_size<SHORT_MAX);
					append_animation_data(&dest_address, default_data, animation_data.get_default_data_size());
					append_animation_data(&dest_address, compressed_data, animation_data.get_compressed_data_size());
					append_animation_data(&dest_address, static_node_flags, animation_data.get_static_node_flags_data_size());
					append_animation_data(&dest_address, animated_node_flags, animation_data.get_animated_node_flags_data_size());
					append_animation_data(&dest_address, movement_data, animation_data.get_movement_data_size());
					append_animation_data(&dest_address, new_data, copy_size);
					append_animation_data(&dest_address, uncompressed_data, animation_data.get_uncompressed_data_size());
					data_sizes.set_pill_offset_data_size(copy_size);
					break;
				case _animation_default_data:
					match_assert(THIS_FILE, 2499, copy_size<SHORT_MAX);
					append_animation_data(&dest_address, new_data, copy_size);
					append_animation_data(&dest_address, compressed_data, animation_data.get_compressed_data_size());
					append_animation_data(&dest_address, static_node_flags, animation_data.get_static_node_flags_data_size());
					append_animation_data(&dest_address, animated_node_flags, animation_data.get_animated_node_flags_data_size());
					append_animation_data(&dest_address, movement_data, animation_data.get_movement_data_size());
					append_animation_data(&dest_address, pill_offset_data, animation_data.get_pill_offset_data_size());
					append_animation_data(&dest_address, uncompressed_data, animation_data.get_uncompressed_data_size());
					data_sizes.set_default_data_size(copy_size);
					break;
				case _animation_uncompressed_data:
					match_assert(THIS_FILE, 2512, copy_size<LONG_MAX);
					append_animation_data(&dest_address, default_data, animation_data.get_default_data_size());
					append_animation_data(&dest_address, compressed_data, animation_data.get_compressed_data_size());
					append_animation_data(&dest_address, static_node_flags, animation_data.get_static_node_flags_data_size());
					append_animation_data(&dest_address, animated_node_flags, animation_data.get_animated_node_flags_data_size());
					append_animation_data(&dest_address, movement_data, animation_data.get_movement_data_size());
					append_animation_data(&dest_address, pill_offset_data, animation_data.get_pill_offset_data_size());
					append_animation_data(&dest_address, new_data, copy_size);
					data_sizes.set_uncompressed_data_size(copy_size);
					break;
				case _animation_compressed_data:
					match_assert(THIS_FILE, 2525, copy_size<LONG_MAX);
					append_animation_data(&dest_address, default_data, animation_data.get_default_data_size());
					append_animation_data(&dest_address, new_data, copy_size);
					append_animation_data(&dest_address, static_node_flags, animation_data.get_static_node_flags_data_size());
					append_animation_data(&dest_address, animated_node_flags, animation_data.get_animated_node_flags_data_size());
					append_animation_data(&dest_address, movement_data, animation_data.get_movement_data_size());
					append_animation_data(&dest_address, pill_offset_data, animation_data.get_pill_offset_data_size());
					append_animation_data(&dest_address, uncompressed_data, animation_data.get_uncompressed_data_size());
					data_sizes.set_compressed_data_size(copy_size);
					break;
				}
			}
			else
			{
				result = false;
			}

			delete[] static_node_flags;
			delete[] animated_node_flags;
			delete[] movement_data;
			delete[] pill_offset_data;
			delete[] default_data;
			delete[] uncompressed_data;
			delete[] compressed_data;
		}
	}

	return result;
}

bool c_model_animation::remove_animation_data(char data_type)
{
	bool result = false;

	if (data_sizes.total_size())
	{
		c_animation_data animation_data;

		get_local_animation_data(&animation_data);

		byte *static_node_flags = new byte[animation_data.get_static_node_flags_data_size() + 1];
		byte *animated_node_flags = new byte[animation_data.get_animated_node_flags_data_size() + 1];
		byte *movement_data = new byte[animation_data.get_movement_data_size() + 1];
		byte *pill_offset_data = new byte[animation_data.get_pill_offset_data_size() + 1];
		byte *default_data = new byte[animation_data.get_default_data_size() + 1];
		byte *uncompressed_data = new byte[animation_data.get_uncompressed_data_size() + 1];
		byte *compressed_data = new byte[animation_data.get_compressed_data_size() + 1];

		if (animation_data.contains_static_node_flags_data())
		{
			csmemcpy(static_node_flags, animation_data.get_static_node_flags_data(), animation_data.get_static_node_flags_data_size());
		}

		if (animation_data.contains_animated_node_flags_data())
		{
			csmemcpy(animated_node_flags, animation_data.get_animated_node_flags_data(), animation_data.get_animated_node_flags_data_size());
		}

		if (animation_data.contains_movement_data())
		{
			csmemcpy(movement_data, animation_data.get_movement_data(), animation_data.get_movement_data_size());
		}

		if (animation_data.contains_pill_offset_data())
		{
			csmemcpy(pill_offset_data, animation_data.get_pill_offset_data(), animation_data.get_pill_offset_data_size());
		}

		if (animation_data.contains_default_data())
		{
			csmemcpy(default_data, animation_data.get_default_data(), animation_data.get_default_data_size());
		}

		if (animation_data.contains_uncompressed_data())
		{
			csmemcpy(uncompressed_data, animation_data.get_uncompressed_data(), animation_data.get_uncompressed_data_size());
		}

		if (animation_data.contains_compressed_data())
		{
			csmemcpy(compressed_data, animation_data.get_compressed_data(), animation_data.get_compressed_data_size());
		}

		long new_size = animation_tag_data.size;
		long old_size = new_size;

		switch (data_type)
		{
		case _animation_static_node_flags_data:
			new_size -= animation_data.get_static_node_flags_data_size();
			break;
		case _animation_animated_node_flags_data:
			new_size -= animation_data.get_animated_node_flags_data_size();
			break;
		case _animation_movement_data:
			new_size -= animation_data.get_movement_data_size();
			break;
		case _animation_pill_offset_data:
			new_size -= animation_data.get_pill_offset_data_size();
			break;
		case _animation_default_data:
			new_size -= animation_data.get_default_data_size();
			break;
		case _animation_uncompressed_data:
			new_size -= animation_data.get_uncompressed_data_size();
			break;
		case _animation_compressed_data:
			new_size -= animation_data.get_compressed_data_size();
			break;
		}

		if (!old_size || tag_data_resize(&animation_tag_data, new_size))
		{
			result = true;

			byte *dest_address = (byte *)animation_tag_data.address;

			switch (data_type)
			{
			case _animation_static_node_flags_data:
				append_animation_data(&dest_address, default_data, animation_data.get_default_data_size());
				append_animation_data(&dest_address, compressed_data, animation_data.get_compressed_data_size());
				append_animation_data(&dest_address, animated_node_flags, animation_data.get_animated_node_flags_data_size());
				append_animation_data(&dest_address, movement_data, animation_data.get_movement_data_size());
				append_animation_data(&dest_address, pill_offset_data, animation_data.get_pill_offset_data_size());
				append_animation_data(&dest_address, uncompressed_data, animation_data.get_uncompressed_data_size());
				data_sizes.set_static_node_flags_data_size(0);
				break;
			case _animation_animated_node_flags_data:
				append_animation_data(&dest_address, default_data, animation_data.get_default_data_size());
				append_animation_data(&dest_address, compressed_data, animation_data.get_compressed_data_size());
				append_animation_data(&dest_address, static_node_flags, animation_data.get_static_node_flags_data_size());
				append_animation_data(&dest_address, movement_data, animation_data.get_movement_data_size());
				append_animation_data(&dest_address, pill_offset_data, animation_data.get_pill_offset_data_size());
				append_animation_data(&dest_address, uncompressed_data, animation_data.get_uncompressed_data_size());
				data_sizes.set_animated_node_flags_data_size(0);
				break;
			case _animation_movement_data:
				append_animation_data(&dest_address, default_data, animation_data.get_default_data_size());
				append_animation_data(&dest_address, compressed_data, animation_data.get_compressed_data_size());
				append_animation_data(&dest_address, static_node_flags, animation_data.get_static_node_flags_data_size());
				append_animation_data(&dest_address, animated_node_flags, animation_data.get_animated_node_flags_data_size());
				append_animation_data(&dest_address, pill_offset_data, animation_data.get_pill_offset_data_size());
				append_animation_data(&dest_address, uncompressed_data, animation_data.get_uncompressed_data_size());
				data_sizes.set_movement_data_size(0);
				break;
			case _animation_pill_offset_data:
				append_animation_data(&dest_address, default_data, animation_data.get_default_data_size());
				append_animation_data(&dest_address, compressed_data, animation_data.get_compressed_data_size());
				append_animation_data(&dest_address, static_node_flags, animation_data.get_static_node_flags_data_size());
				append_animation_data(&dest_address, animated_node_flags, animation_data.get_animated_node_flags_data_size());
				append_animation_data(&dest_address, movement_data, animation_data.get_movement_data_size());
				append_animation_data(&dest_address, uncompressed_data, animation_data.get_uncompressed_data_size());
				data_sizes.set_pill_offset_data_size(0);
				break;
			case _animation_default_data:
				append_animation_data(&dest_address, compressed_data, animation_data.get_compressed_data_size());
				append_animation_data(&dest_address, static_node_flags, animation_data.get_static_node_flags_data_size());
				append_animation_data(&dest_address, animated_node_flags, animation_data.get_animated_node_flags_data_size());
				append_animation_data(&dest_address, movement_data, animation_data.get_movement_data_size());
				append_animation_data(&dest_address, pill_offset_data, animation_data.get_pill_offset_data_size());
				append_animation_data(&dest_address, uncompressed_data, animation_data.get_uncompressed_data_size());
				data_sizes.set_default_data_size(0);
				break;
			case _animation_uncompressed_data:
				append_animation_data(&dest_address, default_data, animation_data.get_default_data_size());
				append_animation_data(&dest_address, compressed_data, animation_data.get_compressed_data_size());
				append_animation_data(&dest_address, static_node_flags, animation_data.get_static_node_flags_data_size());
				append_animation_data(&dest_address, animated_node_flags, animation_data.get_animated_node_flags_data_size());
				append_animation_data(&dest_address, movement_data, animation_data.get_movement_data_size());
				append_animation_data(&dest_address, pill_offset_data, animation_data.get_pill_offset_data_size());
				data_sizes.set_uncompressed_data_size(0);
				break;
			case _animation_compressed_data:
				append_animation_data(&dest_address, default_data, animation_data.get_default_data_size());
				append_animation_data(&dest_address, static_node_flags, animation_data.get_static_node_flags_data_size());
				append_animation_data(&dest_address, animated_node_flags, animation_data.get_animated_node_flags_data_size());
				append_animation_data(&dest_address, movement_data, animation_data.get_movement_data_size());
				append_animation_data(&dest_address, pill_offset_data, animation_data.get_pill_offset_data_size());
				append_animation_data(&dest_address, uncompressed_data, animation_data.get_uncompressed_data_size());
				playback_flags &= ~(FLAG(_disable_interpolation_in_bit) | FLAG(_disable_weapon_ik_bit));
				data_sizes.set_compressed_data_size(0);
				break;
			default:
				match_unreachable(THIS_FILE, 2724);
				break;
			}
		}

		delete[] static_node_flags;
		delete[] animated_node_flags;
		delete[] movement_data;
		delete[] pill_offset_data;
		delete[] default_data;
		delete[] uncompressed_data;
		delete[] compressed_data;
	}

	return result;
}

bool c_model_animation::set_animated_node_flags(unsigned long const *rotation_flags, unsigned long const *translation_flags, unsigned long const *scale_flags, long size_in_longs)
{
	match_assert(THIS_FILE, 2780, size_in_longs == (long)BIT_VECTOR_SIZE_IN_LONGS(node_count));

	long total_size_in_longs = k_total_orientation_components * BIT_VECTOR_SIZE_IN_LONGS(node_count);
	dynamic_array data;

	dynamic_array_new(&data, sizeof(unsigned long));
	dynamic_array_resize_fill(&data, total_size_in_longs, 0);

	unsigned long *flags = (unsigned long *)dynamic_array_get_element(&data, 0, sizeof(unsigned long));
	long scale_offset = 2 * size_in_longs;

	for (long index = 0; index < size_in_longs; index++)
	{
		flags[index] = rotation_flags[index];
		flags[size_in_longs + index] = translation_flags[index];
		flags[scale_offset + index] = scale_flags[index];
	}

	bool result = insert_animation_data(&data, _animation_animated_node_flags_data);

	dynamic_array_delete(&data);

	return result;
}

bool c_model_animation::set_static_node_flags(unsigned long const *rotation_flags, unsigned long const *translation_flags, unsigned long const *scale_flags, long size_in_longs)
{
	match_assert(THIS_FILE, 2814, size_in_longs == (long)BIT_VECTOR_SIZE_IN_LONGS(node_count));

	long total_size_in_longs = k_total_orientation_components * BIT_VECTOR_SIZE_IN_LONGS(node_count);
	dynamic_array data;

	dynamic_array_new(&data, sizeof(unsigned long));
	dynamic_array_resize_fill(&data, total_size_in_longs, 0);

	unsigned long *flags = (unsigned long *)dynamic_array_get_element(&data, 0, sizeof(unsigned long));
	long scale_offset = 2 * size_in_longs;

	for (long index = 0; index < size_in_longs; index++)
	{
		flags[index] = rotation_flags[index];
		flags[size_in_longs + index] = translation_flags[index];
		flags[scale_offset + index] = scale_flags[index];
	}

	bool result = insert_animation_data(&data, _animation_static_node_flags_data);

	dynamic_array_delete(&data);

	return result;
}

bool c_model_animation::set_movement_data(dynamic_array const *data)
{
	return insert_animation_data(data, _animation_movement_data);
}

bool c_model_animation::set_pill_offset_data(dynamic_array const *data)
{
	return insert_animation_data(data, _animation_pill_offset_data);
}

bool c_model_animation::set_default_data(dynamic_array const *data)
{
	return insert_animation_data(data, _animation_default_data);
}

bool c_model_animation::set_uncompressed_data(dynamic_array const *data)
{
	return insert_animation_data(data, _animation_uncompressed_data);
}

bool c_model_animation::set_compressed_data(dynamic_array const *data)
{
	return insert_animation_data(data, _animation_compressed_data);
}

bool c_model_animation::remove_compressed_data()
{
	return remove_animation_data(_animation_compressed_data);
}

bool c_model_animation::remove_uncompressed_data()
{
	return remove_animation_data(_animation_uncompressed_data);
}

bool c_model_animation::remove_default_data()
{
	return remove_animation_data(_animation_default_data);
}

bool c_model_animation::remove_movement_data()
{
	return remove_animation_data(_animation_movement_data);
}

bool c_model_animation::remove_pill_offset_data()
{
	return remove_animation_data(_animation_pill_offset_data);
}

bool c_model_animation::remove_animated_node_flags()
{
	return remove_animation_data(_animation_animated_node_flags_data);
}

bool c_model_animation::remove_static_node_flags()
{
	return remove_animation_data(_animation_static_node_flags_data);
}
#endif // TAG_BUILD

void c_model_animation_graph::get_xaxis_offsets(c_animation_id animation_id, real *key_frame_offset_reference, real *last_frame_offset_reference) const
{
	real current_offset = 0.0f;
	real key_frame_offset = 0.0f;
	c_model_animation const *animation = get_animation(animation_id);
	c_animation_data animation_data;

	get_animation_data(animation_id, &animation_data);

	if (animation_data.contains_movement_data())
	{
		real const *frame_info = (real const *)animation_data.get_movement_data();
		short primary_keyframe_index = animation->get_primary_key_frame_index();

		/* This only steps over one real in every frame, however many the frame has. */
		for (short frame_index = 0; frame_index < animation->frame_count; frame_index++)
		{
			switch (animation->frame_info_type)
			{
			case _animation_frame_info_xy_translation:
				current_offset += *frame_info;
				frame_info++;
				break;
			case _animation_frame_info_xy_translation_yaw_rotation:
				current_offset += *frame_info;
				frame_info++;
				break;
			case _animation_frame_info_xyz_translation_yaw_rotation:
				current_offset += *frame_info;
				frame_info++;
				break;
			}

			if (frame_index == primary_keyframe_index)
			{
				key_frame_offset = current_offset;
			}
		}
	}

	if (last_frame_offset_reference)
	{
		*last_frame_offset_reference = current_offset;
	}

	if (key_frame_offset_reference)
	{
		*key_frame_offset_reference = key_frame_offset;
	}
}

string_id c_model_animation::get_string_id() const
{
	return name;
}

char const *c_model_animation::get_name() const
{
	return string_id_get_string_const(name);
}

long c_model_animation::get_total_keyframe_events() const
{
	return frame_events.count;
}

s_frame_event const *c_model_animation::get_keyframe_event(long index) const
{
	match_assert(THIS_FILE, 3021, index>=0 && index<frame_events.count);

	s_frame_event const *event = TAG_BLOCK_GET_ELEMENT(&frame_events, index, s_frame_event);

	return event;
}

long c_model_animation::get_total_sound_events() const
{
	return sound_events.count;
}

s_sound_event const *c_model_animation::get_sound_event(long index) const
{
	match_assert(THIS_FILE, 3033, index>=0 && index<sound_events.count);

	s_sound_event const *event = TAG_BLOCK_GET_ELEMENT(&sound_events, index, s_sound_event);

	return event;
}

long c_model_animation::get_total_effect_events() const
{
	return effect_events.count;
}

s_effect_event const *c_model_animation::get_effect_event(long index) const
{
	match_assert(THIS_FILE, 3045, index>=0 && index<effect_events.count);

	s_effect_event const *event = TAG_BLOCK_GET_ELEMENT(&effect_events, index, s_effect_event);

	return event;
}

short c_model_animation::find_first_key_of_type(long type) const
{
	for (long i = 0; i < frame_events.count; i++)
	{
		s_frame_event const *event = TAG_BLOCK_GET_ELEMENT(&frame_events, i, s_frame_event);

		if (event->event_type == type)
		{
			return event->frame_index;
		}
	}

	return NONE;
}

short c_model_animation::find_next_key_of_type(long type, long previous_frame) const
{
	for (long i = 0; i < frame_events.count; i++)
	{
		s_frame_event const *event = TAG_BLOCK_GET_ELEMENT(&frame_events, i, s_frame_event);

		if (event->event_type == type && event->frame_index > previous_frame)
		{
			return event->frame_index;
		}
	}

	return NONE;
}

short c_model_animation::find_first_sound_event(long *sound_reference_index) const
{
	if (sound_events.count > 0)
	{
		s_sound_event const *event = TAG_BLOCK_GET_ELEMENT(&sound_events, 0, s_sound_event);

		if (sound_reference_index)
		{
			*sound_reference_index = event->sound_index;
		}

		return event->frame_index;
	}

	return 0;
}

short c_model_animation::get_primary_key_frame_index() const
{
	return find_first_key_of_type(_animation_frame_event_primary_key_frame_bit);
}

short c_model_animation::get_secondary_key_frame_index() const
{
	return find_first_key_of_type(_animation_frame_event_secondary_key_frame_bit);
}

short c_model_animation::get_left_foot_frame_index() const
{
	return find_first_key_of_type(_animation_frame_event_left_foot_bit);
}

short c_model_animation::get_right_foot_frame_index() const
{
	return find_first_key_of_type(_animation_frame_event_right_foot_bit);
}

short c_model_animation::get_sound_frame_index() const
{
	return find_first_sound_event(NULL);
}

short c_model_animation::get_loop_frame_index() const
{
	return private_loop_frame_index;
}

real c_model_animation::get_max_frame_time() const
{
	return frame_count - _real_epsilon;
}

real c_model_animation::get_frame_time_from_fractional_time(real fractional_time) const
{
	real time_limit = (frame_count - 1) + _real_epsilon;
	real frame_time = PIN(fractional_time * time_limit, 0.0f, time_limit);

	return frame_time;
}

short c_model_animation::get_animation_type() const
{
	return animation_type;
}

short c_model_animation::get_frame_info_type() const
{
	return frame_info_type;
}

short c_model_animation::get_node_count() const
{
	return node_count;
}

unsigned long c_model_animation::get_node_checksum() const
{
	return node_list_checksum;
}

short c_model_animation::get_sound_reference_index() const
{
	long result = NONE;

	find_first_sound_event(&result);

	return (short)result;
}

bool c_model_animation::same_variation_family(c_model_animation const *animation) const
{
	return runtime_parent_animation_index != NONE && runtime_parent_animation_index == animation->runtime_parent_animation_index;
}

bool c_model_animation::animation_is_world_relative() const
{
	return TEST_BIT(internal_flags, _animation_world_relative_bit);
}

char c_model_animation::get_static_node_flags_data_size() const
{
	return (char)data_sizes.get_static_node_flags_data_size();
}

char c_model_animation::get_animated_node_flags_data_size() const
{
	return (char)data_sizes.get_animated_node_flags_data_size();
}

short c_model_animation::get_movement_data_size() const
{
	return (short)data_sizes.get_movement_data_size();
}

short c_model_animation::get_pill_offset_data_size() const
{
	return (short)data_sizes.get_pill_offset_data_size();
}

short c_model_animation::get_default_data_size() const
{
	return (short)data_sizes.get_default_data_size();
}

long c_model_animation::get_uncompressed_data_size() const
{
	return data_sizes.get_uncompressed_data_size();
}

#ifdef TAG_BUILD

long c_model_animation_graph::create(char const *name)
{
	return tag_new(MODEL_ANIMATION_GRAPH_TAG, name);
}

long c_model_animation_graph::load(char const *name, unsigned long flags)
{
	return tag_load(MODEL_ANIMATION_GRAPH_TAG, name, flags);
}
#endif // TAG_BUILD

long c_model_animation::get_compressed_data_size() const
{
	return data_sizes.get_compressed_data_size();
}

bool c_model_animation::member_of_variation_family() const
{
	return runtime_parent_animation_index != NONE || next_animation_index != NONE;
}

c_model_animation_graph const *c_model_animation_graph::get(long index)
{
	c_model_animation_graph const *graph = (c_model_animation_graph const *)tag_get(MODEL_ANIMATION_GRAPH_TAG, index);

	match_assert(THIS_FILE, 3399, graph->test_inheritance_list());

	return graph;
}

c_model_animation_graph *c_model_animation_graph::get_writable(long index)
{
	c_model_animation_graph *graph = (c_model_animation_graph *)tag_get(MODEL_ANIMATION_GRAPH_TAG, index);

	return graph;
}

c_model_animation const *c_model_animation_graph::get_local_animation(long index) const
{
	c_model_animation const *result = NULL;

	if (index != NONE)
	{
		match_assert(THIS_FILE, 3415, index >= 0);
		match_assert(THIS_FILE, 3416, index < resources.animations.count);

		result = TAG_BLOCK_GET_ELEMENT(&resources.animations, index, c_model_animation);
	}

	return result;
}

c_model_animation *c_model_animation_graph::get_local_writable_animation(long index)
{
	c_model_animation *result = NULL;

	if (index != NONE)
	{
		match_assert(THIS_FILE, 3430, index >= 0);
		match_assert(THIS_FILE, 3431, index < resources.animations.count);

		result = TAG_BLOCK_GET_ELEMENT(&resources.animations, index, c_model_animation);
	}

	return result;
}

c_model_animation const *c_model_animation_graph::get_animation(c_animation_id animation_id) const
{
	c_model_animation const *result = NULL;

	if (animation_id.valid())
	{
		if (animation_id.subgraph() == NONE)
		{
			result = get_local_animation(animation_id.index());
		}
		else
		{
			c_model_animation_graph const *graph = get_inherited_graph(animation_id.subgraph());

			result = graph->get_local_animation(animation_id.index());
		}
	}

	if (result)
	{
		precache_animation(animation_id);
	}

	return result;
}

c_model_animation const *c_model_animation_graph::get_animation_interface(c_animation_id animation_id) const
{
	return get_animation(animation_id);
}

animation_aiming_screen_bounds const *c_model_animation_graph::get_local_blend_screen_bounds(long index) const
{
	match_assert(THIS_FILE, 3472, index>=0 && index<resources.blend_screens.count);

	s_animation_blend_screen const *blend_screen = TAG_BLOCK_GET_ELEMENT(&resources.blend_screens, index, s_animation_blend_screen);

	return &blend_screen->bounds;
}

animation_aiming_screen_bounds const *c_model_animation_graph::get_blend_screen_bounds(c_animation_id animation_id) const
{
	animation_aiming_screen_bounds const *result = NULL;
	c_model_animation const *animation = NULL;
	c_model_animation_graph const *graph = this;

	if (animation_id.valid())
	{
		precache_animation(animation_id);

		if (animation_id.subgraph() != NONE)
		{
			graph = get_inherited_graph(animation_id.subgraph());
		}

		animation = graph->get_local_animation(animation_id.index());

		if (animation->blend_screen_index != NONE)
		{
			result = graph->get_local_blend_screen_bounds(animation->blend_screen_index);
		}
	}

	return result;
}

c_model_animation_graph const *c_model_animation_graph::get_parent_graph() const
{
	c_model_animation_graph const *graph = NULL;

	match_assert(THIS_FILE, 3506, test_inheritance_list());

	if (resources.parent_tag_reference.index != NONE)
	{
		graph = get(resources.parent_tag_reference.index);
	}

	return graph;
}

animation_graph_node *c_model_animation_graph::get_node(long index) const
{
	return TAG_BLOCK_GET_ELEMENT(&resources.node_list, index, animation_graph_node);
}

short c_model_animation::get_frame_count() const
{
	return frame_count;
}

c_model_animation_graph const *c_model_animation_graph::get_inherited_graph(long index) const
{
	match_assert(THIS_FILE, 3523, index>=0 && index<runtime_data.inheritence_block.count);
	match_assert(THIS_FILE, 3524, test_inheritance_list());

	c_model_animation_graph const *graph = NULL;

	if (index < runtime_data.inheritence_block.count)
	{
		s_animation_inheritence const *inheritence_data = TAG_BLOCK_GET_ELEMENT(&runtime_data.inheritence_block, index, s_animation_inheritence);

		if (inheritence_data->inherited_tag_reference.index != NONE)
		{
			graph = get(inheritence_data->inherited_tag_reference.index);
		}
	}

	match_assert(THIS_FILE, 3536, graph!=NULL);

	return graph;
}

s_animation_inheritence const *c_model_animation_graph::get_node_remap_data_for_animation(long graph_index, c_animation_id animation_id) const
{
	s_animation_inheritence const *inheritence_data = NULL;

	if (animation_id.valid() && animation_id.subgraph() >= 0 && animation_id.subgraph() < runtime_data.inheritence_block.count)
	{
		precache_animation(animation_id);

		s_animation_inheritence const *this_data = TAG_BLOCK_GET_ELEMENT(&runtime_data.inheritence_block, animation_id.subgraph(), s_animation_inheritence);

		match_assert(THIS_FILE, 3553, this_data->inherited_tag_reference.index!=NONE);

		if (this_data->inherited_tag_reference.index != NONE
			&& this_data->node_remap_flags.count > 0
			&& this_data->node_remap.count > 0
			&& this_data->node_remap_flags.address
			&& this_data->node_remap.address)
		{
			inheritence_data = this_data;
		}
		else
		{
			match_assert(THIS_FILE, 3566, graph_index!=NONE);

			if (this_data->inherited_tag_reference.index != NONE)
			{
				c_model_animation const *animation = get_animation(animation_id);

				error(_error_category_animation, _error_silent, "### WARNING Animation Graph [%s]: Inheritance data for %s in subgraph #%i (%s) is bad.",
					tag_get_name(graph_index),
					string_id_get_string_const(animation->name),
					animation_id.subgraph(),
					tag_get_name(this_data->inherited_tag_reference.index));
			}
			else
			{
				error(_error_category_animation, _error_silent, "### WARNING Animation Graph [%s]: Inheritance data is unusable for subgraph #%i.",
					tag_get_name(graph_index),
					animation_id.subgraph());
			}
		}
	}

	return inheritence_data;
}

short c_model_animation_graph::get_node_count() const
{
	return (short)resources.node_list.count;
}

short c_model_animation_graph::get_animation_count() const
{
	return (short)resources.animations.count;
}

c_weapon_class const *c_animation_mode::find_class(string_id class_name) const
{
	c_weapon_class const *result = (c_weapon_class const *)find_named_block_entry_with_size(&weapon_class, class_name, sizeof(c_weapon_class));

	return result;
}

c_weapon_type const *c_weapon_class::find_type(string_id type_name) const
{
	c_weapon_type const *result = (c_weapon_type const *)find_named_block_entry_with_size(&types, type_name, sizeof(c_weapon_type));

	return result;
}

c_animation_id c_weapon_type::find_action(string_id name) const
{
	c_animation_id result;
	s_animation_entry const *entry = (s_animation_entry const *)find_named_block_entry_with_size(&actions, name, sizeof(s_animation_entry));

	if (entry)
	{
		result = entry->animation;
	}

	return result;
}

c_animation_id c_weapon_type::find_overlay(string_id name) const
{
	c_animation_id result;
	s_animation_entry const *entry = (s_animation_entry const *)find_named_block_entry_with_size(&overlays, name, sizeof(s_animation_entry));

	if (entry)
	{
		result = entry->animation;
	}

	return result;
}

c_animation_id c_weapon_type::find_damage_animation(string_id name, long direction_index, long region_index) const
{
	c_animation_id result;
	s_animation_damage_actions const *damage_action = (s_animation_damage_actions const *)find_named_block_entry_with_size(&damage_animations, name, sizeof(s_animation_damage_actions));

	if (damage_action)
	{
		s_animation_damage_direction const *direction = TAG_BLOCK_GET_ELEMENT(&damage_action->direction, direction_index, s_animation_damage_direction);
		c_animation_id const *entry = TAG_BLOCK_GET_ELEMENT(&direction->region, region_index, c_animation_id);

		result = *entry;
	}

	return result;
}

c_animation_id c_weapon_type::find_transition(string_id src_action, char src_index_a, char src_index_b, string_id dest_mode, string_id dest_action, char dest_index_a, char dest_index_b, char transition_type) const
{
	c_animation_id result;

	for (long source_index = 0; source_index < transitions.count; source_index++)
	{
		s_animation_transition_source const *transition_set = TAG_BLOCK_GET_ELEMENT(&transitions, source_index, s_animation_transition_source);

		if (transition_set->state.name == src_action
			&& transition_set->state.index_a == src_index_a
			&& transition_set->state.index_b == src_index_b)
		{
			for (long dest_index = 0; dest_index < transition_set->destinations.count; dest_index++)
			{
				s_animation_transition_destination const *destination = TAG_BLOCK_GET_ELEMENT(&transition_set->destinations, dest_index, s_animation_transition_destination);

				if (destination->mode_name == dest_mode
					&& destination->state.name == dest_action
					&& destination->state.index_a == dest_index_a
					&& destination->state.index_b == dest_index_b
					&& destination->state.transition_type == transition_type)
				{
					result = destination->animation;

					return result;
				}
			}
		}
	}

	return result;
}

c_animation_mode const *c_model_animation_graph::find_mode(string_id name) const
{
	c_animation_mode const *result = (c_animation_mode const *)find_named_block_entry_with_size(&contents.modes, name, sizeof(c_animation_mode));

	return result;
}

c_vehicle_suspension const *c_model_animation_graph::find_suspension(string_id name) const
{
	c_vehicle_suspension const *result = (c_vehicle_suspension const *)find_named_block_entry_with_size(&contents.suspensions, name, sizeof(c_vehicle_suspension));

	return result;
}

s_object_overlay const *c_model_animation_graph::find_object_overlay(string_id name) const
{
	s_object_overlay const *result = (s_object_overlay const *)find_named_block_entry_with_size(&contents.object_overlays, name, sizeof(s_object_overlay));

	return result;
}

c_weapon_class const *c_model_animation_graph::find_weapon_class(string_id mode_name, string_id class_name) const
{
	c_weapon_class const *result = NULL;
	c_animation_mode const *mode = find_mode(mode_name);

	if (mode)
	{
		result = mode->find_class(class_name);
	}

	return result;
}

c_weapon_type const *c_model_animation_graph::find_weapon_type(string_id mode_name, string_id class_name, string_id type_name) const
{
	c_weapon_type const *result = NULL;
	c_weapon_class const *weapon_class = find_weapon_class(mode_name, class_name);

	if (weapon_class)
	{
		result = weapon_class->find_type(type_name);
	}

	return result;
}

string_id c_model_animation_graph::find_weapon_class_name(string_id weapon_name) const
{
	string_id weapon_class_name = _string_id_invalid;
	s_weapon_class_listing const *entry = (s_weapon_class_listing const *)find_named_block_entry_with_size(&runtime_data.weapon_block, weapon_name, sizeof(s_weapon_class_listing));

	if (entry)
	{
		weapon_class_name = entry->weapon_class;
	}

	return weapon_class_name;
}

c_animation_id c_model_animation_graph::find_state_animation_in_mode(string_id mode_name, string_id state_name, string_id *weapon_class_name, string_id *weapon_type_name) const
{
	c_animation_id animation_id;
	c_animation_mode const *mode = find_mode(mode_name);

	if (mode)
	{
		for (long class_index = 0; class_index < mode->weapon_class.count; class_index++)
		{
			c_weapon_class const *weapon_class = TAG_BLOCK_GET_ELEMENT(&mode->weapon_class, class_index, c_weapon_class);

			for (long type_index = 0; type_index < weapon_class->types.count; type_index++)
			{
				c_weapon_type const *weapon_type = TAG_BLOCK_GET_ELEMENT(&weapon_class->types, type_index, c_weapon_type);

				animation_id = weapon_type->find_action(state_name);

				if (animation_id.valid())
				{
					if (weapon_class_name)
					{
						*weapon_class_name = weapon_class->name;
					}

					if (weapon_type_name)
					{
						*weapon_type_name = weapon_type->name;
					}

					return animation_id;
				}
			}
		}
	}

	animation_id.clear();

	return animation_id;
}

c_animation_id c_model_animation_graph::find_action(string_id mode_name, string_id weapon_class_name, string_id weapon_name, string_id action_name, string_id *actual_mode_name, string_id *actual_weapon_class_name, string_id *actual_weapon_type_name) const
{
	c_animation_id animation_id;

	if (weapon_class_name != NONE)
	{
		string_id search_mode_name = _string_id_invalid;
		string_id search_weapon_class_name = _string_id_invalid;
		string_id search_weapon_type_name = _string_id_invalid;
		c_animation_search_path_iterator iterator;

		iterator.begin(this, mode_name, weapon_class_name, weapon_name);

		c_weapon_type const *weapon_type = iterator.get_next_weapon_type(&search_mode_name, &search_weapon_class_name, &search_weapon_type_name);

		while (!animation_id.valid() && weapon_type)
		{
			animation_id = weapon_type->find_action(action_name);

			if (!animation_id.valid())
			{
				weapon_type = iterator.get_next_weapon_type(&search_mode_name, &search_weapon_class_name, &search_weapon_type_name);
			}
		}

		if (actual_mode_name)
		{
			*actual_mode_name = search_mode_name;
		}

		if (actual_weapon_class_name)
		{
			*actual_weapon_class_name = search_weapon_class_name;
		}

		if (actual_weapon_type_name)
		{
			*actual_weapon_type_name = search_weapon_type_name;
		}

		if (animation_id.valid())
		{
			precache_animation(animation_id);
			precache_animations_in_precache_lists(mode_name, weapon_class_name, weapon_name, true, false);
			precache_animations_in_precache_lists(search_mode_name, search_weapon_class_name, search_weapon_type_name, true, false);
		}
	}

	return animation_id;
}

c_animation_id c_model_animation_graph::find_overlay(string_id mode_name, string_id weapon_class_name, string_id weapon_name, string_id overlay_name, string_id *actual_mode_name, string_id *actual_weapon_class_name, string_id *actual_weapon_type_name) const
{
	c_animation_id animation_id;

	if (weapon_class_name != NONE)
	{
		string_id search_mode_name = _string_id_invalid;
		string_id search_weapon_class_name = _string_id_invalid;
		string_id search_weapon_type_name = _string_id_invalid;
		c_animation_search_path_iterator iterator;

		iterator.begin(this, mode_name, weapon_class_name, weapon_name);

		c_weapon_type const *weapon_type = iterator.get_next_weapon_type(&search_mode_name, &search_weapon_class_name, &search_weapon_type_name);

		while (!animation_id.valid() && weapon_type)
		{
			animation_id = weapon_type->find_overlay(overlay_name);

			if (!animation_id.valid())
			{
				weapon_type = iterator.get_next_weapon_type(&search_mode_name, &search_weapon_class_name, &search_weapon_type_name);
			}
		}

		if (actual_mode_name)
		{
			*actual_mode_name = search_mode_name;
		}

		if (actual_weapon_class_name)
		{
			*actual_weapon_class_name = search_weapon_class_name;
		}

		if (actual_weapon_type_name)
		{
			*actual_weapon_type_name = search_weapon_type_name;
		}

		if (animation_id.valid())
		{
			precache_animation(animation_id);
			precache_animations_in_precache_lists(mode_name, weapon_class_name, weapon_name, true, false);
			precache_animations_in_precache_lists(search_mode_name, search_weapon_class_name, search_weapon_type_name, true, false);
		}
	}

	return animation_id;
}

c_animation_id c_model_animation_graph::find_damage_animation(string_id mode_name, string_id weapon_class_name, string_id weapon_name, string_id damage_name, long direction, long region, string_id *actual_mode_name, string_id *actual_weapon_class_name, string_id *actual_weapon_type_name) const
{
	c_animation_id animation_id;

	if (weapon_class_name != NONE)
	{
		string_id search_mode_name = _string_id_invalid;
		string_id search_weapon_class_name = _string_id_invalid;
		string_id search_weapon_type_name = _string_id_invalid;
		c_animation_search_path_iterator iterator;

		iterator.begin(this, mode_name, weapon_class_name, weapon_name);

		c_weapon_type const *weapon_type = iterator.get_next_weapon_type(&search_mode_name, &search_weapon_class_name, &search_weapon_type_name);

		while (!animation_id.valid() && weapon_type)
		{
			animation_id = weapon_type->find_damage_animation(damage_name, direction, region);

			if (!animation_id.valid())
			{
				weapon_type = iterator.get_next_weapon_type(&search_mode_name, &search_weapon_class_name, &search_weapon_type_name);
			}
		}

		if (actual_mode_name)
		{
			*actual_mode_name = search_mode_name;
		}

		if (actual_weapon_class_name)
		{
			*actual_weapon_class_name = search_weapon_class_name;
		}

		if (actual_weapon_type_name)
		{
			*actual_weapon_type_name = search_weapon_type_name;
		}

		if (animation_id.valid())
		{
			precache_animation(animation_id);
		}
	}

	return animation_id;
}

c_animation_id c_model_animation_graph::find_transition(string_id mode_name, string_id weapon_class_name, string_id weapon_name, string_id action_name, char src_index_a, char src_index_b, string_id dest_mode, string_id dest_action, char dest_index_a, char dest_index_b, char transition_type) const
{
	c_animation_id animation_id;

	if (weapon_class_name != NONE)
	{
		string_id search_mode_name = _string_id_invalid;
		string_id search_weapon_class_name = _string_id_invalid;
		string_id search_weapon_type_name = _string_id_invalid;
		c_animation_search_path_iterator iterator;

		iterator.begin(this, mode_name, weapon_class_name, weapon_name);

		c_weapon_type const *weapon_type = iterator.get_next_weapon_type(&search_mode_name, &search_weapon_class_name, &search_weapon_type_name);

		while (!animation_id.valid() && weapon_type)
		{
			animation_id = weapon_type->find_transition(action_name, src_index_a, src_index_b, dest_mode, dest_action, dest_index_a, dest_index_b, transition_type);

			if (!animation_id.valid())
			{
				weapon_type = iterator.get_next_weapon_type(&search_mode_name, &search_weapon_class_name, &search_weapon_type_name);
			}
		}

		if (animation_id.valid())
		{
			precache_animation(animation_id);
			precache_animations_in_precache_lists(dest_mode, search_weapon_class_name, search_weapon_type_name, true, false);
		}
	}

	return animation_id;
}

bool c_model_animation_graph::find_next_object_overlay(object_overlay_iterator *iterator) const
{
	short next_index = iterator->index + 1;

	match_assert(THIS_FILE, 4005, next_index>=0);

	if (next_index < contents.object_overlays.count)
	{
		iterator->index = next_index;

		s_object_overlay const *overlay = TAG_BLOCK_GET_ELEMENT(&contents.object_overlays, iterator->index, s_object_overlay);

		iterator->object_function_reference = overlay->object_function_reference;
		iterator->mode = overlay->mode;
		iterator->animation_id = overlay->animation;

		if (iterator->animation_id.valid())
		{
			precache_animation(iterator->animation_id);
		}

		return true;
	}

	return false;
}

bool c_model_animation_graph::find_next_vehicle_suspension(suspension_animation_iterator *iterator) const
{
	short next_index = iterator->index + 1;

	match_assert(THIS_FILE, 4033, next_index>=0);

	if (next_index < contents.suspensions.count)
	{
		iterator->index = next_index;

		c_vehicle_suspension const *suspension = TAG_BLOCK_GET_ELEMENT(&contents.suspensions, iterator->index, c_vehicle_suspension);

		iterator->animation_id = suspension->animation;
		iterator->compression_distance = suspension->compression_distance;
		iterator->extension_distance = suspension->extension_distance;
		iterator->marker_name = suspension->marker_name;
		iterator->offset = suspension->offset;
		iterator->suspension_index = next_index;
		iterator->region_name = suspension->region_name;
		iterator->destroyed_compression_distance = suspension->destroyed_compression_distance;
		iterator->destroyed_extension_distance = suspension->destroyed_extension_distance;
		iterator->destroyed_offset = suspension->destroyed_offset;

		if (iterator->animation_id.valid())
		{
			precache_animation(iterator->animation_id);
		}

		return true;
	}

	return false;
}

bool c_model_animation_graph::find_next_mode_ik_point(ik_point_iterator *iterator) const
{
	match_assert(THIS_FILE, 4066, iterator);

	long next_index = iterator->index + 1;

	match_assert(THIS_FILE, 4069, next_index>=0);

	bool finished = false;

	while (!finished)
	{
		c_animation_mode const *mode = NULL;

		while (iterator->pass < ik_point_iterator::k_total_mode_search_passes && !mode)
		{
			switch (iterator->pass)
			{
			case ik_point_iterator::_source_mode:
				mode = find_mode(iterator->mode_name);
				break;
			case ik_point_iterator::_universal_mode:
				mode = find_mode(_string_id_any);
				break;
			}

			if (!mode)
			{
				iterator->pass++;
				next_index = 0;
			}
		}

		if (mode)
		{
			if (next_index < mode->ik_points.count)
			{
				s_animation_ik_point const *ik_point = TAG_BLOCK_GET_ELEMENT(&mode->ik_points, next_index, s_animation_ik_point);

				iterator->marker_name = ik_point->marker;
				iterator->attach_to_marker_name = ik_point->parent;
				iterator->index = (short)next_index;

				return true;
			}

			/* an original bug: next_index is not set back to 0, so the next pass skips as many points as this one had */
			iterator->pass++;
		}
		else
		{
			finished = true;
		}
	}

	return false;
}

bool c_model_animation_graph::find_next_weapon_ik_point(ik_point_iterator *iterator) const
{
	match_assert(THIS_FILE, 4122, iterator);

	long next_index = iterator->index + 1;

	match_assert(THIS_FILE, 4125, next_index>=0);

	bool finished = false;

	while (!finished)
	{
		c_weapon_class const *weapon_class = NULL;

		while (iterator->pass < ik_point_iterator::k_total_weapon_search_passes && !weapon_class)
		{
			switch (iterator->pass)
			{
			case ik_point_iterator::_source_mode_and_weapon:
				weapon_class = find_weapon_class(iterator->mode_name, iterator->weapon_class_name);
				break;
			case ik_point_iterator::_source_mode_universal_weapon:
				weapon_class = find_weapon_class(iterator->mode_name, _string_id_any);
				break;
			case ik_point_iterator::_universal_mode_source_weapon:
				weapon_class = find_weapon_class(_string_id_any, iterator->weapon_class_name);
				break;
			case ik_point_iterator::_universal_mode_universal_weapon:
				weapon_class = find_weapon_class(_string_id_any, _string_id_any);
				break;
			}

			if (!weapon_class)
			{
				iterator->pass++;
				next_index = 0;
			}
		}

		if (weapon_class)
		{
			if (next_index < weapon_class->ik_points.count)
			{
				s_animation_ik_point const *ik_point = TAG_BLOCK_GET_ELEMENT(&weapon_class->ik_points, next_index, s_animation_ik_point);

				iterator->marker_name = ik_point->marker;
				iterator->attach_to_marker_name = ik_point->parent;
				iterator->index = (short)next_index;

				return true;
			}

			/* an original bug: next_index is not set back to 0, so the next pass skips as many points as this one had */
			iterator->pass++;
		}
		else
		{
			finished = true;
		}
	}

	return false;
}

c_animation_id c_model_animation_graph::find_animation(string_id name) const
{
	c_animation_id animation_id;
	c_model_animation_graph const *graph = this;
	long subgraph = NONE;

	while (graph && !animation_id.valid())
	{
		for (long i = 0; i < graph->resources.animations.count; i++)
		{
			c_model_animation const *animation = graph->get_local_animation(i);

			if (animation->name == name)
			{
				animation_id.set_subgraph((short)subgraph);
				animation_id.set_index((short)i);
				break;
			}
		}

		if (!animation_id.valid())
		{
			subgraph++;

			if (subgraph < runtime_data.inheritence_block.count)
			{
				graph = get_inherited_graph(subgraph);
			}
			else
			{
				graph = NULL;
			}
		}
	}

	if (animation_id.valid())
	{
		precache_animation(animation_id);
	}

	return animation_id;
}

void c_model_animation_graph::node_matrices_from_orientations(real_matrix4x3 *node_matrices, real_orientation const *node_orientations, real_point3d const *origin, real_vector3d const *forward, real_vector3d const *up) const
{
	real_matrix4x3 root_matrix;

	matrix4x3_from_point_and_vectors(&root_matrix, origin, forward, up);

	node_matrices_from_orientations(node_matrices, node_orientations, &root_matrix);
}

void c_model_animation_graph::node_matrices_from_orientations(real_matrix4x3 *node_matrices, real_orientation const *node_orientations, real_matrix4x3 const *root_matrix) const
{
	if (resources.node_list.count > 0)
	{
		long node_stack[MAXIMUM_NODES_PER_MODEL];
		long read_index = 0;
		long write_index = 1;

		node_stack[0] = 0;

		while (read_index != write_index)
		{
			long node_index = node_stack[read_index++];
			animation_graph_node const *node = get_node(node_index);
			real_matrix4x3 const *parent_matrix = node_index == 0 ? root_matrix : &node_matrices[node->parent_node_index];
			real_matrix4x3 orientation_matrix;

			matrix4x3_from_orientation(&orientation_matrix, &node_orientations[node_index]);
			matrix4x3_multiply(parent_matrix, &orientation_matrix, &node_matrices[node_index]);

			if (node->next_sibling_node_index != NONE)
			{
				match_assert(THIS_FILE, 4268, write_index<MAXIMUM_NODES_PER_MODEL);
				node_stack[write_index++] = node->next_sibling_node_index;
			}

			if (node->first_child_node_index != NONE)
			{
				match_assert(THIS_FILE, 4274, write_index<MAXIMUM_NODES_PER_MODEL);
				node_stack[write_index++] = node->first_child_node_index;
			}
		}
	}
}

/* The child node is mirrored and attached to the alternate parent. */
void c_model_animation_graph::node_matrices_from_orientations_with_reparenting(real_matrix4x3 *node_matrices, real_orientation const *node_orientations, real_matrix4x3 const *root_matrix, short child_node_index, short alternate_parent_node_index) const
{
	match_assert(THIS_FILE, 4297, child_node_index != NONE);
	match_assert(THIS_FILE, 4298, alternate_parent_node_index != NONE);
	match_assert(THIS_FILE, 4299, alternate_parent_node_index < child_node_index);

	if (resources.node_list.count > 0)
	{
		long node_stack[MAXIMUM_NODES_PER_MODEL];
		long read_index = 0;
		long write_index = 1;

		node_stack[0] = 0;

		while (read_index != write_index)
		{
			long node_index = node_stack[read_index++];
			animation_graph_node const *node = get_node(node_index);
			real_matrix4x3 const *parent_matrix = node_index == 0 ? root_matrix : &node_matrices[node->parent_node_index];
			real_matrix4x3 orientation_matrix;

			matrix4x3_from_orientation(&orientation_matrix, &node_orientations[node_index]);

			if (child_node_index == node_index)
			{
				real_point3d child_pos;
				real_vector3d child_forward;
				real_vector3d child_up;

				parent_matrix = &node_matrices[alternate_parent_node_index];

				matrix4x3_to_point_and_vectors(&orientation_matrix, &child_pos, &child_forward, &child_up);
				child_pos.y = -child_pos.y;
				child_forward.j = -child_forward.j;
				child_up.j = -child_up.j;
				matrix4x3_from_point_and_vectors(&orientation_matrix, &child_pos, &child_forward, &child_up);
			}

			matrix4x3_multiply(parent_matrix, &orientation_matrix, &node_matrices[node_index]);

			if (node->next_sibling_node_index != NONE)
			{
				match_assert(THIS_FILE, 4342, write_index<MAXIMUM_NODES_PER_MODEL);
				node_stack[write_index++] = node->next_sibling_node_index;
			}

			if (node->first_child_node_index != NONE)
			{
				match_assert(THIS_FILE, 4348, write_index<MAXIMUM_NODES_PER_MODEL);
				node_stack[write_index++] = node->first_child_node_index;
			}
		}
	}
}

long c_model_animation_graph::find_node(string_id name) const
{
	for (long animation_graph_node_index = 0; animation_graph_node_index < resources.node_list.count; animation_graph_node_index++)
	{
		struct animation_graph_node const *animation_graph_node = get_node(animation_graph_node_index);

		if (animation_graph_node->name == name)
		{
			return animation_graph_node_index;
		}
	}

	return NONE;
}

long c_model_animation_graph::find_node_with_flags(unsigned long flags) const
{
	for (long animation_graph_node_index = 0; animation_graph_node_index < resources.node_list.count; animation_graph_node_index++)
	{
		struct animation_graph_node const *animation_graph_node = get_node(animation_graph_node_index);

		if ((animation_graph_node->model_flags & flags) == flags)
		{
			return animation_graph_node_index;
		}
	}

	return NONE;
}

bool c_model_animation_graph::build_model_mapping_table(long model_index, long *model_node_count, long *model_node_indices_to_animation_node_indices) const
{
	render_model_definition const *model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, model_index);
	bool success = true;
	long model_node_index;

	match_assert(THIS_FILE, 4396, model_node_count);
	match_assert(THIS_FILE, 4397, model_node_indices_to_animation_node_indices);

	*model_node_count = model->nodes.count;

	for (model_node_index = 0; model_node_index < model->nodes.count; model_node_index++)
	{
		render_model_node const *model_node = TAG_BLOCK_GET_ELEMENT(&model->nodes, model_node_index, render_model_node const);
		long matching_animation_graph_node_index = NONE;

		for (long animation_graph_node_index = 0; animation_graph_node_index < resources.node_list.count; animation_graph_node_index++)
		{
			struct animation_graph_node const *animation_graph_node = get_node(animation_graph_node_index);

			if (*(string_id const *)&model_node->name == animation_graph_node->name)
			{
				matching_animation_graph_node_index = animation_graph_node_index;
				break;
			}
		}

		model_node_indices_to_animation_node_indices[model_node_index] = matching_animation_graph_node_index;

		if (matching_animation_graph_node_index == NONE)
		{
			error(_error_category_animation, _error_silent, "### WARNING first-person model %s node %s couldn't find a matching node in animation rig and will animate incorrectly!",
				tag_name_strip_path(tag_get_name(model_index)), model_node->name.get_string());
			success = false;
		}
	}

	return success;
}

animation_graph_sound_reference const *c_model_animation_graph::get_sound_reference(long index) const
{
	return index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&resources.sound_references, index, animation_graph_sound_reference const);
}

animation_graph_effect_reference const *c_model_animation_graph::get_effect_reference(long index) const
{
	return index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&resources.effect_references, index, animation_graph_effect_reference const);
}

#ifdef TAG_BUILD
#else

void *find_named_block_entry_with_size(tag_block const *block, string_id label, long size)
{
	long total_count = block->count;
	void *result = NULL;
	c_profile_section_scoped profile_scope_find_named_block_entry_with_size(&profile_section_find_named_block_entry_with_size);
	long range_start = 0;
	long range_end = total_count - 1;
	bool finished = false;

	while (result == NULL && !finished && range_end >= range_start)
	{
		finished = range_start == range_end;

		long test_entry = (range_start + range_end) >> 1;
		string_id *element_label = (string_id *)tag_block_get_element_with_size(block, test_entry, size);

		if (*element_label == label)
		{
			result = element_label;
		}
		else if (*element_label > label)
		{
			range_end = test_entry - 1;
		}
		else if (*element_label < label)
		{
			range_start = test_entry + 1;
		}
	}

	return result;
}
#endif

#ifdef TAG_BUILD

void c_model_animation_graph::sort_contents()
{
	contents.sort();
}

void c_model_animation_graph::sort_animations(short *output_list, unsigned long buffer_size)
{
	unsigned long total_animations = resources.animations.count;

	match_assert(THIS_FILE, 4464, !output_list || buffer_size>=total_animations);

	/* one more than there are, so that it is never empty */
	short *old_indices = new short[total_animations + 1];
	unsigned long index;

	for (index = 0; index < total_animations; index++)
	{
		old_indices[index] = (short)index;
	}

	for (unsigned long index_a = 0; index_a < total_animations - 1; index_a++)
	{
		for (unsigned long index_b = index_a + 1; index_b < total_animations; index_b++)
		{
			c_model_animation const *animation_a = get_local_writable_animation(index_a);
			c_model_animation const *animation_b = get_local_writable_animation(index_b);
			char const *name = string_id_get_string_const(animation_a->name);
			char const *test_name = string_id_get_string_const(animation_b->name);

			if (strcmp(name, test_name) > 0)
			{
				tag_block_swap_elements(&resources.animations, index_a, index_b);
				long swap_index = old_indices[index_a];

				old_indices[index_a] = old_indices[index_b];
				old_indices[index_b] = (short)swap_index;
			}
		}
	}

	if (output_list)
	{
		for (unsigned long old_index = 0; old_index < total_animations; old_index++)
		{
			for (index = 0; index < total_animations; index++)
			{
				if (old_indices[index] == old_index)
				{
					output_list[old_index] = (short)index;
				}
			}
		}
	}

	delete[] old_indices;
}

bool c_model_animation_graph::validate_variation_links(long graph_index)
{
	bool result = true;
	long total_animations = resources.animations.count;

	for (long index = 0; index < total_animations; index++)
	{
		c_model_animation *animation = get_local_writable_animation(index);

		if (animation->next_animation_index != NONE && animation->next_animation_index >= total_animations)
		{
			error(_error_category_animation, _error_silent, "Invalid variant link for animation '%s' in graph [%s]", string_id_get_string_const(animation->name), tag_get_name(graph_index));
			animation->next_animation_index = NONE;
			result = false;
		}

		if (animation->runtime_parent_animation_index != NONE && animation->runtime_parent_animation_index >= total_animations)
		{
			error(_error_category_animation, _error_silent, "Invalid runtime parent for animation '%s' in graph [%s]", string_id_get_string_const(animation->name), tag_get_name(graph_index));
			animation->runtime_parent_animation_index = NONE;
			result = false;
		}
	}

	return result;
}

/* "name", "name:var1" and "name:var2" are variations of each other */
void c_model_animation_graph::build_variation_links()
{
	long total_animations = resources.animations.count;
	long index;

	for (index = 0; index < total_animations; index++)
	{
		c_model_animation *animation = get_local_writable_animation(index);

		animation->runtime_parent_animation_index = NONE;
		animation->next_animation_index = NONE;
	}

	for (index = 0; index < total_animations; index++)
	{
		c_model_animation *animation = get_local_writable_animation(index);

		if (animation->runtime_parent_animation_index == NONE)
		{
			char animation_name[128];
			char rev_animation_name[128];
			long compare_length;

			string_id_get_string(animation->name, animation_name);
			string_id_get_string(animation->name, rev_animation_name);
			_strrev(rev_animation_name);

			char const *reversed_suffix = strstr(rev_animation_name, reversed_variation_suffix);

			compare_length = strlen(animation_name);
			if (reversed_suffix)
			{
				compare_length -= reversed_suffix - rev_animation_name;
			}
			else
			{
				strncat_debug(animation_name, variation_suffix, sizeof(animation_name) - strlen(variation_suffix));
				compare_length = strlen(animation_name);
			}

			c_model_animation *previous_animation = animation;

			for (long test_index = 0; test_index < total_animations; test_index++)
			{
				if (test_index != index)
				{
					c_model_animation *test_animation = get_local_writable_animation(test_index);

					if (test_animation->runtime_parent_animation_index == NONE)
					{
						char const *test_name = string_id_get_string_const(test_animation->name);

						if (strncmp(animation_name, test_name, compare_length) == 0)
						{
							match_assert(THIS_FILE, 4611, test_index >=0 && test_index<total_animations);

							previous_animation->next_animation_index = (short)test_index;
							test_animation->runtime_parent_animation_index = (short)index;
							previous_animation = test_animation;
							animation->weight = MAX(animation->weight, k_real_epsilon);
							test_animation->weight = MAX(test_animation->weight, k_real_epsilon);
						}
					}
				}
			}
		}
	}
}

/* the weight of a variation becomes the upper end of its part of 0 to 1 */
void c_model_animation_graph::normalize_variation_weights()
{
	long total_animations = resources.animations.count;

	for (long index = 0; index < total_animations; index++)
	{
		c_model_animation *animation = get_local_writable_animation(index);

		if (animation->runtime_parent_animation_index == NONE && animation->next_animation_index != NONE)
		{
			real total_weight = 0.0f;
			long variation_index = index;

			while (variation_index != NONE)
			{
				c_model_animation *variation = get_local_writable_animation(variation_index);

				variation->weight = MAX(variation->weight, k_real_epsilon);
				total_weight += variation->weight;
				variation_index = variation->next_animation_index;
			}

			real cumulative_weight = 0.0f;
			c_model_animation *last_variation = NULL;

			variation_index = index;

			while (variation_index != NONE)
			{
				last_variation = get_local_writable_animation(variation_index);
				cumulative_weight += last_variation->weight;
				last_variation->weight = (1.0f / total_weight) * cumulative_weight;
				variation_index = last_variation->next_animation_index;
			}

			if (last_variation)
			{
				last_variation->weight = 1.0f;
			}
		}
	}
}

/* The game searches the blocks of a cache file by the value of the string_id. In a tag they are sorted by name, with "any" in front. */
static void sort_named_block(tag_block *block)
{
	match_assert(THIS_FILE, 4679, block);
	match_assert(THIS_FILE, 4680, block->definition->field_sets->field_ptr->type == _field_string_id);

	long count = block->count;
	long index_a;
	long index_b;

	if (g_cache_file_build_in_progress)
	{
		for (index_a = 0; index_a < count - 1; index_a++)
		{
			string_id name_a = *(string_id *)tag_block_get_element(block, index_a);

			for (index_b = index_a + 1; index_b < count; index_b++)
			{
				string_id name_b = *(string_id *)tag_block_get_element(block, index_b);

				if (name_a > name_b)
				{
					tag_block_swap_elements(block, index_a, index_b);
					name_a = name_b;
				}
			}
		}
	}
	else
	{
		bool found_any = false;

		for (index_a = 0; index_a < count; index_a++)
		{
			if (*(string_id *)tag_block_get_element(block, index_a) == _string_id_any)
			{
				found_any = true;

				if (index_a > 0)
				{
					tag_block_swap_elements(block, index_a, 0);
				}
			}
		}

		for (index_a = found_any ? 1 : 0; index_a < count - 1; index_a++)
		{
			char const *top_name = string_id_get_string_const(*(string_id *)tag_block_get_element(block, index_a));

			for (index_b = index_a + 1; index_b < count; index_b++)
			{
				char const *test_name = string_id_get_string_const(*(string_id *)tag_block_get_element(block, index_b));

				if (strcmp(top_name, test_name) > 0)
				{
					tag_block_swap_elements(block, index_a, index_b);
					top_name = test_name;
				}
			}
		}
	}
}

/* finds the nodes of the parent in this graph */
bool c_model_animation_graph::build_node_remap(long graph_index, long parent_graph_index, s_animation_inheritence *inheritence_data, c_model_animation_graph const *parent_graph) const
{
	bool result = false;
	tag_block const *parent_nodes = &parent_graph->resources.node_list;

	if (parent_nodes->count > 0)
	{
		result = true;

		tag_block *node_remap = &inheritence_data->node_remap;
		long parent_node_index;

		inheritence_data->inheritance_flags = resources.inheritance_flags;
		tag_block_resize(node_remap, parent_nodes->count);
		tag_block_resize(&inheritence_data->node_remap_flags, BIT_VECTOR_SIZE_IN_LONGS(parent_nodes->count));

		unsigned long *node_bit_vector = (unsigned long *)inheritence_data->node_remap_flags.address;

		csmemset(node_bit_vector, 0, BIT_VECTOR_SIZE_IN_LONGS(parent_nodes->count) * sizeof(unsigned long));

		for (parent_node_index = 0; parent_node_index < node_remap->count; parent_node_index++)
		{
			*TAG_BLOCK_GET_ELEMENT(node_remap, parent_node_index, short) = NONE;
		}

		inheritence_data->z_scale = 1.0f;

		if (resources.node_list.count > 0)
		{
			animation_graph_node const *parent_root = TAG_BLOCK_GET_ELEMENT(parent_nodes, 0, animation_graph_node);
			animation_graph_node const *root = TAG_BLOCK_GET_ELEMENT(&resources.node_list, 0, animation_graph_node);

			inheritence_data->z_scale = parent_root->z_pos != 0.0f ? root->z_pos / parent_root->z_pos : 1.0f;
		}

		for (parent_node_index = 0; parent_node_index < parent_nodes->count; parent_node_index++)
		{
			animation_graph_node const *parent_node = TAG_BLOCK_GET_ELEMENT(parent_nodes, parent_node_index, animation_graph_node);
			short *remapped_node_index = TAG_BLOCK_GET_ELEMENT(node_remap, parent_node_index, short);

			*remapped_node_index = NONE;

			for (long node_index = 0; node_index < resources.node_list.count; node_index++)
			{
				animation_graph_node const *node = get_node(node_index);

				if (node->name == parent_node->name)
				{
					animation_graph_node const *node_parent = node->parent_node_index >= 0 ? get_node(node->parent_node_index) : NULL;
					animation_graph_node const *parent_node_parent = parent_node->parent_node_index >= 0 ? parent_graph->get_node(parent_node->parent_node_index) : NULL;

					if (node_parent && parent_node_parent && node_parent->name != parent_node_parent->name)
					{
						error(_error_category_animation, _error_silent, "Failed to inherit graph [%s] from graph [%s]. Node %s appears in both graphs, but has different parents in each.",
							tag_get_name(parent_graph_index), tag_get_name(graph_index), string_id_get_string_const(node->name));
						result = false;
					}
					else
					{
						*remapped_node_index = (short)node_index;
						BIT_VECTOR_SET_FLAG(node_bit_vector, parent_node_index, true);
					}
				}
			}
		}

		if (result)
		{
			bool found_common_node = false;

			for (parent_node_index = 0; parent_node_index < node_remap->count; parent_node_index++)
			{
				if (*TAG_BLOCK_GET_ELEMENT(node_remap, parent_node_index, short) != NONE && BIT_VECTOR_TEST_FLAG(node_bit_vector, parent_node_index))
				{
					found_common_node = true;
				}
			}

			if (!found_common_node)
			{
				error(_error_category_animation, _error_silent, "Animation graph %s inherits %s, but they share no common nodes", tag_get_name(graph_index), tag_get_name(parent_graph_index));
			}

			result = found_common_node;
		}
	}

	return result;
}

void c_model_animation_graph::build_inheritance_list(long graph_index)
{
	c_model_animation_graph const *parent_graph = get_parent_graph();

	if (parent_graph)
	{
		c_model_animation_graph const *graph = this;

		tag_block_delete_all_elements(&runtime_data.inheritence_block);

		while (parent_graph)
		{
			match_assert(THIS_FILE, 4876, parent_graph != this);

			long index = tag_block_add_element(&runtime_data.inheritence_block);

			match_assert(THIS_FILE, 4879, index != NONE);

			s_animation_inheritence *inheritence_data = (s_animation_inheritence *)tag_block_get_element(&runtime_data.inheritence_block, index);

			tag_reference_copy(&graph->resources.parent_tag_reference, &inheritence_data->inherited_tag_reference);

			if (!build_node_remap(graph_index, graph->resources.parent_tag_reference.index, inheritence_data, parent_graph))
			{
				tag_block_delete_element(&runtime_data.inheritence_block, index);
				match_assert(THIS_FILE, 4894, runtime_data.inheritence_block.count == index);
			}
			else
			{
				match_assert(THIS_FILE, 4898, inheritence_data->inherited_tag_reference.index != NONE);
				match_assert(THIS_FILE, 4899, inheritence_data->node_remap.count> 0);
				match_assert(THIS_FILE, 4900, inheritence_data->node_remap_flags.count> 0);
				match_assert(THIS_FILE, 4901, inheritence_data->node_remap.address);
				match_assert(THIS_FILE, 4902, inheritence_data->node_remap_flags.address);
			}

			graph = parent_graph;
			parent_graph = graph->get_parent_graph();
		}
	}
}

/* which class each weapon belongs to */
void c_model_animation_graph::build_weapon_list()
{
	tag_block *weapon_block = &runtime_data.weapon_block;

	tag_block_delete_all_elements(weapon_block);

	long listing_index = tag_block_add_element(weapon_block);
	s_weapon_class_listing *listing = (s_weapon_class_listing *)tag_block_get_element(weapon_block, listing_index);

	listing->weapon_name = _string_id_any;
	listing->weapon_class = _string_id_any;

	for (long mode_index = 0; mode_index < contents.modes.count; mode_index++)
	{
		c_animation_mode const *mode = TAG_BLOCK_GET_ELEMENT(&contents.modes, mode_index, c_animation_mode);

		for (long class_index = 0; class_index < mode->weapon_class.count; class_index++)
		{
			c_weapon_class const *weapon_class = TAG_BLOCK_GET_ELEMENT(&mode->weapon_class, class_index, c_weapon_class);

			for (long type_index = 0; type_index < weapon_class->types.count; type_index++)
			{
				c_weapon_type const *weapon_type = TAG_BLOCK_GET_ELEMENT(&weapon_class->types, type_index, c_weapon_type);

				if (weapon_type->name != _string_id_any)
				{
					listing = (s_weapon_class_listing *)find_named_block_entry_with_size(weapon_block, weapon_type->name, sizeof(s_weapon_class_listing));

					if (!listing)
					{
						listing = (s_weapon_class_listing *)tag_block_get_element(weapon_block, tag_block_add_element(weapon_block));
						listing->weapon_name = weapon_type->name;
						listing->weapon_class = weapon_class->name;
					}
					else if (listing->weapon_class == _string_id_any || listing->weapon_class == _string_id_dual)
					{
						listing->weapon_class = weapon_class->name;
					}
				}
			}
		}
	}

	sort_named_block(weapon_block);
}

/* the animations of an element that comes from the parent are in the next graph of the inheritance list */
static void increment_animation_subgraphs(tag_block *block, long element_index)
{
	tag_block_definition const *definition = block->definition;
	tag_field_scan_state source;

	tag_field_scan_state_new(&source, definition->current_field_set->field_ptr, tag_block_get_element(block, element_index));
	tag_field_scan_state_add_all_field_types(&source);

	while (tag_field_scan(&source))
	{
		if (source.fields == animation_index_struct.struct_block_definition->field_sets->field_ptr)
		{
			c_animation_id *animation_index = (c_animation_id *)source.address;

			if (animation_index->valid())
			{
				animation_index->set_subgraph(animation_index->subgraph() + 1);
			}

			break;
		}

		if (source.field->type == _field_struct)
		{
			if (((tag_struct_definition const *)source.field->definition)->tag == 'ANII')
			{
				c_animation_id *animation_index = (c_animation_id *)source.address;

				if (animation_index->valid())
				{
					animation_index->set_subgraph(animation_index->subgraph() + 1);
				}
			}
		}
		else if (source.field->type == _field_block)
		{
			tag_block *child_block = (tag_block *)source.address;
			long child_count = child_block->count;

			for (long child_index = 0; child_index < child_count; child_index++)
			{
				increment_animation_subgraphs(child_block, child_index);
			}
		}
	}
}

/* adds the elements whose names the destination does not have */
static void inherit_named_block(tag_block const *src, tag_block *dest)
{
	match_assert(THIS_FILE, 5018, src);
	match_assert(THIS_FILE, 5019, dest);
	match_assert(THIS_FILE, 5021, src->definition->field_sets->field_ptr->type == _field_string_id);
	match_assert(THIS_FILE, 5022, dest->definition->field_sets->field_ptr->type == _field_string_id);

	for (long source_index = 0; source_index < src->count; source_index++)
	{
		string_id const *source_name = (string_id const *)tag_block_get_element(src, source_index);

		if (find_named_block_entry_index(dest, *source_name) == NONE)
		{
			long destination_index = tag_block_add_element(dest);

			duplicate_recursive_tag_block(src, source_index, dest, destination_index);
			increment_animation_subgraphs(dest, destination_index);
		}
	}
}

/* the name of the index in the block is element_index */
#define DELETE_ELEMENTS_NOT_USED_ON_PLAYER(block, animation_id) \
	{ \
		long element_index = 0; \
		while (element_index < (block)->count) \
		{ \
			c_model_animation const *animation = get_animation(animation_id); \
			if (animation && TEST_BIT(animation->production_flags, _animation_do_not_inherit_for_player_graphs_bit)) \
			{ \
				tag_block_delete_element(block, element_index); \
			} \
			else \
			{ \
				element_index++; \
			} \
		} \
	}

void c_model_animation_graph::remove_animations_not_used_on_player()
{
	if (TEST_BIT(resources.inheritance_flags, k_inherit_for_use_on_player))
	{
		DELETE_ELEMENTS_NOT_USED_ON_PLAYER(&contents.suspensions, TAG_BLOCK_GET_ELEMENT(&contents.suspensions, element_index, c_vehicle_suspension)->animation);
		DELETE_ELEMENTS_NOT_USED_ON_PLAYER(&contents.object_overlays, TAG_BLOCK_GET_ELEMENT(&contents.object_overlays, element_index, s_object_overlay)->animation);

		for (long mode_index = 0; mode_index < contents.modes.count; mode_index++)
		{
			c_animation_mode *mode = (c_animation_mode *)tag_block_get_element(&contents.modes, mode_index);

			for (long class_index = 0; class_index < mode->weapon_class.count; class_index++)
			{
				c_weapon_class *weapon_class = (c_weapon_class *)tag_block_get_element(&mode->weapon_class, class_index);

				for (long type_index = 0; type_index < weapon_class->types.count; type_index++)
				{
					c_weapon_type *weapon_type = (c_weapon_type *)tag_block_get_element(&weapon_class->types, type_index);

					DELETE_ELEMENTS_NOT_USED_ON_PLAYER(&weapon_type->actions, TAG_BLOCK_GET_ELEMENT(&weapon_type->actions, element_index, s_animation_entry)->animation);
					DELETE_ELEMENTS_NOT_USED_ON_PLAYER(&weapon_type->overlays, TAG_BLOCK_GET_ELEMENT(&weapon_type->overlays, element_index, s_animation_entry)->animation);

					for (long damage_index = 0; damage_index < weapon_type->damage_animations.count; damage_index++)
					{
						s_animation_damage_actions *damage_actions = TAG_BLOCK_GET_ELEMENT(&weapon_type->damage_animations, damage_index, s_animation_damage_actions);

						for (long direction_index = 0; direction_index < damage_actions->direction.count; direction_index++)
						{
							s_animation_damage_direction *damage_direction = TAG_BLOCK_GET_ELEMENT(&damage_actions->direction, direction_index, s_animation_damage_direction);

							DELETE_ELEMENTS_NOT_USED_ON_PLAYER(&damage_direction->region, *TAG_BLOCK_GET_ELEMENT(&damage_direction->region, element_index, c_animation_id));
						}
					}

					for (long transition_index = 0; transition_index < weapon_type->transitions.count; transition_index++)
					{
						s_animation_transition_source *transition = TAG_BLOCK_GET_ELEMENT(&weapon_type->transitions, transition_index, s_animation_transition_source);

						DELETE_ELEMENTS_NOT_USED_ON_PLAYER(&transition->destinations, TAG_BLOCK_GET_ELEMENT(&transition->destinations, element_index, s_animation_transition_destination)->animation);
					}
				}
			}
		}

		long animation_index = 0;

		while (animation_index < resources.animations.count)
		{
			c_model_animation const *animation = TAG_BLOCK_GET_ELEMENT(&resources.animations, animation_index, c_model_animation);

			if (TEST_BIT(animation->production_flags, _animation_do_not_inherit_for_player_graphs_bit))
			{
				remove_animation(NULL, animation_index);
			}
			else
			{
				animation_index++;
			}
		}
	}
}

void c_model_animation_graph::inherit_contents()
{
	if (runtime_data.inheritence_block.count > 0)
	{
		s_animation_inheritence const *inheritence_data = (s_animation_inheritence const *)tag_block_get_element(&runtime_data.inheritence_block, 0);

		match_assert(THIS_FILE, 5194, inheritence_data);
		match_assert(THIS_FILE, 5195, inheritence_data->inherited_tag_reference.index != NONE);

		c_model_animation_graph const *parent_graph = get(inheritence_data->inherited_tag_reference.index);

		match_assert(THIS_FILE, 5197, parent_graph);

		inherit_named_block(&parent_graph->contents.suspensions, &contents.suspensions);
		inherit_named_block(&parent_graph->contents.object_overlays, &contents.object_overlays);
		inherit_named_block(&parent_graph->contents.modes, &contents.modes);

		for (long mode_index = 0; mode_index < parent_graph->contents.modes.count; mode_index++)
		{
			c_animation_mode const *source_mode = (c_animation_mode const *)tag_block_get_element(&parent_graph->contents.modes, mode_index);
			c_animation_mode *dest_mode = (c_animation_mode *)find_named_block_entry_with_size(&contents.modes, source_mode->name, sizeof(c_animation_mode));

			match_assert(THIS_FILE, 5207, dest_mode);

			inherit_named_block(&source_mode->weapon_class, &dest_mode->weapon_class);

			for (long class_index = 0; class_index < source_mode->weapon_class.count; class_index++)
			{
				c_weapon_class const *source_class = (c_weapon_class const *)tag_block_get_element(&source_mode->weapon_class, class_index);
				c_weapon_class *dest_class = (c_weapon_class *)find_named_block_entry_with_size(&dest_mode->weapon_class, source_class->name, sizeof(c_weapon_class));

				match_assert(THIS_FILE, 5215, dest_class);

				inherit_named_block(&source_class->types, &dest_class->types);

				for (long type_index = 0; type_index < source_class->types.count; type_index++)
				{
					c_weapon_type const *source_type = (c_weapon_type const *)tag_block_get_element(&source_class->types, type_index);
					c_weapon_type *dest_type = (c_weapon_type *)find_named_block_entry_with_size(&dest_class->types, source_type->name, sizeof(c_weapon_type));

					match_assert(THIS_FILE, 5223, dest_type);

					inherit_named_block(&source_type->actions, &dest_type->actions);
					inherit_named_block(&source_type->overlays, &dest_type->overlays);
					inherit_named_block(&source_type->damage_animations, &dest_type->damage_animations);
					inherit_named_block(&source_type->transitions, &dest_type->transitions);
				}
			}
		}
	}

	remove_animations_not_used_on_player();
}

bool c_model_animation_graph::recompress_animations(long graph_index, bool force, bool compress)
{
	long animation_index;

	if (resources.compression_codec_version == 0 || resources.compression_codec_version == 1)
	{
		choose_desired_compression_settings();
		force = true;
	}
	else if (resources.compression_codec_version != k_current_animation_codec_pack)
	{
		force = true;
	}

	if (force)
	{
		error(_error_category_animation, _error_silent, "Animation graph [%s] required recompression during post-process. Please re-import the graph.", tag_get_name(graph_index));
	}

	for (animation_index = 0; animation_index < resources.animations.count; animation_index++)
	{
		c_model_animation *animation = get_local_writable_animation(animation_index);

		if (!(animation->internal_flags & (FLAG(_animation_written_to_cache_bit) | FLAG(_animation_compression_disabled_bit))))
		{
			if (animation->contains_compressed_data() && animation->contains_uncompressed_data())
			{
				if (animation->blend_screen_index != NONE)
				{
					c_animation_data animation_data;

					animation->get_local_animation_data(&animation_data);
					animation->desired_compression_setting = _animation_compression_best_accuracy;

					if (((s_animation_codec_header const *)animation_data.get_compressed_data())->compression_type != _blend_screen_codec)
					{
						animation->desired_compression_setting = _animation_compression_best_accuracy;
						compress_animation(graph_index, animation, animation->desired_compression_setting);
					}
				}
			}
			else if (animation->desired_compression_setting != _animation_compression_best_accuracy)
			{
				char const *name = string_id_get_string_const(animation->name);

				if (strstr(name, ":acc_") && animation->frame_count < 10)
				{
					animation->desired_compression_setting = _animation_compression_best_accuracy;
					compress_animation(graph_index, animation, animation->desired_compression_setting);
				}
			}
		}
	}

	long total_recompressed = 0;

	if (compress || force)
	{
		for (animation_index = 0; animation_index < resources.animations.count; animation_index++)
		{
			c_model_animation *animation = get_local_writable_animation(animation_index);

			if (!TEST_BIT(animation->internal_flags, _animation_written_to_cache_bit))
			{
				if ((!TEST_BIT(animation->internal_flags, _animation_compression_disabled_bit) && animation->current_compression_setting != animation->desired_compression_setting) || force)
				{
					total_recompressed++;
					compress_animation(graph_index, animation, animation->desired_compression_setting);
				}
			}
		}

		if (total_recompressed > 0)
		{
			error(_error_category_animation, _error_silent, "Animation graph [%s] had %i animations recompressed. Re-import the graph to avoid this operation.", tag_get_name(graph_index), total_recompressed);
		}
	}

	resources.compression_codec_version = k_current_animation_codec_pack;

	return true;
}

bool c_model_animation_graph::prepare_to_save(long graph_index)
{
	return recompress_animations(graph_index, false, true);
}

void c_model_animation_graph::rebuild_inheritance(long graph_index)
{
	update_parent_graph_index(graph_index);
	inherit_contents();
	build_weapon_list();
	contents.sort();
}

void c_model_animation_graph::remove_data_not_used_at_runtime()
{
	for (long animation_index = 0; animation_index < resources.animations.count; animation_index++)
	{
		c_model_animation *animation = get_local_writable_animation(animation_index);

		if (!TEST_BIT(animation->internal_flags, _animation_written_to_cache_bit))
		{
			animation->remove_uncompressed_data();

			if (animation->animation_type != _animation_base)
			{
				animation->remove_default_data();
				animation->remove_static_node_flags();
			}
		}
	}
}

bool c_model_animation_graph::postprocess(long graph_index, bool for_editing)
{
	bool result = true;

	clear_precache_lists();
	update_parent_graph_index(graph_index);

	if (!TEST_BIT(resources.flags, k_imported_with_codec_compressors_bit) || !resources.compression_codec_version)
	{
		choose_desired_compression_settings();
	}

	for (long animation_index = 0; animation_index < resources.animations.count; animation_index++)
	{
		c_model_animation *animation = get_local_writable_animation(animation_index);

		if (animation->animation_tag_data.size > 0)
		{
			SET_BIT(animation->internal_flags, _animation_written_to_cache_bit, false);
		}

		animation->parent_graph_starting_index = NONE;
	}

	tag_block_resize(&runtime_data.inheritence_block, 0);
	tag_block_resize(&runtime_data.weapon_block, 0);
	csmemset(&runtime_data.left_arm_bit_vector, 0, sizeof(runtime_data.left_arm_bit_vector));
	csmemset(&runtime_data.right_arm_bit_vector, 0, sizeof(runtime_data.right_arm_bit_vector));

	result &= convert_old_animation_data_order(graph_index);

	if (result && !for_editing)
	{
		resolve_tag_reference(&resources.parent_tag_reference);

		if (g_cache_file_build_in_progress)
		{
			report_unverified_sounds(graph_index);
		}

		validate_blend_screens(graph_index);
		remove_unused_blend_screens();
		build_variation_links();
		result &= validate_variation_links(graph_index);
		normalize_variation_weights();
		tag_data_resize(&last_import_results, 0);
		build_inheritance_list(graph_index);
		build_runtime_arm_node_bit_vectors();
		result &= recompress_animations(graph_index, false, g_cache_file_build_in_progress);

		if (result)
		{
			remove_data_not_used_at_runtime();
			tag_block_resize(&additional_node_data, 0);
			SET_BIT(resources.flags, k_prepared_for_cache_bit, false);

			if (!g_cache_file_build_in_progress)
			{
				rebuild_inheritance(graph_index);
			}
		}
	}

	match_assert(THIS_FILE, 5436, test_inheritance_list());

	if (!result)
	{
		error(_error_category_animation, _error_silent, "ERROR!! post-processing graph [%s] failed. Animations may have been removed.", tag_get_name(graph_index));
	}

	return true;
}

/* sets or clears the mark of an animation and its variations; for for_each_animation_id() */
static void mark_animation_unused(c_model_animation_graph *graph, c_model_animation *animation, c_animation_id *animation_id, long data)
{
	match_assert(THIS_FILE, 5456, animation_id);

	if (animation_id->valid())
	{
		c_animation_id process_animation_id = graph->find_top_of_variation_chain(*animation_id);

		while (process_animation_id.valid() && process_animation_id.subgraph() == NONE)
		{
			match_assert(THIS_FILE, 5465, process_animation_id.valid());

			animation = graph->get_local_writable_animation(process_animation_id.index());

			match_assert(THIS_FILE, 5467, animation);

			process_animation_id.set_index(animation->next_animation_index);
			SET_BIT(animation->internal_flags, _animation_unused_bit, data);
		}
	}
}

/* for for_each_animation_id(): the indices behind an animation that goes away */
static void adjust_animation_id_for_removal(c_model_animation_graph *graph, c_model_animation *animation, c_animation_id *animation_id, long data)
{
	if (animation_id->subgraph() == NONE)
	{
		long index = animation_id->index();

		if (index > data)
		{
			animation_id->set_index((short)(index - 1));
		}
		else if (index == data)
		{
			animation_id->set_index(NONE);
		}
	}
}

void c_model_animation_graph::for_each_animation_id(for_each_animation_id_proc callback, long data)
{
	match_assert(THIS_FILE, 5496, callback);

	for (long index = 0; index < contents.suspensions.count; index++)
	{
		c_vehicle_suspension *anim_entry = TAG_BLOCK_GET_ELEMENT(&contents.suspensions, index, c_vehicle_suspension);

		if (anim_entry->animation.valid())
		{
			match_assert(THIS_FILE, 5504, anim_entry->animation.subgraph() == NONE);
			c_model_animation *animation = get_local_writable_animation(anim_entry->animation.index());

			callback(this, animation, &anim_entry->animation, data);
		}
	}

	for (long index = 0; index < contents.object_overlays.count; index++)
	{
		s_object_overlay *anim_entry = TAG_BLOCK_GET_ELEMENT(&contents.object_overlays, index, s_object_overlay);

		if (anim_entry->animation.valid())
		{
			match_assert(THIS_FILE, 5515, anim_entry->animation.subgraph() == NONE);
			c_model_animation *animation = get_local_writable_animation(anim_entry->animation.index());

			callback(this, animation, &anim_entry->animation, data);
		}
	}

	for (long mode_index = 0; mode_index < contents.modes.count; mode_index++)
	{
		c_animation_mode *mode = (c_animation_mode *)tag_block_get_element(&contents.modes, mode_index);

		for (long class_index = 0; class_index < mode->weapon_class.count; class_index++)
		{
			c_weapon_class *weapon_class = (c_weapon_class *)tag_block_get_element(&mode->weapon_class, class_index);

			for (long type_index = 0; type_index < weapon_class->types.count; type_index++)
			{
				long index;
				c_weapon_type *weapon_type = (c_weapon_type *)tag_block_get_element(&weapon_class->types, type_index);

				for (index = 0; index < weapon_type->actions.count; index++)
				{
					s_animation_entry *anim_entry = TAG_BLOCK_GET_ELEMENT(&weapon_type->actions, index, s_animation_entry);

					if (anim_entry->animation.valid())
					{
						match_assert(THIS_FILE, 5536, anim_entry->animation.subgraph() == NONE);
						c_model_animation *animation = get_local_writable_animation(anim_entry->animation.index());

						callback(this, animation, &anim_entry->animation, data);
					}
				}

				for (index = 0; index < weapon_type->overlays.count; index++)
				{
					s_animation_entry *anim_entry = TAG_BLOCK_GET_ELEMENT(&weapon_type->overlays, index, s_animation_entry);

					if (anim_entry->animation.valid())
					{
						match_assert(THIS_FILE, 5546, anim_entry->animation.subgraph() == NONE);
						c_model_animation *animation = get_local_writable_animation(anim_entry->animation.index());

						callback(this, animation, &anim_entry->animation, data);
					}
				}

				for (index = 0; index < weapon_type->damage_animations.count; index++)
				{
					s_animation_damage_actions *damage_actions = TAG_BLOCK_GET_ELEMENT(&weapon_type->damage_animations, index, s_animation_damage_actions);

					for (long direction_index = 0; direction_index < damage_actions->direction.count; direction_index++)
					{
						s_animation_damage_direction *damage_direction = TAG_BLOCK_GET_ELEMENT(&damage_actions->direction, direction_index, s_animation_damage_direction);

						for (long region_index = 0; region_index < damage_direction->region.count; region_index++)
						{
							c_animation_id *animation_id = TAG_BLOCK_GET_ELEMENT(&damage_direction->region, region_index, c_animation_id);

							if (animation_id->valid())
							{
								match_assert(THIS_FILE, 5562, animation_id->subgraph() == NONE);
								c_model_animation *animation = get_local_writable_animation(animation_id->index());

								callback(this, animation, animation_id, data);
							}
						}
					}
				}

				for (index = 0; index < weapon_type->transitions.count; index++)
				{
					s_animation_transition_source *transition = TAG_BLOCK_GET_ELEMENT(&weapon_type->transitions, index, s_animation_transition_source);

					for (long destination_index = 0; destination_index < transition->destinations.count; destination_index++)
					{
						s_animation_transition_destination *anim_entry = TAG_BLOCK_GET_ELEMENT(&transition->destinations, destination_index, s_animation_transition_destination);

						if (anim_entry->animation.valid())
						{
							match_assert(THIS_FILE, 5577, anim_entry->animation.subgraph() == NONE);
							c_model_animation *animation = get_local_writable_animation(anim_entry->animation.index());

							callback(this, animation, &anim_entry->animation, data);
						}
					}
				}
			}
		}
	}
}

void c_model_animation_graph::cull_graph_and_parents(long graph_index, s_file_reference *file, array_template<string_id> *seat_array, array_template<string_id> *class_array, array_template<string_id> *weapon_array)
{
	match_assert(THIS_FILE, 5603, file);
	match_assert(THIS_FILE, 5604, seat_array);
	match_assert(THIS_FILE, 5605, weapon_array);

	for (long index = 0; index < runtime_data.inheritence_block.count; index++)
	{
		s_animation_inheritence const *inheritence_data = TAG_BLOCK_GET_ELEMENT(&runtime_data.inheritence_block, index, s_animation_inheritence);
		long inherited_graph_index = inheritence_data->inherited_tag_reference.index;

		if (inherited_graph_index != NONE && inheritence_data->node_remap.count > 0 && inheritence_data->node_remap_flags.count > 0)
		{
			file_printf(file, "PROCESSING SUBGRAPH %s\r\n", tag_get_name(inherited_graph_index));
			get_writable(inheritence_data->inherited_tag_reference.index)->cull_graph_and_parents(inheritence_data->inherited_tag_reference.index, file, seat_array, class_array, weapon_array);
		}
	}

	if (!TEST_BIT(resources.flags, k_prepared_for_cache_bit))
	{
		SET_BIT(resources.flags, k_prepared_for_cache_bit, true);
		cull_unused_animations(file, seat_array, class_array, weapon_array);
		build_animation_starting_points();
		rebuild_inheritance(graph_index);
	}
}

static bool string_id_in_array(string_id name, array_template<string_id> *names)
{
	for (string_id *element = names->begin(); element != names->end(); element++)
	{
		if (*element == name)
		{
			return true;
		}
	}

	return false;
}

void c_model_animation_graph::cull_unused_animations(s_file_reference *file, array_template<string_id> *seat_array, array_template<string_id> *class_array, array_template<string_id> *weapon_array)
{
	if (resources.animations.count > 0)
	{
		long mode_index;

		for (long animation_index = 0; animation_index < resources.animations.count; animation_index++)
		{
			c_model_animation *animation = TAG_BLOCK_GET_ELEMENT(&resources.animations, animation_index, c_model_animation);

			SET_BIT(animation->internal_flags, _animation_unused_bit, false);
		}

		/* everything that is used is marked before the culling, and what is still used loses the mark behind it */
		for_each_animation_id(mark_animation_unused, true);

		mode_index = 0;

		while (mode_index < contents.modes.count)
		{
			c_animation_mode const *mode = TAG_BLOCK_GET_ELEMENT(&contents.modes, mode_index, c_animation_mode);

			if (string_id_in_array(mode->name, seat_array))
			{
				mode_index++;
			}
			else
			{
				if (file)
				{
					file_printf(file, "  culling unused mode (%s)\r\n", string_id_get_string_const(mode->name));
				}

				tag_block_delete_element(&contents.modes, mode_index);
			}
		}

		for (long mode_index = 0; mode_index < contents.modes.count; mode_index++)
		{
			c_animation_mode *mode = (c_animation_mode *)tag_block_get_element(&contents.modes, mode_index);

			for (long class_index = 0; class_index < mode->weapon_class.count; class_index++)
			{
				c_weapon_class *weapon_class = (c_weapon_class *)tag_block_get_element(&mode->weapon_class, class_index);

				long type_index = 0;

				while (type_index < weapon_class->types.count)
				{
					c_weapon_type const *weapon_type = (c_weapon_type const *)tag_block_get_element(&weapon_class->types, type_index);

					if (string_id_in_array(weapon_type->name, weapon_array))
					{
						type_index++;
					}
					else
					{
						if (file)
						{
							file_printf(file, "  culling unused weapon (%s:%s:%s)\r\n", string_id_get_string_const(mode->name), string_id_get_string_const(weapon_class->name), string_id_get_string_const(weapon_type->name));
						}

						tag_block_delete_element(&weapon_class->types, type_index);
					}
				}
			}
		}

		for (long mode_index = 0; mode_index < contents.modes.count; mode_index++)
		{
			c_animation_mode *mode = (c_animation_mode *)tag_block_get_element(&contents.modes, mode_index);

			long class_index = 0;

			while (class_index < mode->weapon_class.count)
			{
				c_weapon_class const *weapon_class = (c_weapon_class const *)tag_block_get_element(&mode->weapon_class, class_index);
				string_id only_type_name = _string_id_any;

				if (weapon_class->types.count == 1)
				{
					only_type_name = ((c_weapon_type const *)tag_block_get_element(&weapon_class->types, 0))->name;
				}

				string_id class_name = weapon_class->name;

				if (string_id_in_array(class_name, class_array) || weapon_class->types.count > 1 || only_type_name != _string_id_any)
				{
					class_index++;
				}
				else
				{
					if (file)
					{
						file_printf(file, "  culling unused weapon class (%s:%s)\r\n", string_id_get_string_const(mode->name), string_id_get_string_const(weapon_class->name));
					}

					tag_block_delete_element(&mode->weapon_class, class_index);
				}
			}
		}

		for_each_animation_id(mark_animation_unused, false);

		long removal_count = 0;
		long starting_count = resources.animations.count;
		/* volatile, and another variable than final_count below: inferred from Halo 2 Vista (August 2007), the name is ours */
		volatile long current_count = resources.animations.count;

		long animation_index = 0;

		while (animation_index < resources.animations.count)
		{
			c_model_animation const *animation = TAG_BLOCK_GET_ELEMENT(&resources.animations, animation_index, c_model_animation);

			if (TEST_BIT(animation->internal_flags, _animation_unused_bit))
			{
				removal_count++;
				remove_animation(file, animation_index);
				current_count = resources.animations.count;
			}
			else
			{
				animation_index++;
			}
		}

		long final_count = resources.animations.count;

		match_assert(THIS_FILE, 5812, removal_count+final_count == starting_count);
	}
}

void c_model_animation_graph::remove_animation(s_file_reference *file, long animation_index)
{
	c_model_animation *animation;

	for_each_animation_id(adjust_animation_id_for_removal, animation_index);

	for (long index = 0; index < resources.animations.count; index++)
	{
		if (index != animation_index)
		{
			animation = TAG_BLOCK_GET_ELEMENT(&resources.animations, index, c_model_animation);

			if (animation->next_animation_index > animation_index)
			{
				animation->next_animation_index--;
			}

			if (animation->runtime_parent_animation_index > animation_index)
			{
				animation->runtime_parent_animation_index--;
			}
		}
	}

	animation = TAG_BLOCK_GET_ELEMENT(&resources.animations, animation_index, c_model_animation);

	if (file)
	{
		file_printf(file, "  removed animation %s\r\n", string_id_get_string_const(animation->name));
	}

	tag_block_delete_element(&resources.animations, animation_index);
}

void c_model_animation_graph::reset()
{
	tag_reference_set(&resources.parent_tag_reference, (unsigned long)NONE, "");
	tag_block_delete_all_elements(&resources.node_list);
	tag_block_delete_all_elements(&resources.sound_references);
	tag_block_delete_all_elements(&resources.animations);
	tag_block_delete_all_elements(&resources.blend_screens);
	resources.flags = 0;
	tag_block_delete_all_elements(&contents.modes);
	tag_block_delete_all_elements(&contents.suspensions);
	tag_block_delete_all_elements(&contents.object_overlays);
	tag_block_delete_all_elements(&runtime_data.inheritence_block);
	tag_data_resize(&last_import_results, 0);
}

long c_model_animation_graph::find_blend_screen(animation_aiming_screen_bounds const *bounds) const
{
	long blend_screen_count = resources.blend_screens.count;

	for (long index = 0; index < blend_screen_count; index++)
	{
		s_animation_blend_screen const *blend_screen = (s_animation_blend_screen const *)tag_block_get_element(&resources.blend_screens, index);

		if (blend_screen->bounds.negative_pitch_frame_count == bounds->negative_pitch_frame_count &&
			blend_screen->bounds.negative_yaw_frame_count == bounds->negative_yaw_frame_count &&
			blend_screen->bounds.positive_pitch_frame_count == bounds->positive_pitch_frame_count &&
			blend_screen->bounds.positive_yaw_frame_count == bounds->positive_yaw_frame_count &&
			realcmp(blend_screen->bounds.negative_pitch_delta, bounds->negative_pitch_delta) &&
			realcmp(blend_screen->bounds.positive_pitch_delta, bounds->positive_pitch_delta) &&
			realcmp(blend_screen->bounds.negative_yaw_delta, bounds->negative_yaw_delta) &&
			realcmp(blend_screen->bounds.positive_yaw_delta, bounds->positive_yaw_delta))
		{
			return index;
		}
	}

	return NONE;
}

/* also those that are equal to one before them */
void c_model_animation_graph::remove_unused_blend_screens()
{
	if (resources.blend_screens.count > 0)
	{
		for (long index = 1; index < resources.blend_screens.count; index++)
		{
			s_animation_blend_screen const *blend_screen = (s_animation_blend_screen const *)tag_block_get_element(&resources.blend_screens, index);
			bool block_is_used = false;
			long animation_index;

			for (animation_index = 0; animation_index < resources.animations.count; animation_index++)
			{
				if (get_local_animation(animation_index)->blend_screen_index == index)
				{
					block_is_used = true;
				}
			}

			long equal_index = NONE;

			if (block_is_used)
			{
				equal_index = find_blend_screen(&blend_screen->bounds);
			}

			if (!block_is_used || (equal_index != NONE && equal_index < index))
			{
				tag_block_delete_element(&resources.blend_screens, index);

				for (animation_index = 0; animation_index < resources.animations.count; animation_index++)
				{
					c_model_animation *animation = get_local_writable_animation(animation_index);

					if (animation->blend_screen_index == index)
					{
						match_assert(THIS_FILE, 5926, block_is_used);
						animation->blend_screen_index = (char)equal_index;
					}
					else if (animation->blend_screen_index > index)
					{
						animation->blend_screen_index--;
					}
				}
			}
		}
	}
}

void c_weapon_type::sort()
{
	sort_named_block(&actions);
	sort_named_block(&overlays);
	sort_named_block(&damage_animations);
	sort_named_block(&transitions);
}

void c_model_animation_graph_contents::sort()
{
	sort_named_block(&modes);
	sort_named_block(&suspensions);
	sort_named_block(&object_overlays);

	for (long mode_index = 0; mode_index < modes.count; mode_index++)
	{
		c_animation_mode *mode = (c_animation_mode *)tag_block_get_element(&modes, mode_index);

		sort_named_block(&mode->weapon_class);

		for (long class_index = 0; class_index < mode->weapon_class.count; class_index++)
		{
			c_weapon_class *weapon_class = (c_weapon_class *)tag_block_get_element(&mode->weapon_class, class_index);

			sort_named_block(&weapon_class->types);

			for (long type_index = 0; type_index < weapon_class->types.count; type_index++)
			{
				((c_weapon_type *)tag_block_get_element(&weapon_class->types, type_index))->sort();
			}
		}
	}
}

long find_next_named_block_entry_index(tag_block const *block, string_id label, long previous_index)
{
	match_assert(THIS_FILE, 5985, block);
	match_assert(THIS_FILE, 5986, block->definition->field_sets->field_ptr->type == _field_string_id);

	long result = NONE;
	long count = block->count;

	for (long index = previous_index + 1; result == NONE && index < count; index++)
	{
		if (*(string_id const *)tag_block_get_element(block, index) == label)
		{
			result = index;
		}
	}

	return result;
}

long find_named_block_entry_index(tag_block const *block, string_id label)
{
	match_assert(THIS_FILE, 6035, block);
	match_assert(THIS_FILE, 6036, block->definition->field_sets->field_ptr->type == _field_string_id);

	return find_next_named_block_entry_index(block, label, NONE);
}

void *find_named_block_entry_with_size(tag_block const *block, string_id label, long size)
{
	match_assert(THIS_FILE, 6043, block);
	match_assert(THIS_FILE, 6044, block->definition->field_sets->field_ptr->type == _field_string_id);

	long index = find_named_block_entry_index(block, label);
	void *result = NULL;

	if (index != NONE)
	{
		result = tag_block_get_element_with_size(block, index, size);
	}

	return result;
}

/* The original never returns true: it combines with "and", and begins with false. */
bool c_model_animation_graph::inherited_graph_is_orphan() const
{
	bool result = false;

	for (long index = 0; !result && index < runtime_data.inheritence_block.count; index++)
	{
		s_animation_inheritence const *inheritence_data = TAG_BLOCK_GET_ELEMENT(&runtime_data.inheritence_block, index, s_animation_inheritence);

		result &= tag_is_orphan(inheritence_data->inherited_tag_reference.index);
	}

	return result;
}

void c_model_animation_graph::report_unverified_sounds(long graph_index)
{
	long total_animations = resources.animations.count;

	for (long animation_index = 0; animation_index < total_animations; animation_index++)
	{
		c_model_animation const *animation = get_local_writable_animation(animation_index);

		if (animation->production_checksum &&
			TEST_BIT(animation->production_flags, _animation_verify_sound_events_bit) &&
			!TEST_BIT(animation->production_flags, _animation_do_not_monitor_changes_bit))
		{
			error(_error_category_animation_audio_content, _error_silent, "Animation '%s' in graph [%s] needs to have its sound assets verified.", string_id_get_string_const(animation->name), tag_get_name(graph_index));
		}
	}
}
#endif // TAG_BUILD

bool c_model_animation_graph::animation_is_part_of_a_variation_chain(c_animation_id animation_id) const
{
	bool result = false;

	if (animation_id.valid())
	{
		c_model_animation const *animation = get_animation(animation_id);

		result = animation->runtime_parent_animation_index != NONE || animation->next_animation_index != NONE;
	}

	return result;
}

c_animation_id c_model_animation_graph::find_top_of_variation_chain(c_animation_id animation_id) const
{
	c_animation_id result = animation_id;

	if (animation_is_part_of_a_variation_chain(animation_id))
	{
		c_model_animation const *animation = get_animation(animation_id);

		if (animation->runtime_parent_animation_index != NONE)
		{
			result.set_index(animation->runtime_parent_animation_index);
		}
	}

	return result;
}

c_animation_id c_model_animation_graph::choose_random_permutation(c_animation_id animation_id, bool randomness_affects_game_state) const
{
	if (animation_id.valid())
	{
		match_assert(THIS_FILE, 6136, test_inheritance_list());
		match_assert(THIS_FILE, 6138, animation_id.subgraph() >= NONE && animation_id.subgraph()<runtime_data.inheritence_block.count);

		if (animation_is_part_of_a_variation_chain(animation_id))
		{
			c_model_animation_graph const *local_graph = this;

			if (animation_id.subgraph() != NONE)
			{
				local_graph = get_inherited_graph(animation_id.subgraph());
			}

			animation_id = find_top_of_variation_chain(animation_id);

			match_assert(THIS_FILE, 6150, animation_id.index() >= 0 && animation_id.index()<local_graph->resources.animations.count);

			c_model_animation const *animation = local_graph->get_local_animation(animation_id.index());

			if (animation->weight < 1.0f)
			{
				real random_number;

				if (randomness_affects_game_state)
				{
					random_number = _real_random(get_random_seed_address(), "animation-permutation", THIS_FILE, 6163);
				}
				else
				{
					random_number = _real_random(get_local_random_seed_address(), NULL, THIS_FILE, 6167);
				}

				while (animation->next_animation_index != NONE)
				{
					match_assert(THIS_FILE, 6173, animation->next_animation_index >= 0 && animation->next_animation_index<local_graph->resources.animations.count);

					if (random_number <= animation->weight)
					{
						break;
					}

					animation_id.set_index(animation->next_animation_index);
					animation = local_graph->get_local_animation(animation->next_animation_index);
				}
			}
		}

		match_assert(THIS_FILE, 6189, animation_id.valid());

		if (animation_id.valid())
		{
			precache_animation(animation_id);
		}
	}

	return animation_id;
}

long c_model_animation_graph::count_max_chain_length_below_node(long node_index) const
{
	long result = 0;

	if (node_index != NONE)
	{
		animation_graph_node const *node = get_node(node_index);

		if (node->first_child_node_index != NONE)
		{
			long sub_nodes = count_max_chain_length_below_node(node->first_child_node_index);
			animation_graph_node const *child_node = get_node(node->first_child_node_index);

			while (child_node->next_sibling_node_index != NONE)
			{
				long max_below_sibling = count_max_chain_length_below_node(child_node->next_sibling_node_index);

				sub_nodes = MAX(sub_nodes, max_below_sibling);
				child_node = get_node(child_node->next_sibling_node_index);
			}

			result = sub_nodes + 1;
		}
	}

	return result;
}

long c_model_animation_graph::count_chain_length_above_node(long node_index) const
{
	long result = 0;
	animation_graph_node const *node = get_node(node_index);

	if (node->parent_node_index != NONE)
	{
		result = count_chain_length_above_node(node->parent_node_index) + 1;
	}

	return result;
}

#ifdef TAG_BUILD

void c_model_animation_graph::validate_blend_screens(long graph_index)
{
	long total_animations = resources.animations.count;

	for (long animation_index = 0; animation_index < total_animations; animation_index++)
	{
		c_model_animation *animation = get_local_writable_animation(animation_index);

		if (animation->blend_screen_index != NONE)
		{
			c_animation_id anim_id;

			anim_id.set_index((short)animation_index);

			animation_aiming_screen_bounds const *bounds = get_blend_screen_bounds(anim_id);

			if (bounds)
			{
				long yaw_frame_count = bounds->negative_yaw_frame_count + bounds->positive_yaw_frame_count + 1;
				long pitch_frame_count = bounds->negative_pitch_frame_count + bounds->positive_pitch_frame_count + 1;

				if (yaw_frame_count * pitch_frame_count != animation->frame_count)
				{
					error(_error_category_animation, _error_silent, "Animation '%s' in graph [%s] linked to an invalid blend screen. (The blend screen dimensions do not match the frame count of the animation)",
						string_id_get_string_const(animation->name), tag_get_name(graph_index));
					animation->blend_screen_index = NONE;
				}
			}
			else
			{
				error(_error_category_animation, _error_silent, "Animation '%s' in graph [%s] has bad blend screen index", string_id_get_string_const(animation->name), tag_get_name(graph_index));
				animation->blend_screen_index = NONE;
			}
		}
	}
}

bool c_model_animation_graph::prepare_for_cache(long graph_index, bool compress)
{
	bool success = false;

	if (!TEST_BIT(resources.flags, k_imported_with_codec_compressors_bit) || !resources.compression_codec_version)
	{
		choose_desired_compression_settings();
	}

	if (convert_old_animation_data_order(graph_index) && recompress_animations(graph_index, false, compress))
	{
		remove_data_not_used_at_runtime();
		build_animation_starting_points();
		success = true;
	}

	return success;
}

bool c_model_animation::validate_old_uncompressed_data() const
{
	bool valid = true;
	c_animation_data animation_data;

	get_local_animation_data(&animation_data);

	long uncompressed_data_size = animation_data.get_uncompressed_data_size();

	if (uncompressed_data_size)
	{
		real const *uncompressed_data = (real const *)animation_data.get_uncompressed_data();
		long value_index = 0;

		for (long frame = 0; valid && frame < frame_count; frame++)
		{
			for (long node_index = 0; valid && node_index < node_count; node_index++)
			{
				if (animation_data.node_contains_animated_rotation_data((short)node_index))
				{
					value_index += sizeof(c_quantized_quaternion_8byte) / sizeof(real);
				}

				if (animation_data.node_contains_animated_translation_data((short)node_index))
				{
					if (!valid_real_vector3d((real_vector3d const *)&uncompressed_data[value_index]))
					{
						valid = false;
					}

					value_index += 3;
				}

				if (animation_data.node_contains_animated_scale_data((short)node_index))
				{
					if (!valid_real(uncompressed_data[value_index]))
					{
						valid = false;
					}

					value_index++;
				}
			}
		}

		if (value_index * (long)sizeof(real) != uncompressed_data_size)
		{
			valid = false;
		}
	}

	return valid;
}

bool c_model_animation::validate_old_default_data() const
{
	bool valid = true;
	c_animation_data animation_data;

	get_local_animation_data(&animation_data);

	long default_data_size = animation_data.get_default_data_size();
	long value_index = 0;

	if (default_data_size)
	{
		real const *default_data = (real const *)animation_data.get_default_data();

		for (long node_index = 0; node_index < node_count; node_index++)
		{
			if (!animation_data.contains_static_node_flags_data() || BIT_VECTOR_TEST_FLAG((unsigned long const *)animation_data.get_static_node_flags_data(), node_index))
			{
				if (!animation_data.node_contains_animated_rotation_data((short)node_index))
				{
					value_index += sizeof(c_quantized_quaternion_8byte) / sizeof(real);
				}

				if (!animation_data.node_contains_animated_translation_data((short)node_index))
				{
					if (!valid_real_vector3d((real_vector3d const *)&default_data[value_index]))
					{
						valid = false;
					}

					value_index += 3;
				}

				if (!animation_data.node_contains_animated_scale_data((short)node_index))
				{
					if (!valid_real(default_data[value_index]))
					{
						valid = false;
					}

					value_index++;
				}
			}
		}

		if (value_index * (long)sizeof(real) != default_data_size)
		{
			valid = false;
		}
	}

	return valid;
}

/* takes the values of each node together, turns them so that they do not jump, and writes them with the header of the codec */
bool c_model_animation::convert_old_uncompressed_data()
{
	bool result = false;
	c_animation_data animation_data;

	get_local_animation_data(&animation_data);

	if (data_sizes.contains_uncompressed_data())
	{
		if (validate_old_uncompressed_data())
		{
			static array_template<byte> node_rotations[k_max_nodes_per_animation];
			static array_template<byte> node_translations[k_max_nodes_per_animation];
			static array_template<byte> node_scales[k_max_nodes_per_animation];
			static array_template<byte> new_uncompressed_data;
			long node_index;

			for (node_index = 0; node_index < k_max_nodes_per_animation; node_index++)
			{
				node_rotations[node_index].resize(0);
				node_translations[node_index].resize(0);
				node_scales[node_index].resize(0);
			}

			new_uncompressed_data.resize(0);

			byte const *old_uncompressed_data = animation_data.get_uncompressed_data();
			unsigned long const *rotation_flags = animation_data.get_animated_rotation_flags();
			unsigned long const *translation_flags = animation_data.get_animated_translation_flags();
			unsigned long const *scale_flags = animation_data.get_animated_scale_flags();
			long total_nodes_with_animated_rotation = 0;
			long total_nodes_with_animated_translation = 0;
			long total_nodes_with_animated_scale = 0;

			for (node_index = 0; node_index < node_count; node_index++)
			{
				total_nodes_with_animated_rotation += animation_data.node_contains_animated_rotation_data((short)node_index) ? 1 : 0;
				total_nodes_with_animated_translation += animation_data.node_contains_animated_translation_data((short)node_index) ? 1 : 0;
				total_nodes_with_animated_scale += animation_data.node_contains_animated_scale_data((short)node_index) ? 1 : 0;
			}

			long counted_nodes_with_animated_rotation = bit_vector_count_bits(animation_data.get_animated_rotation_flags(), node_count);
			long counted_nodes_with_animated_translation = bit_vector_count_bits(animation_data.get_animated_translation_flags(), node_count);
			long counted_nodes_with_animated_scale = bit_vector_count_bits(animation_data.get_animated_scale_flags(), node_count);

			match_assert(THIS_FILE, 6510, counted_nodes_with_animated_rotation==total_nodes_with_animated_rotation);
			match_assert(THIS_FILE, 6511, counted_nodes_with_animated_translation==total_nodes_with_animated_translation);
			match_assert(THIS_FILE, 6512, counted_nodes_with_animated_scale==total_nodes_with_animated_scale);

			for (long frame = 0; frame < frame_count; frame++)
			{
				for (node_index = 0; node_index < node_count; node_index++)
				{
					short short_node_index = (short)node_index;

					if (animation_data.node_contains_animated_rotation_data(short_node_index))
					{
						real_quaternion rotation;

						((c_quantized_quaternion_8byte const *)old_uncompressed_data)->decompress(&rotation);
						quaternion_normalize(&rotation);

						if (!valid_real_quaternion(&rotation))
						{
							error(_error_category_animation, _error_silent, "Animation '%s' contained a bad rotation value. Reimport the animation graph.", string_id_get_string_const(name));
							return false;
						}

						node_rotations[node_index].append(&rotation, sizeof(rotation));
						old_uncompressed_data += sizeof(c_quantized_quaternion_8byte);
					}

					/* The original looks at the address of the data (and at what is behind it on the stack) instead of the data here. */
					if (animation_data.node_contains_animated_translation_data((short)node_index))
					{
						if (!valid_real_vector3d((real_vector3d const *)&old_uncompressed_data))
						{
							error(_error_category_animation, _error_silent, "Animation '%s' contained a bad translation value. Reimport the animation graph.", string_id_get_string_const(name));
							return false;
						}

						node_translations[node_index].append(old_uncompressed_data, sizeof(real_point3d));
						old_uncompressed_data += sizeof(real_point3d);
					}

					if (animation_data.node_contains_animated_scale_data((short)node_index))
					{
						real scale = *(real const *)&old_uncompressed_data;

						if (!valid_real(scale))
						{
							error(_error_category_animation, _error_silent, "Animation '%s' contained a bad scale value. Reimport the animation graph.", string_id_get_string_const(name));
							return false;
						}

						node_scales[node_index].append(old_uncompressed_data, sizeof(real));
						old_uncompressed_data += sizeof(real);
					}
				}
			}

			for (node_index = 0; node_index < node_count; node_index++)
			{
				if (node_rotations[node_index].count > 1)
				{
					for (long frame = 1; frame < frame_count; frame++)
					{
						real_quaternion *rotations = (real_quaternion *)node_rotations[node_index].elements;
						real_quaternion *rotation = &rotations[frame];

						if (quaternions_dot(&rotations[frame - 1], rotation) < 0.0f)
						{
							rotation->v.i = -rotation->v.i;
							rotation->v.j = -rotation->v.j;
							rotation->v.k = -rotation->v.k;
							rotation->w = -rotation->w;
						}
					}
				}
			}

			if (old_uncompressed_data - animation_data.get_uncompressed_data() == data_sizes.get_uncompressed_data_size())
			{
				/* The header has more members than there is room for in front of the rotations. */
				new_uncompressed_data.resize(sizeof(s_animation_codec_header));

				for (node_index = 0; node_index < node_count; node_index++)
				{
					new_uncompressed_data.append(&node_rotations[node_index]);
				}

				for (node_index = 0; node_index < node_count; node_index++)
				{
					new_uncompressed_data.append(&node_translations[node_index]);
				}

				for (node_index = 0; node_index < node_count; node_index++)
				{
					new_uncompressed_data.append(&node_scales[node_index]);
				}

				match_assert(THIS_FILE, 6610, total_nodes_with_animated_rotation== bit_vector_count_bits(rotation_flags, node_count));
				match_assert(THIS_FILE, 6611, total_nodes_with_animated_translation== bit_vector_count_bits(translation_flags, node_count));
				match_assert(THIS_FILE, 6612, total_nodes_with_animated_scale== bit_vector_count_bits(scale_flags, node_count));

				long total_rotation_data_size = total_nodes_with_animated_rotation * frame_count * sizeof(real_quaternion);
				long total_translation_data_size = total_nodes_with_animated_translation * frame_count * sizeof(real_point3d);
				long total_scale_data_size = total_nodes_with_animated_scale * frame_count * sizeof(real);
				long total_data_size = sizeof(s_animation_codec_header) + total_rotation_data_size + total_translation_data_size + total_scale_data_size;
				s_fullframe_codec_header *animation_header = (s_fullframe_codec_header *)new_uncompressed_data.elements;

				csmemset(animation_header, 0, sizeof(*animation_header));
				animation_header->compression_type = _uncompressed_animated_data_codec;
				animation_header->total_rotated_nodes = (byte)total_nodes_with_animated_rotation;
				animation_header->total_translated_nodes = (byte)total_nodes_with_animated_translation;
				animation_header->total_scaled_nodes = (byte)total_nodes_with_animated_scale;
				animation_header->translation_offset = sizeof(*animation_header) + total_rotation_data_size;
				animation_header->scale_offset = animation_header->translation_offset + total_translation_data_size;
				animation_header->rotation_stride = frame_count * sizeof(real_quaternion);
				animation_header->translation_stride = frame_count * sizeof(real_point3d);
				animation_header->scale_stride = frame_count * sizeof(real);

				if (new_uncompressed_data.count == total_data_size)
				{
					if (set_uncompressed_data((dynamic_array const *)&new_uncompressed_data))
					{
						result = true;
					}
					else
					{
						error(_error_category_animation, _error_silent, "Animation '%s' failed to insert uncompressed animation", string_id_get_string_const(name));
					}

					match_assert(THIS_FILE, 6643, result);
				}
				else
				{
					error(_error_category_animation, _error_silent, "Animation '%s' processing old uncompressed data size error", string_id_get_string_const(name));
				}
			}
			else
			{
				error(_error_category_animation, _error_silent, "Animation '%s' error processing old uncompressed data read error", string_id_get_string_const(name));
			}
		}
		else
		{
			error(_error_category_animation, _error_silent, "Animation '%s' old uncompressed data failed to validate ", string_id_get_string_const(name));
		}
	}
	else
	{
		match_assert(THIS_FILE, 6663, bit_vector_count_bits(animation_data.get_animated_rotation_flags(), node_count)==0);
		match_assert(THIS_FILE, 6664, bit_vector_count_bits(animation_data.get_animated_translation_flags(), node_count)==0);
		match_assert(THIS_FILE, 6665, bit_vector_count_bits(animation_data.get_animated_scale_flags(), node_count)==0);
		result = true;
	}

	return result;
}

bool c_model_animation::convert_old_default_data()
{
	bool result = false;
	c_animation_data animation_data;

	get_local_animation_data(&animation_data);

	long default_data_size = animation_data.get_default_data_size();

	if (default_data_size)
	{
		if (validate_old_default_data())
		{
			static array_template<byte> node_rotations[k_max_nodes_per_animation];
			static array_template<byte> node_translations[k_max_nodes_per_animation];
			static array_template<byte> node_scales[k_max_nodes_per_animation];
			static array_template<byte> new_static_data;
			byte const *default_data = animation_data.get_default_data();
			long node_index;

			for (node_index = 0; node_index < k_max_nodes_per_animation; node_index++)
			{
				node_rotations[node_index].resize(0);
				node_translations[node_index].resize(0);
				node_scales[node_index].resize(0);
			}

			new_static_data.resize(sizeof(s_fullframe_codec_header));

			long total_static_rotations = 0;
			long total_static_translations = 0;
			long total_static_scales = 0;
			long flag_count = BIT_VECTOR_SIZE_IN_LONGS(node_count);
			array_template<unsigned long> static_flags;

			static_flags.resize(k_total_orientation_components * flag_count);

			unsigned long *static_rotation_flags = &static_flags.elements[0];
			unsigned long *static_translation_flags = &static_flags.elements[flag_count];
			unsigned long *static_scale_flags = &static_flags.elements[2 * flag_count];

			csmemset(static_rotation_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(node_count) * sizeof(unsigned long));
			csmemset(static_translation_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(node_count) * sizeof(unsigned long));
			csmemset(static_scale_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(node_count) * sizeof(unsigned long));

			for (node_index = 0; node_index < node_count; node_index++)
			{
				if (!animation_data.contains_static_node_flags_data() || BIT_VECTOR_TEST_FLAG((unsigned long const *)animation_data.get_static_node_flags_data(), node_index))
				{
					if (!animation_data.node_contains_animated_rotation_data((short)node_index))
					{
						real_quaternion rotation;

						((c_quantized_quaternion_8byte const *)default_data)->decompress(&rotation);
						quaternion_normalize(&rotation);
						default_data += sizeof(c_quantized_quaternion_8byte);
						node_rotations[node_index].append(&rotation, sizeof(rotation));
						total_static_rotations++;
						BIT_VECTOR_SET_FLAG(static_rotation_flags, node_index, true);
					}

					if (!animation_data.node_contains_animated_translation_data((short)node_index))
					{
						node_translations[node_index].append(default_data, sizeof(real_point3d));
						default_data += sizeof(real_point3d);
						total_static_translations++;
						BIT_VECTOR_SET_FLAG(static_translation_flags, node_index, true);
					}

					if (!animation_data.node_contains_animated_scale_data((short)node_index))
					{
						node_scales[node_index].append(default_data, sizeof(real));
						default_data += sizeof(real);
						total_static_scales++;
						BIT_VECTOR_SET_FLAG(static_scale_flags, node_index, true);
					}
				}
			}

			if (default_data - animation_data.get_default_data() == data_sizes.get_default_data_size())
			{
				remove_default_data();
				new_static_data.resize(sizeof(s_fullframe_codec_header));

				for (node_index = 0; node_index < node_count; node_index++)
				{
					new_static_data.append(&node_rotations[node_index]);
				}

				for (node_index = 0; node_index < node_count; node_index++)
				{
					new_static_data.append(&node_translations[node_index]);
				}

				for (node_index = 0; node_index < node_count; node_index++)
				{
					new_static_data.append(&node_scales[node_index]);
				}

				long static_rotation_data = total_static_rotations * sizeof(real_quaternion);
				long static_translation_data = total_static_translations * sizeof(real_point3d);
				long static_scale_data = total_static_scales * sizeof(real);
				long total_static_data_size = sizeof(s_fullframe_codec_header) + static_rotation_data + static_translation_data + static_scale_data;
				s_fullframe_codec_header *animation_header = (s_fullframe_codec_header *)new_static_data.elements;

				csmemset(animation_header, 0, sizeof(*animation_header));
				animation_header->compression_type = _uncompressed_static_data_codec;
				animation_header->total_rotated_nodes = (byte)total_static_rotations;
				animation_header->total_translated_nodes = (byte)total_static_translations;
				animation_header->total_scaled_nodes = (byte)total_static_scales;
				animation_header->translation_offset = sizeof(*animation_header) + static_rotation_data;
				animation_header->scale_offset = animation_header->translation_offset + static_translation_data;

				match_assert(THIS_FILE, 6789, (long)animation_header->scale_offset+static_scale_data == total_static_data_size);

				if (new_static_data.count == total_static_data_size)
				{
					if (set_default_data((dynamic_array const *)&new_static_data))
					{
						if (insert_animation_data((dynamic_array const *)&static_flags, _animation_static_node_flags_data))
						{
							result = true;
						}
						else
						{
							error(_error_category_animation, _error_silent, "Animation '%s' unable to insert new static flags.", string_id_get_string_const(name));
						}
					}
					else
					{
						error(_error_category_animation, _error_silent, "Animation '%s' unable to insert new static data.", string_id_get_string_const(name));
					}
				}
				else
				{
					error(_error_category_animation, _error_silent, "Animation '%s' data did not process correctly.", string_id_get_string_const(name));
				}
			}
			else
			{
				error(_error_category_animation, _error_silent, "Animation '%s' data did not convert correctly.", string_id_get_string_const(name));
			}
		}
		else
		{
			error(_error_category_animation, _error_silent, "Animation '%s' old data did not convert correctly.", string_id_get_string_const(name));
		}
	}
	else
	{
		remove_default_data();
		remove_static_node_flags();
		result = true;
	}

	match_assert(THIS_FILE, 6839, result);

	return result;
}

/* The parts of the data had another order before codec pack 5, and the codecs of the default data need 12 more bytes for their header. */
bool c_model_animation_graph::convert_old_animation_data_order(long graph_index)
{
	bool result = true;

	if (!TEST_BIT(resources.flags, k_animation_data_reordered_bit) && resources.compression_codec_version <= 5)
	{
		SET_BIT(resources.flags, k_animation_data_reordered_bit, true);

		for (long animation_index = 0; animation_index < resources.animations.count; animation_index++)
		{
			c_model_animation *animation = get_local_writable_animation(animation_index);
			long old_data_size = animation->animation_tag_data.size;

			if (old_data_size > 0)
			{
				byte *temp_buffer = (byte *)match_malloc(THIS_FILE, 6885, old_data_size);

				match_assert(THIS_FILE, 6886, temp_buffer);

				csmemcpy(temp_buffer, animation->animation_tag_data.address, old_data_size);

				c_animation_data_sizes old_sizes;

				csmemcpy(&old_sizes, &animation->data_sizes, sizeof(old_sizes));

				long header_growth = sizeof(s_fullframe_codec_header) - sizeof(s_animation_codec_header);
				long old_static_data_size = old_sizes.get_default_data_size();
				long aligned_static_data_size = align_animation_data_offset(old_static_data_size + header_growth);

				match_assert(THIS_FILE, 6897, aligned_static_data_size>=old_static_data_size);
				match_assert(THIS_FILE, 6898, old_static_data_size>0 || aligned_static_data_size==old_static_data_size);

				animation->data_sizes.set_default_data_size(aligned_static_data_size);

				match_assert(THIS_FILE, 6900, old_sizes.get_old_total_size() <= animation->data_sizes.total_size());

				tag_data_resize(&animation->animation_tag_data, animation->data_sizes.total_size());

				byte *new_data = (byte *)animation->animation_tag_data.address;

				if (old_sizes.contains_default_data())
				{
					s_fullframe_codec_header *new_header = (s_fullframe_codec_header *)new_data;
					long old_static_data_offset = old_sizes.get_old_default_data_offset();

					csmemset(new_data, 0, animation->data_sizes.get_default_data_size());

					byte const *old_static_data = temp_buffer + old_static_data_offset;

					csmemcpy(new_data, old_static_data, sizeof(s_animation_codec_header));
					csmemcpy(new_data + sizeof(s_fullframe_codec_header), old_static_data + sizeof(s_animation_codec_header), old_sizes.get_default_data_size() - sizeof(s_animation_codec_header));
					new_header->scale_offset += header_growth;
					new_header->translation_offset += header_growth;
				}

				if (old_sizes.get_compressed_data_size())
				{
					csmemcpy(new_data + animation->data_sizes.get_compressed_data_offset(), temp_buffer + old_sizes.get_old_compressed_data_offset(), old_sizes.get_compressed_data_size());
				}

				if (old_sizes.get_static_node_flags_data_size())
				{
					csmemcpy(new_data + animation->data_sizes.get_static_node_flags_data_offset(), temp_buffer + old_sizes.get_old_static_node_flags_data_offset(), old_sizes.get_static_node_flags_data_size());
				}

				if (old_sizes.get_animated_node_flags_data_size())
				{
					csmemcpy(new_data + animation->data_sizes.get_animated_node_flags_data_offset(), temp_buffer + old_sizes.get_old_animated_node_flags_data_offset(), old_sizes.get_animated_node_flags_data_size());
				}

				if (old_sizes.get_movement_data_size())
				{
					csmemcpy(new_data + animation->data_sizes.get_movement_data_offset(), temp_buffer + old_sizes.get_old_movement_data_offset(), old_sizes.get_movement_data_size());
				}

				if (old_sizes.get_pill_offset_data_size())
				{
					csmemcpy(new_data + animation->data_sizes.get_pill_offset_data_offset(), temp_buffer + old_sizes.get_old_pill_offset_data_offset(), old_sizes.get_pill_offset_data_size());
				}

				if (old_sizes.get_uncompressed_data_size())
				{
					csmemcpy(new_data + animation->data_sizes.get_uncompressed_data_offset(), temp_buffer + old_sizes.get_old_uncompressed_data_offset(), old_sizes.get_uncompressed_data_size());
				}

				match_free(THIS_FILE, 6970, temp_buffer);
			}
		}
	}

	if (!TEST_BIT(resources.flags, k_imported_with_codec_compressors_bit))
	{
		result = false;
	}

	return result;
}

void c_model_animation_graph::choose_desired_compression_settings()
{
	resources.compression_codec_version = 0;

	for (long animation_index = 0; animation_index < resources.animations.count; animation_index++)
	{
		c_model_animation *animation = get_local_writable_animation(animation_index);

		animation->choose_desired_compression_setting();
	}
}

void c_model_animation::choose_desired_compression_setting()
{
	char const *searchable_name;

	desired_compression_setting = _animation_compression_best_score;
	searchable_name = get_name();

	if (strstr(searchable_name, string_id_get_string_const(_string_id_first_person)) && strstr(searchable_name, string_id_get_string_const(_string_id_idle)))
	{
		desired_compression_setting = _animation_compression_best_accuracy;
	}

	if (animation_type != _animation_base)
	{
		if (blend_screen_index != NONE ||
			strstr(searchable_name, "suspension") ||
			strstr(searchable_name, "steering") ||
			strstr(searchable_name, "aim") ||
			strstr(searchable_name, "look") ||
			strstr(searchable_name, "acc_") ||
			strstr(searchable_name, "overlays") ||
			strstr(searchable_name, "pitch_and_turn") ||
			strstr(searchable_name, "phonemes") ||
			strstr(searchable_name, "emotions") ||
			strstr(searchable_name, "mouth_closed") ||
			strstr(searchable_name, "moving") ||
			strstr(searchable_name, "ground_speed") ||
			strstr(searchable_name, "closing") ||
			strstr(searchable_name, "opening"))
		{
			desired_compression_setting = _animation_compression_best_accuracy;
		}
	}
}
#endif // TAG_BUILD

void suspension_animation_iterator::clear()
{
	marker_name = _string_id_invalid;
	offset = 0.0f;
	extension_distance = 0.0f;
	compression_distance = 0.0f;
	suspension_index = NONE;
	animation_id.clear();
	subgraph = NONE;
	index = NONE;
}

void ik_point_iterator::clear()
{
	marker_name = _string_id_invalid;
	attach_to_marker_name = _string_id_invalid;
	index = NONE;
	pass = 0;
	mode_name = _string_id_invalid;
	weapon_class_name = _string_id_invalid;
}

static void set_left_arm_node_flags_recursive(c_model_animation_graph *graph, long node_index)
{
	if (node_index != NONE)
	{
		animation_graph_node *node = graph->get_node(node_index);

		SET_FLAG(node->model_flags, k_animation_node_model_left_arm_bit, true);
		set_left_arm_node_flags_recursive(graph, node->first_child_node_index);
		set_left_arm_node_flags_recursive(graph, node->next_sibling_node_index);
	}
}

void c_model_animation_graph::build_left_arm_node_flags()
{
	long node_index = find_node(_string_id_l_clavicle);

	if (node_index == NONE)
	{
		node_index = find_node(_string_id_l_upperarm);
	}

	if (node_index != NONE)
	{
		animation_graph_node *node = get_node(node_index);

		SET_FLAG(node->model_flags, k_animation_node_model_left_arm_bit, true);
		set_left_arm_node_flags_recursive(this, node->first_child_node_index);
	}
}

void c_model_animation_graph::build_runtime_arm_node_bit_vectors()
{
	runtime_data.left_arm_bit_vector.clear();
	runtime_data.right_arm_bit_vector.clear();

	match_assert(THIS_FILE, 7240, get_node_count() <= k_max_nodes_per_animation);

	for (long node_index = 0; node_index < get_node_count(); node_index++)
	{
		animation_graph_node const *node = get_node(node_index);
		bool left_arm_node = TEST_FLAG(node->model_flags, k_animation_node_model_left_arm_bit);

		runtime_data.left_arm_bit_vector.set(node_index, left_arm_node);
		runtime_data.right_arm_bit_vector.set(node_index, !left_arm_node);
	}
}

s_additional_node_data const *c_model_animation_graph::get_additional_node_data(long node_index) const
{
	match_assert(THIS_FILE, 7255, node_index>=0);

	if (node_index < additional_node_data.count)
	{
		return TAG_BLOCK_GET_ELEMENT(&additional_node_data, node_index, s_additional_node_data const);
	}

	return NULL;
}

byte const *c_model_animation_graph::get_animation_data_address(c_animation_id animation_id) const
{
	match_assert(THIS_FILE, 7296, animation_id.valid());

	c_model_animation_graph const *parent_graph = this;

	if (animation_id.subgraph() != NONE)
	{
		parent_graph = get_inherited_graph(animation_id.subgraph());
	}

	match_assert(THIS_FILE, 7303, parent_graph != NULL);

	return parent_graph->get_animation_data_address_from_local_animation(animation_id.index());
}

byte const *c_model_animation_graph::get_animation_data_address_from_local_animation(long local_index) const
{
	byte const *result = NULL;
	c_model_animation const *animation = get_local_animation(local_index);

	if (TEST_FLAG(animation->internal_flags, _animation_written_to_cache_bit))
	{
		match_assert(THIS_FILE, 7317, animation->animation_tag_data.size == 0);
		match_assert(THIS_FILE, 7318, animation->parent_graph_block_index != NONE);
		match_assert(THIS_FILE, 7319, animation->parent_graph_block_index < animation_cache_blocks.count);

		s_animation_block_info *subblock_info = TAG_BLOCK_GET_ELEMENT(&animation_cache_blocks, animation->parent_graph_block_index, s_animation_block_info);

		match_assert(THIS_FILE, 7323, subblock_info->written_to_cache== true);
		match_assert(THIS_FILE, 7324, animation->parent_graph_block_offset>=0);
		match_assert(THIS_FILE, 7325, animation->parent_graph_block_offset + animation->data_sizes.total_size() <= subblock_info->animation_block_size);

		result = (byte const *)animation_cache_retrieve_data(subblock_info, animation->name);
		result += animation->parent_graph_block_offset;
	}
	else
	{
		match_assert(THIS_FILE, 7332, animation->animation_tag_data.size != 0);

		result = (byte const *)tag_data_get_pointer(&animation->animation_tag_data, 0, 0);
	}

	match_assert(THIS_FILE, 7336, result!=NULL);

	return result;
}

byte const *c_model_animation_graph::get_animation_data_address(string_id animation_name, long subblock_index) const
{
	match_assert(THIS_FILE, 7345, subblock_index != NONE);
	match_assert(THIS_FILE, 7346, subblock_index < animation_cache_blocks.count);

	byte const *result = NULL;
	s_animation_block_info *subblock_info = TAG_BLOCK_GET_ELEMENT(&animation_cache_blocks, subblock_index, s_animation_block_info);

	match_assert(THIS_FILE, 7351, subblock_info->written_to_cache== true);

	result = (byte const *)animation_cache_retrieve_data(subblock_info, animation_name);

	return result;
}

void c_model_animation_graph::precache_animation_data_from_local_animation(long local_index) const
{
	match_assert(THIS_FILE, 7375, local_index>=0 && local_index<resources.animations.count);

	c_model_animation const *animation = get_local_animation(local_index);

	if (TEST_FLAG(animation->internal_flags, _animation_written_to_cache_bit))
	{
		match_assert(THIS_FILE, 7381, animation->parent_graph_block_index != NONE);
		match_assert(THIS_FILE, 7382, animation->animation_tag_data.size == 0);

		precache_animation_data(animation->parent_graph_block_index, true);
	}
}

void c_model_animation_graph::precache_animation_data(long subblock_index, bool important) const
{
	match_assert(THIS_FILE, 7392, subblock_index != NONE);
	match_assert(THIS_FILE, 7393, subblock_index < animation_cache_blocks.count);

	s_animation_block_info *subblock_info = TAG_BLOCK_GET_ELEMENT(&animation_cache_blocks, subblock_index, s_animation_block_info);

	if (subblock_info->written_to_cache)
	{
		animation_cache_preload_data(subblock_info, important);
	}
}

#ifdef TAG_BUILD

s_animation_block_info *c_model_animation_graph::new_animation_cache_block(long graph_index, array_template<byte> const *animation_cache)
{
	long block_index = tag_block_add_element(&animation_cache_blocks);

	match_vassert(THIS_FILE, 7411, block_index != NONE, "not enough maximum blocks in the animation_cache_blocks tag block");

	s_animation_block_info *animation_info = TAG_BLOCK_GET_ELEMENT(&animation_cache_blocks, animation_cache_blocks.count - 1, s_animation_block_info);

	animation_info->owner_tag_index = graph_index;
	animation_info->animation_block_offset = animation_cache->size();
	animation_info->animation_block_size = 0;
	animation_info->runtime_cache_block_index = NONE;
	animation_info->written_to_cache = false;

	return animation_info;
}

/* animations share a block of the cache until it has 32K */
void c_model_animation_graph::add_animation_to_cache(long graph_index, c_animation_id animation_id, array_template<byte> *animation_cache)
{
	if (animation_id.valid() && animation_id.subgraph() == NONE)
	{
		c_model_animation *animation = get_local_writable_animation(animation_id.index());

		if (animation->parent_graph_block_index == NONE)
		{
			s_animation_block_info *animation_info = NULL;
			long write_offset = 0;
			bool new_block_required = true;

			if (animation_cache_blocks.count > 0)
			{
				animation_info = TAG_BLOCK_GET_ELEMENT(&animation_cache_blocks, animation_cache_blocks.count - 1, s_animation_block_info);

				long proposed_write_offset = align_animation_data_offset(animation_info->animation_block_size);

				match_assert(THIS_FILE, 7449, proposed_write_offset >= animation_info->animation_block_size);

				if (proposed_write_offset + animation->animation_tag_data.size < k_maximum_shared_animation_block_size)
				{
					write_offset = proposed_write_offset;
					new_block_required = false;
				}
			}

			if (new_block_required)
			{
				new_animation_cache_block(graph_index, animation_cache);
				animation_info = TAG_BLOCK_GET_ELEMENT(&animation_cache_blocks, animation_cache_blocks.count - 1, s_animation_block_info);
				write_offset = 0;
				match_assert(THIS_FILE, 7464, animation_info->animation_block_size == 0);
			}

			long alignment_padding = write_offset - animation_info->animation_block_size;

			match_assert(THIS_FILE, 7472, alignment_padding <= k_animation_alignment_mask);

			animation->parent_graph_block_index = animation_cache_blocks.count - 1;
			animation->parent_graph_block_offset = write_offset;
			animation_info->animation_block_size = write_offset + animation->animation_tag_data.size;

			if (alignment_padding > 0)
			{
				animation_cache->grow(alignment_padding);
			}

			animation_cache->append(animation->animation_tag_data.address, animation->animation_tag_data.size);
		}
	}
}

/* the animations that are used together are next to each other */
void c_model_animation_graph::build_animation_cache(long graph_index, array_template<byte> *animation_cache)
{
	long index;

	animation_cache->resize(0);
	tag_block_resize(&animation_cache_blocks, 0);

	for (index = 0; index < resources.animations.count; index++)
	{
		c_model_animation *animation = get_local_writable_animation(index);

		animation->parent_graph_block_index = NONE;
		SET_BIT(animation->internal_flags, _animation_written_to_cache_bit, false);
	}

	for (index = 0; index < contents.suspensions.count; index++)
	{
		c_vehicle_suspension const *suspension = TAG_BLOCK_GET_ELEMENT(&contents.suspensions, index, c_vehicle_suspension);

		add_animation_to_cache(graph_index, suspension->animation, animation_cache);
	}

	for (index = 0; index < contents.object_overlays.count; index++)
	{
		s_object_overlay const *object_overlay = TAG_BLOCK_GET_ELEMENT(&contents.object_overlays, index, s_object_overlay);

		add_animation_to_cache(graph_index, object_overlay->animation, animation_cache);
	}

	for (long mode_index = 0; mode_index < contents.modes.count; mode_index++)
	{
		c_animation_mode const *mode = (c_animation_mode const *)tag_block_get_element(&contents.modes, mode_index);

		for (long class_index = 0; class_index < mode->weapon_class.count; class_index++)
		{
			c_weapon_class const *weapon_class = (c_weapon_class const *)tag_block_get_element(&mode->weapon_class, class_index);

			for (long type_index = 0; type_index < weapon_class->types.count; type_index++)
			{
				c_weapon_type const *weapon_type = (c_weapon_type const *)tag_block_get_element(&weapon_class->types, type_index);

				for (index = 0; index < weapon_type->actions.count; index++)
				{
					s_animation_entry const *action = TAG_BLOCK_GET_ELEMENT(&weapon_type->actions, index, s_animation_entry);

					add_animation_to_cache(graph_index, action->animation, animation_cache);
				}

				for (index = 0; index < weapon_type->overlays.count; index++)
				{
					s_animation_entry const *overlay = TAG_BLOCK_GET_ELEMENT(&weapon_type->overlays, index, s_animation_entry);

					add_animation_to_cache(graph_index, overlay->animation, animation_cache);
				}

				for (index = 0; index < weapon_type->damage_animations.count; index++)
				{
					s_animation_damage_actions const *damage_actions = TAG_BLOCK_GET_ELEMENT(&weapon_type->damage_animations, index, s_animation_damage_actions);

					for (long direction_index = 0; direction_index < damage_actions->direction.count; direction_index++)
					{
						s_animation_damage_direction const *damage_direction = TAG_BLOCK_GET_ELEMENT(&damage_actions->direction, direction_index, s_animation_damage_direction);

						for (long region_index = 0; region_index < damage_direction->region.count; region_index++)
						{
							add_animation_to_cache(graph_index, *TAG_BLOCK_GET_ELEMENT(&damage_direction->region, region_index, c_animation_id), animation_cache);
						}
					}
				}

				for (index = 0; index < weapon_type->transitions.count; index++)
				{
					s_animation_transition_source const *transition = TAG_BLOCK_GET_ELEMENT(&weapon_type->transitions, index, s_animation_transition_source);

					for (long destination_index = 0; destination_index < transition->destinations.count; destination_index++)
					{
						s_animation_transition_destination const *destination = TAG_BLOCK_GET_ELEMENT(&transition->destinations, destination_index, s_animation_transition_destination);

						add_animation_to_cache(graph_index, destination->animation, animation_cache);
					}
				}
			}
		}
	}

	c_animation_id animation_id;

	animation_id.set_index(0);

	for (index = 0; index < resources.animations.count; index++)
	{
		animation_id.set_index((short)index);
		add_animation_to_cache(graph_index, animation_id, animation_cache);
	}
}

void c_model_animation_graph::release_animation_data_written_to_cache()
{
	for (long animation_index = 0; animation_index < resources.animations.count; animation_index++)
	{
		c_model_animation *animation = get_local_writable_animation(animation_index);

		SET_BIT(animation->internal_flags, _animation_written_to_cache_bit, false);

		if (animation->parent_graph_block_index != NONE && animation_block_written_to_cache(animation->parent_graph_block_index))
		{
			SET_BIT(animation->internal_flags, _animation_written_to_cache_bit, true);
			tag_data_resize(&animation->animation_tag_data, 0);
		}
	}
}

bool c_model_animation_graph::write_to_cache(long graph_index, c_tag_file_cache_writer *tag_file_cache_writer)
{
	match_assert(THIS_FILE, 7633, tag_file_cache_writer);

	if (!TEST_BIT(resources.flags, k_written_to_cache_bit))
	{
		match_assert(THIS_FILE, 7640, !g_cache_file_build_in_progress || TEST_BIT(resources.flags, k_prepared_for_cache_bit));

		array_template<byte> temp_animation_cache;

		temp_animation_cache.clear();
		build_animation_cache(graph_index, &temp_animation_cache);

		bool success = true;

		for (long block_index = 0; success && block_index < animation_cache_blocks.count; block_index++)
		{
			s_animation_block_info *animation_block = TAG_BLOCK_GET_ELEMENT(&animation_cache_blocks, block_index, s_animation_block_info);

			if (animation_block->animation_block_size > 0)
			{
				match_assert(THIS_FILE, 7655, animation_block->animation_block_size + animation_block->animation_block_offset <= temp_animation_cache.size());

				long cache_file_offset = 0;

				byte const *block_data = temp_animation_cache.elements + animation_block->animation_block_offset;

				if (!tag_file_cache_writer->write(6, block_data, animation_block->animation_block_size, &cache_file_offset))
				{
					error(_error_category_animation, _error_silent, "failed to add animation graph to dynamic cache file.\n");
					success = false;
					break;
				}

				animation_block->animation_block_offset = cache_file_offset;
				animation_block->written_to_cache = true;
			}
		}

		temp_animation_cache.resize(0);
		SET_BIT(resources.flags, k_written_to_cache_bit, true);
		release_animation_data_written_to_cache();
		build_precache_lists();
	}

	return true;
}

/* the root of the first frame of each animation, for which the game does not have to read the animation from the disk */
void c_model_animation_graph::build_animation_starting_points()
{
	tag_block_resize(&animation_starting_points, 0);

	for (long animation_index = 0; animation_index < resources.animations.count; animation_index++)
	{
		c_model_animation *animation = get_local_writable_animation(animation_index);

		animation->parent_graph_starting_index = NONE;

		if (animation->animation_type == _animation_base && animation->frame_info_type == _animation_frame_info_none)
		{
			long starting_point_index = tag_block_add_element(&animation_starting_points);

			if (starting_point_index != NONE)
			{
				real_orientation orientation = *global_identity_orientation;
				real_orientation decompressed;
				c_animation_id animation_id;

				animation_id.set_index((short)animation_index);
				compute_node_orientations(this, animation_id, 1, 0.0f, 1.0f, NULL, NULL, &orientation, false);

				c_quantized_orientation *starting_point = TAG_BLOCK_GET_ELEMENT(&animation_starting_points, starting_point_index, c_quantized_orientation);

				starting_point->compress(&orientation);
				starting_point->decompress(&decompressed);

				match_assert(THIS_FILE, 7757, realcmp(orientation.rotation.v.i, decompressed.rotation.v.i));
				match_assert(THIS_FILE, 7758, realcmp(orientation.rotation.v.j, decompressed.rotation.v.j));
				match_assert(THIS_FILE, 7759, realcmp(orientation.rotation.v.k, decompressed.rotation.v.k));
				match_assert(THIS_FILE, 7760, realcmp(orientation.rotation.w, decompressed.rotation.w));
				match_assert(THIS_FILE, 7761, realcmp(orientation.translation.x, decompressed.translation.x));
				match_assert(THIS_FILE, 7762, realcmp(orientation.translation.y, decompressed.translation.y));
				match_assert(THIS_FILE, 7763, realcmp(orientation.translation.z, decompressed.translation.z));
				match_assert(THIS_FILE, 7764, realcmp(orientation.scale, decompressed.scale));
			}

			animation->parent_graph_starting_index = (short)starting_point_index;
		}
	}
}

bool c_model_animation_graph::animation_block_written_to_cache(long subblock_index) const
{
	match_assert(THIS_FILE, 7776, subblock_index != NONE);
	match_assert(THIS_FILE, 7777, subblock_index < animation_cache_blocks.count);

	bool written_to_cache = false;
	s_animation_block_info const *animation_info = TAG_BLOCK_GET_ELEMENT(&animation_cache_blocks, subblock_index, s_animation_block_info);

	if (animation_info->written_to_cache)
	{
		written_to_cache = true;
	}

	return written_to_cache;
}
#endif // TAG_BUILD

void c_model_animation_graph::update_parent_graph_index(long graph_index)
{
	for (long subblock_index = 0; subblock_index < animation_cache_blocks.count; subblock_index++)
	{
		s_animation_block_info *subblock_info = TAG_BLOCK_GET_ELEMENT(&animation_cache_blocks, subblock_index, s_animation_block_info);

		subblock_info->owner_tag_index = graph_index;
	}
}

void c_model_animation_graph::get_graph_and_animation(c_animation_id animation_id, c_model_animation_graph const **graph, c_model_animation const **animation) const
{
	match_assert(THIS_FILE, 7810, animation_id.valid());
	match_assert(THIS_FILE, 7811, graph);
	match_assert(THIS_FILE, 7812, animation);
	match_assert(THIS_FILE, 7814, test_inheritance_list());

	*graph = NULL;
	*animation = NULL;

	if (animation_id.subgraph() == NONE)
	{
		*graph = this;
	}
	else
	{
		*graph = get_inherited_graph(animation_id.subgraph());
	}

	match_assert(THIS_FILE, 7828, *graph);
	*animation = (*graph)->get_local_animation(animation_id.index());
	match_assert(THIS_FILE, 7830, *animation);
}

bool c_model_animation_graph::get_animation_starting_point(c_animation_id animation_id, real_orientation *orientation) const
{
	match_assert(THIS_FILE, 7837, orientation);
	match_assert(THIS_FILE, 7838, animation_id.valid());

	c_model_animation_graph const *graph;
	c_model_animation const *animation;
	bool result = false;

	get_graph_and_animation(animation_id, &graph, &animation);

	match_assert(THIS_FILE, 7844, graph);
	match_assert(THIS_FILE, 7845, animation);

	if (animation->parent_graph_starting_index != NONE)
	{
		match_assert(THIS_FILE, 7849, animation->parent_graph_starting_index<graph->animation_starting_points.count);

		c_quantized_orientation const *starting_point = TAG_BLOCK_GET_ELEMENT(&graph->animation_starting_points, animation->parent_graph_starting_index, c_quantized_orientation const);

		starting_point->decompress(orientation);
		precache_animation(animation_id);
		result = true;
	}
	else
	{
		*orientation = *global_identity_orientation;
	}

	return result;
}

bool c_model_animation_graph::test_inheritance_list() const
{
	bool result = true;

	for (long i = 0; i < runtime_data.inheritence_block.count; i++)
	{
		s_animation_inheritence const *this_data = TAG_BLOCK_GET_ELEMENT(&runtime_data.inheritence_block, i, s_animation_inheritence const);

		if (this_data->inherited_tag_reference.index == NONE ||
			this_data->node_remap_flags.count <= 0 ||
			this_data->node_remap.count <= 0 ||
			this_data->node_remap_flags.address == NULL ||
			this_data->node_remap.address == NULL)
		{
			result = false;
		}
	}

	return result;
}

void c_model_animation_graph::precache_animation(c_animation_id animation_id) const
{
	c_profile_section_scoped profile_scope_precache_animation(&profile_section_precache_animation);

	if (!animation_cache_unavailable() && animation_id.valid())
	{
		c_model_animation_graph const *local_graph = this;

		if (animation_id.subgraph() != NONE)
		{
			local_graph = get_inherited_graph(animation_id.subgraph());
		}

		c_model_animation const *animation = local_graph->get_local_animation(animation_id.index());

		if (animation->runtime_parent_animation_index != NONE)
		{
			animation = local_graph->get_local_animation(animation->runtime_parent_animation_index);
		}

		local_graph->precache_animation_data_from_local_animation(animation_id.index());

		while (animation->next_animation_index != NONE)
		{
			local_graph->precache_animation_data_from_local_animation(animation->next_animation_index);
			animation = local_graph->get_local_animation(animation->next_animation_index);
		}
	}
}

void c_model_animation_graph::precache_all_local_animations() const
{
	for (long subblock_index = 0; subblock_index < animation_cache_blocks.count; subblock_index++)
	{
		s_animation_block_info *subblock_info = TAG_BLOCK_GET_ELEMENT(&animation_cache_blocks, subblock_index, s_animation_block_info);

		if (subblock_info->written_to_cache)
		{
			animation_cache_preload_data(subblock_info, false);
		}
	}
}

void c_model_animation_graph::precache_all_animations() const
{
	precache_all_local_animations();

	for (long subgraph_index = 0; subgraph_index < runtime_data.inheritence_block.count; subgraph_index++)
	{
		c_model_animation_graph const *subgraph = get_inherited_graph(subgraph_index);

		match_assert(THIS_FILE, 7946, subgraph);
		subgraph->precache_all_local_animations();
	}
}

void c_model_animation::get_local_animation_data(c_animation_data *animation_data) const
{
#ifdef TAG_BUILD
	c_profile_section_scoped profile_scope_get_animation_data(&profile_section_get_local_animation_data);

	match_assert(THIS_FILE, 7956, animation_data);
	match_assert(THIS_FILE, 7957, animation_tag_data.size != 0);

	byte const *data_address = TAG_DATA_GET_POINTER(&animation_tag_data, 0, 0, byte);

	animation_data->setup(data_address, node_count, frame_info_type, frame_count, &data_sizes);
#else
	match_unreachable(THIS_FILE, 7962);
#endif
}

void c_model_animation_graph::get_animation_data(c_animation_id animation_id, c_animation_data *animation_data) const
{
	c_profile_section_scoped profile_scope_get_animation_data(&profile_section_get_animation_data);

	match_assert(THIS_FILE, 7971, animation_data);

	if (animation_id.valid())
	{
		c_model_animation const *animation = get_animation(animation_id);
		byte const *data_address = get_animation_data_address(animation_id);

		animation_data->setup(data_address, animation->node_count, animation->frame_info_type, animation->frame_count, &animation->data_sizes);
	}
}

void animation_graph_flag_deterministic_nodes(long animation_graph_index, c_static_flags<k_max_nodes_per_animation> *flags)
{
	c_model_animation_graph const *graph = c_model_animation_graph::get(animation_graph_index);
	long physics_node = graph->find_node(_string_id_physics_control);
	long camera_node = graph->find_node(_string_id_camera_control);
	long origin_marker_node = graph->find_node(_string_id_origin_marker);

	if (physics_node >= 0)
	{
		flags->set(physics_node, true);
	}

	if (camera_node >= 0)
	{
		flags->set(camera_node, true);
	}

	if (origin_marker_node >= 0)
	{
		flags->set(origin_marker_node, true);
	}
}

bool animation_graph_verify_cached_data(long animation_graph_index)
{
	bool result = true;

	return result;
}

void c_model_animation_graph::internal_precache_animations_for_weapon_type(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, bool high_priority, bool low_priority) const
{
	if (high_priority || low_priority)
	{
		c_weapon_type const *weapon_type = find_weapon_type(mode_name, weapon_class_name, weapon_type_name);

		if (weapon_type != NULL)
		{
			if (high_priority)
			{
				for (long high_index = 0; high_index < weapon_type->high_precache_list.count; high_index++)
				{
					long const *subblock_index = TAG_BLOCK_GET_ELEMENT(&weapon_type->high_precache_list, high_index, long const);

					precache_animation_data(*subblock_index, true);
				}
			}

			if (low_priority)
			{
				for (long low_index = 0; low_index < weapon_type->low_precache_list.count; low_index++)
				{
					long const *subblock_index = TAG_BLOCK_GET_ELEMENT(&weapon_type->low_precache_list, low_index, long const);

					precache_animation_data(*subblock_index, false);
				}
			}
		}
	}
}

void c_model_animation_graph::internal_precache_local_animations(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, bool high_priority, bool low_priority) const
{
	if (high_priority || low_priority)
	{
		internal_precache_animations_for_weapon_type(mode_name, weapon_class_name, weapon_type_name, high_priority, low_priority);
		internal_precache_animations_for_weapon_type(mode_name, weapon_class_name, _string_id_any, high_priority, low_priority);
		internal_precache_animations_for_weapon_type(mode_name, _string_id_any, weapon_type_name, high_priority, low_priority);
		internal_precache_animations_for_weapon_type(mode_name, _string_id_any, _string_id_any, high_priority, low_priority);
		internal_precache_animations_for_weapon_type(_string_id_any, _string_id_any, _string_id_any, high_priority, low_priority);
	}
}

void c_model_animation_graph::precache_animations_in_precache_lists(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, bool high_priority, bool low_priority) const
{
	if (high_priority || low_priority)
	{
		internal_precache_local_animations(mode_name, weapon_class_name, weapon_type_name, high_priority, low_priority);

		for (long subgraph_index = 0; subgraph_index < runtime_data.inheritence_block.count; subgraph_index++)
		{
			c_model_animation_graph const *subgraph = get_inherited_graph(subgraph_index);

			match_assert(THIS_FILE, 8101, subgraph);
			subgraph->internal_precache_local_animations(mode_name, weapon_class_name, weapon_type_name, high_priority, low_priority);
		}
	}
}

#ifdef TAG_BUILD

void c_model_animation_graph::add_animation_to_precache_list(tag_block *precache_list, c_animation_id animation_id) const
{
	if (animation_id.valid() && animation_id.subgraph() == NONE)
	{
		c_model_animation const *animation = get_local_animation(animation_id.index());

		if (animation && animation->parent_graph_block_index != NONE && animation_block_written_to_cache(animation->parent_graph_block_index))
		{
			long subblock_index = animation->parent_graph_block_index;
			bool found = false;

			for (long index = 0; index < precache_list->count && !found; index++)
			{
				if (*TAG_BLOCK_GET_ELEMENT(precache_list, index, long) == subblock_index)
				{
					found = true;
				}
			}

			if (!found)
			{
				long new_index = tag_block_add_element(precache_list);

				if (new_index != NONE)
				{
					*TAG_BLOCK_GET_ELEMENT(precache_list, new_index, long) = subblock_index;
				}
			}
		}
	}
}

void c_model_animation_graph::add_animation_and_variations_to_precache_list(tag_block *precache_list, c_animation_id animation_id) const
{
	if (animation_id.valid() && animation_id.subgraph() == NONE)
	{
		animation_id = find_top_of_variation_chain(animation_id);

		match_assert(THIS_FILE, 8163, animation_id.index() >= 0 && animation_id.index()<resources.animations.count);

		c_model_animation const *animation = get_local_animation(animation_id.index());

		add_animation_to_precache_list(precache_list, animation_id);

		/* The original adds the first animation again for each variation. */
		while (animation->next_animation_index != NONE)
		{
			animation = get_local_animation(animation->next_animation_index);
			add_animation_to_precache_list(precache_list, animation_id);
		}
	}
}

void c_model_animation_graph::build_precache_lists_for_weapon_type(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, c_weapon_type *weapon_type) const
{
	tag_block *high_precache_list = &weapon_type->high_precache_list;
	c_animation_id animation_id;
	long index;

	tag_block_resize(high_precache_list, 0);

	tag_block *low_precache_list = &weapon_type->low_precache_list;

	tag_block_resize(low_precache_list, 0);

	animation_id = find_action(mode_name, weapon_class_name, weapon_type_name, _string_id_idle, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_overlay(mode_name, weapon_class_name, weapon_type_name, _string_id_look, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_overlay(mode_name, weapon_class_name, weapon_type_name, _string_id_grip, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_overlay(mode_name, weapon_class_name, weapon_type_name, _string_id_aim_still_up, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_overlay(mode_name, weapon_class_name, weapon_type_name, _string_id_aim_still_down, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_overlay(mode_name, weapon_class_name, weapon_type_name, _string_id_aim_move_up, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_overlay(mode_name, weapon_class_name, weapon_type_name, _string_id_aim_move_down, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_action(mode_name, weapon_class_name, weapon_type_name, _string_id_turn_left, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_action(mode_name, weapon_class_name, weapon_type_name, _string_id_turn_right, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_action(mode_name, weapon_class_name, weapon_type_name, _string_id_move_front, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_action(mode_name, weapon_class_name, weapon_type_name, _string_id_move_back, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_action(mode_name, weapon_class_name, weapon_type_name, _string_id_move_left, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_action(mode_name, weapon_class_name, weapon_type_name, _string_id_move_right, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_action(mode_name, weapon_class_name, weapon_type_name, _string_id_walk_front, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_action(mode_name, weapon_class_name, weapon_type_name, _string_id_walk_back, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_action(mode_name, weapon_class_name, weapon_type_name, _string_id_walk_left, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_action(mode_name, weapon_class_name, weapon_type_name, _string_id_walk_right, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_action(mode_name, weapon_class_name, weapon_type_name, _string_id_airborne, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_action(mode_name, weapon_class_name, weapon_type_name, _string_id_enter, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_action(mode_name, weapon_class_name, weapon_type_name, _string_id_exit, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_action(mode_name, weapon_class_name, weapon_type_name, _string_id_ready, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_action(mode_name, weapon_class_name, weapon_type_name, _string_id_put_away, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_overlay(mode_name, weapon_class_name, weapon_type_name, _string_id_acc_front_back, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_overlay(mode_name, weapon_class_name, weapon_type_name, _string_id_acc_left_right, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_overlay(mode_name, weapon_class_name, weapon_type_name, _string_id_acc_up_down, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_overlay(mode_name, weapon_class_name, weapon_type_name, _string_id_fire_1, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_overlay(mode_name, weapon_class_name, weapon_type_name, _string_id_fire_2, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_overlay(mode_name, weapon_class_name, weapon_type_name, _string_id_reload_1, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_overlay(mode_name, weapon_class_name, weapon_type_name, _string_id_reload_2, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_overlay(mode_name, weapon_class_name, weapon_type_name, _string_id_reload_empty, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_overlay(mode_name, weapon_class_name, weapon_type_name, _string_id_reload_full, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_overlay(mode_name, weapon_class_name, weapon_type_name, _string_id_landing_dead, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);
	animation_id = find_overlay(mode_name, weapon_class_name, weapon_type_name, _string_id_airborne_dead, NULL, NULL, NULL);
	add_animation_and_variations_to_precache_list(high_precache_list, animation_id);

	for (index = 0; index < weapon_type->actions.count; index++)
	{
		s_animation_entry const *action = TAG_BLOCK_GET_ELEMENT(&weapon_type->actions, index, s_animation_entry);

		add_animation_and_variations_to_precache_list(low_precache_list, action->animation);
	}

	for (index = 0; index < weapon_type->overlays.count; index++)
	{
		s_animation_entry const *overlay = TAG_BLOCK_GET_ELEMENT(&weapon_type->overlays, index, s_animation_entry);

		add_animation_and_variations_to_precache_list(low_precache_list, overlay->animation);
	}

	for (index = 0; index < weapon_type->damage_animations.count; index++)
	{
		s_animation_damage_actions const *damage_actions = TAG_BLOCK_GET_ELEMENT(&weapon_type->damage_animations, index, s_animation_damage_actions);

		for (long direction_index = 0; direction_index < damage_actions->direction.count; direction_index++)
		{
			s_animation_damage_direction const *damage_direction = TAG_BLOCK_GET_ELEMENT(&damage_actions->direction, direction_index, s_animation_damage_direction);

			for (long region_index = 0; region_index < damage_direction->region.count; region_index++)
			{
				add_animation_and_variations_to_precache_list(low_precache_list, *TAG_BLOCK_GET_ELEMENT(&damage_direction->region, region_index, c_animation_id));
			}
		}
	}

	for (index = 0; index < weapon_type->transitions.count; index++)
	{
		s_animation_transition_source const *transition = TAG_BLOCK_GET_ELEMENT(&weapon_type->transitions, index, s_animation_transition_source);

		for (long destination_index = 0; destination_index < transition->destinations.count; destination_index++)
		{
			s_animation_transition_destination const *destination = TAG_BLOCK_GET_ELEMENT(&transition->destinations, destination_index, s_animation_transition_destination);

			add_animation_and_variations_to_precache_list(low_precache_list, destination->animation);
		}
	}
}

void c_model_animation_graph::build_precache_lists()
{
	for (long mode_index = 0; mode_index < contents.modes.count; mode_index++)
	{
		c_animation_mode *mode = (c_animation_mode *)tag_block_get_element(&contents.modes, mode_index);

		for (long class_index = 0; class_index < mode->weapon_class.count; class_index++)
		{
			c_weapon_class *weapon_class = (c_weapon_class *)tag_block_get_element(&mode->weapon_class, class_index);

			for (long type_index = 0; type_index < weapon_class->types.count; type_index++)
			{
				c_weapon_type *weapon_type = (c_weapon_type *)tag_block_get_element(&weapon_class->types, type_index);

				build_precache_lists_for_weapon_type(mode->name, weapon_class->name, weapon_type->name, weapon_type);
			}
		}
	}
}
#endif // TAG_BUILD

void precache_animation_by_name(long animation_graph_index, string_id animation_name)
{
	if (animation_graph_index != NONE)
	{
		c_model_animation_graph const *graph = c_model_animation_graph::get(animation_graph_index);
		graph->find_animation(animation_name);
	}
}

#ifdef TAG_BUILD

void c_model_animation_graph::clear_precache_lists()
{
	for (long mode_index = 0; mode_index < contents.modes.count; mode_index++)
	{
		c_animation_mode *mode = (c_animation_mode *)tag_block_get_element(&contents.modes, mode_index);

		for (long class_index = 0; class_index < mode->weapon_class.count; class_index++)
		{
			c_weapon_class *weapon_class = (c_weapon_class *)tag_block_get_element(&mode->weapon_class, class_index);

			for (long type_index = 0; type_index < weapon_class->types.count; type_index++)
			{
				c_weapon_type *weapon_type = (c_weapon_type *)tag_block_get_element(&weapon_class->types, type_index);

				tag_block_resize(&weapon_type->high_precache_list, 0);
				tag_block_resize(&weapon_type->low_precache_list, 0);
			}
		}
	}
}
#endif // TAG_BUILD
