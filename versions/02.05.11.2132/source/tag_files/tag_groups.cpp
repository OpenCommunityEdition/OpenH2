/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cseries/async.h"
#include <ctype.h>
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD
#include "bitmaps/bitmaps_inlines.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "editor/editor_stubs.h"
#include "memory/crc.h"
#include "memory/data.h"
#include "memory/hashtable.h"
#include "scenario/scenario.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_list.h"
#include "tag_files/tag_group_loading.h"
#include "toolbox/tag_helpers.h"
#include <stdio.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\tag_files\\tag_groups.cpp"

enum
{
	k_string_id_length = 128,
	k_maximum_string_ids = 4096,
	k_maximum_string_id_storage = 131072
};

#ifdef TAG_BUILD

enum
{
	k_string_id_hash_table_size = 8192,
	k_number_of_constant_string_ids = 198,

	MAXIMUM_TAG_INSTANCES = 4000,
	MAXIMUM_FIELD_BYTE_SWAP_CODES = 1024,
	MAXIMUM_TAGS_PER_TAG_CHAIN = 4,
	MISSING_TAG_BUFFER_SIZE = 50 * (TAG_FILE_NAME_LENGTH),

	TAG_BLOCK_FIELD_SET_SIGNATURE = 'tbfd'
};

/* ---------- macros */

#define TAG_INSTANCE_GET(tag_index) DATUM_GET(tag_instances, tag_index, tag_instance_datum)

/* ---------- types */

struct tag_instance_datum :
	s_datum_header
{
	short flags;
	char name[TAG_FILE_NAME_LENGTH + 1];
	unsigned long group_tag;
	unsigned long parent_group_tags[2];
	bool for_editing;
	bool read_only;
	bool orphan;
	bool root_block_is_shared;
	bool loading;
	bool failed_to_load;
	bool postprocessed;
	long reloaded_tag_index;
	unsigned long checksum;
	unsigned long name_hash;
	tag_block root_block;
};

struct tag_field_type_definition
{
	short size;
	byte_swap_code *byte_swap_codes;
};

union real_ahsv_color
{
	real n[4];
	struct
	{
		real alpha;
		union
		{
			real_hsv_color hsv;
			struct
			{
				real hue;
				real saturation;
				real value;
			};
		};
	};
};

struct tag_chain_element
{
	tag_group *group;
	long field_count;
	long field_set_index;
};

struct string_id_constant
{
	string_id id;
	char const *string;
};

#endif // TAG_BUILD

/* ---------- prototypes */

#ifdef TAG_BUILD
extern "C" unsigned long adler32(unsigned long adler, byte const *buffer, unsigned int size);

static void string_id_initialize(void);
static void string_id_dispose(void);
static void make_constant_strings(void);
static void dump_all_loaded_tags(void);
static void reset_missing_tags(void);
static void record_missing_tag(tag_group const *group, char const *name);
static void report_missing_tags(void);
static void remove_invalid_tags(void);
static long tag_load_internal(unsigned long parent_group_tag, char const *parent_name, unsigned long group_tag, char const *name, unsigned long flags);
static bool resolve_tag_reference_internal(unsigned long parent_group_tag, char const *parent_name, tag_reference *reference, unsigned long flags);
static void tag_on_fatal_error(void);
static long find_tag_instance(unsigned long group_tag, char const *name);
static bool group_postprocess_tag(long tag_index, bool for_editing);
static tag_block *tag_block_index_resolve_recursive(tag_block *block, tag_field const *field, void const *block_index_reference);
static tag_block *tag_block_index_resolve_recursive_with_reference(tag_block *block, tag_field const *field, void const *block_index_reference, tag_block *parent_block, long depth, long *reference_depth, long *best_depth, bool *found_reference);
static void tag_block_indexes_adjust_recursive(tag_block *block, long tag_index, tag_block *adjusted_block, long *new_indexes, long count);
static bool resolve_recursive_tag_references(unsigned long parent_group_tag, char const *parent_name, tag_block_definition const *definition, tag_block *block, unsigned long flags);
static bool resolve_recursive_tag_reference(unsigned long parent_group_tag, char const *parent_name, tag_reference_definition const *definition, tag_reference *reference, unsigned long flags);
static bool verify_recursive_tag_block(tag_block_definition const *definition, tag_block *block, bool report_errors);
static void verify_recursive_tag_block_useless_padding(tag_block const *block);
static bool write_recursive_tag_block(tag_block *block, long *file_offset);
static bool write_recursive_tag_struct(tag_struct_definition const *definition, void *address, long *file_offset);
static bool write_recursive_tag_block_children(tag_block *block, long *file_offset);
static void generate_default_tag_block_element(tag_block_definition const *definition, void *element);
static void tag_load_children_recursive(unsigned long parent_group_tag, char const *parent_name, tag_block *block, unsigned long flags);
static bool write_string_id(string_id *id, long *file_offset);
static bool write_recursive_tag_reference(tag_reference *reference, long *file_offset);
static bool write_recursive_tag_data(void *block_element, tag_data *data, long *file_offset);
static void build_group_byte_swap_codes(void);
static void destroy_group_byte_swap_codes(void);
static void build_byte_swap_codes_for_block_definition(tag_block_definition *block_definition);
static void destroy_group_parents(void);
static long tag_fields_count(tag_field const *fields);
static void build_group_parents(void);
static void destroy_byte_swap_codes_for_block_definition(tag_block_definition *block_definition);
static void verify_group_field_definitions(void);
static void verify_block_field_definitions(tag_block_definition const *block);
#else
static void string_id_read_from_cache_file(unsigned long index, char *string);
static char const *string_id_get_from_cache_file(unsigned long index);
#endif
static char const *tag_block_get_name(tag_block const *block);

/* ---------- globals */

#ifdef TAG_BUILD

static tag_group *tag_groups[NUMBER_OF_TAG_GROUPS] =
{
	&model_group,
	&render_model_group,
	&collision_model_group,
	&physics_model_group,
	&model_animations_group,
	&animation2_graph_group,
	&bitmap_group,
	&color_table_group,
	&string_list_group,
	&unicode_string_list_group,
	&unit_group,
	&biped_group,
	&vehicle_group,
	&scenery_group,
	&physics_group,
	&object_group,
	&contrail_group,
	&weapon_group,
	&light_group,
	&effect_group,
	&particle_group,
	&particle_old_group,
	&globals_group,
	&sound_group,
	&sound_looping_group,
	&item_group,
	&equipment_group,
	&flag_group,
	&antenna_group,
	&weather_particle_system_group,
	&glow_group,
	&light_volume_group,
	&lightning_group,
	&camera_track_group,
	&particle_system_old_group,
	&emitter_tag_group,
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
	&old_shader_group,
	&shader_environment_group,
	&shader_model_group,
	&shader_transparent_generic_group,
	&shader_transparent_chicago_group,
	&shader_transparent_plasma_group,
	&shader_stencilshadow_group,
	&actor_group,
	&actor_variant_group,
	&sky_group,
	&wind_group,
	&sound_environment_group,
	&lens_flare_group,
	&fog_group,
	&meter_group,
	&decal_group,
	&damage_effect_group,
	&dialogue_group,
	&item_collection_group,
	&weapon_hud_interface_group,
	&grenade_hud_interface_group,
	&unit_hud_interface_group,
	&hud_number_group,
	&hud_globals_group,
	&multiplayer_scenario_description_group,
	&detail_object_collection_group,
	&sound_scenery_group,
	&hud_message_text_group,
	&user_interface_screen_widget_definition_group,
	&user_interface_list_skin_definition_group,
	&user_interface_globals_definition_group,
	&continuous_damage_effect_group,
	&material_effects_group,
	&garbage_group,
	&style_group,
	&character_group,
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
	&scenario_hs_source_file_group,
	&scenario_ai_resource_group,
	&breakable_surface_group,
	&material_physics_group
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
	{ 32, string_byte_swap_codes },
	{ 1, byte_byte_swap_codes },
	{ 2, short_byte_swap_codes },
	{ 4, long_byte_swap_codes },
	{ 4, long_byte_swap_codes },
	{ 4, long_byte_swap_codes },
	{ 2, short_byte_swap_codes },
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
	"enum",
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

#endif // TAG_BUILD

unsigned long k_string_id_length_shift = 24;
unsigned long k_string_id_index_mask = 0x00FFFFFF;

#ifdef TAG_BUILD

string_id_constant string_id_constant_strings[k_number_of_constant_string_ids] =
{
	{ _string_id_default, "default" },
	{ _string_id_reload_1, "reload-1" },
	{ _string_id_reload_2, "reload-2" },
	{ _string_id_chamber_1, "chamber-1" },
	{ _string_id_chamber_2, "chamber-2" },
	{ _string_id_fire_1, "fire-1" },
	{ _string_id_fire_2, "fire-2" },
	{ _string_id_charged_1, "charged-1" },
	{ _string_id_charged_2, "charged-2" },
	{ _string_id_melee, "melee" },
	{ _string_id_overheat, "overheat" },
	{ _string_id_idle, "idle" },
	{ _string_id_gesture, "gesture" },
	{ _string_id_turn_left, "turn-left" },
	{ _string_id_turn_right, "turn-right" },
	{ _string_id_dive_front, "dive-front" },
	{ _string_id_dive_back, "dive-back" },
	{ _string_id_dive_left, "dive-left" },
	{ _string_id_dive_right, "dive-right" },
	{ _string_id_move_front, "move-front" },
	{ _string_id_move_back, "move-back" },
	{ _string_id_move_left, "move-left" },
	{ _string_id_move_right, "move-right" },
	{ _string_id_slide_front, "slide-front" },
	{ _string_id_slide_back, "slide-back" },
	{ _string_id_slide_left, "slide-left" },
	{ _string_id_slide_right, "slide-right" },
	{ _string_id_airborne, "airborne" },
	{ _string_id_land_soft, "land-soft" },
	{ _string_id_land_hard, "land-hard" },
	{ _string_id_throw_grenade, "throw-grenade" },
	{ _string_id_disarm, "disarm" },
	{ _string_id_drop, "drop" },
	{ _string_id_ready, "ready" },
	{ _string_id_put_away, "put-away" },
	{ _string_id_aim_still, "aim-still" },
	{ _string_id_aim_move, "aim-move" },
	{ _string_id_surprise_front, "surprise-front" },
	{ _string_id_surprise_back, "surprise-back" },
	{ _string_id_berserk, "berserk" },
	{ _string_id_evade_left, "evade-left" },
	{ _string_id_evade_right, "evade-right" },
	{ _string_id_signal_move, "signal-move" },
	{ _string_id_signal_attack, "signal-attack" },
	{ _string_id_warn, "warn" },
	{ _string_id_stunned_front, "stunned-front" },
	{ _string_id_stunned_back, "stunned-back" },
	{ _string_id_stunned_left, "stunned-left" },
	{ _string_id_stunned_right, "stunned-right" },
	{ _string_id_celebrate, "celebrate" },
	{ _string_id_panic, "panic" },
	{ _string_id_melee_airborne, "melee-airborne" },
	{ _string_id_flaming, "flaming" },
	{ _string_id_resurrect_front, "resurrect-front" },
	{ _string_id_resurrect_back, "resurrect-back" },
	{ _string_id_melee_continuous, "melee-continuous" },
	{ _string_id_feeding, "feeding" },
	{ _string_id_leap_start, "leap-start" },
	{ _string_id_leap_airborne, "leap-airborne" },
	{ _string_id_leap_melee, "leap-melee" },
	{ _string_id_zapping, "zapping" },
	{ _string_id_airborne_dead, "airborne-dead" },
	{ _string_id_landing_dead, "landing-dead" },
	{ _string_id_acc_front_back, "acc-front-back" },
	{ _string_id_acc_left_right, "acc-left-right" },
	{ _string_id_acc_up_down, "acc-up-down" },
	{ _string_id_push, "push" },
	{ _string_id_twist, "twist" },
	{ _string_id_enter, "enter" },
	{ _string_id_exit, "exit" },
	{ _string_id_look, "look" },
	{ _string_id_talk, "talk" },
	{ _string_id_emotions, "emotions" },
	{ _string_id_user0, "user0" },
	{ _string_id_user1, "user1" },
	{ _string_id_user2, "user2" },
	{ _string_id_user3, "user3" },
	{ _string_id_user4, "user4" },
	{ _string_id_user5, "user5" },
	{ _string_id_user6, "user6" },
	{ _string_id_user7, "user7" },
	{ _string_id_user8, "user8" },
	{ _string_id_user9, "user9" },
	{ _string_id_flying_front, "flying-front" },
	{ _string_id_flying_back, "flying-back" },
	{ _string_id_flying_left, "flying-left" },
	{ _string_id_flying_right, "flying-right" },
	{ _string_id_opening, "opening" },
	{ _string_id_closing, "closing" },
	{ _string_id_hovering, "hovering" },
	{ _string_id_posing, "posing" },
	{ _string_id_moving, "moving" },
	{ _string_id_overlays, "overlays" },
	{ _string_id_light_off, "light-off" },
	{ _string_id_light_on, "light-on" },
	{ _string_id_reload_empty, "reload-empty" },
	{ _string_id_reload_full, "reload-full" },
	{ _string_id_overheated, "overheated" },
	{ _string_id_overcharged, "overcharged" },
	{ _string_id_overcharged_jitter, "overcharged-jitter" },
	{ _string_id_ammunition, "ammunition" },
	{ _string_id_misfire_1, "misfire-1" },
	{ _string_id_misfire_2, "misfire-2" },
	{ _string_id_throw_overheated, "throw-overheated" },
	{ _string_id_overheating, "overheating" },
	{ _string_id_overheating_again, "overheating-again" },
	{ _string_id_exit_empty, "exit-empty" },
	{ _string_id_exit_full, "exit-full" },
	{ _string_id_o_h_exit, "o-h-exit" },
	{ _string_id_o_h_s_enter, "o-h-s-enter" },
	{ _string_id_melee_1sthit, "melee-1stHit" },
	{ _string_id_melee_1sthit2idle, "melee-1stHit2Idle" },
	{ _string_id_melee_2ndhit, "melee-2ndHit" },
	{ _string_id_melee_2ndhit2idle, "melee-2ndHit2Idle" },
	{ _string_id_melee_3rdhit, "melee-3rdHit" },
	{ _string_id_steering, "steering" },
	{ _string_id_roll, "roll" },
	{ _string_id_throttle, "throttle" },
	{ _string_id_velocity, "velocity" },
	{ _string_id_braking, "braking" },
	{ _string_id_ground_speed, "ground-speed" },
	{ _string_id_occupied, "occupied" },
	{ _string_id_unoccupied, "unoccupied" },
	{ _string_id_position, "position" },
	{ _string_id_power, "power" },
	{ _string_id_c_dropship, "c_dropship" },
	{ _string_id_unarmed, "unarmed" },
	{ _string_id_asleep, "asleep" },
	{ _string_id_alert, "alert" },
	{ _string_id_stand, "stand" },
	{ _string_id_crouch, "crouch" },
	{ _string_id_flee, "flee" },
	{ _string_id_unused, "unused" },
	{ _string_id_combat, "combat" },
	{ _string_id_s_ping, "s-ping" },
	{ _string_id_h_ping, "h-ping" },
	{ _string_id_s_kill, "s-kill" },
	{ _string_id_h_kill, "h-kill" },
	{ _string_id_front, "front" },
	{ _string_id_left, "left" },
	{ _string_id_right, "right" },
	{ _string_id_back, "back" },
	{ _string_id_gut, "gut" },
	{ _string_id_chest, "chest" },
	{ _string_id_head, "head" },
	{ _string_id_l_arm, "l-arm" },
	{ _string_id_l_hand, "l-hand" },
	{ _string_id_l_leg, "l-leg" },
	{ _string_id_l_foot, "l-foot" },
	{ _string_id_r_arm, "r-arm" },
	{ _string_id_r_hand, "r-hand" },
	{ _string_id_r_leg, "r-leg" },
	{ _string_id_r_foot, "r-foot" },
	{ _string_id_liquid, "liquid" },
	{ _string_id_soft, "soft" },
	{ _string_id_energy, "energy" },
	{ _string_id_hard, "hard" },
	{ _string_id_brittle, "brittle" },
	{ _string_id_liquid_thin_water, "liquid thin water" },
	{ _string_id_hard_metal_thin, "hard metal thin" },
	{ _string_id_hard_floodflesh, "hard floodflesh" },
	{ _string_id_hard_metal_thick, "hard metal thick" },
	{ _string_id_hard_metal_solid, "hard metal solid" },
	{ _string_id_hard_terrain, "hard terrain" },
	{ _string_id_soft_flesh, "soft flesh" },
	{ _string_id_soft_floodflesh, "soft floodflesh" },
	{ _string_id_soft_cloth, "soft cloth" },
	{ _string_id_soft_armor, "soft armor" },
	{ _string_id_soft_plant, "soft plant" },
	{ _string_id_soft_rubber, "soft rubber" },
	{ _string_id_soft_terrain, "soft terrain" },
	{ _string_id_energy_shield_heavy, "energy shield heavy" },
	{ _string_id_energy_shield, "energy shield" },
	{ _string_id_brittle_electronic, "brittle_electronic" },
	{ _string_id_brittle_glass, "brittle glass" },
	{ _string_id_brittle_mechanical, "brittle mechanical" },
	{ _string_id_soft_terrain_dirt, "soft_terrain_dirt" },
	{ _string_id_flashlight, "flashlight" },
	{ _string_id_incident, "incident" },
	{ _string_id_normal, "normal" },
	{ _string_id_reflected, "reflected" },
	{ _string_id_midpoint, "midpoint" },
	{ _string_id_hover_thrusters, "hover_thrusters" },
	{ _string_id_jet_thrusters, "jet_thrusters" },
	{ _string_id_body, "body" },
	{ _string_id_negative_incident, "negative_incident" },
	{ _string_id_reflection, "reflection" },
	{ _string_id_gravity, "gravity" },
	{ _string_id_ground_point, "ground_point" },
	{ _string_id_user_animation, "user_animation" },
	{ _string_id_board, "board" },
	{ _string_id_ejection, "ejection" },
	{ _string_id_suspension_left_front, "suspension_left_front" },
	{ _string_id_suspension_right_front, "suspension_right_front" },
	{ _string_id_suspension_left_back, "suspension_left_back" },
	{ _string_id_suspension_right_back, "suspension_right_back" },
	{ _string_id_stunned, "stunned" },
	{ _string_id_up, "up" }
};

struct
{
	char *storage;
	unsigned long storage_size;
	char **strings;
	long count;
	s_hash_table *hash_table;
} string_id_globals;

static tag_group **temporary_tag_groups;
static long temporary_tag_group_count;
static void (*global_tag_load_progress_callback)(char const *name);

char *missing_tag_ptr;
long missing_tag_offset;
char missing_tag_buffer[MISSING_TAG_BUFFER_SIZE + 1];

static s_data_array *tag_instances;
char const *g_tag_load_group_name;
char const *g_tag_load_tag_name;

#else

static char g_string_id_storage[k_maximum_string_id_storage];
static long g_string_id_index_buffer[k_maximum_string_ids];
static long g_string_id_count;
static long g_string_id_buffers_offset;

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
		if (m_stripped_data != m_source_block->address)
		{
			match_free(THIS_FILE, 247, m_stripped_data);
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
	if (m_stripped_data != m_source_block->address)
	{
		byte *stripped_data_start = (byte *)m_stripped_data;
		byte *stripped_data_output = stripped_data_start;
		long element_size = m_source_block->definition->current_field_set->element_size;

		for (long element_index = 0; element_index < m_source_block->count; element_index++)
		{
			c_tag_field_scanner scanner(m_source_block->definition->current_field_set->field_ptr, tag_block_get_element(m_source_block, element_index));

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
						match_assert(THIS_FILE, 303, field_memory[byte_index]==0);
					}
				}
			}

			match_assert(THIS_FILE, 308, stripped_data_output-stripped_data_start==(element_index+1)*m_stripped_element_size);
		}

		{
			void *expanded_block_memory = match_malloc(THIS_FILE, 315, element_size * m_source_block->count);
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

			match_assert(THIS_FILE, 351, stripped_data_output-stripped_data_start==m_stripped_element_size);
			match_assert(THIS_FILE, 353, memcmp(expanded_block_memory, m_source_block->address, element_size*m_source_block->count)==0);
			match_free(THIS_FILE, 355, expanded_block_memory);
		}
	}
}

void c_tag_block_stripper::calculate_stripped_fields(void)
{
	c_tag_field_scanner scanner(m_source_block->definition->current_field_set->field_ptr, NULL);
	long count;

	scanner.add_all_scan_types();
	while (scanner.next())
	{
		if (scanner.type() != _field_useless_pad)
		{
			m_stripped_element_size += tag_field_size(scanner.field());
		}
	}

	match_assert(THIS_FILE, 376, address_is_aligned(m_stripped_element_size, m_source_block->definition->current_field_set->alignment_bits));

	count = m_source_block->count;
	if (count && m_stripped_element_size != m_source_block->definition->current_field_set->element_size)
	{
		m_stripped_data = match_malloc(THIS_FILE, 382, count * m_stripped_element_size);
	}
	else
	{
		m_stripped_data = m_source_block->address;
	}
}

void tag_groups_initialize(void)
{
	tag_group *group;

	string_id_initialize();

	for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
	{
		match_vassert(THIS_FILE, 410, tag_group_get(group->group_tag) == group,
			csprintf(temporary, "there are two groups using the tag '%s'.", tag_to_string(group->group_tag, temporary)));
	}

	verify_group_field_definitions();
	build_group_parents();
	build_group_byte_swap_codes();

	tag_instances = data_new("tag instance", MAXIMUM_TAG_INSTANCES, sizeof(tag_instance_datum));
	if (tag_instances)
	{
		data_make_valid(tag_instances);
	}
	else
	{
		tag_groups_dispose();
		error(_error_immediate, "couldn't allocate tag group globals");
	}

	reset_missing_tags();
	errors_add_fatal_error_callback(tag_on_fatal_error);
}

void tag_groups_dispose(void)
{
	string_id_dispose();

	if (tag_instances)
	{
		long tag_index;

		for (tag_index = data_next_index(tag_instances, NONE); tag_index != NONE; tag_index = data_next_index(tag_instances, tag_index))
		{
			tag_unload(tag_index);
		}

		data_make_invalid(tag_instances);
		data_dispose(tag_instances);
		tag_instances = NULL;
	}

	destroy_group_byte_swap_codes();
	destroy_group_parents();
}

void tag_groups_initialize_for_new_map(void)
{
}

void tag_groups_dispose_from_old_map(void)
{
	c_data_iterator<tag_instance_datum> iterator;

	iterator.begin(tag_instances);
	while (iterator.next())
	{
		tag_unload(iterator.get_index());
	}
}

void tag_groups_temporary_register(long group_count, tag_group const **group_list)
{
	match_assert(THIS_FILE, 482, (group_count == 0) || (group_list != NULL));

	temporary_tag_groups = (tag_group **)group_list;
	temporary_tag_group_count = group_count;
	build_group_byte_swap_codes();
}

void *tag_get(unsigned long expected_group_tag, long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	if (!instance || instance->failed_to_load || instance->loading)
	{
		char instance_tag_string[8];
		tag_group *group = tag_group_get(instance ? instance->group_tag : expected_group_tag);

		match_vassert(THIS_FILE, 507, false,
			csprintf(temporary, "tag_get(0x%x) %s group '%s' is invalid (%s)",
				tag_index,
				instance ? instance->name : "NULL instance",
				group ? group->name : tag_to_string(instance ? instance->group_tag : expected_group_tag, instance_tag_string),
				!instance ? "" : instance->failed_to_load ? "failed to load" : "inaccessible while loading"));
	}
	else if (instance->group_tag != expected_group_tag && instance->parent_group_tags[0] != expected_group_tag &&
		instance->parent_group_tags[1] != expected_group_tag && expected_group_tag != NONE)
	{
		tag_group *expected_group = tag_group_get(expected_group_tag);
		tag_group *actual_group = tag_group_get(instance->group_tag);
		char group_tag_string[8];
		char instance_tag_string[8];

		match_vassert(THIS_FILE, 521, false,
			csprintf(temporary, "tag_get(0x%x) expected group '%s' but got group '%s'",
				tag_index,
				expected_group ? expected_group->name : tag_to_string(expected_group_tag, group_tag_string),
				actual_group ? actual_group->name : tag_to_string(instance->group_tag, instance_tag_string)));
	}

	return instance ? instance->root_block.address : NULL;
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

char *tag_get_name(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	return instance->name;
}

long tag_new(unsigned long group_tag, char const *name)
{
	tag_group *group = tag_group_get(group_tag);
	long tag_index;

	match_assert(THIS_FILE, 561, name);
	match_assert(THIS_FILE, 562, group);
	match_assert(THIS_FILE, 563, group->child_count==0);

	tag_index = find_tag_instance(group_tag, name);
	if (tag_index != NONE)
	{
		if (TAG_INSTANCE_GET(tag_index)->failed_to_load)
		{
			datum_delete(tag_instances, tag_index);
		}
		else
		{
			error(_error_silent, "there is already a tag named '%s.%s' loaded.", name, group->name);
			return NONE;
		}
	}

	tag_index = datum_new(tag_instances);
	if (tag_index != NONE)
	{
		tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

		tag_block_initialize(&instance->root_block, group->header_block_definition);
		if (tag_block_realloc(&instance->root_block, 1))
		{
			c_tag_group_loader tag_loader(group_tag, name, tag_index, FLAG(_tag_load_for_editing_bit));

			strncpy(instance->name, name, TAG_FILE_NAME_LENGTH);
			instance->name[TAG_FILE_NAME_LENGTH] = '\0';
			instance->group_tag = group_tag;
			instance->parent_group_tags[0] = group->parent_tag;
			instance->parent_group_tags[1] = group->parent_tag == NONE ? NONE : tag_group_get(group->parent_tag)->parent_tag;
			instance->read_only = tag_file_read_only(group_tag, name);
			instance->reloaded_tag_index = NONE;
			instance->name_hash = tag_name_hash(name);

			generate_default_tag_block_element(group->header_block_definition, instance->root_block.address);
			if (tag_loader.create_block_element(&instance->root_block, instance->root_block.address))
			{
				if (group_postprocess_tag(tag_index, true))
				{
					return tag_index;
				}

				error(_error_silent, "couldn't postprocess new tag file '%s.%s'.", name, group->name);
			}
			else
			{
				switch (tag_loader.read_status())
				{
					case _tag_read_success:
						match_vassert(THIS_FILE, 634, false, "create_block_element failed but returned _tag_read_success");
						break;
					case _tag_read_out_of_memory:
						error(_error_silent, "out of memory creating new tag '%s'.", name);
						break;
					case _tag_read_convert_failed:
						error(_error_silent, "unable to convert old to new tag '%s'.", name);
						break;
					default:
						error(_error_silent, "couldn't create new tag '%s'.", name);
						break;
				}
			}
		}
		else
		{
			error(_error_silent, "couldn't allocate memory for new tag file '%s.%s'.", name, group->name);
		}

		tag_block_free(tag_get_root_block(tag_index));
		datum_delete(tag_instances, tag_index);
		tag_index = NONE;
	}
	else
	{
		error(_error_silent, "there are no more free tag slots for new tag file '%s.%s'.", name, group->name);
	}

	return tag_index;
}

void tag_set_progress_callback(void (*callback)(char const *name))
{
	global_tag_load_progress_callback = callback;
}

static void dump_all_loaded_tags(void)
{
	FILE *file = fopen("tag failure.txt", "w");
	c_data_iterator<tag_instance_datum> iterator;

	iterator.begin(tag_instances);
	while (iterator.next())
	{
		fprintf(file, "%s", iterator.get_datum()->name);
	}

	fclose(file);
}

static void reset_missing_tags(void)
{
	csstrnzcpy(missing_tag_buffer, "", MISSING_TAG_BUFFER_SIZE + 1);
	missing_tag_ptr = missing_tag_buffer;
	missing_tag_offset = 0;
}

static void record_missing_tag(tag_group const *group, char const *name)
{
	match_assert(THIS_FILE, 758, group);
	match_assert(THIS_FILE, 759, name);

	if (missing_tag_offset < MISSING_TAG_BUFFER_SIZE)
	{
		long length = _snprintf(missing_tag_ptr, MISSING_TAG_BUFFER_SIZE - missing_tag_offset, "\t%s.%s\n", name, group->name);

		missing_tag_offset += length;
		missing_tag_ptr += length;
		match_assert(THIS_FILE, 768, missing_tag_offset<=MISSING_TAG_BUFFER_SIZE);
	}
}

static void report_missing_tags(void)
{
	if (missing_tag_offset > 0)
	{
		char *line = missing_tag_buffer;

		error(_error_silent, "");
		error(_error_silent, "the following tags were missing:");

		while (line)
		{
			char *line_end = strchr(line, '\n');

			if (line_end)
			{
				*line_end = '\0';
			}

			error(_error_silent, "%s", line);

			if (line_end)
			{
				*line_end = '\n';
				line = line_end + 1;
			}
			else
			{
				line = NULL;
			}
		}

		reset_missing_tags();
	}
}

static void remove_invalid_tags(void)
{
	c_data_iterator<tag_instance_datum> iterator;

	iterator.begin(tag_instances);
	while (iterator.next())
	{
		if (!iterator.get_datum()->orphan && iterator.get_datum()->failed_to_load)
		{
			error(_error_silent, "TAG_LOAD: removing invalid tag %s", iterator.get_datum()->name);
			tag_unload(iterator.get_index());
		}
	}
}

static long tag_load_internal(unsigned long parent_group_tag, char const *parent_name, unsigned long group_tag, char const *name, unsigned long flags)
{
	tag_group *group = tag_group_get(group_tag);
	long tag_index = NONE;

	match_assert(THIS_FILE, 864, name);

	if (group)
	{
		tag_index = TEST_FLAG(flags, _tag_load_orphan_bit) ? NONE : find_tag_instance(group_tag, name);

		if (tag_index == NONE)
		{
			unsigned long checksum;
			long result;
			bool read_only;

			g_tag_load_group_name = group->name;

			if (global_tag_load_progress_callback)
			{
				global_tag_load_progress_callback(name);
			}

			if (TEST_FLAG(flags, _tag_load_for_editing_bit))
			{
				flags |= FLAG(_tag_load_without_default_bit);
			}

			if (tag_file_open(group_tag, name, &read_only, &checksum, true, &result))
			{
				tag_index = datum_new(tag_instances);
				if (tag_index == NONE)
				{
					dump_all_loaded_tags();
					match_vwarn(THIS_FILE, 908, false, "there are no free tag instance slots");
				}

				if (tag_index != NONE)
				{
					tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);
					bool success = false;
					c_tag_group_loader loader(group_tag, name, tag_index, flags);

					strncpy(instance->name, name, TAG_FILE_NAME_LENGTH);
					instance->name[TAG_FILE_NAME_LENGTH] = '\0';
					instance->group_tag = group_tag;
					instance->parent_group_tags[0] = group->parent_tag;
					instance->parent_group_tags[1] = group->parent_tag == NONE ? NONE : tag_group_get(group->parent_tag)->parent_tag;
					instance->for_editing = TEST_FLAG(flags, _tag_load_for_editing_bit);
					instance->orphan = TEST_FLAG(flags, _tag_load_orphan_bit);
					instance->postprocessed = !TEST_FLAG(flags, _tag_load_without_postprocess_bit);
					instance->reloaded_tag_index = NONE;
					instance->read_only = read_only;
					instance->checksum = checksum;
					instance->root_block.address = NULL;
					instance->root_block.definition = group->header_block_definition;
					instance->root_block.count = 1;
					instance->name_hash = tag_name_hash(name);
					instance->loading = true;

					g_tag_load_tag_name = instance->name;

					if (loader.load(&instance->root_block))
					{
						instance->loading = false;

						if (resolve_recursive_tag_references(group_tag, name, group->header_block_definition, &instance->root_block, flags))
						{
							if (TEST_FLAG(flags, _tag_load_for_editing_bit) && !verify_recursive_tag_block(group->header_block_definition, &instance->root_block, false))
							{
								error(_error_silent, "TAG_LOAD: WARNING fixed some invalid fields: '%s.%s'.", instance->name, group->name);
							}

							g_tag_load_group_name = group->name;
							g_tag_load_tag_name = instance->name;

							if (TEST_FLAG(flags, _tag_load_without_postprocess_bit) || group_postprocess_tag(tag_index, TEST_FLAG(flags, _tag_load_for_editing_bit)))
							{
								success = true;
							}
							else
							{
								error(_error_silent, "TAG_LOAD: failed to postprocess: '%s.%s'", instance->name, group->name);
							}
						}
						else
						{
							error(_error_silent, "TAG_LOAD: corrupt tag references: '%s.%s'", instance->name, group->name);
						}
					}
					else
					{
						switch (loader.read_status())
						{
							case _tag_read_success:
								match_vassert(THIS_FILE, 979, false, "read_recursive_tag_block_children failed but returned _tag_read_success");
								break;
							case _tag_read_file_error:
								error(_error_silent, "TAG_LOAD: unexpected end of file: '%s.%s'.", instance->name, group->name);
								break;
							case _tag_read_corrupt:
								error(_error_silent, "TAG_LOAD: invalid format or corrupt file: '%s.%s'.", instance->name, group->name);
								break;
							case _tag_read_out_of_memory:
								error(_error_silent, "TAG_LOAD: out of memory loading: '%s.%s'.", instance->name, group->name);
								break;
							case _tag_read_postprocess_failed:
								error(_error_silent, "TAG_LOAD: postprocess failed loading: '%s.%s'.", instance->name, group->name);
								break;
							case _tag_read_convert_failed:
								error(_error_silent, "TAG_LOAD: convert old to new field set failed: '%s.%s'.", instance->name, group->name);
								break;
							default:
								match_unreachable(THIS_FILE, 1003);
								break;
						}
					}

					if (!success)
					{
						instance->failed_to_load = true;
						tag_index = NONE;
					}
				}
			}
			else
			{
				char error_string[256] = "";

				switch (result)
				{
					case 1:
					case 3:
						if (!TEST_FLAG(flags, _tag_load_fail_silently_bit))
						{
							if (parent_name)
							{
								tag_group *parent_group = tag_group_get(parent_group_tag);

								_snprintf(error_string, sizeof(error_string), "TAG_LOAD: couldn't find file: '%s.%s' (child of '%s.%s').",
									name, group->name, parent_name, parent_group ? parent_group->name : "unknown");
							}
							else
							{
								_snprintf(error_string, sizeof(error_string), "TAG_LOAD: couldn't find file: '%s.%s'.", name, group->name);
							}
						}
						record_missing_tag(group, name);
						break;
					case 4:
						_snprintf(error_string, sizeof(error_string), "TAG_LOAD: tag was the wrong version: '%s.%s'.", name, group->name);
						break;
					case 5:
						_snprintf(error_string, sizeof(error_string), "TAG_LOAD: invalid header or corrupt file: '%s.%s'.", name, group->name);
						break;
					default:
						match_unreachable(THIS_FILE, 1051);
						break;
				}

				if (error_string[0])
				{
					error(_error_silent, error_string);
				}
			}

			if (tag_index == NONE && !TEST_FLAG(flags, _tag_load_without_default_bit) && group->header_block_definition->handle_missing_tag)
			{
				group->header_block_definition->handle_missing_tag(parent_group_tag, parent_name, flags, group_tag, name, &tag_index);
			}

			g_tag_load_tag_name = NULL;
			g_tag_load_group_name = NULL;
		}

		tag_files_flush();
	}
	else
	{
		char group_string[5];

		error(_error_silent, "the group tag '%s' does not exist (can't load '%s').", tag_to_string(group_tag, group_string), name);
	}

	return tag_index;
}

long tag_load(unsigned long group_tag, char const *name, unsigned long flags)
{
	long tag_index = tag_load_internal(NONE, NULL, group_tag, name, flags);

	remove_invalid_tags();

	return tag_index;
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

	match_assert(THIS_FILE, 1112, !instance->failed_to_load);
	match_assert(THIS_FILE, 1113, group);

	instance->read_only = tag_file_read_only(instance->group_tag, instance->name);
	if (!instance->read_only)
	{
		if (tag_file_new(group->group_tag, instance->name))
		{
			long file_offset = 0;

			if (write_recursive_tag_block(&instance->root_block, &file_offset))
			{
				if (!tag_file_current_checksum(&instance->checksum))
				{
					error(_error_silent, "failed to retrieve new checksum for '%s.%s'", tag_get_name(tag_index), group->name);
				}

				success = true;
			}
			else
			{
				error(_error_silent, "failed to save '%s.%s'", tag_get_name(tag_index), group->name);
			}
		}
		else
		{
			error(_error_silent, "failed to create new tag '%s.%s'", tag_get_name(tag_index), group->name);
		}
	}
	else
	{
		error(_error_silent, "cannot save the read-only tag '%s.%s'", tag_get_name(tag_index), group->name);
	}

	tag_files_flush();

	return success;
}

bool tag_rename(long tag_index, char const *new_name)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);
	bool success = false;

	if (find_tag_instance(instance->group_tag, new_name) == NONE)
	{
		match_assert(THIS_FILE, 1241, new_name);

		strncpy(instance->name, new_name, TAG_FILE_NAME_LENGTH);
		instance->name[TAG_FILE_NAME_LENGTH] = '\0';
		instance->name_hash = tag_name_hash(new_name);
		instance->read_only = false;
		success = true;
	}
	else
	{
		error(_error_silent, "can't rename '%s' to '%s' because a tag with that name is already open.", instance->name, new_name);
	}

	return success;
}

void tag_unload(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	if (!instance->root_block_is_shared)
	{
		tag_block_delete_all_elements(&instance->root_block);
	}

	datum_delete(tag_instances, tag_index);
}

/* The tag keeps its index: it takes over the root block of a second instance, which is loaded from the file. */
long tag_reload(unsigned long group_tag, char const *name, bool *is_part_of_scenario)
{
	tag_group *group = tag_group_get(group_tag);
	long result = NONE;
	long tag_index = find_tag_instance(group_tag, name);
	bool part_of_scenario = false;

	if (tag_index != NONE)
	{
		tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

		if (TEST_FLAG(group->flags, _tag_group_can_be_reloaded_bit) || (!game_in_editor() && instance->for_editing))
		{
			long new_tag_index;

			instance->orphan = true;
			if (instance->reloaded_tag_index != NONE)
			{
				tag_unload(instance->reloaded_tag_index);
			}
			instance->reloaded_tag_index = NONE;

			new_tag_index = tag_load(group_tag, name, instance->for_editing ? FLAG(_tag_load_for_editing_bit) : 0);
			if (new_tag_index != NONE)
			{
				tag_instance_datum *new_instance = TAG_INSTANCE_GET(new_tag_index);

				tag_block_delete_element(&instance->root_block, 0);
				csmemcpy(&instance->root_block, &new_instance->root_block, sizeof(tag_block));
				new_instance->root_block_is_shared = true;
				instance->orphan = false;
				instance->reloaded_tag_index = new_tag_index;
				instance->checksum = new_instance->checksum;
				result = tag_index;
			}

			instance->orphan = false;
		}

		part_of_scenario = TEST_FLAG(group->flags, _tag_group_is_part_of_scenario_bit);
	}
	else
	{
		result = tag_load(group_tag, name, 0);
	}

	if (is_part_of_scenario)
	{
		*is_part_of_scenario = part_of_scenario;
	}

	return result;
}

bool tag_reprocess(unsigned long group_tag, char const *name)
{
	bool success;
	long tag_index = tag_load(group_tag, name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

	if (tag_index == NONE)
	{
		error(_error_silent, "### BAD TAG: %s.%s", name, tag_group_get(group_tag)->name);
		success = true;
	}
	else
	{
		tag_verify(tag_index);
		success = tag_save(tag_index);
		tag_unload(tag_index);
	}

	return success;
}

long tag_copy(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);
	long new_tag_index = datum_new(tag_instances);

	if (new_tag_index != NONE)
	{
		tag_instance_datum *new_instance = TAG_INSTANCE_GET(new_tag_index);

		csmemcpy((byte *)new_instance + sizeof(s_datum_header), (byte *)instance + sizeof(s_datum_header), sizeof(tag_instance_datum) - sizeof(s_datum_header));
		new_instance->root_block.address = NULL;
		new_instance->root_block.count = 0;
		duplicate_recursive_tag_block_elements(&instance->root_block, &new_instance->root_block);
		tag_orphan(new_tag_index);
	}

	return new_tag_index;
}

void tag_orphan(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	instance->orphan = true;
	instance->name[0] = '\0';
}

long tag_loaded(unsigned long group_tag, char const *name)
{
	long tag_index = NONE;
	unsigned long name_length = strlen(name);
	c_data_iterator<tag_instance_datum> iterator;

	iterator.begin(tag_instances);
	while (iterator.next())
	{
		tag_instance_datum *instance = iterator.get_datum();

		if (!instance->orphan && !instance->failed_to_load && instance->group_tag == group_tag)
		{
			unsigned long instance_name_length = strlen(instance->name);

			if (name_length <= instance_name_length && strcmp(&instance->name[instance_name_length - name_length], name) == 0)
			{
				tag_index = iterator.get_index();
				break;
			}
		}
	}

	return tag_index;
}

long tag_loaded_exact(unsigned long group_tag, char const *name)
{
	return find_tag_instance(group_tag, name);
}

unsigned long tag_name_hash(char const *name)
{
	return adler32(0, (byte const *)name, strlen(name));
}

bool tag_data_load(void *block_element, tag_data *data, bool fail_silently, void *address)
{
	bool success = false;

	match_assert(THIS_FILE, 1319, block_element);
	match_assert(THIS_FILE, 1320, data && data->definition);

	if (data->size > 0)
	{
		match_assert(THIS_FILE, 1324, address);

		if (tag_file_read(data->stream_position, data->size, fail_silently, address))
		{
			tag_data_definition *definition = data->definition;

			match_assert(THIS_FILE, 1330, data->address==NULL || data->address==address);
			data->address = address;

			if (tag_file_needs_byteswapping() && definition->byte_swap_data)
			{
				definition->byte_swap_data(block_element, data->address, data->size);
			}

			if (definition->copy_data)
			{
				definition->copy_data(block_element, data->address, data->address, data->size, 0);
			}

			success = true;
		}
	}
	else
	{
		success = true;
	}

	match_assert(THIS_FILE, 1353, (data->size>0)==(data->address!=NULL) || !success);

	return success;
}

void tag_data_unload(void *block_element, tag_data *data, bool free_data)
{
	match_assert(THIS_FILE, 1363, data && data->definition);
	match_assert(THIS_FILE, 1364, (data->size>0)==(data->address!=NULL));

	if (free_data)
	{
		tag_data_free(data);
	}

	data->address = NULL;
}

bool tag_data_resize(tag_data *data, long size)
{
	bool success = false;

	match_assert(THIS_FILE, 1380, data && data->definition);
	match_assert(THIS_FILE, 1381, (data->size>0)==(data->address!=NULL));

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

	match_assert(THIS_FILE, 1400, data);
	match_assert(THIS_FILE, 1401, data->definition);

	if (data->definition->alignment_bits)
	{
		address = debug_realloc(data->address, size, data->definition->alignment_bits, THIS_FILE, 1407, "tag", g_tag_load_group_name, data->definition->name);
	}
	else
	{
		address = debug_realloc(data->address, size, 0, THIS_FILE, 1411, "tag", g_tag_load_group_name, data->definition->name);
	}

	if ((size != 0) == (address != NULL))
	{
		data->size = size;
		data->address = address;
		success = true;
	}

	return success;
}

void tag_data_free(tag_data *data)
{
	bool success = tag_data_realloc(data, 0);

	match_assert(THIS_FILE, 1431, success);
}

void reassign_tag_data_and_memory(tag_data *dest, tag_data *src)
{
	match_assert(THIS_FILE, 1438, dest);
	match_assert(THIS_FILE, 1439, src);
	match_assert(THIS_FILE, 1440, dest != src);

	if (dest->address)
	{
		match_free(THIS_FILE, 1443, dest->address);
	}

	csmemcpy(dest, src, sizeof(tag_data));
	src->address = NULL;
}

void tag_block_initialize(tag_block *block, tag_block_definition const *definition)
{
	match_assert(THIS_FILE, 1454, block);
	match_assert(THIS_FILE, 1455, definition);

	csmemset(block, 0, sizeof(tag_block));
	block->definition = definition;
}

void tag_block_delete_all_elements(tag_block *block)
{
	match_assert(THIS_FILE, 1473, block);

	if (block->count > 0)
	{
		tag_block_delete_element_range(block, 0, block->count);
	}
}

void tag_block_delete_element_range(tag_block *block, long first_index, long count)
{
	long element_index;

	match_assert(THIS_FILE, 1488, block && block->definition);
	match_assert(THIS_FILE, 1489, block->count>=0);
	match_assert(THIS_FILE, 1490, first_index>=0 && first_index<block->count);
	match_assert(THIS_FILE, 1491, count>=0 && first_index+count<=block->count);
	match_vassert(THIS_FILE, 1494, block->definition->current_field_set->field_ptr,
		csprintf(temporary, "'%s' block has NULL fields", block->definition->name));

	if (block->definition->delete_block)
	{
		for (element_index = first_index; element_index < first_index + count; element_index++)
		{
			block->definition->delete_block(block, element_index);
		}
	}

	for (element_index = first_index; element_index < first_index + count; element_index++)
	{
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr,
			tag_block_get_element_with_size(block, element_index, block->definition->current_field_set->element_size));
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_data);
		tag_field_scan_state_add_field_type(&state, _field_tag_reference);

		while (tag_field_scan(&state))
		{
			switch (state.field->type)
			{
				case _field_block:
					tag_block_delete_all_elements((tag_block *)state.address);
					break;
				case _field_data:
					tag_data_free((tag_data *)state.address);
					break;
				case _field_tag_reference:
				{
					tag_reference *reference = (tag_reference *)state.address;

					if (reference->name)
					{
						match_free(THIS_FILE, 1546, reference->name);
					}
					break;
				}
				default:
					match_halt(THIS_FILE, 1552);
					break;
			}
		}
	}

	if (first_index + count < block->count)
	{
		void *source = tag_block_get_element_with_size(block, first_index + count, block->definition->current_field_set->element_size);
		void *destination = tag_block_get_element_with_size(block, first_index, block->definition->current_field_set->element_size);

		csmemmove(destination, source, (block->count - first_index - count) * block->definition->current_field_set->element_size);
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

	match_assert(THIS_FILE, 1577, block && block->definition);
	match_assert(THIS_FILE, 1578, block->count>=0);
	match_assert(THIS_FILE, 1579, element_count>=0);

	if (block->count > element_count)
	{
		tag_block_delete_element_range(block, element_count, block->count - element_count);
	}
	else
	{
		while (block->count < element_count)
		{
			if (tag_block_add_element(block) == NONE)
			{
				success = false;
				break;
			}
		}
	}

	return success;
}

bool tag_block_swap_elements(tag_block *block, long index0, long index1)
{
	void *temporary_element = match_malloc(THIS_FILE, 1621, block->definition->current_field_set->element_size);
	bool success = false;

	match_assert(THIS_FILE, 1624, block && block->definition);

	if (temporary_element)
	{
		void *element0 = tag_block_get_element(block, index0);
		void *element1 = tag_block_get_element(block, index1);

		csmemcpy(temporary_element, element0, block->definition->current_field_set->element_size);
		csmemcpy(element0, element1, block->definition->current_field_set->element_size);
		csmemcpy(element1, temporary_element, block->definition->current_field_set->element_size);
		match_free(THIS_FILE, 1635, temporary_element);
		success = true;
	}

	return success;
}

long tag_block_insert_element(tag_block *block, long index)
{
	void *temporary_element = match_malloc(THIS_FILE, 1647, block->definition->current_field_set->element_size);
	long new_index = NONE;

	match_assert(THIS_FILE, 1650, block && block->definition);

	if (temporary_element)
	{
		match_assert(THIS_FILE, 1654, index>=0 && index<=block->count);

		new_index = tag_block_add_element(block);
		if (new_index != NONE)
		{
			csmemcpy(temporary_element, tag_block_get_element(block, new_index), block->definition->current_field_set->element_size);
			csmemmove(
				(byte *)block->address + (index + 1) * block->definition->current_field_set->element_size,
				(byte *)block->address + index * block->definition->current_field_set->element_size,
				(block->count - index - 1) * block->definition->current_field_set->element_size);
			csmemcpy(tag_block_get_element(block, index), temporary_element, block->definition->current_field_set->element_size);
			new_index = index;
		}

		match_free(THIS_FILE, 1668, temporary_element);
	}

	return new_index;
}

long tag_block_add_element(tag_block *block)
{
	tag_block_definition const *definition = block->definition;
	long element_index = NONE;

	match_assert(THIS_FILE, 1680, block && block->definition);

	if (block->count >= definition->maximum_element_count || !tag_block_realloc(block, block->count + 1))
	{
		goto exit;
	}

	{
		c_tag_group_loader loader(NONE, NULL, NONE, FLAG(_tag_load_for_editing_bit));
		element_index = block->count - 1;

		generate_default_tag_block_element(block->definition, tag_block_get_element(block, element_index));
		if (!loader.create_block_element(block, tag_block_get_element(block, element_index)))
		{
			block->count--;
			element_index = NONE;
		}
	}

exit:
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

	match_assert(THIS_FILE, 1713, master_block->definition->current_field_set->field_ptr[0].type==_field_string);
	match_assert(THIS_FILE, 1714, slave_block->definition->current_field_set->field_ptr[0].type==_field_string);

	for (element_index = 0; element_index < master_block->count; element_index++)
	{
		char const *name = (char const *)tag_block_get_element_with_size(master_block, element_index, master_block->definition->current_field_set->element_size);
		long first_index = element_index;
		long last_index = element_index;
		bool add_element = false;
		bool found = false;
		long slave_index;
		long delete_index;

		if (element_index < slave_block->count)
		{
			for (slave_index = element_index; slave_index < slave_block->count; slave_index++)
			{
				char const *slave_name = (char const *)tag_block_get_element_with_size(slave_block, element_index, slave_block->definition->current_field_set->element_size);

				if (strcmp(slave_name, name) == 0)
				{
					last_index = slave_index;
					found = true;
					break;
				}
			}

			if (!found)
			{
				add_element = true;
			}
		}
		else
		{
			add_element = true;
		}

		if (element_index == master_block->count - 1)
		{
			if (found)
			{
				first_index = element_index + 1;
			}
			last_index = slave_block->count;
		}

		for (delete_index = first_index; delete_index != last_index; delete_index++)
		{
			tag_block_delete_element(slave_block, first_index);
		}

		if (add_element)
		{
			char *slave_name;

			tag_block_insert_element(slave_block, element_index);
			slave_name = (char *)tag_block_get_element_with_size(slave_block, element_index, slave_block->definition->current_field_set->element_size);
			strcpy(slave_name, name);
		}
	}
}

bool tag_block_realloc(tag_block *block, long element_count)
{
	bool success = false;
	void *address;

	match_assert(THIS_FILE, 1821, block);
	match_assert(THIS_FILE, 1822, block->definition);
	match_assert(THIS_FILE, 1823, block->definition->current_field_set);

	if (block->definition->current_field_set->alignment_bits)
	{
		address = debug_realloc(block->address, element_count * block->definition->current_field_set->element_size,
			block->definition->current_field_set->alignment_bits, THIS_FILE, 1832, "tag", g_tag_load_group_name, block->definition->name);
	}
	else
	{
		address = debug_realloc(block->address, element_count * block->definition->current_field_set->element_size,
			0, THIS_FILE, 1836, "tag", g_tag_load_group_name, block->definition->name);
	}

	if ((element_count != 0) == (address != NULL))
	{
		block->count = element_count;
		block->address = address;
		success = true;
	}

	return success;
}

void tag_block_free(tag_block *block)
{
	bool success = tag_block_realloc(block, 0);

	match_assert(THIS_FILE, 1856, success);
}

char *format_tag_block_element(long tag_index, tag_block *block, long element_index, char *buffer)
{
	match_assert(THIS_FILE, 1790, block && buffer);

	buffer[0] = '\0';

	if (element_index >= 0 && element_index < block->count)
	{
		tag_block_definition const *definition = block->definition;

		if (definition && definition->format_block)
		{
			definition->format_block(tag_index, block, element_index, buffer);
		}

		if (!buffer[0])
		{
			sprintf(buffer, "%d. %s", element_index, definition->name);
		}
	}
	else
	{
		sprintf(buffer, "<bad element #%d>", element_index);
	}

	return buffer;
}

void create_tag_reference(tag_reference *reference)
{
	match_assert(THIS_FILE, 1864, reference->name==NULL);

	reference->name = (char *)match_malloc(THIS_FILE, 1866, 1);
	reference->name[0] = '\0';
	reference->name_length = 0;
	reference->group_tag = NONE;
	reference->index = NONE;
}

void destroy_tag_reference(tag_reference *reference)
{
	if (reference->name)
	{
		match_free(THIS_FILE, 1880, reference->name);
		reference->name = NULL;
	}
}

void reassign_tag_reference_and_memory(tag_reference *dest, tag_reference *src)
{
	match_assert(THIS_FILE, 1889, dest);
	match_assert(THIS_FILE, 1890, src);
	match_assert(THIS_FILE, 1891, dest != src);

	if (dest->name)
	{
		match_free(THIS_FILE, 1894, dest->name);
	}

	csmemcpy(dest, src, sizeof(tag_reference));
	src->name = NULL;
}

bool reference_is_valid(tag_reference const *reference)
{
	return reference && tag_file_exists(reference->group_tag, reference->name);
}

bool resolve_tag_reference(tag_reference *reference)
{
	return resolve_tag_reference_internal(NONE, NULL, reference, 0);
}

bool tag_references_match(tag_reference const *lhs, tag_reference const *rhs)
{
	match_assert(THIS_FILE, 1917, lhs);
	match_assert(THIS_FILE, 1918, rhs);

	return lhs->group_tag == rhs->group_tag && csstricmp(lhs->name, rhs->name) == 0;
}

static bool resolve_tag_reference_internal(unsigned long parent_group_tag, char const *parent_name, tag_reference *reference, unsigned long flags)
{
	bool success = false;
	long tag_index = NONE;

	match_assert(THIS_FILE, 1934, reference);

	if (reference->group_tag == NONE || !strlen(reference->name) || (tag_index = tag_load(reference->group_tag, reference->name, flags)) != NONE)
	{
		success = true;
	}

	reference->index = tag_index;

	return success;
}

void tag_field_scan_state_new(tag_field_scan_state *state, tag_field const *fields, void const *address)
{
	match_assert(THIS_FILE, 1952, fields);

	state->fields = fields;
	state->base_address = address;
	state->flags = 0;
	state->field_index = 0;
	state->stack_index = 0;
	state->offset = 0;
	state->done = false;
	csmemset(state->type_masks, 0, sizeof(state->type_masks));
}

void tag_field_scan_state_add_field_type(tag_field_scan_state *state, short field_type)
{
	BIT_VECTOR_SET_FLAG(state->type_masks, field_type, true);
}

void tag_field_scan_state_add_all_field_types(tag_field_scan_state *state)
{
	csmemset(state->type_masks, NONE, sizeof(state->type_masks));
}

bool tag_field_scan(tag_field_scan_state *state)
{
	match_assert(THIS_FILE, 1983, !state->done);

	do
	{
		tag_field const *field = &state->fields[state->field_index++];

		switch (field->type)
		{
			case _field_array_start:
				match_vassert(THIS_FILE, 1994, state->stack_index<TAG_FIELD_SCAN_STACK_SIZE, "increase TAG_FIELD_SCAN_STACK_SIZE in tag_field_scan.h");
				state->stack[state->stack_index].fields = NULL;
				state->stack[state->stack_index].field_index = state->field_index;
				state->stack[state->stack_index].count = (short)field->definition;
				match_assert(THIS_FILE, 1998, state->stack[state->stack_index].count>0);
				state->stack_index++;
				break;
			case _field_array_end:
				match_assert(THIS_FILE, 2003, state->stack_index>0);
				state->stack[state->stack_index - 1].count--;
				if (state->stack[state->stack_index - 1].count <= 0)
				{
					state->stack_index--;
				}
				else
				{
					state->field_index = state->stack[state->stack_index - 1].field_index;
				}
				break;
			case _field_struct:
				if (!TEST_FLAG(state->flags, _tag_field_scan_structs_bit))
				{
					while (field->type == _field_struct)
					{
						match_vassert(THIS_FILE, 2021, state->stack_index<TAG_FIELD_SCAN_STACK_SIZE, "increase TAG_FIELD_SCAN_STACK_SIZE in tag_field_scan.h");
						state->stack[state->stack_index].fields = state->fields;
						state->stack[state->stack_index].field_index = state->field_index;
						state->stack[state->stack_index].count = 1;
						state->stack_index++;

						state->fields = ((tag_struct_definition const *)field->definition)->struct_block_definition->current_field_set->field_ptr;
						state->field_index = 1;
						field = state->fields;
					}
				}
				break;
			case _field_terminator:
				if (state->stack_index > 0)
				{
					match_assert(THIS_FILE, 2039, state->stack[state->stack_index-1].fields!=NULL);
					match_assert(THIS_FILE, 2040, state->stack[state->stack_index-1].fields!=state->fields);
					state->fields = state->stack[state->stack_index - 1].fields;
					state->field_index = state->stack[state->stack_index - 1].field_index;
					state->stack_index--;
					continue;
				}
				break;
		}

		state->field = field;
		state->address = state->base_address ? (byte *)state->base_address + state->offset : NULL;
		state->size = tag_field_size(field);
		state->offset += state->size;

		if (field->type == _field_terminator)
		{
			state->done = true;
			return false;
		}

		if (BIT_VECTOR_TEST_FLAG(state->type_masks, field->type))
		{
			return true;
		}
	} while (true);
}

tag_block *tag_block_index_resolve(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address)
{
	tag_block *block;

	if ((field->type == _field_short_block_index_custom_search || field->type == _field_long_block_index_custom_search) && field->definition)
	{
		match_assert(THIS_FILE, 2088, parent_element_address<=block_index_reference);
		block = ((s_block_index_custom_search_definition const *)field->definition)->search(tag_index, field, block_index_reference, parent_element_address);
	}
	else
	{
		block = tag_block_index_resolve_recursive(tag_get_root_block(tag_index), field, block_index_reference);
	}

	return block;
}

tag_block *tag_block_index_resolve_with_reference(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element_address, tag_block *parent_block)
{
	tag_block *block;

	if ((field->type == _field_short_block_index_custom_search || field->type == _field_long_block_index_custom_search) && field->definition)
	{
		block = ((s_block_index_custom_search_definition const *)field->definition)->search(tag_index, field, block_index_reference, parent_element_address);
	}
	else
	{
		long depth = 0;
		long best_depth = NONE;
		bool found_reference = false;

		block = tag_block_index_resolve_recursive_with_reference(tag_get_root_block(tag_index), field, (void *)block_index_reference, parent_block, 0, &depth, &best_depth, &found_reference);
	}

	return block;
}

void tag_block_indexes_adjust(long tag_index, tag_block *block, long *new_indexes, long count)
{
	tag_block_indexes_adjust_recursive(tag_get_root_block(tag_index), tag_index, block, new_indexes, count);
}

long tag_block_size(tag_block const *block)
{
	long size = block->count * block->definition->current_field_set->element_size;
	long element_index;

	match_assert(THIS_FILE, 2183, block && block->definition);

	for (element_index = 0; element_index < block->count; element_index++)
	{
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr,
			tag_block_get_element_with_size(block, element_index, block->definition->current_field_set->element_size));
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
				{
					tag_data const *data = (tag_data const *)state.address;

					if (data->address)
					{
						size += data->size;
					}
					break;
				}
			}
		}
	}

	return size;
}

long tag_size(long tag_index)
{
	return tag_block_size(tag_get_root_block(tag_index));
}

unsigned long tag_checksum(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	return instance->checksum;
}

bool tag_postprocess(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	if (!instance->postprocessed)
	{
		instance->postprocessed = group_postprocess_tag(tag_index, false);
	}

	return instance->postprocessed;
}

bool tag_read_only(long tag_index)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	return instance->read_only;
}

void tag_get_path(long tag_index, char *path)
{
	tag_instance_datum *instance = TAG_INSTANCE_GET(tag_index);

	tag_file_get_path(instance->group_tag, instance->name, path);
}

unsigned long tag_group_get_base_class(unsigned long group_tag)
{
	tag_group *group;

	while ((group = tag_group_get(group_tag)) != NULL && group->parent_tag != NONE)
	{
		group_tag = group->parent_tag;
	}

	return group_tag;
}

unsigned long tag_groups_checksum(void)
{
	unsigned long result;
	c_data_iterator<tag_instance_datum> instance_iterator;

	crc_new(&result);

	instance_iterator.begin(tag_instances);
	while (instance_iterator.next())
	{
		tag_instance_datum *instance = instance_iterator.get_datum();

		if (!instance->orphan)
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

		if (iterator->key_group_tag == NONE || iterator->key_group_tag == instance->group_tag ||
			iterator->key_group_tag == instance->parent_group_tags[0] || iterator->key_group_tag == instance->parent_group_tags[1])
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

	sprintf(file_name, "%s%s_tag_dump.txt", "", scenario_get_name());
	dump = fopen(file_name, "w");
	if (dump)
	{
		tag_group *group;

		for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
		{
			long group_size = 0;
			bool found_tag = false;
			c_data_iterator<tag_instance_datum> instance_iterator;

			instance_iterator.begin(tag_instances);
			while (instance_iterator.next())
			{
				tag_instance_datum *instance = instance_iterator.get_datum();

				if (!instance->orphan && instance->group_tag == group->group_tag)
				{
					long size = tag_block_size(tag_get_root_block(instance_iterator.get_index()));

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
	long element_index;

	for (element_index = 0; element_index < block->count; element_index++)
	{
		tag_field_scan_state state;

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
					if (!TEST_FLAG(((tag_reference_definition const *)state.field->definition)->flags, _tag_reference_non_resolving_bit))
					{
						resolve_tag_reference_internal(parent_group_tag, parent_name, (tag_reference *)state.address, flags);
					}
					break;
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
		error(_error_silent, "TAG_LOAD: fatal error while loading '%s.%s'", g_tag_load_tag_name, g_tag_load_group_name);
	}
}

static long find_tag_instance(unsigned long group_tag, char const *name)
{
	long tag_index = NONE;
	unsigned long name_hash = tag_name_hash(name);
	c_data_iterator<tag_instance_datum> iterator;

	iterator.begin(tag_instances);
	while (iterator.next())
	{
		tag_instance_datum *instance = iterator.get_datum();

		if (!instance->orphan && !instance->root_block_is_shared && instance->group_tag == group_tag &&
			instance->name_hash == name_hash && strcmp(instance->name, name) == 0)
		{
			tag_index = iterator.get_index();
			break;
		}
	}

	return tag_index;
}

static bool group_postprocess_tag(long tag_index, bool for_editing)
{
	tag_group *group = tag_group_get(TAG_INSTANCE_GET(tag_index)->group_tag);
	bool success = true;

	while (group && success)
	{
		/* the loader has postprocessed the header block of the tag's own group */
		if (group->child_count > 0)
		{
			tag_block_definition *definition = group->header_block_definition;

			if (definition->postprocess_block)
			{
				success = success && definition->postprocess_block(tag_index, tag_get(NONE, tag_index), for_editing);
			}
		}

		if (group->postprocess_tag)
		{
			success = success && group->postprocess_tag(tag_index, for_editing);
		}

		group = tag_group_get(group->parent_tag);
	}

	return success;
}

static tag_block *tag_block_index_resolve_recursive(tag_block *block, tag_field const *field, void const *block_index_reference)
{
	tag_block *result = NULL;
	long element_index;

	for (element_index = 0; element_index < block->count; element_index++)
	{
		bool found_reference = false;
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr,
			(byte *)block->address + element_index * block->definition->current_field_set->element_size);
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_short_block_index);
		tag_field_scan_state_add_field_type(&state, _field_long_block_index);

		while (tag_field_scan(&state) && !result)
		{
			switch (state.field->type)
			{
				case _field_block:
					if (state.field->definition == field->definition)
					{
						result = (tag_block *)state.address;
					}
					else
					{
						result = tag_block_index_resolve_recursive((tag_block *)state.address, field, block_index_reference);
					}
					break;
				case _field_short_block_index:
				case _field_long_block_index:
					if (state.address == block_index_reference)
					{
						found_reference = true;
					}
					break;
			}
		}

		if (found_reference && result)
		{
			break;
		}
	}

	return result;
}

static tag_block *tag_block_index_resolve_recursive_with_reference(tag_block *block, tag_field const *field, void const *block_index_reference, tag_block *parent_block, long depth, long *reference_depth, long *best_depth, bool *found_reference)
{
	tag_block *result = NULL;

	if (block->address)
	{
		long element_index = block->count;

		if (!*found_reference)
		{
			for (element_index = 0; element_index < block->count; element_index++)
			{
				tag_field_scan_state state;

				tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr,
					(byte *)block->address + element_index * block->definition->current_field_set->element_size);
				tag_field_scan_state_add_field_type(&state, _field_block);
				tag_field_scan_state_add_field_type(&state, _field_short_block_index);
				tag_field_scan_state_add_field_type(&state, _field_long_block_index);

				while (!*found_reference && tag_field_scan(&state))
				{
					switch (state.field->type)
					{
						case _field_block:
						{
							tag_block *child_block = (tag_block *)state.address;

							if (parent_block && parent_block == child_block)
							{
								(*reference_depth)++;
								*found_reference = true;
							}
							else
							{
								(*reference_depth)++;
								result = tag_block_index_resolve_recursive_with_reference(child_block, field, block_index_reference, parent_block, depth + 1, reference_depth, best_depth, found_reference);
								(*reference_depth)--;
							}
							break;
						}
						case _field_short_block_index:
						case _field_long_block_index:
							if (state.address == block_index_reference)
							{
								*found_reference = true;
							}
							break;
					}
				}

				if (*found_reference)
				{
					break;
				}
			}
		}

		match_assert(THIS_FILE, 2616, element_index>=0 && element_index<=block->count);

		if (*found_reference && !result && element_index != block->count)
		{
			tag_field_scan_state state;

			tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr,
				(byte *)block->address + element_index * block->definition->current_field_set->element_size);
			tag_field_scan_state_add_field_type(&state, _field_block);

			while (tag_field_scan(&state) && !result)
			{
				if (state.field->type == _field_block)
				{
					if (state.field->definition == field->definition && *reference_depth > *best_depth)
					{
						result = (tag_block *)state.address;
						*best_depth = *reference_depth;
					}
					else
					{
						result = tag_block_index_resolve_recursive_with_reference((tag_block *)state.address, field, block_index_reference, parent_block, depth + 1, reference_depth, best_depth, found_reference);
					}
				}
			}
		}

		*reference_depth = MIN(*reference_depth, depth);
	}

	return result;
}

long tag_field_size(tag_field const *field)
{
	long size;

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

char const *tag_field_type_name(long field_type)
{
	match_assert(THIS_FILE, 2687, IN_RANGE(field_type, 0, NUMBER_OF_TAG_FIELD_TYPES-1));

	return tag_field_type_names[field_type];
}

void const *tag_field_type_byte_swap_codes(long field_type)
{
	match_assert(THIS_FILE, 2694, IN_RANGE(field_type, 0, NUMBER_OF_TAG_FIELD_TYPES-1));

	return tag_field_type_definitions[field_type].byte_swap_codes;
}

void *tag_field_copy(tag_field const *field, void *field_address, void const *new_value)
{
	switch (field->type)
	{
		case _field_block:
		{
			tag_block const *source_block = (tag_block const *)new_value;
			tag_block *destination_block = (tag_block *)field_address;

			match_assert(THIS_FILE, 2710, destination_block->count==0);
			duplicate_recursive_tag_block_elements(source_block, destination_block);
			break;
		}
		case _field_data:
		{
			tag_data const *source_data = (tag_data const *)new_value;
			tag_data *destination_data = (tag_data *)field_address;

			if (source_data->address && tag_data_resize(destination_data, source_data->size))
			{
				csmemcpy(destination_data->address, source_data->address, source_data->size);
			}
			break;
		}
		case _field_tag_reference:
		{
			tag_reference const *source_reference = (tag_reference const *)new_value;
			tag_reference *destination_reference = (tag_reference *)field_address;

			tag_reference_set(destination_reference, source_reference->group_tag, source_reference->name);
			destination_reference->index = source_reference->index;
			break;
		}
		case _field_struct:
			match_halt(THIS_FILE, 2744);
			break;
		default:
			csmemcpy(field_address, new_value, tag_field_size(field));
			break;
	}

	return field_address;
}

bool tag_field_matches_block_definition(tag_field const *field, tag_block_definition const *block_definition, bool fatal)
{
	bool result = false;

	switch (field->type)
	{
		case _field_short_block_index:
		case _field_long_block_index:
			result = field->definition == block_definition;
			break;
		case _field_short_block_index_custom_search:
		case _field_long_block_index_custom_search:
		{
			s_block_index_custom_search_definition const *definition = (s_block_index_custom_search_definition const *)field->definition;

			if (definition)
			{
				result = definition->match(field, block_definition);
			}
			break;
		}
		default:
			if (fatal)
			{
				match_vassert(THIS_FILE, 2782, false, "tried to match a block_definition to a non-block-index field");
			}
			break;
	}

	return result;
}

long tag_field_get_block_index(tag_field const *field, void const *address, bool fatal)
{
	long index = NONE;

	if (address)
	{
		switch (field->type)
		{
			case _field_short_block_index:
			case _field_short_block_index_custom_search:
				index = *(short const *)address;
				break;
			case _field_long_block_index:
			case _field_long_block_index_custom_search:
				index = *(long const *)address;
				break;
			default:
				if (fatal)
				{
					match_vassert(THIS_FILE, 2810, false, "tried to get the index of a non-block-index field");
				}
				break;
		}
	}
	else
	{
		match_assert(THIS_FILE, 2815, !fatal);
	}

	return index;
}

void tag_field_set_block_index(tag_field const *field, void *address, long index, bool fatal)
{
	match_assert(THIS_FILE, 2827, address);

	switch (field->type)
	{
		case _field_short_block_index:
		case _field_short_block_index_custom_search:
			if (index == NONE || (index >= 0 && index <= SHORT_MAX))
			{
				*(short *)address = (short)index;
			}
			else if (fatal)
			{
				match_vassert(THIS_FILE, 2841, false, "index out of bounds for a short block index");
			}
			break;
		case _field_long_block_index:
		case _field_long_block_index_custom_search:
			if (index == NONE || index >= 0)
			{
				*(long *)address = index;
			}
			else if (fatal)
			{
				match_vassert(THIS_FILE, 2855, false, "index out of bounds for a long block index");
			}
			break;
		default:
			if (fatal)
			{
				match_vassert(THIS_FILE, 2861, false, "tried to set the index on a non-block-index field");
			}
			break;
	}
}

real tag_field_get_real(tag_field const *field, void const *address, long index, bool fatal)
{
	real value = 0.0f;

	switch (field->type)
	{
		case _field_real:
			if (index == 0)
			{
				real_definition const *definition = (real_definition const *)field->definition;

				if (definition)
				{
					value = definition->convert_to_shown(*(real const *)address);
				}
				else
				{
					value = *(real const *)address;
				}
			}
			else if (fatal)
			{
				match_vassert(THIS_FILE, 2996, false, "trying to get a real with an index!=0 on a _field_real");
			}
			break;
		case _field_real_bounds:
			if (IN_RANGE(index, 0, 1))
			{
				real_definition const *definition = (real_definition const *)field->definition;

				if (definition)
				{
					value = definition->convert_to_shown(((real const *)address)[index]);
				}
				else
				{
					value = ((real const *)address)[index];
				}
			}
			else if (fatal)
			{
				match_vassert(THIS_FILE, 3015, false, "trying to get a real with an index out of range on a _field_real_bounds");
			}
			break;
		default:
			if (fatal)
			{
				match_vassert(THIS_FILE, 3020, false, "trying to get a real from a non-real field");
			}
			break;
	}

	return value;
}

void tag_field_set_real(tag_field const *field, void *address, long index, real value, bool fatal)
{
	switch (field->type)
	{
		case _field_real:
			if (index == 0)
			{
				real_definition const *definition = (real_definition const *)field->definition;

				if (definition)
				{
					*(real *)address = definition->convert_from_shown(value);
				}
				else
				{
					*(real *)address = value;
				}
			}
			else if (fatal)
			{
				match_vassert(THIS_FILE, 3050, false, "trying to set a real with an index!=0 on a _field_real");
			}
			break;
		case _field_real_bounds:
			if (IN_RANGE(index, 0, 1))
			{
				real_definition const *definition = (real_definition const *)field->definition;

				if (definition)
				{
					((real *)address)[index] = definition->convert_from_shown(value);
				}
				else
				{
					((real *)address)[index] = value;
				}
			}
			else if (fatal)
			{
				match_vassert(THIS_FILE, 3069, false, "trying to get a real with an index out of range on a _field_real_bounds");
			}
			break;
		default:
			if (fatal)
			{
				match_vassert(THIS_FILE, 3074, false, "trying to set a real from a non-real field");
			}
			break;
	}
}

void tag_field_get_color(tag_field const *field, void const *address, real_argb_color *color, bool fatal)
{
	switch (field->type)
	{
		case _field_real_rgb_color:
			color->alpha = 1.0f;
			color->rgb = *(real_rgb_color const *)address;
			break;
		case _field_real_argb_color:
			*color = *(real_argb_color const *)address;
			break;
		case _field_real_hsv_color:
			color->alpha = 1.0f;
			real_hsv_color_to_real_rgb_color((real_hsv_color const *)address, &color->rgb);
			break;
		case _field_real_ahsv_color:
			color->alpha = ((real_ahsv_color const *)address)->alpha;
			real_hsv_color_to_real_rgb_color(&((real_ahsv_color const *)address)->hsv, &color->rgb);
			break;
		case _field_rgb_color:
		case _field_argb_color:
			pixel32_to_real_argb_color(*(unsigned long const *)address, color);
			break;
		default:
			if (fatal)
			{
				match_vassert(THIS_FILE, 3113, false, "trying to get a color from a non-color field");
			}
			*color = *global_real_argb_black;
			break;
	}
}

void tag_field_set_color(tag_field const *field, void *address, real_argb_color const *color, bool fatal)
{
	switch (field->type)
	{
		case _field_real_rgb_color:
			*(real_rgb_color *)address = color->rgb;
			break;
		case _field_real_argb_color:
			*(real_argb_color *)address = *color;
			break;
		case _field_real_hsv_color:
			real_rgb_color_to_real_hsv_color(&color->rgb, (real_hsv_color *)address);
			break;
		case _field_real_ahsv_color:
			((real_ahsv_color *)address)->alpha = color->alpha;
			real_rgb_color_to_real_hsv_color(&color->rgb, &((real_ahsv_color *)address)->hsv);
			break;
		case _field_rgb_color:
			*(unsigned long *)address = real_rgb_color_to_pixel32(&color->rgb);
			break;
		case _field_argb_color:
			*(unsigned long *)address = real_argb_color_to_pixel32(color);
			break;
		default:
			if (fatal)
			{
				match_vassert(THIS_FILE, 3149, false, "trying to set a color on a non-color field");
			}
			break;
	}
}

long tag_field_max_string_size(tag_field const *field)
{
	long size = NONE;

	switch (field->type)
	{
		case _field_string:
			size = TAG_STRING_LENGTH;
			break;
		case _field_long_string:
			size = TAG_FILE_NAME_LENGTH;
			break;
		case _field_string_id:
		case _field_old_string_id:
			size = k_string_id_length - 1;
			break;
	}

	return size;
}

void tag_field_get_string(tag_field const *field, void const *address, char *out_string, long out_string_size, bool fatal)
{
	match_assert(THIS_FILE, 2896, field);
	match_assert(THIS_FILE, 2897, address);
	match_assert(THIS_FILE, 2898, out_string);

	switch (field->type)
	{
		case _field_string:
		case _field_long_string:
			strncpy(out_string, (char const *)address, out_string_size);
			break;
		case _field_string_id:
			if (out_string_size >= k_string_id_length - 1)
			{
				string_id_get_string(*(string_id const *)address, out_string);
			}
			else if (fatal)
			{
				match_vassert(THIS_FILE, 2914, false, "buffer for string_id is too small");
			}
			break;
		case _field_old_string_id:
			if (out_string_size >= k_string_id_length - 1)
			{
				string_id_get_string(((c_old_string_id const *)address)->m_id, out_string);
			}
			else if (fatal)
			{
				match_vassert(THIS_FILE, 2925, false, "buffer for string_id is too small");
			}
			break;
		default:
			if (fatal)
			{
				match_vassert(THIS_FILE, 2930, false, "trying to get a string from a non-string field");
			}
			break;
	}
}

void tag_field_set_string(tag_field const *field, void *address, char const *in_string, bool fatal)
{
	match_assert(THIS_FILE, 2942, field);
	match_assert(THIS_FILE, 2943, address);
	match_assert(THIS_FILE, 2944, in_string);

	switch (field->type)
	{
		case _field_string:
			strncpy((char *)address, in_string, TAG_STRING_LENGTH + 1);
			break;
		case _field_long_string:
			strncpy((char *)address, in_string, TAG_FILE_NAME_LENGTH + 1);
			break;
		case _field_string_id:
			*(string_id *)address = string_id_new(in_string);
			break;
		case _field_old_string_id:
			((c_old_string_id *)address)->set_string(in_string);
			break;
		default:
			if (fatal)
			{
				match_vassert(THIS_FILE, 2965, false, "trying to set a string for a non-string field");
			}
			break;
	}
}

static void tag_block_indexes_adjust_recursive(tag_block *block, long tag_index, tag_block *adjusted_block, long *new_indexes, long count)
{
	long element_index;

	for (element_index = 0; element_index < block->count; element_index++)
	{
		void *element = (byte *)block->address + element_index * block->definition->current_field_set->element_size;
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr, element);
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_short_block_index);
		tag_field_scan_state_add_field_type(&state, _field_short_block_index_custom_search);
		tag_field_scan_state_add_field_type(&state, _field_long_block_index);
		tag_field_scan_state_add_field_type(&state, _field_long_block_index_custom_search);

		while (tag_field_scan(&state))
		{
			switch (state.field->type)
			{
				case _field_block:
					tag_block_indexes_adjust_recursive((tag_block *)state.address, tag_index, adjusted_block, new_indexes, count);
					break;
				case _field_short_block_index:
				case _field_short_block_index_custom_search:
				case _field_long_block_index:
				case _field_long_block_index_custom_search:
					if (tag_field_matches_block_definition(state.field, adjusted_block->definition, true) && tag_block_index_resolve_with_reference(tag_index, state.field, state.address, element, block) == adjusted_block)
					{
						long index = tag_field_get_block_index(state.field, state.address, false);
						long new_index = NONE;

						if (VALID_INDEX(index, count))
						{
							new_index = new_indexes[index];
						}

						tag_field_set_block_index(state.field, state.address, new_index, true);
					}
					break;
			}
		}
	}
}

bool duplicate_recursive_tag_block_elements(tag_block const *source_block, tag_block *destination_block)
{
	long first_destination_index = destination_block->count;
	bool success = tag_block_resize(destination_block, destination_block->count + source_block->count);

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
	bool success = true;
	tag_block_definition const *definition = source_block->definition;
	void const *source_element = tag_block_get_element(source_block, source_index);
	void *destination_element = tag_block_get_element(destination_block, destination_index);
	tag_field_scan_state source;
	tag_field_scan_state destination;

	match_assert(THIS_FILE, 3169, source_block->definition==destination_block->definition);

	tag_field_scan_state_new(&source, definition->current_field_set->field_ptr, source_element);
	tag_field_scan_state_add_all_field_types(&source);
	tag_field_scan_state_new(&destination, definition->current_field_set->field_ptr, destination_element);
	tag_field_scan_state_add_all_field_types(&destination);

	while (tag_field_scan(&source))
	{
		tag_field_scan(&destination);
		match_assert(THIS_FILE, 3178, source.field->type==destination.field->type);
		tag_field_copy(source.field, destination.address, source.address);
	}

	return success;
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
			(byte *)block->address + element_index * block->definition->current_field_set->element_size);
		tag_field_scan_state_add_field_type(&state, _field_block);

		while (tag_field_scan(&state))
		{
			if (state.field->type == _field_block)
			{
				verify_recursive_tag_block_useless_padding((tag_block const *)state.address);
			}
		}
	}
}

bool tag_verify(long tag_index)
{
	verify_recursive_tag_block_useless_padding(tag_get_root_block(tag_index));

	return true;
}

void tags_verify_all(void)
{
	tag_iterator iterator;
	long tag_index;

	tag_iterator_new(&iterator, NONE);
	for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		tag_verify(tag_index);
	}
}

static bool resolve_recursive_tag_references(unsigned long parent_group_tag, char const *parent_name, tag_block_definition const *definition, tag_block *block, unsigned long flags)
{
	bool success = true;
	long element_index;

	for (element_index = 0; element_index < block->count; element_index++)
	{
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, definition->current_field_set->field_ptr,
			(byte *)block->address + element_index * definition->current_field_set->element_size);
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_tag_reference);

		while (tag_field_scan(&state))
		{
			switch (state.field->type)
			{
				case _field_block:
					if (editor_should_resolve_block_references(state.field) &&
						!resolve_recursive_tag_references(parent_group_tag, parent_name, (tag_block_definition const *)state.field->definition, (tag_block *)state.address, flags))
					{
						success = false;
					}
					break;
				case _field_tag_reference:
					if (editor_should_resolve_tag_reference(state.field) &&
						!resolve_recursive_tag_reference(parent_group_tag, parent_name, (tag_reference_definition const *)state.field->definition, (tag_reference *)state.address, flags))
					{
						success = false;
					}
					break;
				default:
					match_halt(THIS_FILE, 3265);
					break;
			}
		}
	}

	return success;
}

static bool resolve_recursive_tag_reference(unsigned long parent_group_tag, char const *parent_name, tag_reference_definition const *definition, tag_reference *reference, unsigned long flags)
{
	bool success = false;
	long tag_index = NONE;

	if (reference->group_tag == NONE || !reference->name_length || TEST_FLAG(flags, _tag_load_without_children_bit) || TEST_FLAG(definition->flags, _tag_reference_non_resolving_bit))
	{
		success = true;
	}
	else if (IN_RANGE_INCLUSIVE(reference->name_length, 0, TAG_FILE_NAME_LENGTH) && reference->name[reference->name_length] == '\0')
	{
		tag_index = tag_load_internal(parent_group_tag, parent_name, reference->group_tag, reference->name, flags);
		success = true;
	}

	reference->index = tag_index;

	return success;
}

static bool verify_recursive_tag_block(tag_block_definition const *definition, tag_block *block, bool report_errors)
{
	bool success = true;
	long element_index;

	for (element_index = 0; element_index < block->count; element_index++)
	{
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, definition->current_field_set->field_ptr,
			(byte *)block->address + element_index * definition->current_field_set->element_size);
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
							error(_error_silent, "fixed corrupt tag string field (%s).", state.field->name);
						}
						string[maximum_length] = '\0';
						success = false;
					}

					bool found_character = false;
					for (short character_index = (short)strlen(string) - 1; character_index >= 0; character_index--)
					{
						if (string[character_index] < 0 || !isprint(string[character_index]))
						{
							string[character_index] = '_';
						}

						if (isspace(string[character_index]))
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
				case _field_enum:
				{
					if (*(short *)state.address < 0 || *(short *)state.address >= ((enum_definition const *)state.field->definition)->count)
					{
						if (report_errors)
						{
							error(_error_silent, "fixed corrupt tag enum field (%s).", state.field->name);
						}
						*(short *)state.address = 0;
						success = false;
					}
					break;
				}
				case _field_long_flags:
				{
					flags_definition const *flags = (flags_definition const *)state.field->definition;

					if (flags->count < LONG_BITS && (*(unsigned long *)state.address >> flags->count) != 0)
					{
						if (report_errors)
						{
							error(_error_silent, "fixed corrupt tag flags field (%s).", state.field->name);
						}
						*(unsigned long *)state.address &= MASK(flags->count);
						success = false;
					}
					break;
				}
				case _field_pad:
					csmemset(state.address, 0, state.size);
					break;
				case _field_block:
					if (!verify_recursive_tag_block((tag_block_definition const *)state.field->definition, (tag_block *)state.address, report_errors))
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
	bool success = true;
	tag_block_definition const *definition = block->definition;
	long element_index;

	for (element_index = 0; element_index < block->count; element_index++)
	{
		tag_field_scan_state state;

		tag_field_scan_state_new(&state, definition->current_field_set->field_ptr,
			(byte *)block->address + element_index * definition->current_field_set->element_size);
		state.flags = FLAG(_tag_field_scan_structs_bit);
		tag_field_scan_state_add_field_type(&state, _field_block);
		tag_field_scan_state_add_field_type(&state, _field_data);
		tag_field_scan_state_add_field_type(&state, _field_tag_reference);
		tag_field_scan_state_add_field_type(&state, _field_string_id);
		tag_field_scan_state_add_field_type(&state, _field_struct);

		while (tag_field_scan(&state))
		{
			switch (state.field->type)
			{
				case _field_block:
					if (!write_recursive_tag_block((tag_block *)state.address, file_offset))
					{
						success = false;
					}
					break;
				case _field_tag_reference:
					if (!write_recursive_tag_reference((tag_reference *)state.address, file_offset))
					{
						success = false;
					}
					break;
				case _field_data:
					if (!write_recursive_tag_data((void *)state.base_address, (tag_data *)state.address, file_offset))
					{
						success = false;
					}
					break;
				case _field_string_id:
					if (!write_string_id((string_id *)state.address, file_offset))
					{
						success = false;
					}
					break;
				case _field_struct:
					if (!write_recursive_tag_struct((tag_struct_definition const *)state.field->definition, state.address, file_offset))
					{
						success = false;
					}
					break;
				default:
					match_halt(THIS_FILE, 3531);
					break;
			}
		}
	}

	return success;
}

static bool write_recursive_tag_struct(tag_struct_definition const *definition, void *address, long *file_offset)
{
	bool success;
	field_set_definition fsd;
	tag_block fake_struct_block;

	tag_block_initialize(&fake_struct_block, definition->struct_block_definition);
	fake_struct_block.count = 1;
	fake_struct_block.address = address;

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
		error(_error_silent, "couldn't write field set header for %s inlined struct", definition->name);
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
				byte_swap_data_explicit(definition->name, definition->current_field_set->element_size, definition->current_field_set->bsd.codes, block->count, block->address);
			}

			success = tag_file_write(*file_offset, size, block->address);

			if (tag_file_needs_byteswapping())
			{
				byte_swap_data_explicit(definition->name, definition->current_field_set->element_size, definition->current_field_set->bsd.codes, block->count, block->address);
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
				error(_error_silent, "couldn't write elements for %s block", block->definition->name);
			}
		}
		else
		{
			error(_error_silent, "couldn't write field set header for %s block", block->definition->name);
		}
	}

	return success;
}

static void generate_default_tag_block_element(tag_block_definition const *definition, void *element)
{
	tag_field_scan_state state;

	csmemset(element, 0, definition->current_field_set->element_size);

	tag_field_scan_state_new(&state, definition->current_field_set->field_ptr, element);
	tag_field_scan_state_add_field_type(&state, _field_short_block_index);
	tag_field_scan_state_add_field_type(&state, _field_short_block_index_custom_search);
	tag_field_scan_state_add_field_type(&state, _field_long_block_index);
	tag_field_scan_state_add_field_type(&state, _field_long_block_index_custom_search);

	while (tag_field_scan(&state))
	{
		switch (state.field->type)
		{
			case _field_short_block_index:
			case _field_short_block_index_custom_search:
			case _field_long_block_index:
			case _field_long_block_index_custom_search:
				tag_field_set_block_index(state.field, state.address, NONE, true);
				break;
		}
	}
}

void tag_reference_set(tag_reference *reference, unsigned long group_tag, char const *name)
{
	match_assert(THIS_FILE, 3821, group_tag==NONE || tag_group_get(group_tag));

	reference->group_tag = group_tag;
	match_assert(THIS_FILE, 3824, strlen(name)<TAG_FILE_NAME_LENGTH);
	match_assert(THIS_FILE, 3825, reference->name);

	reference->name_length = strlen(name);
	if (reference->name != name)
	{
		reference->name = (char *)debug_realloc(reference->name, reference->name_length + 1, 0, THIS_FILE, 3830, "tag", NULL, "tag_reference name");
		strcpy(reference->name, name);
	}
}

void tag_reference_copy(tag_reference const *src, tag_reference *dst)
{
	tag_reference_set(dst, src->group_tag, src->name);
	dst->index = src->index;

	match_assert(THIS_FILE, 3840, src->group_tag == dst->group_tag);
	match_assert(THIS_FILE, 3841, src->index == dst->index);
	match_assert(THIS_FILE, 3842, src->name_length == dst->name_length);
}

static bool write_string_id(string_id *id, long *file_offset)
{
	bool success;
	char buffer[k_string_id_length];
	char *string = string_id_get_string(*id, buffer);

	match_assert(THIS_FILE, 3857, string != NULL);
	match_assert(THIS_FILE, 3858, 0 == strlen(""));

	if (!string || strlen(string) <= 0)
	{
		success = true;
	}
	else
	{
		success = tag_file_write(*file_offset, strlen(string), string);
		*file_offset += strlen(string);
	}

	return success;
}

static bool write_recursive_tag_reference(tag_reference *reference, long *file_offset)
{
	bool success;

	match_assert(THIS_FILE, 3879, reference->name);
	match_assert(THIS_FILE, 3880, reference->name_length<=TAG_FILE_NAME_LENGTH);
	match_vassert(THIS_FILE, 3882, reference->name_length==strlen(reference->name),
		csprintf(temporary, "can't change a tag reference name or group without calling tag_reference_set()"));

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

		match_assert(THIS_FILE, 3908, data_definition);
		match_vassert(THIS_FILE, 3910, data->address, csprintf(temporary, "can't write data that hasn't been loaded"));

		if (tag_file_needs_byteswapping() && data_definition->byte_swap_data)
		{
			data_definition->byte_swap_data(block_element, data->address, data->size);
		}

		success = tag_file_write(*file_offset, data->size, data->address);

		if (tag_file_needs_byteswapping() && data_definition->byte_swap_data)
		{
			data_definition->byte_swap_data(block_element, data->address, data->size);
		}

		*file_offset += data->size;
	}

	return success;
}

static void build_byte_swap_codes_for_block_definition(tag_block_definition *block_definition)
{
	unsigned long field_set_index;

	for (field_set_index = 0; field_set_index < block_definition->field_set_count; field_set_index++)
	{
		tag_field_set *field_set = &block_definition->field_sets[field_set_index];

		if (!field_set->bsd.codes)
		{
			bool has_children = false;
			bool has_structs = false;
			tag_field const *fields = field_set->field_ptr;
			short field_index = 0;
			short code_index = 0;
			byte_swap_code temporary_codes[MAXIMUM_FIELD_BYTE_SWAP_CODES];
			byte_swap_code *allocated_codes;

			temporary_codes[code_index++] = _begin_bs_array;
			temporary_codes[code_index++] = 1;

			do
			{
				byte_swap_code const *field_codes;
				short field_code_index;

				match_assert(THIS_FILE, 4041, fields[field_index].type>=0 && fields[field_index].type<NUMBER_OF_TAG_FIELD_TYPES);

				field_codes = tag_field_type_definitions[fields[field_index].type].byte_swap_codes;
				for (field_code_index = 0; field_codes[field_code_index]; field_code_index++)
				{
					match_assert(THIS_FILE, 4050, code_index<MAXIMUM_FIELD_BYTE_SWAP_CODES);
					temporary_codes[code_index++] = field_codes[field_code_index];
				}

				switch (fields[field_index].type)
				{
					case _field_array_start:
					case _field_pad:
					case _field_skip:
						match_assert(THIS_FILE, 4067, code_index<MAXIMUM_FIELD_BYTE_SWAP_CODES);
						temporary_codes[code_index++] = (byte_swap_code)fields[field_index].definition;
						break;
					case _field_block:
						match_vassert(THIS_FILE, 4080, fields[field_index].definition,
							csprintf(temporary, "definition '%s' of block field '%s' is NULL", fields[field_index].name, block_definition->name));
						match_assert(THIS_FILE, 4081, fields[field_index].definition != block_definition);
						build_byte_swap_codes_for_block_definition((tag_block_definition *)fields[field_index].definition);
						/* and now like the other fields with children */
					case _field_string_id:
					case _field_old_string_id:
					case _field_tag_reference:
					case _field_data:
						has_children = true;
						break;
					case _field_struct:
					{
						tag_block_definition *struct_block_definition;

						match_vassert(THIS_FILE, 4090, fields[field_index].definition,
							csprintf(temporary, "definition '%s' of struct field '%s' is NULL", fields[field_index].name, block_definition->name));
						struct_block_definition = ((tag_struct_definition const *)fields[field_index].definition)->struct_block_definition;
						match_assert(THIS_FILE, 4094, struct_block_definition != block_definition);
						build_byte_swap_codes_for_block_definition(struct_block_definition);
						match_assert(THIS_FILE, 4097, struct_block_definition->current_field_set->bsd.codes);
						temporary_codes[code_index++] = _extern_bs_definition;
						temporary_codes[code_index++] = (byte_swap_code)&struct_block_definition->current_field_set->bsd;
						has_children = true;
						has_structs = true;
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

			allocated_codes = (byte_swap_code *)match_malloc(THIS_FILE, 4114, code_index * sizeof(byte_swap_code));
			if (allocated_codes)
			{
				csmemcpy(allocated_codes, temporary_codes, code_index * sizeof(byte_swap_code));
				field_set->bsd.codes = allocated_codes;
				byte_swap_data_explicit(block_definition->name, field_set->element_size, allocated_codes, 1, NULL);
				field_set->bsd.verified = true;
			}
			else
			{
				error(_error_silent, "couldn't allocate memory for tag block definition byte swapping codes");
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
			match_free(THIS_FILE, 4145, group->header_block_definition->current_field_set->field_ptr);
		}
	}
}

static long tag_fields_count(tag_field const *fields)
{
	tag_field_scan_state state;

	tag_field_scan_state_new(&state, fields, NULL);
	while (tag_field_scan(&state))
	{
	}

	return state.field_index - 1;
}

/* A tag begins with the fields of its parents: give the groups without children the fields of the whole chain. */
static void build_group_parents(void)
{
	tag_group *group;

	for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
	{
		tag_group *parent_group;

		for (parent_group = tag_group_get(group->parent_tag); parent_group; parent_group = tag_group_get(parent_group->parent_tag))
		{
			match_assert(THIS_FILE, 4172, parent_group->child_count<MAXIMUM_CHILDREN_PER_TAG);
			parent_group->child_tags[parent_group->child_count++] = group->group_tag;
		}
	}

	for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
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
				tag_group *parent_group = group;
				long parent_field_set_index = field_set_index;
				tag_field_set *field_set = &parent_group->header_block_definition->field_sets[parent_field_set_index];
				byte *combined_fields;

				do
				{
					match_assert(THIS_FILE, 4207, parent_group->header_block_definition);

					tag_chain[tag_chain_size].field_count = tag_fields_count(field_set->field_ptr);
					total_field_count += tag_chain[tag_chain_size].field_count;
					total_element_size += field_set->element_size;
					tag_chain[tag_chain_size].group = parent_group;
					if (parent_field_set_index == NONE)
					{
						parent_field_set_index = 0;
					}
					tag_chain[tag_chain_size].field_set_index = parent_field_set_index;
					tag_chain_size++;
					match_assert(THIS_FILE, 4234, tag_chain_size<=MAXIMUM_TAGS_PER_TAG_CHAIN);

					parent_group = tag_group_get(parent_group->parent_tag);
					parent_field_set_index = field_set->parent_version;
					if (parent_group)
					{
						if (!VALID_INDEX(parent_field_set_index, parent_group->header_block_definition->field_set_count))
						{
							match_vassert(THIS_FILE, 4244, false, "parent tag version outside valid range");
							parent_field_set_index = parent_group->header_block_definition->field_set_count - 1;
						}
						field_set = &parent_group->header_block_definition->field_sets[parent_field_set_index];
					}
				} while (parent_group);

				combined_fields = (byte *)match_malloc(THIS_FILE, 4255, (total_field_count + 1) * sizeof(tag_field));
				if (combined_fields)
				{
					byte *next_combined_field = combined_fields;
					short tag_chain_index;

					for (tag_chain_index = tag_chain_size - 1; tag_chain_index >= 0; tag_chain_index--)
					{
						tag_chain_element const *element = &tag_chain[tag_chain_index];
						long size = element->field_count * sizeof(tag_field);

						csmemcpy(next_combined_field, element->group->header_block_definition->field_sets[element->field_set_index].field_ptr, size);
						next_combined_field += size;
					}

					match_assert(THIS_FILE, 4277, (struct tag_field *)next_combined_field-(struct tag_field *)combined_fields==total_field_count);

					csmemset(next_combined_field, 0, sizeof(tag_field));
					((tag_field *)next_combined_field)->type = _field_terminator;

					field_set = &group->header_block_definition->field_sets[field_set_index];
					field_set->field_ptr = (tag_field *)combined_fields;
					field_set->element_size = total_element_size;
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
		long field_index;

		for (field_index = 0; fields[field_index].type != _field_terminator; field_index++)
		{
			match_assert(THIS_FILE, 4336, fields[field_index].type>=0 && fields[field_index].type<NUMBER_OF_TAG_FIELD_TYPES);

			switch (fields[field_index].type)
			{
				case _field_block:
					match_assert(THIS_FILE, 4341, fields[field_index].definition != block_definition);
					destroy_byte_swap_codes_for_block_definition((tag_block_definition *)fields[field_index].definition);
					break;
				case _field_struct:
					match_vassert(THIS_FILE, 4346, ((tag_struct_definition const *)fields[field_index].definition)->struct_block_definition != block_definition,
						"((const struct tag_struct_definition *)fields[field_index].definition)->struct_block_definition != block_definition");
					destroy_byte_swap_codes_for_block_definition(((tag_struct_definition const *)fields[field_index].definition)->struct_block_definition);
					break;
			}
		}

		if (field_set->bsd.codes)
		{
			match_free(THIS_FILE, 4355, (void *)field_set->bsd.codes);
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

	match_assert(THIS_FILE, 4380, block);
	match_assert(THIS_FILE, 4381, block->name);
	match_assert(THIS_FILE, 4382, block->maximum_element_count>=0);
	match_assert(THIS_FILE, 4383, block->current_field_set>=block->field_sets && block->current_field_set<block->field_sets+block->field_set_count);

	for (field_set_index = 0; field_set_index < block->field_set_count; field_set_index++)
	{
		tag_field_set const *field_set = &block->field_sets[field_set_index];
		tag_field const *field;

		match_assert(THIS_FILE, 4390, field_set->element_size>=0);
		match_assert(THIS_FILE, 4391, field_set->alignment_bits>=0 && field_set->alignment_bits<=CHAR_BITS);
		match_assert(THIS_FILE, 4392, address_is_aligned(field_set->element_size, field_set->alignment_bits));
		match_assert(THIS_FILE, 4393, field_set->field_ptr);

		for (field = block->current_field_set->field_ptr; field->type != _field_terminator; field++)
		{
			switch (field->type)
			{
				case _field_enum:
				{
					enum_definition const *definition = (enum_definition const *)field->definition;
					short string_index;

					match_vassert(THIS_FILE, 4405, definition, "no definition specified for enum field.");
					match_assert(THIS_FILE, 4406, definition->count>=0);

					for (string_index = 0; string_index < definition->count; string_index++)
					{
						if (!definition->strings[string_index])
						{
							error(_error_silent, "enum field '%s' in block '%s' doesn't have enough strings", field->name, block->name);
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

					match_vassert(THIS_FILE, 4429, definition, "no definition specified for flags field.");

					switch (field->type)
					{
						case _field_long_flags: match_assert(THIS_FILE, 4433, definition->count>=0 && definition->count<=LONG_BITS); break;
						case _field_word_flags: match_assert(THIS_FILE, 4434, definition->count>=0 && definition->count<=SHORT_BITS); break;
						case _field_byte_flags: match_assert(THIS_FILE, 4435, definition->count>=0 && definition->count<=CHAR_BITS); break;
					}

					for (string_index = 0; string_index < definition->count; string_index++)
					{
						if (!definition->strings[string_index])
						{
							error(_error_silent, "flags field '%s' in block '%s' doesn't have enough strings", field->name, block->name);
						}
					}
					break;
				}
				case _field_tag_reference:
				{
					tag_reference_definition const *definition = (tag_reference_definition const *)field->definition;

					match_vassert(THIS_FILE, 4455, definition, "no definition specified for tag reference field.");
					match_assert(THIS_FILE, 4456, VALID_FLAGS(definition->flags, NUMBER_OF_TAG_GROUP_TAG_REFERENCE_FLAGS));

					if (definition->group_tag != NONE)
					{
						match_vassert(THIS_FILE, 4460, tag_group_get(definition->group_tag), "this tag likely needs to get added to tag_group_list.h");
						match_assert(THIS_FILE, 4461, definition->group_tags==NULL);
					}
					else if (definition->group_tags)
					{
						unsigned long const *group_tag;

						for (group_tag = definition->group_tags; *group_tag != NONE; group_tag++)
						{
							match_assert(THIS_FILE, 4469, tag_group_get(*group_tag));
						}
					}
					break;
				}
				case _field_block:
					match_vassert(THIS_FILE, 4482, field->definition, "no definition specified for block field.");
					verify_block_field_definitions((tag_block_definition const *)field->definition);
					break;
				case _field_data:
				{
					tag_data_definition const *definition = (tag_data_definition const *)field->definition;

					match_vassert(THIS_FILE, 4491, definition, "no definition specified for tag_data field.");
					match_assert(THIS_FILE, 4492, definition->name);
					match_assert(THIS_FILE, 4493, VALID_FLAGS(definition->flags, NUMBER_OF_TAG_DATA_DEFINITION_FLAGS));
					match_assert(THIS_FILE, 4494, definition->alignment_bits>=0 && definition->alignment_bits<=CHAR_BITS);
					match_assert(THIS_FILE, 4495, definition->maximum_size>0);
					break;
				}
				case _field_short_block_index:
				case _field_short_block_index_custom_search:
				case _field_long_block_index:
				case _field_long_block_index_custom_search:
					match_vassert(THIS_FILE, 4505, field->definition, "no definition specified for block index field.");
					break;
				case _field_array_start:
				case _field_pad:
				case _field_skip:
					match_assert(THIS_FILE, 4513, (long)field->definition>0);
					break;
				case _field_explanation:
					match_vassert(THIS_FILE, 4519, field->definition, "no definition specified for explanation field.");
					break;
				default:
					match_vassert(THIS_FILE, 4525, field->type>=0 && field->type<NUMBER_OF_TAG_FIELD_TYPES, "possibly missing _field_terminator");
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
					if (group_index + 1 >= temporary_tag_group_count)
					{
						return tag_groups[0];
					}
					next_group = temporary_tag_groups[group_index + 1];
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

						replaced = false;
						next_group = tag_groups[++group_index];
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

		for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
		{
			if (group->group_tag == group_tag)
			{
				result = group;
				break;
			}
		}
	}

	return result;
}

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
	match_assert(THIS_FILE, 4780, block);

	return tag_block_get_element_with_size(block, index, block->definition->current_field_set->element_size);
}

#endif

void *tag_data_get_pointer(tag_data const *data, long offset, long size)
{
	match_assert(THIS_FILE, 4807, size>=0);
	match_assert(THIS_FILE, 4808, offset>=0 && offset+size<=data->size);

	return (byte *)data->address + offset;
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

			if (!found && block->address)
			{
				tag_field_scan_state state;
				long count;

				tag_field_scan_state_new(&state, block->definition->current_field_set->field_ptr, block->address);
				tag_field_scan_state_add_field_type(&state, _field_block);
				count = block->count;

				while (!found && tag_field_scan(&state))
				{
					if (state.field->type == _field_block)
					{
						long element_index;

						for (element_index = 0; !found && element_index < count; element_index++)
						{
							tag_block *child_block = (tag_block *)((byte *)state.address + element_index * block->definition->current_field_set->element_size);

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
	long tag_index;

	tag_iterator_new(&iterator, NONE);
	for (tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
	{
		if (tag_block_finder.find(tag_index))
		{
			break;
		}
	}

	return tag_index;
}

#endif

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

void *tag_block_get_element_with_size(tag_block const *block, long index, long element_size)
{
	match_assert(THIS_FILE, 4911, block);
	match_assert(THIS_FILE, 4912, block->count>=0);
#ifdef TAG_BUILD
	match_assert(THIS_FILE, 4915, block->definition && block->definition->current_field_set->element_size==element_size);
#else
	match_assert(THIS_FILE, 4917, !block->definition);
#endif

	if (index < 0 || index >= block->count)
	{
#ifdef TAG_BUILD
		match_vwarn(THIS_FILE, 4931, false,
			csprintf(temporary, "#%d is not a valid %s index in [#0, #%d)",
				index, tag_block_get_name(block), block->count));

		if (!is_debugger_present())
		{
			long tag_index = find_tag_block_parent_tag(block);
			tag_instance_datum *result = tag_index != NONE ? TAG_INSTANCE_GET(tag_index) : NULL;
			char const *group_name = result ? tag_group_get(result->group_tag)->name : "";
			char const *tag_name = result ? result->name : "<unknown>";

			match_vassert(THIS_FILE, 4955, false,
				csprintf(temporary, "#%d is not a valid %s index in [#0, #%d) in tag '%s.%s'",
					index, block->definition ? tag_block_get_name(block) : "<unknown>", block->count, tag_name, group_name));
		}
#else
		match_vwarn(THIS_FILE, 4931, false,
			csprintf(temporary, "#%d is not a valid %s index in [#0, #%d)",
				index, tag_block_get_name(block), block->count));
#endif
	}

	match_assert(THIS_FILE, 4960, block->address);

	return (byte *)block->address + index * element_size;
}

#ifdef DEBUG
void *tag_block_get_range_with_size(tag_block const *block, long index, long count, long element_size)
{
	void *address = tag_block_get_element_with_size(block, index, element_size);

	if (count > 1 && index + count > block->count)
	{
		match_vwarn(THIS_FILE, 4986, false,
			csprintf(temporary, "[#%d, #%d) is not a valid %s range in [#0, #%d)",
				index, index + count, tag_block_get_name(block), block->count));

#ifdef TAG_BUILD
		if (!is_debugger_present())
		{
			long tag_index = find_tag_block_parent_tag(block);
			tag_instance_datum *instance = tag_index != NONE ? TAG_INSTANCE_GET(tag_index) : NULL;
			char const *group_name = instance ? tag_group_get(instance->group_tag)->name : "";
			char const *tag_name = instance ? instance->name : "<unknown>";

			match_vassert(THIS_FILE, 5011, false,
				csprintf(temporary, "[#%d, #%d) is not a valid %s index in [#0, #%d) in tag '%s.%s'",
					index, index + count, block->definition ? tag_block_get_name(block) : "<unknown>", block->count, tag_name, group_name));
		}
#endif
	}

	return address;
}
#endif

void string_id_convert_string(char *string)
{
	for (char *character = string; *character; character++)
	{
		*character = tolower(*character);

		if (*character == ' ' || *character == '-')
		{
			*character = '_';
		}
	}
}

#ifdef TAG_BUILD

void string_id_get_pointers(char ***strings, long *count)
{
	*strings = string_id_globals.strings;
	*count = string_id_globals.count;
}

static void string_id_initialize(void)
{
	string_id_globals.strings = (char **)match_malloc(THIS_FILE, 5075, k_maximum_string_ids * sizeof(char *));
	match_assert(THIS_FILE, 5076, string_id_globals.strings != NULL);
	string_id_globals.storage = (char *)match_malloc(THIS_FILE, 5078, k_maximum_string_id_storage);
	match_assert(THIS_FILE, 5079, string_id_globals.storage != NULL);
	string_id_globals.hash_table = hash_table_new(k_string_id_hash_table_size, k_maximum_string_ids, string_hash_table_hash_function, string_hash_table_compare_function);

	make_constant_strings();
}

static void string_id_dispose(void)
{
	if (string_id_globals.strings)
	{
		match_free(THIS_FILE, 5094, string_id_globals.strings);
	}

	if (string_id_globals.storage)
	{
		match_free(THIS_FILE, 5099, string_id_globals.storage);
	}

	if (string_id_globals.hash_table)
	{
		hash_table_delete(string_id_globals.hash_table);
	}

	csmemset(&string_id_globals, 0, sizeof(string_id_globals));
}

void string_id_reset(void)
{
	csmemset(string_id_globals.strings, 0, k_maximum_string_ids * sizeof(char *));
	string_id_globals.count = 0;
	csmemset(string_id_globals.storage, 0, k_maximum_string_id_storage);
	string_id_globals.storage_size = 0;
	hash_table_reset(string_id_globals.hash_table);

	make_constant_strings();
}

char *string_id_get_string(string_id id, char *buffer)
{
	unsigned long index = id & 0x00FFFFFF;
	char *result = NULL;

	match_assert(THIS_FILE, 5126, buffer != NULL);

	csmemset(buffer, 0, k_string_id_length);
	buffer[0] = '\0';

	if (index > 0 && index < string_id_globals.count)
	{
		strcpy(buffer, string_id_globals.strings[index]);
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
	unsigned long index = id & k_string_id_index_mask;
	char const *text = NULL;

	if (index < string_id_globals.count)
	{
		text = string_id_globals.strings[index];
	}

	return text;
}

string_id string_id_exists(char const *string)
{
	char local_string[k_string_id_length];
	unsigned long result;

	strcpy(local_string, string);
	string_id_convert_string(local_string);

	result = _string_id_invalid;
	if (!hash_table_find(string_id_globals.hash_table, local_string, &result))
	{
		match_assert(THIS_FILE, 5175, _string_id_invalid == result);
	}

	return (string_id)result;
}

/* The numbers of the constant strings are known to the code. When the list has changed, print the new one. */
static void make_constant_strings(void)
{
	bool list_is_old = false;
	long string_index;

	string_id_new("");

	for (string_index = 0; string_index < k_number_of_constant_string_ids && !list_is_old; string_index++)
	{
		string_id id = string_id_new(string_id_constant_strings[string_index].string);

		if (id != string_id_constant_strings[string_index].id)
		{
			string_id_constant_strings[string_index].id = id;
			list_is_old = true;
		}
	}

	if (list_is_old)
	{
		char buffer[256];

		error(_error_silent, "PASTE THIS INTO TAG_GROUP_ACCESS.H - REPLACE ALL BETWEEN _string_id_empty_string and STRING_ID_IS_LONG");
		for (string_index = 0; string_index < k_number_of_constant_string_ids; string_index++)
		{
			string_id id = string_id_exists(string_id_constant_strings[string_index].string);
			long length;

			if (id != _string_id_invalid)
			{
				if (string_id_constant_strings[string_index].id != id)
				{
					string_id_constant_strings[string_index].id = _string_id_invalid;
					continue;
				}
			}
			else
			{
				id = string_id_new(string_id_constant_strings[string_index].string);
				string_id_constant_strings[string_index].id = id;
			}

			length = string_id_length(id);
			error(_error_silent, "\t_string_id_%-31s= ((%2d) << %d) | (%3d),",
				string_id_get_string(id, buffer), length, k_string_id_length_shift, id & k_string_id_index_mask);
		}

		error(_error_silent, "\nPASTE THIS INTO TAG_GROUP.CPP - REPLACE string_id_constant_strings[] ELEMENTS");
		for (string_index = 0; string_index < k_number_of_constant_string_ids; string_index++)
		{
			if (string_id_constant_strings[string_index].id != _string_id_invalid)
			{
				error(_error_silent, "{\t_string_id_%-31s, \"%s\"},",
					string_id_get_string(string_id_constant_strings[string_index].id, buffer), string_id_constant_strings[string_index].string);
			}
		}

		match_vassert(THIS_FILE, 5451, false, "rebuild the string_id list with the console output");
	}
}

string_id string_id_new(char const *string)
{
	char local_string[k_string_id_length];
	string_id result;

	strcpy(local_string, string);
	string_id_convert_string(local_string);

	result = string_id_exists(local_string);
	if (result != _string_id_invalid)
	{
		return result;
	}

	if (string_id_globals.count >= k_maximum_string_ids)
	{
		error(_error_silent, "maximum string ids exceeded");
	}
	else
	{
		match_assert(THIS_FILE, 5474, 0 == strlen(""));

		if (string_id_globals.storage_size + strlen(local_string) + 1 > k_maximum_string_id_storage)
		{
			error(_error_silent, "maximum string storage exceeded");
		}
		else
		{
			unsigned long s_length;
			char *stored_string;
			bool success;

			result = (string_id)string_id_globals.count;
			string_id_globals.strings[result] = string_id_globals.storage + string_id_globals.storage_size;
			string_id_globals.count++;
			s_length = strlen(local_string);
			stored_string = string_id_globals.storage + string_id_globals.storage_size;
			strcpy(stored_string, local_string);
			string_id_globals.storage_size += s_length + 1;

			result = (string_id)(result | (s_length << k_string_id_length_shift));
			success = hash_table_add(string_id_globals.hash_table, stored_string, result);
			match_assert(THIS_FILE, 5496, success);
		}
	}

	return result;
}

string_id string_id_unique_new(void)
{
	system_unique_identifier identifier;
	char string[64] = "";
	string_id retval;

	system_unique_identifier_get(&identifier);
	system_unique_identifier_to_string(&identifier, string, sizeof(string));
	retval = string_id_new(string);
	match_assert(THIS_FILE, 5515, retval!=_string_id_empty_string && retval!=_string_id_invalid);

	return retval;
}

bool string_id_is_string(string_id id, char const *string)
{
	bool result = false;

	if (id != _string_id_invalid)
	{
		result = id == string_id_exists(string);
	}

	return result;
}

unsigned int string_id_length(string_id id)
{
	return (unsigned long)id >> k_string_id_length_shift;
}

#else

void string_id_load_strings(cache_file_header *header)
{
	long offset;
	long read_count;
	bool completion_flag;

	g_string_id_buffers_offset = header->string_id_buffers_offset;
	g_string_id_count = header->string_id_count;

	offset = header->string_id_index_offset;
	read_count = cache_file_round_up_read_size(header->string_id_count * sizeof(long));
	match_assert(THIS_FILE, 5570, read_count < sizeof(g_string_id_index_buffer));
	cache_file_read(NONE, offset, read_count, g_string_id_index_buffer, &completion_flag, _async_priority_generic_blocking);
	async_yield_until_done(&completion_flag, false);

	offset = header->string_id_data_offset;
	read_count = cache_file_round_up_read_size(header->string_id_data_count);
	match_assert(THIS_FILE, 5586, read_count < sizeof(g_string_id_storage));
	cache_file_read(NONE, offset, read_count, g_string_id_storage, &completion_flag, _async_priority_generic_blocking);
	async_yield_until_done(&completion_flag, false);
}

string_id string_id_exists(char const *string)
{
	string_id id = _string_id_invalid;
	long count = g_string_id_count;
	long index;
	char local_string[k_string_id_length];
	char cache_file_string[k_string_id_length];

	strcpy(local_string, string);
	string_id_convert_string(local_string);

	for (index = 0; index < count; index++)
	{
		string_id_read_from_cache_file(index, cache_file_string);
		if (strcmp(local_string, cache_file_string) == 0)
		{
			id = (string_id)((strlen(local_string) << k_string_id_length_shift) | index);
			break;
		}
	}

	return id;
}

static void string_id_read_from_cache_file(unsigned long index, char *string)
{
	long storage_index;

	match_assert(THIS_FILE, 5634, index >= 0);
	match_assert(THIS_FILE, 5635, index < g_string_id_count);

	storage_index = g_string_id_index_buffer[index];
	match_assert(THIS_FILE, 5641, (storage_index >= 0)&& (storage_index < k_maximum_string_id_storage));
	strcpy(string, &g_string_id_storage[storage_index]);
}

char *string_id_get_string(string_id id, char *buffer)
{
	unsigned long index = id & k_string_id_index_mask;

	csmemset(buffer, 0, k_string_id_length);
	match_vwarn(THIS_FILE, 5713, index < g_string_id_count, "string id out of range");
	if (index < g_string_id_count)
	{
		string_id_read_from_cache_file(index, buffer);
	}

	return buffer;
}

char const *string_id_get_string_const(string_id id)
{
	unsigned long index = id & k_string_id_index_mask;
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

	match_assert(THIS_FILE, 5608, index >= 0);
	match_assert(THIS_FILE, 5609, index < g_string_id_count);

	storage_index = g_string_id_index_buffer[index];
	match_assert(THIS_FILE, 5615, (storage_index >= 0)&& (storage_index < k_maximum_string_id_storage));
	text = &g_string_id_storage[storage_index];

	return text;
}

#endif // TAG_BUILD

bool c_old_string_id::is_string(char const *string) const
{
	char local_string[sizeof(m_string)];
	char id_string[sizeof(m_string)];
	bool result;

	strncpy(local_string, string, sizeof(local_string));
	local_string[sizeof(local_string) - 1] = '\0';
	string_id_convert_string(local_string);

	strcpy(id_string, m_string);
	string_id_convert_string(id_string);

	result = strcmp(local_string, id_string) == 0;

	return result;
}

#ifdef TAG_BUILD

void c_old_string_id::rebuild(void)
{
	m_string[sizeof(m_string) - 1] = '\0';
	string_id_convert_string(m_string);
	m_id = string_id_new(m_string);
	match_assert(THIS_FILE, 5762, m_id != _string_id_invalid);
}

void c_old_string_id::set_string(char const *string)
{
	strncpy(m_string, string, sizeof(m_string));
	rebuild();
}

#endif
