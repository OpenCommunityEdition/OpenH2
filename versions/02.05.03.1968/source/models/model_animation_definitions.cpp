/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef TAG_BUILD
#include "animations/animation_graph_definitions.h"
#include "cseries/cseries_errors.h"
#include "memory/byte_swapping.h"
#include "models/render_model_definitions.h"
#include "sound/sound_definitions.h"
#include "units/vehicles.h"
#endif

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\models\\model_animation_definitions.cpp"

/* ---------- macros */

/* an animation without a weight counts as one with a weight of one */
#define ANIMATION_WEIGHT(animation) (fabs((animation)->weight) < _real_epsilon ? 1.0 : fabsf((animation)->weight))

#ifdef TAG_BUILD

/* ---------- prototypes */

long equalize_tag_blocks(tag_block *block0, tag_block *block1);
animation_graph_unit_seat *find_seat(animation_graph *graph, char const *name);
animation_graph_weapon_type *find_weapon_type(animation_graph_weapon_class *weapon_class, char const *name);
static void byte_swap_frame_info(animation *animation, void *data, long size);
static void byte_swap_animation_frame_data(animation *animation, void *data, long size);
static void byte_swap_animation_default_data(animation *animation, void *data, long size);
bool postprocess_animation_graph_tag(long tag_index, bool for_editing);
static bool postprocess_animation_graph(long tag_index, animation_graph *animation_graph, bool for_editing);
static bool postprocess_animation(long tag_index, animation *animation, bool for_editing);
static char *format_weapon_animations(long tag_index, tag_block *block, long element_index, char *string);
static char *format_device_animations(long tag_index, tag_block *block, long element_index, char *string);
static char *format_vehicle_animations(long tag_index, tag_block *block, long element_index, char *string);
static char *format_unit_seat_animations(long tag_index, tag_block *block, long element_index, char *string);
static char *format_weapon_class_animations(long tag_index, tag_block *block, long element_index, char *string);
static char *format_weapon_type_animations(long tag_index, tag_block *block, long element_index, char *string);
static char *format_first_person_weapon_animations(long tag_index, tag_block *block, long element_index, char *string);

#endif // TAG_BUILD

/* ---------- globals */

string_id damage_type_string_id_list[NUMBER_OF_ANIMATION_DAMAGE_TYPES] =
{
	_string_id_s_ping,
	_string_id_h_ping,
	_string_id_s_kill,
	_string_id_h_kill
};

string_id damage_direction_string_id_list[NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS] =
{
	_string_id_front,
	_string_id_left,
	_string_id_right,
	_string_id_back
};

#ifdef TAG_BUILD

static byte_swap_code animation_frame_info_xy_translation_bs_codes[] =
{
	_begin_bs_array, 1,
	_4byte,
	_4byte,
	_end_bs_array
};

static byte_swap_definition animation_frame_info_xy_translation_bs_definition =
{
	"animation_frame_info_xy_translation",
	sizeof(animation_frame_info_xy_translation),
	animation_frame_info_xy_translation_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code animation_frame_info_xy_translation_yaw_rotation_bs_codes[] =
{
	_begin_bs_array, 1,
	_4byte,
	_4byte,
	_4byte,
	_end_bs_array
};

static byte_swap_definition animation_frame_info_xy_translation_yaw_rotation_bs_definition =
{
	"animation_frame_info_xy_translation_yaw_rotation",
	sizeof(animation_frame_info_xy_translation_yaw_rotation),
	animation_frame_info_xy_translation_yaw_rotation_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code animation_frame_info_xyz_translation_yaw_rotation_bs_codes[] =
{
	_begin_bs_array, 1,
	_4byte,
	_4byte,
	_4byte,
	_4byte,
	_end_bs_array
};

static byte_swap_definition animation_frame_info_xyz_translation_yaw_rotation_bs_definition =
{
	"animation_frame_info_xyz_translation_yaw_rotation",
	sizeof(animation_frame_info_xyz_translation_yaw_rotation),
	animation_frame_info_xyz_translation_yaw_rotation_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code animation_frame_info_none_bs_codes[] =
{
	_begin_bs_array, 1,
	_end_bs_array
};

static byte_swap_definition animation_frame_info_none_bs_definition =
{
	"animation_frame_info_none",
	0,
	animation_frame_info_none_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_definition *animation_frame_info_bs_definitions[NUMBER_OF_ANIMATION_FRAME_INFO_TYPES] =
{
	&animation_frame_info_none_bs_definition,
	&animation_frame_info_xy_translation_bs_definition,
	&animation_frame_info_xy_translation_yaw_rotation_bs_definition,
	&animation_frame_info_xyz_translation_yaw_rotation_bs_definition
};

static byte_swap_code animation_node_translation_bs_codes[] =
{
	_begin_bs_array, 1,
	_4byte,
	_4byte,
	_4byte,
	_end_bs_array
};

static byte_swap_definition animation_node_translation_bs_definition =
{
	"animation_node_translation",
	sizeof(real_point3d),
	animation_node_translation_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code animation_node_rotation_bs_codes[] =
{
	_begin_bs_array, 1,
	_2byte,
	_2byte,
	_2byte,
	_2byte,
	_end_bs_array
};

static byte_swap_definition animation_node_rotation_bs_definition =
{
	"animation_node_rotation",
	sizeof(compressed_quaternion_8byte),
	animation_node_rotation_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code animation_node_scale_bs_codes[] =
{
	_begin_bs_array, 1,
	_4byte,
	_end_bs_array
};

static byte_swap_definition animation_node_scale_bs_definition =
{
	"animation_node_scale",
	sizeof(real),
	animation_node_scale_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

/* ---------- definitions */

GLOBAL_TAG_STRUCT(animation_aiming_screen_struct, 'aaim', "", sizeof(animation_aiming_screen_bounds))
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

static TAG_DATA_DEFINITION(frame_info_data_definition, 0, 0, MAXIMUM_ANIMATION_FRAME_INFO_DATA_SIZE, (byte_swap_tag_data_proc)byte_swap_frame_info, NULL); static TAG_DATA_DEFINITION(animation_frame_data_definition, 0, 0, MAXIMUM_ANIMATION_FRAME_DATA_SIZE, (byte_swap_tag_data_proc)byte_swap_animation_frame_data, NULL); static TAG_DATA_DEFINITION(animation_default_data_definition, 0, 0, MAXIMUM_ANIMATION_DEFAULT_DATA_SIZE, (byte_swap_tag_data_proc)byte_swap_animation_default_data, NULL); GLOBAL_TAG_BLOCK(animation_graph_sound_reference_block, MAXIMUM_SOUND_REFERENCES_PER_ANIMATION_GRAPH, sizeof(animation_graph_sound_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "sound^", &global_sound_reference },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_ENUM(animation_type_enum, NUMBER_OF_ANIMATION_TYPES)
{
	"base",
	"overlay",
	"replacement"
};

TAG_ENUM(animation_frame_info_type_enum, NUMBER_OF_ANIMATION_FRAME_INFO_TYPES)
{
	"none",
	"dx,dy",
	"dx,dy,dyaw",
	"dx,dy,dz,dyaw"
};

TAG_FLAGS(animation_flags, NUMBER_OF_ANIMATION_FLAGS)
{
	"compressed data",
	"world relative",
	"25Hz (PAL)"
};

TAG_ENUM(animation_compression_setting_enum, NUMBER_OF_ANIMATION_COMPRESSION_SETTINGS)
{
	"high",
	"medium",
	"low",
	"off"
};

GLOBAL_TAG_BLOCK(animation_block, MAXIMUM_ANIMATIONS_PER_GRAPH, sizeof(animation), postprocess_animation, NULL, NULL)
{
	{ _field_old_string_id, "name*^" },
	{ _field_enum, "type*", &animation_type_enum },
	{ _field_short_integer, "frame count*" },
	{ _field_short_integer, "frame size*" },
	{ _field_enum, "frame info type*", &animation_frame_info_type_enum },
	{ _field_long_integer, "node list checksum*" },
	{ _field_short_integer, "node count*" },
	{ _field_short_integer, "loop frame index" },
	{ _field_real_fraction, "weight" },
	{ _field_short_integer, "key frame index" },
	{ _field_short_integer, "second key frame index" },
	{ _field_short_block_index, "next animation*", &animation_block },
	{ _field_word_flags, "flags*", &animation_flags },
	{ _field_short_block_index, "sound", &animation_graph_sound_reference_block },
	{ _field_short_integer, "sound frame index" },
	{ _field_char_integer, "left foot frame index" },
	{ _field_char_integer, "right foot frame index" },
	FIELD_PAD(2),
	FIELD_PAD(4),
	{ _field_data, "frame info*", &frame_info_data_definition },
	{ _field_array_start, "node trans. flag data*", (void *)2 },
	{ _field_long_integer, "" },
	FIELD_ARRAY_END,
	{ _field_long_integer, "unique identifier*" },
	{ _field_enum, "compression setting", &animation_compression_setting_enum },
	FIELD_PAD(2),
	{ _field_array_start, "node rotation flag data*", (void *)2 },
	{ _field_long_integer, "" },
	FIELD_ARRAY_END,
	FIELD_PAD(8),
	{ _field_array_start, "node scale flag data*", (void *)2 },
	{ _field_long_integer, "" },
	FIELD_ARRAY_END,
	FIELD_PAD(4),
	{ _field_long_integer, "offset to compressed data:bytes*" },
	{ _field_data, "default data*", &animation_default_data_definition },
	{ _field_data, "frame data*", &animation_frame_data_definition },
	FIELD_TERMINATOR
};

TAG_ENUM(animation_graph_object_overlay_function_enum, NUMBER_OF_OBJECT_OVERLAY_FUNCTIONS)
{
	"A out",
	"B out",
	"C out",
	"D out"
};

TAG_ENUM(animation_graph_object_overlay_function_controls_enum, NUMBER_OF_OBJECT_OVERLAY_FUNCTION_CONTROLS)
{
	"frame",
	"scale"
};

TAG_BLOCK(animation_graph_object_overlay, MAXIMUM_OBJECT_OVERLAYS_PER_ANIMATION_GRAPH, sizeof(struct animation_graph_object_overlay), NULL, NULL, NULL)
{
	{ _field_short_block_index, "animation", &animation_block },
	{ _field_enum, "function", &animation_graph_object_overlay_function_enum },
	{ _field_enum, "function controls", &animation_graph_object_overlay_function_controls_enum },
	FIELD_PAD(2),
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

TAG_BLOCK(animation_graph_unit_seat_ik_point, MAXIMUM_IK_POINTS_PER_LIST, sizeof(animation_graph_ik_point), NULL, NULL, NULL)
{
	{ _field_old_string_id, "marker#the marker name on the object being attached" },
	{ _field_old_string_id, "attach to marker#the marker name object (weapon, vehicle, etc.) the above marker is being attached to" },
	FIELD_TERMINATOR
};

TAG_BLOCK(weapon_type_animation_block, NUMBER_OF_UNIT_WEAPON_TYPE_ANIMATIONS, sizeof(animation_graph_animation_index), NULL, format_weapon_type_animations, NULL)
{
	{ _field_short_block_index, "animation", &animation_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation_graph_weapon_type_block, MAXIMUM_WEAPON_TYPES_PER_WEAPON_CLASS, sizeof(animation_graph_weapon_type), NULL, NULL, NULL)
{
	{ _field_old_string_id, "label^" },
	FIELD_PAD(16),
	{ _field_block, "animations", &weapon_type_animation_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(weapon_class_animation_block, NUMBER_OF_UNIT_WEAPON_CLASS_ANIMATIONS, sizeof(animation_graph_animation_index), NULL, format_weapon_class_animations, NULL)
{
	{ _field_short_block_index, "animation", &animation_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(unit_damage_animations, NUMBER_OF_DAMAGE_ANIMATIONS, sizeof(animation_graph_animation_index), NULL, NULL, NULL)
{
	{ _field_short_block_index, "animation^", &animation_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation_graph_weapon_class_block, MAXIMUM_WEAPON_CLASSES_PER_SEAT, sizeof(animation_graph_weapon_class), NULL, NULL, NULL)
{
	{ _field_old_string_id, "label^" },
	{ _field_old_string_id, "grip marker#the marker name on the weapon to which the hand is attached (leave blank to use origin)" },
	{ _field_old_string_id, "hand marker#the marker name on the unit to which the weapon is attached" },
	{ _field_struct, "aiming screen", &animation_aiming_screen_struct },
	FIELD_PAD(32),
	{ _field_block, "animations", &weapon_class_animation_block },
	{ _field_block, "ik points", &animation_graph_unit_seat_ik_point },
	{ _field_block, "weapon types", &animation_graph_weapon_type_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(unit_seat_animation_block, NUMBER_OF_UNIT_SEAT_ANIMATIONS, sizeof(animation_graph_animation_index), NULL, format_unit_seat_animations, NULL)
{
	{ _field_short_block_index, "animation", &animation_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(animation_graph_unit_seat_block, MAXIMUM_UNIT_SEATS_PER_GRAPH, sizeof(animation_graph_unit_seat), NULL, NULL, NULL)
{
	{ _field_old_string_id, "label^" },
	FIELD_EXPLANATION("looking screen bounds", ""),
	{ _field_struct, "aiming screen", &animation_aiming_screen_struct },
	FIELD_PAD(8),
	{ _field_block, "animations", &unit_seat_animation_block },
	{ _field_block, "ik points", &animation_graph_unit_seat_ik_point },
	{ _field_block, "weapons", &animation_graph_weapon_class_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(weapon_animation_block, NUMBER_OF_WEAPON_ANIMATIONS, sizeof(animation_graph_animation_index), NULL, format_weapon_animations, NULL)
{
	{ _field_short_block_index, "animation", &animation_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation_graph_weapon_animations_block, 1, sizeof(animation_graph_weapon_animations), NULL, NULL, NULL)
{
	FIELD_PAD(16),
	{ _field_block, "animations", &weapon_animation_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(first_person_weapon_block, NUMBER_OF_FIRST_PERSON_WEAPON_ANIMATIONS, sizeof(animation_graph_animation_index), NULL, format_first_person_weapon_animations, NULL)
{
	{ _field_short_block_index, "animation", &animation_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation_graph_first_person_weapon_animations_block, 1, sizeof(animation_graph_first_person_weapon_animations), NULL, NULL, NULL)
{
	FIELD_PAD(16),
	{ _field_block, "animations", &first_person_weapon_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(suspension_animation_block, MAXIMUM_NUMBER_OF_SUSPENSION_ANIMATIONS, sizeof(animation_graph_vehicle_suspension_animation), NULL, NULL, NULL)
{
	{ _field_short_integer, "mass point index" },
	{ _field_short_block_index, "animation^", &animation_block },
	{ _field_real, "full extension ground_depth" },
	{ _field_real, "full compression ground_depth" },
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

TAG_BLOCK(vehicle_animation_block, NUMBER_OF_VEHICLE_ANIMATIONS, sizeof(animation_graph_animation_index), NULL, format_vehicle_animations, NULL)
{
	{ _field_short_block_index, "animation", &animation_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation_graph_vehicle_animations_block, 1, sizeof(animation_graph_vehicle_animations), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("steering screen", ""),
	{ _field_struct, "aiming screen", &animation_aiming_screen_struct },
	FIELD_PAD(68),
	{ _field_block, "animations", &vehicle_animation_block },
	{ _field_block, "suspension animations", &suspension_animation_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(device_animation_block, NUMBER_OF_DEVICE_ANIMATIONS, sizeof(animation_graph_animation_index), NULL, format_device_animations, NULL)
{
	{ _field_short_block_index, "animation", &animation_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(device_animations, 1, sizeof(animation_graph_device_animations), NULL, NULL, NULL)
{
	FIELD_PAD(84),
	{ _field_block, "animations", &device_animation_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(animation_graph_node_joint_flags, NUMBER_OF_ANIMATION_GRAPH_NODE_FLAGS)
{
	"ball-socket",
	"hinge",
	"no movement"
};

GLOBAL_TAG_BLOCK(animation_graph_node_block, MAXIMUM_NODES_PER_MODEL, sizeof(animation_graph_node), NULL, NULL, NULL)
{
	{ _field_old_string_id, "name^" },
	{ _field_short_block_index, "next sibling node index*", &animation_graph_node_block },
	{ _field_short_block_index, "first child node index*", &animation_graph_node_block },
	{ _field_short_block_index, "parent node index*", &animation_graph_node_block },
	FIELD_PAD(2),
	{ _field_long_flags, "Node joint flags", &animation_graph_node_joint_flags },
	{ _field_real_vector3d, "base vector*" },
	{ _field_real, "vector range*" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_FLAGS(model_animations_flags, NUMBER_OF_ANIMATION_GRAPH_FLAGS)
{
	"compress all animations",
	"force idle compression",
	"inheritance completed flag...do not use",
	"use new animation system"
};

static TAG_REFERENCE_DEFINITION(model_animations_inherited_animation_graph_reference, MODEL_ANIMATION_GRAPH_TAG);

static TAG_DATA_DEFINITION(animation_graph_inheritance_remap_definition, 0, 0, MAXIMUM_NODES_PER_ANIMATION*UNSIGNED_CHAR_MAX, NULL, NULL); TAG_GROUP_FULL(model_animations, MODEL_ANIMATION_GRAPH_TAG, 4, sizeof(animation_graph), FLAG(_tag_group_is_game_critical_bit) | FLAG(_tag_group_can_be_reloaded_bit), NONE, postprocess_animation_graph_tag, postprocess_animation_graph, NULL, NULL, NULL)
{
	{ _field_block, "OBJECTS", &animation_graph_object_overlay },
	{ _field_block, "UNITS", &animation_graph_unit_seat_block },
	{ _field_block, "WEAPONS", &animation_graph_weapon_animations_block },
	{ _field_block, "VEHICLES", &animation_graph_vehicle_animations_block },
	{ _field_block, "DEVICES", &device_animations },
	{ _field_block, "UNIT DAMAGE", &unit_damage_animations },
	{ _field_block, "FIRST PERSON WEAPONS", &animation_graph_first_person_weapon_animations_block },
	{ _field_block, "sound references", &animation_graph_sound_reference_block },
	{ _field_real, "limp body node radius#0 uses 0.04 default" },
	{ _field_word_flags, "flags", &model_animations_flags },
	FIELD_PAD(2),
	{ _field_block, "nodes*", &animation_graph_node_block },
	{ _field_block, "animations*", &animation_block },
	{ _field_tag_reference, "inherited animation graph", &model_animations_inherited_animation_graph_reference },
	{ _field_data, "inherited animation graph nodes remap table", &animation_graph_inheritance_remap_definition },
	{ _field_long_integer, "node list checksum*" },
	{ _field_long_integer, "animation2_graph_index" },
	FIELD_PAD(40),
	FIELD_TERMINATOR
};

static char const *damage_type_string_entries[] =
{
	"s-ping",
	"h-ping",
	"s-kill",
	"h-kill"
};

string_list damage_type_strings = { NUMBEROF(damage_type_string_entries), damage_type_string_entries };

static char const *damage_direction_string_entries[] =
{
	"front",
	"left",
	"right",
	"back"
};

string_list damage_direction_strings = { NUMBEROF(damage_direction_string_entries), damage_direction_string_entries };

static char const *damage_part_string_entries[] =
{
	"gut",
	"chest",
	"head",
	"l-arm",
	"l-hand",
	"l-leg",
	"l-foot",
	"r-arm",
	"r-hand",
	"r-leg",
	"r-foot"
};

string_list damage_part_strings = { NUMBEROF(damage_part_string_entries), damage_part_string_entries };

static char const *weapon_type_animation_list_entries[] =
{
	"reload-1",
	"reload-2",
	"chamber-1",
	"chamber-2",
	"fire-1",
	"fire-2",
	"charged-1",
	"charged-2",
	"melee",
	"overheat"
};

animation_list weapon_type_animation_list = { NUMBEROF(weapon_type_animation_list_entries), weapon_type_animation_list_entries };

static char const *weapon_class_animation_list_entries[] =
{
	"idle",
	"gesture",
	"turn-left",
	"turn-right",
	"dive-front",
	"dive-back",
	"dive-left",
	"dive-right",
	"move-front",
	"move-back",
	"move-left",
	"move-right",
	"slide-front",
	"slide-back",
	"slide-left",
	"slide-right",
	"airborne",
	"land-soft",
	"land-hard",
	"unused",
	"throw-grenade",
	"disarm",
	"drop",
	"ready",
	"put-away",
	"aim-still",
	"aim-move",
	"surprise-front",
	"surprise-back",
	"berserk",
	"evade-left",
	"evade-right",
	"signal-move",
	"signal-attack",
	"warn",
	"stunned-front",
	"stunned-back",
	"stunned-left",
	"stunned-right",
	"melee",
	"celebrate",
	"panic",
	"melee-airborne",
	"flaming",
	"resurrect-front",
	"resurrect-back",
	"melee-continuous",
	"feeding",
	"leap-start",
	"leap-airborne",
	"leap-melee",
	"zapping",
	"board",
	"unused",
	"unused"
};

animation_list weapon_class_animation_list = { NUMBEROF(weapon_class_animation_list_entries), weapon_class_animation_list_entries };

static char const *unit_seat_animation_list_entries[] =
{
	"airborne-dead",
	"landing-dead",
	"acc-front-back",
	"acc-left-right",
	"acc-up-down",
	"push",
	"twist",
	"enter",
	"exit",
	"look",
	"talk",
	"emotions",
	"ejection",
	"user0",
	"user1",
	"user2",
	"user3",
	"user4",
	"user5",
	"user6",
	"user7",
	"user8",
	"user9",
	"flying-front",
	"flying-back",
	"flying-left",
	"flying-right",
	"opening",
	"closing",
	"hovering"
};

animation_list unit_seat_animation_list = { NUMBEROF(unit_seat_animation_list_entries), unit_seat_animation_list_entries };

static char const *first_person_weapon_animation_list_entries[] =
{
	"idle",
	"posing",
	"fire-1",
	"moving",
	"overlays",
	"light-off",
	"light-on",
	"reload-empty",
	"reload-full",
	"overheated",
	"ready",
	"put-away",
	"overcharged",
	"melee",
	"fire-2",
	"overcharged-jitter",
	"throw-grenade",
	"ammunition",
	"misfire-1",
	"misfire-2",
	"throw-overheated",
	"overheating",
	"overheating-again",
	"enter",
	"exit-empty",
	"exit-full",
	"o-h-exit",
	"o-h-s-enter",
	"melee-1stHit",
	"melee-1stHit2Idle",
	"melee-2ndHit",
	"melee-2ndHit2Idle",
	"melee-3rdHit"
};

animation_list first_person_weapon_animation_list = { NUMBEROF(first_person_weapon_animation_list_entries), first_person_weapon_animation_list_entries };

static char const *weapon_animation_list_entries[] =
{
	"idle",
	"ready",
	"put-away",
	"reload-1",
	"reload-2",
	"chamber-1",
	"chamber-2",
	"charged-1",
	"charged-2",
	"fire-1",
	"fire-2"
};

animation_list weapon_animation_list = { NUMBEROF(weapon_animation_list_entries), weapon_animation_list_entries };

static char const *vehicle_animation_list_entries[] =
{
	"steering",
	"roll",
	"throttle",
	"velocity",
	"braking",
	"ground-speed",
	"occupied",
	"unoccupied"
};

animation_list vehicle_animation_list = { NUMBEROF(vehicle_animation_list_entries), vehicle_animation_list_entries };

static char const *device_animation_list_entries[] =
{
	"position",
	"power"
};

animation_list device_animation_list = { NUMBEROF(device_animation_list_entries), device_animation_list_entries };

#endif // TAG_BUILD

/* ---------- code */

#ifdef TAG_BUILD

static void byte_swap_frame_info(animation *animation, void *data, long size)
{
	byte_swap_definition *definition;

	/* an original bug: this is never true */
	if (animation->frame_info_type < 0 && animation->frame_info_type >= NUMBER_OF_ANIMATION_FRAME_INFO_TYPES)
	{
		animation->frame_info_type = _animation_frame_info_none;
	}

	definition = animation_frame_info_bs_definitions[animation->frame_info_type];

	if (size == animation->frame_count * definition->size)
	{
		byte_swap_data(definition, data, animation->frame_count);
	}
	else
	{
		error(_error_silent, "animation frame info has incorrect size (%d) count was (%d) byte swap (%d)", size, animation->frame_count, definition->size);
		animation->frame_count = 0;
	}
}

static void byte_swap_animation_frame_data(animation *animation, void *data, long size)
{
	short frame_index;

	match_assert(THIS_FILE, 185, animation);
	match_assert(THIS_FILE, 186, data);

	if (!TEST_FLAG(animation->flags, _animation_compressed_bit) && size != animation->frame_count * animation->frame_size)
	{
		error(_error_silent, "animation frame data has incorrect size.");
		animation->frame_count = 0;
	}

	for (frame_index = 0; frame_index < animation->frame_count; frame_index++)
	{
		byte *frame_data = (byte *)data + frame_index * animation->frame_size;
		byte *node_data = frame_data;
		short node_index;

		for (node_index = 0; node_index < animation->node_count; node_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(animation->nodes_with_rotation_flags, node_index))
			{
				byte_swap_data(&animation_node_rotation_bs_definition, node_data, 1);
				node_data += sizeof(compressed_quaternion_8byte);
			}

			if (BIT_VECTOR_TEST_FLAG(animation->nodes_with_translation_flags, node_index))
			{
				byte_swap_data(&animation_node_translation_bs_definition, node_data, 1);
				node_data += sizeof(real_point3d);
			}

			if (BIT_VECTOR_TEST_FLAG(animation->nodes_with_scale_flags, node_index))
			{
				byte_swap_data(&animation_node_scale_bs_definition, node_data, 1);
				node_data += sizeof(real);
			}
		}

		if (node_data != frame_data + animation->frame_size)
		{
			error(_error_silent, "animation frame data has incorrect size.");
			animation->frame_count = 0;
		}
	}
}

/* the default data has what the frames do not have */
static void byte_swap_animation_default_data(animation *animation, void *data, long size)
{
	byte *node_data = (byte *)data;
	short node_index;

	match_assert(THIS_FILE, 241, animation);
	match_assert(THIS_FILE, 242, data);

	for (node_index = 0; node_index < animation->node_count; node_index++)
	{
		if (!BIT_VECTOR_TEST_FLAG(animation->nodes_with_rotation_flags, node_index))
		{
			byte_swap_data(&animation_node_rotation_bs_definition, node_data, 1);
			node_data += sizeof(compressed_quaternion_8byte);
		}

		if (!BIT_VECTOR_TEST_FLAG(animation->nodes_with_translation_flags, node_index))
		{
			byte_swap_data(&animation_node_translation_bs_definition, node_data, 1);
			node_data += sizeof(real_point3d);
		}

		if (!BIT_VECTOR_TEST_FLAG(animation->nodes_with_scale_flags, node_index))
		{
			byte_swap_data(&animation_node_scale_bs_definition, node_data, 1);
			node_data += sizeof(real);
		}
	}

	if (node_data != (byte *)data + size)
	{
		error(_error_silent, "animation default data has incorrect size.");
		animation->frame_count = 0;
	}
}

long equalize_tag_blocks(tag_block *block0, tag_block *block1)
{
	if (block0->count > block1->count)
	{
		tag_block_resize(block1, block0->count);
	}
	else
	{
		tag_block_resize(block0, block1->count);
	}

	return block0->count;
}

bool postprocess_animation_graph_tag(long tag_index, bool for_editing)
{
	animation_graph *graph = animation_graph_definition_get(tag_index);
	char const *name = tag_get_name(tag_index);

	if (!for_editing && graph->inherited_animation_graph.index != NONE)
	{
		animation_graph_node *inherited_nodes[MAXIMUM_NODES_PER_ANIMATION];
		animation_graph *inherited_graph = animation_graph_definition_get(graph->inherited_animation_graph.index);
		long inherited_node_count = inherited_graph->inherited_animation_graph.index != NONE ? inherited_graph->inherited_animation_graph_nodes_remap_table.size : inherited_graph->nodes.count;
		byte *remap_table;
		short inherited_node_index;

		for (inherited_node_index = 0; inherited_node_index < inherited_node_count; inherited_node_index++)
		{
			if (inherited_node_index < inherited_graph->nodes.count)
			{
				inherited_nodes[inherited_node_index] = TAG_BLOCK_GET_ELEMENT(&inherited_graph->nodes, inherited_node_index, animation_graph_node);
			}
			else
			{
				long node_index = ((byte *)graph->inherited_animation_graph_nodes_remap_table.address)[inherited_node_index];
				long parent_graph_index = animation_graph_definition_get(graph->inherited_animation_graph.index)->inherited_animation_graph.index;

				while (parent_graph_index != NONE)
				{
					animation_graph *parent_graph = animation_graph_definition_get(parent_graph_index);

					/* an original bug: the comparison is the wrong way round */
					if (node_index < parent_graph->nodes.count)
					{
						node_index = ((byte *)parent_graph->inherited_animation_graph_nodes_remap_table.address)[node_index];
					}
					else
					{
						inherited_nodes[inherited_node_index] = TAG_BLOCK_GET_ELEMENT(&parent_graph->nodes, node_index, animation_graph_node);
					}

					parent_graph_index = parent_graph->inherited_animation_graph.index;
				}
			}
		}

		tag_data_resize(&graph->inherited_animation_graph_nodes_remap_table, inherited_node_count);
		remap_table = (byte *)graph->inherited_animation_graph_nodes_remap_table.address;

		for (inherited_node_index = 0; inherited_node_index < inherited_node_count; inherited_node_index++)
		{
			bool found = false;
			short node_index;

			for (node_index = 0; node_index < graph->nodes.count; node_index++)
			{
				animation_graph_node *node = TAG_BLOCK_GET_ELEMENT(&graph->nodes, node_index, animation_graph_node);

				if (node->name.is_string(inherited_nodes[inherited_node_index]->name.get_string()))
				{
					remap_table[inherited_node_index] = (byte)node_index;
					found = true;
					break;
				}
			}

			if (!found)
			{
				remap_table[inherited_node_index] = (byte)NONE;
			}
		}
	}

	SET_FLAG(graph->flags, _animation_graph_inheritance_completed_bit, true);
	graph->animation2_graph_index = NONE;

	if (!for_editing)
	{
		c_animation2_graph_definition *animation2_graph;
		long seat_index;

		for (seat_index = 0; seat_index < graph->unit_seats.count; seat_index++)
		{
			animation_graph_unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&graph->unit_seats, seat_index, animation_graph_unit_seat);
			long weapon_class_index;

			for (weapon_class_index = 0; weapon_class_index < seat->weapon_classes.count; weapon_class_index++)
			{
				animation_graph_weapon_class *weapon_class = TAG_BLOCK_GET_ELEMENT(&seat->weapon_classes, weapon_class_index, animation_graph_weapon_class);
				long weapon_type_index;

				for (weapon_type_index = 0; weapon_type_index < weapon_class->weapon_types.count; weapon_type_index++)
				{
					animation_graph_weapon_type *weapon_type = TAG_BLOCK_GET_ELEMENT(&weapon_class->weapon_types, weapon_type_index, animation_graph_weapon_type);

					if (!weapon_type->label.get_string()[0])
					{
						weapon_type->label.set_string(weapon_class->label.get_string());
					}
				}
			}
		}

		graph->animation2_graph_index = tag_load(ANIMATION2_GRAPH_DEFINITION_TAG, name, 0);
		animation2_graph = animation_graph_get_animation2_graph(graph);

		if (!animation2_graph)
		{
			error(_error_immediate, "%s does not have an animation2_graph tag file matching the model_animations tag file.  Create the empty file please!", name);
		}

		animation2_graph->clear();
		animation2_graph->copy_legacy_animation_graph(graph);
	}

	return true;
}

#endif // TAG_BUILD

void *animation_get_frame_data(animation const *animation, short frame_index)
{
	bool compressed = TEST_FLAG(animation->flags, _animation_compressed_bit) && hs_model_animation_compression_enabled;
	byte *data = (byte *)tag_data_get_pointer(&animation->data, 0, 0);

	match_assert(THIS_FILE, 1665, animation);
	match_assert(THIS_FILE, 1666, frame_index>=0 && frame_index<animation->frame_count);

	if (compressed)
	{
		data += animation->compressed_data_offset;
	}
	else
	{
		data += frame_index * animation->frame_size;
	}

	return data;
}

void *animation_get_frame_info(animation const *animation, short frame_index, short size)
{
	match_assert(THIS_FILE, 1686, frame_index>=0 && frame_index<animation->frame_count);

	return tag_data_get_pointer(&animation->frame_info, frame_index * size, size);
}

#ifdef TAG_BUILD

char *animation_list_get_string(animation_list const *list, short index)
{
	char const *string;

	match_assert(THIS_FILE, 1701, list);
	match_assert(THIS_FILE, 1702, index >= 0);
	match_assert(THIS_FILE, 1703, index < list->count);

	string = list->names[index];

	return (char *)(string ? string : "#<invalid>");
}

#endif // TAG_BUILD

animation *animation_graph_get_animation(animation_graph const *animation_graph, short animation_index)
{
	match_assert(THIS_FILE, 1752, animation_graph != NULL);

	animation *result = NULL;

	if (animation_index != NONE)
	{
		match_assert(THIS_FILE, 1761, animation_index >= 0);
		match_assert(THIS_FILE, 1762, animation_index < animation_graph->animations.count);

		result = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, animation_index, animation);
	}

	return result;
}

#ifdef TAG_BUILD

animation_graph_unit_seat *find_seat(animation_graph *graph, char const *name)
{
	animation_graph_unit_seat *seat = NULL;
	char label[128];
	short index = NONE;
	short element_index;

	strcpy(label, name);
	string_id_convert_string(label);

	for (element_index = 0; element_index < graph->unit_seats.count; element_index++)
	{
		animation_graph_unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&graph->unit_seats, element_index, animation_graph_unit_seat);

		if (seat->label.is_string(label))
		{
			index = element_index;
			break;
		}
	}

	if (index != NONE)
	{
		seat = TAG_BLOCK_GET_ELEMENT(&graph->unit_seats, index, animation_graph_unit_seat);
	}

	return seat;
}

animation_graph_unit_seat *find_or_add_seat(animation_graph *graph, char const *name, bool *added)
{
	char label[128];
	short index = NONE;
	short element_index;

	strcpy(label, name);
	string_id_convert_string(label);

	for (element_index = 0; element_index < graph->unit_seats.count; element_index++)
	{
		animation_graph_unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&graph->unit_seats, element_index, animation_graph_unit_seat);

		if (seat->label.is_string(label))
		{
			index = element_index;
			break;
		}
	}

	if (index == NONE)
	{
		animation_graph_unit_seat *seat;

		if (added)
		{
			*added = true;
		}

		index = (short)tag_block_add_element(&graph->unit_seats);
		seat = TAG_BLOCK_GET_ELEMENT(&graph->unit_seats, index, animation_graph_unit_seat);
		seat->label.set_string(label);
	}
	else if (added)
	{
		*added = false;
	}

	return TAG_BLOCK_GET_ELEMENT(&graph->unit_seats, index, animation_graph_unit_seat);
}

animation_graph_weapon_class *find_weapon_class(animation_graph_unit_seat *seat, char const *name)
{
	animation_graph_weapon_class *weapon_class = NULL;
	char label[128];
	short index = NONE;
	short element_index;

	strcpy(label, name);
	string_id_convert_string(label);

	for (element_index = 0; element_index < seat->weapon_classes.count; element_index++)
	{
		animation_graph_weapon_class *weapon_class = TAG_BLOCK_GET_ELEMENT(&seat->weapon_classes, element_index, animation_graph_weapon_class);

		if (weapon_class->label.is_string(label))
		{
			index = element_index;
			break;
		}
	}

	if (index != NONE)
	{
		weapon_class = TAG_BLOCK_GET_ELEMENT(&seat->weapon_classes, index, animation_graph_weapon_class);
	}

	return weapon_class;
}

animation_graph_weapon_class *find_or_add_weapon_class(animation_graph_unit_seat *seat, char const *name, bool *added)
{
	char label[128];
	short index = NONE;
	short element_index;

	strcpy(label, name);
	string_id_convert_string(label);

	for (element_index = 0; element_index < seat->weapon_classes.count; element_index++)
	{
		animation_graph_weapon_class *weapon_class = TAG_BLOCK_GET_ELEMENT(&seat->weapon_classes, element_index, animation_graph_weapon_class);

		if (weapon_class->label.is_string(label))
		{
			index = element_index;
			break;
		}
	}

	if (index == NONE)
	{
		animation_graph_weapon_class *weapon_class;

		if (added)
		{
			*added = true;
		}

		index = (short)tag_block_add_element(&seat->weapon_classes);
		weapon_class = TAG_BLOCK_GET_ELEMENT(&seat->weapon_classes, index, animation_graph_weapon_class);
		weapon_class->label.set_string(label);
	}
	else if (added)
	{
		*added = false;
	}

	return TAG_BLOCK_GET_ELEMENT(&seat->weapon_classes, index, animation_graph_weapon_class);
}

animation_graph_weapon_type *find_weapon_type(animation_graph_weapon_class *weapon_class, char const *name)
{
	animation_graph_weapon_type *weapon_type = NULL;
	char label[128];
	short index = NONE;
	short element_index;

	strcpy(label, name);
	string_id_convert_string(label);

	for (element_index = 0; element_index < weapon_class->weapon_types.count; element_index++)
	{
		animation_graph_weapon_type *weapon_type = TAG_BLOCK_GET_ELEMENT(&weapon_class->weapon_types, element_index, animation_graph_weapon_type);

		if (weapon_type->label.is_string(label))
		{
			index = element_index;
			break;
		}
	}

	if (index != NONE)
	{
		weapon_type = TAG_BLOCK_GET_ELEMENT(&weapon_class->weapon_types, index, animation_graph_weapon_type);
	}

	return weapon_type;
}

animation_graph_weapon_type *find_or_add_weapon_type(animation_graph_weapon_class *weapon_class, char const *name, bool *added)
{
	char label[128];
	short index = NONE;
	short element_index;

	strcpy(label, name);
	string_id_convert_string(label);

	for (element_index = 0; element_index < weapon_class->weapon_types.count; element_index++)
	{
		animation_graph_weapon_type *weapon_type = TAG_BLOCK_GET_ELEMENT(&weapon_class->weapon_types, element_index, animation_graph_weapon_type);

		if (weapon_type->label.is_string(label))
		{
			index = element_index;
			break;
		}
	}

	if (index == NONE)
	{
		animation_graph_weapon_type *weapon_type;

		if (added)
		{
			*added = true;
		}

		index = (short)tag_block_add_element(&weapon_class->weapon_types);
		weapon_type = TAG_BLOCK_GET_ELEMENT(&weapon_class->weapon_types, index, animation_graph_weapon_type);
		weapon_type->label.set_string(label);
	}
	else if (added)
	{
		*added = false;
	}

	return TAG_BLOCK_GET_ELEMENT(&weapon_class->weapon_types, index, animation_graph_weapon_type);
}

static bool postprocess_animation_graph(long tag_index, animation_graph *animation_graph, bool for_editing)
{
	if (!for_editing)
	{
		short animation_index;

		for (animation_index = 0; animation_index < animation_graph->animations.count; animation_index++)
		{
			animation_graph_get_animation(animation_graph, animation_index)->runtime_parent_animation_index = NONE;
		}

		for (animation_index = 0; animation_index < animation_graph->animations.count; animation_index++)
		{
			animation *first_animation = animation_graph_get_animation(animation_graph, animation_index);

			if (first_animation->runtime_parent_animation_index == NONE)
			{
				real total_weight = 0.0f;
				real accumulated_weight;
				short next_animation_index;

				for (next_animation_index = animation_index; next_animation_index != NONE; )
				{
					animation *next_animation = animation_graph_get_animation(animation_graph, next_animation_index);

					if (next_animation->runtime_parent_animation_index != NONE)
					{
						first_animation->next_animation_index = NONE;
						total_weight = (real)fabs(first_animation->weight);
						break;
					}

					total_weight += ANIMATION_WEIGHT(next_animation);
					next_animation->runtime_parent_animation_index = animation_index;
					next_animation_index = next_animation->next_animation_index;
				}

				if (total_weight == 0.0f)
				{
					total_weight = 1.0f;
				}

				accumulated_weight = 0.0f;

				for (next_animation_index = animation_index; next_animation_index != NONE; )
				{
					animation *next_animation = animation_graph_get_animation(animation_graph, next_animation_index);

					accumulated_weight += ANIMATION_WEIGHT(next_animation);
					next_animation->runtime_normalized_weight = (1.0f / total_weight) * accumulated_weight;
					next_animation_index = next_animation->next_animation_index;
				}
			}
		}

		if (animation_graph->sound_references.count == 0)
		{
			for (animation_index = 0; animation_index < animation_graph->animations.count; animation_index++)
			{
				animation_graph_get_animation(animation_graph, animation_index)->sound_index = NONE;
			}
		}
	}

	return true;
}

static bool postprocess_animation(long tag_index, animation *animation, bool for_editing)
{
	return true;
}

static char *format_weapon_animations(long tag_index, tag_block *block, long element_index, char *string)
{
	strcpy(string, animation_list_get_string(&weapon_animation_list, (short)element_index));

	return string;
}

static char *format_device_animations(long tag_index, tag_block *block, long element_index, char *string)
{
	strcpy(string, animation_list_get_string(&device_animation_list, (short)element_index));

	return string;
}

static char *format_vehicle_animations(long tag_index, tag_block *block, long element_index, char *string)
{
	strcpy(string, animation_list_get_string(&vehicle_animation_list, (short)element_index));

	return string;
}

static char *format_unit_seat_animations(long tag_index, tag_block *block, long element_index, char *string)
{
	strcpy(string, animation_list_get_string(&unit_seat_animation_list, (short)element_index));

	return string;
}

static char *format_weapon_class_animations(long tag_index, tag_block *block, long element_index, char *string)
{
	strcpy(string, animation_list_get_string(&weapon_class_animation_list, (short)element_index));

	return string;
}

static char *format_weapon_type_animations(long tag_index, tag_block *block, long element_index, char *string)
{
	strcpy(string, animation_list_get_string(&weapon_type_animation_list, (short)element_index));

	return string;
}

static char *format_first_person_weapon_animations(long tag_index, tag_block *block, long element_index, char *string)
{
	strcpy(string, animation_list_get_string(&first_person_weapon_animation_list, (short)element_index));

	return string;
}

#endif // TAG_BUILD
