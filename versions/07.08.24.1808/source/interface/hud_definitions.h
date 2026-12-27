#ifndef __HUD_DEFINITIONS_H__
#define __HUD_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define HUD_GLOBALS_DEFINITION_TAG 'hudg'
#ifdef TAG_BUILD
#define HUD_NUMBER_DEFINITION_TAG 'hud#'

enum
{
	_hud_draw_flashing_bit = 0,
	_hud_draw_disabled_bit,
	_hud_draw_in_multiplayer_bit,
	NUMBER_OF_HUD_DRAW_FLAGS,
};

enum
{
	MAXIMUM_NUMBER_OF_HUD_SOUNDS = 12,
	MAXIMUM_NUMBER_OF_WAYPOINTS = 16,
	MAXIMUM_NUMBER_OF_HUD_DECIMAL_DIGITS = 4,
	MAXIMUM_NUMBER_OF_HUD_SCREEN_EFFECTS = 1,
	MAXIMUM_NUMBER_OF_MULTITEXTURE_OVERLAYS = 30,
	MAXIMUM_NUMBER_OF_MULTITEXTURE_OVERLAY_EFFECTORS = 30,
};
#endif

enum
{
	_hud_top_left = 0,
	_hud_top_right,
	_hud_bottom_left,
	_hud_bottom_right,
	_hud_center,
	_hud_crosshair,
	NUMBER_OF_HUD_ANCHORS,
};

enum
{
	_waypoint_on_screen = 0,
	_waypoint_off_screen,
	_waypoint_occluded,
	NUMBER_OF_WAYPOINT_TYPES,
};

#ifdef TAG_BUILD
enum
{
	_hud_waypoint_dont_rotate_offscreen,
	NUMBER_OF_WAYPOINT_FLAGS,
};

enum
{
	_hud_number_show_all_leading_zeros_bit,
	_hud_number_show_only_when_zoomed,
	_hud_number_show_trailing_m,
	NUMBER_OF_HUD_NUMBER_FLAGS,
};
#endif

enum
{
	_hud_flash_reverse_colors_bit = 0,
	NUMBER_OF_HUD_FLASH_FLAGS,
};

#ifdef TAG_BUILD
enum
{
	_hud_icon_use_text_bit = 0,
	_hud_icon_use_color_bit,
	_hud_icon_absolute_width_bit,
	NUMBER_OF_ICON_FLAGS,
};

enum
{
	_hud_dont_scale_offset_bit = 0,
	_hud_dont_scale_size_bit,
	NUMBER_OF_HUD_SCALING_FLAGS,
};

enum
{
	_hud_number_decimal_index = 10,
	_hud_number_colon_index,
	_hud_number_negative_sign_index,
	_hud_number_meters_index,
	_hud_number_kilometers_index,
};

enum
{
	_hud_meter_switch_color_on_state_change = 0,
	_hud_meter_interpolates_between_min_max_bit,
	_hud_meter_interpolate_in_hsv_space_bit,
	_hud_meter_interpolate_along_farthest_hue_path_bit,
	_hud_meter_invert_interpolation_value_bit,
	NUMBER_OF_HUD_METER_FLAGS,
};

enum
{
	_hud_multitexture_overlay_effector_type_tint = 0,
	_hud_multitexture_overlay_effector_type_horizontal_offset,
	_hud_multitexture_overlay_effector_type_vertical_offset,
	_hud_multitexture_overlay_effector_type_alpha,
	NUMBER_OF_HUD_MULTITEXTURE_OVERLAY_EFFECTOR_TYPES,
};

enum
{
	_hud_multitexture_overlay_effector_destination_geometry_offset = 0,
	_hud_multitexture_overlay_effector_destination_primary_map,
	_hud_multitexture_overlay_effector_destination_secondary_map,
	_hud_multitexture_overlay_effector_destination_tertiary_map,
	NUMBER_OF_HUD_MULTITEXTURE_OVERLAY_EFFECTOR_DESTINATIONS,
};

enum
{
	_hud_multitexture_overlay_effector_source_player_pitch = 0,
	_hud_multitexture_overlay_effector_source_player_pitch_tangent,
	_hud_multitexture_overlay_effector_source_player_yaw,
	_hud_multitexture_overlay_effector_source_weapon_ammo_loaded,
	_hud_multitexture_overlay_effector_source_weapon_ammo_total,
	_hud_multitexture_overlay_effector_source_weapon_heat,
	_hud_multitexture_overlay_effector_source_explicit,
	_hud_multitexture_overlay_effector_source_zoom_level,
	NUMBER_OF_HUD_MULTITEXTURE_OVERLAY_EFFECTOR_SOURCES,
};

enum
{
	_hud_multitexture_overlay_hud_element_blend_function_add = 0,
	_hud_multitexture_overlay_hud_element_blend_function_subtract,
	_hud_multitexture_overlay_hud_element_blend_function_multiply,
	_hud_multitexture_overlay_hud_element_blend_function_multiply2x,
	_hud_multitexture_overlay_hud_element_blend_function_dot,
	NUMBER_OF_HUD_MULTITEXTURE_OVERLAY_BLEND_MODES,
};

enum
{
	_hud_multitexture_overlay_anchor_texture = 0,
	_hud_multitexture_overlay_anchor_screen,
	NUMBER_OF_HUD_MULTITEXTURE_OVERLAY_ANCHORS,
};

enum
{
	_hud_multitexture_overlay_wrap_mode_clamp = 0,
	_hud_multitexture_overlay_wrap_mode_wrap,
	NUMBER_OF_HUD_MULTITEXTURE_OVERLAY_WRAP_MODES,
};
#endif

enum
{
	_hud_blip_type_medium = 0,
	_hud_blip_type_small,
	_hud_blip_type_large,
	NUMBER_OF_HUD_BLIP_TYPES,
};

/* ---------- macros */

#ifdef TAG_BUILD
#define hud_globals_definition_get(index) ((hud_globals_definition *)tag_get(HUD_GLOBALS_DEFINITION_TAG, (index)))
#define hud_number_definition_get(index) ((hud_number_definition *)tag_get(HUD_NUMBER_DEFINITION_TAG, (index)))
#endif

#ifdef TAG_BUILD
/* the fields of the structures that several definitions share */

#define HUD_ABSOLUTE_PLACEMENT_FIELDS \
	{ _field_enum, "anchor", &global_hud_anchor_enum_definition }, \
	FIELD_PAD(2), \
	FIELD_PAD(32)

#define HUD_PLACEMENT_FIELDS \
	{ _field_point2d, "anchor offset" }, \
	{ _field_real, "width scale" }, \
	{ _field_real, "height scale" }, \
	{ _field_word_flags, "scaling flags", &global_hud_scaling_flags_definition }, \
	FIELD_PAD(2), \
	FIELD_PAD(20)

#define HUD_COLOR_FIELDS \
	{ _field_argb_color, "default color" }, \
	{ _field_argb_color, "flashing color" }, \
	{ _field_real, "flash period" }, \
	{ _field_real, "flash delay#time between flashes" }, \
	{ _field_short_integer, "number of flashes" }, \
	{ _field_word_flags, "flash flags", &global_hud_flash_flags_definition }, \
	{ _field_real, "flash length#time of each flash" }, \
	{ _field_argb_color, "disabled color" }

#define STATIC_HUD_ELEMENT_FIELDS \
	HUD_PLACEMENT_FIELDS, \
	{ _field_tag_reference, "interface bitmap", &global_bitmap_reference }, \
	HUD_COLOR_FIELDS, \
	FIELD_PAD(4), \
	{ _field_short_integer, "sequence index" }, \
	FIELD_PAD(2), \
	{ _field_block, "multitex overlay", &global_hud_multitexture_overlay_definition }, \
	FIELD_PAD(4)

#define METER_HUD_ELEMENT_FIELDS \
	HUD_PLACEMENT_FIELDS, \
	{ _field_tag_reference, "meter bitmap", &global_bitmap_reference }, \
	{ _field_rgb_color, "color at meter minimum" }, \
	{ _field_rgb_color, "color at meter maximum" }, \
	{ _field_rgb_color, "flash color" }, \
	{ _field_argb_color, "empty color" }, \
	{ _field_byte_flags, "flags", &global_hud_meter_flags_definition }, \
	{ _field_char_integer, "minumum meter value" }, \
	{ _field_short_integer, "sequence index" }, \
	{ _field_char_integer, "alpha multiplier" }, \
	{ _field_char_integer, "alpha bias" }, \
	{ _field_short_integer, "value scale#used for non-integral values, i.e. health and shields" }, \
	{ _field_real, "opacity" }, \
	{ _field_real, "translucency" }, \
	{ _field_argb_color, "disabled color" }, \
	{ _field_block, "", &g_null_block }, \
	FIELD_PAD(4)

#define NUMBER_HUD_ELEMENT_FIELDS \
	HUD_PLACEMENT_FIELDS, \
	HUD_COLOR_FIELDS, \
	FIELD_PAD(4), \
	{ _field_char_integer, "maximum number of digits" }, \
	{ _field_byte_flags, "flags", &global_hud_number_flags_definition }, \
	{ _field_char_integer, "number of fractional digits" }, \
	FIELD_PAD(1), \
	FIELD_PAD(12)

#define ICON_HUD_ELEMENT_FIELDS \
	{ _field_short_integer, "sequence index#sequence index into the global hud icon bitmap" }, \
	{ _field_short_integer, "width offset#extra spacing beyond bitmap width for text alignment" }, \
	{ _field_point2d, "offset from reference corner" }, \
	{ _field_argb_color, "override icon color" }, \
	{ _field_char_integer, "frame rate [0,30]" }, \
	{ _field_byte_flags, "flags", &global_hud_icon_flags_definition }, \
	{ _field_short_integer, "text index" }
#endif

/* ---------- types */

struct hud_waypoint_arrow
{
	char name[32];
	long unused0[2];
	pixel32 color;
	real opacity;
	real fade;
	short sequence_indices[NUMBER_OF_WAYPOINT_TYPES];
	short pad;
	long unused1[4];
	unsigned long flags;
	long unused2[6];
};

struct hud_absolute_placement_definition
{
	short corner;
	short pad;
	long unused[8];
};

struct hud_placement_definition
{
	point2d offset;
	real_vector2d scale;
	short multiplayer_scaling_flags;
	short pad;
	long unused0[5];
};

struct icon_hud_element_definition
{
	short sequence_index;
	short width_offset;
	point2d offset;
	pixel32 color;
	char frame_rate;
	byte flags;
	short text_index;
};

struct hud_color_definition
{
	pixel32 color;
	pixel32 flash_color;
	real flash_period;
	real flash_delay;
	short number_of_flashes;
	word flash_flags;
	real flash_length;
	pixel32 disabled_color;
	union
	{
		long unused;
		struct
		{
			short up_ticks;
			short fade_ticks;
		} objective;
	} custom;
};

struct hud_messaging_parameters_definition
{
	hud_absolute_placement_definition absolute_placement;
	hud_placement_definition placement;
	tag_reference single_player_font;
	tag_reference multi_player_font;
	real up_time;
	real fade_time;
	real_argb_color state_color;
	real_argb_color text_color;
	real spacing;
	tag_reference hud_item_messages;
	tag_reference messaging_icons;
	tag_reference alternate_icon_text;
	tag_block button_icons; /* icon_hud_element_definition */
	hud_color_definition color;
	tag_reference hud_messages;
	hud_color_definition objective_color;
};

struct hud_waypoint_definition
{
	real top_offset;
	real bottom_offset;
	real left_offset;
	real right_offset;
	long unused0[8];
	tag_reference arrow_bitmap;
	tag_block arrows; /* hud_waypoint_arrow */
	long unused1[20];
};

struct hud_defaults_definition
{
	long unused0[4];
	real motion_sensor_range;
	real motion_sensor_velocity_sensitivity;
	real motion_sensor_scale;
	rectangle2d default_title_bounds;
	long unused[11];
};

struct hud_damage_indicators_definition
{
	short top_offset;
	short bottom_offset;
	short left_offset;
	short right_offset;
	long unused[8];
	tag_reference indicator_bitmap;
	short sequence_index;
	short multiplayer_sequence_index;
	pixel32 color;
	long unused2[4];
};

struct hud_timer_definition
{
	hud_color_definition color;
	hud_color_definition time_up_color;
	long unused[10];
};

#ifdef TAG_BUILD
struct sound_hud_element_definition
{
	tag_reference sound;
	long type_flags;
	real scale;
	long unused[3];
	byte pad0;
	byte pad[3];
	long unused2[4];
};
#endif

struct static_hud_element_definition
{
	hud_placement_definition placement;
	tag_reference interface_bitmap;
	hud_color_definition colors;
	short sequence_index;
	short pad;
	tag_block multitexture_overlays; /* multitexture_overlay_hud_element_definition */
	long unused0[1];
};

struct meter_hud_element_definition
{
	hud_placement_definition placement;
	tag_reference meter_bitmap;
	pixel32 min_color;
	pixel32 max_color;
	pixel32 flash_color;
	pixel32 empty_color;
	byte meter_flags;
	byte minimum_value;
	short sequence_index;
	byte alpha_multiplier;
	byte alpha_bias;
	short value_scale;
	real opacity;
	real fade;
	pixel32 disabled_color;
	tag_block multitexture_overlays; /* multitexture_overlay_hud_element_definition */
	long unused0[1];
};

struct number_hud_element_definition
{
	hud_placement_definition placement;
	hud_color_definition colors;
	char digits;
	byte number_flags;
	char fractional_digits;
	byte pad;
	long unused1[3];
};

#ifdef TAG_BUILD
struct hud_number_definition
{
	tag_reference number_bitmap; /* bitmap_group */
	char character_width;
	char screen_width;
	char x_offset;
	char y_offset;
	char decimal_point_width;
	char colon_width;
	word pad;
	long unused[19];
};

struct multitexture_overlay_hud_element_effector_definition
{
	long unused1[16];
	short destination_type;
	short destination;
	short source;
	word pad1;
	real in_bounds[2];
	real out_bounds[2];
	long unused2[16];
	real_rgb_color tint_color_lower_bounds;
	real_rgb_color tint_color_upper_bounds;
	short periodic_function;
	word pad2;
	real periodic_function_period;
	real periodic_function_phase;
	long unused3[8];
};

struct multitexture_overlay_hud_element_definition
{
	word flags;
	short type;
	short framebuffer_blend_function;
	word pad1;
	long unused1[8];
	word map_flags[3];
	short map_blending_function[2];
	word pad2;
	real_vector2d map_scale[3];
	real_vector2d map_offset[3];
	tag_reference map[3]; /* bitmap_group */
	short map_clamp[3];
	word pad3;
	long unused2[46];
	tag_block functions; /* multitexture_overlay_hud_element_effector_definition */
	long unused3[32];
};
#endif

struct hud_multiplayer_parameters_definition
{
	real hud_scale;
	long unused[64];
};

struct hud_globals_definition
{
	hud_messaging_parameters_definition messaging;
	hud_waypoint_definition waypoint;
	hud_multiplayer_parameters_definition multiplayer;
	hud_defaults_definition defaults;
	hud_damage_indicators_definition damage_indicators;
	hud_timer_definition timer_definition;
	tag_reference carnage_report_bitmap;
	short loading_begin_index;
	short loading_end_index;
	short checkpoint_begin_index;
	short checkpoint_end_index;
	tag_reference checkpoint_sound;
	long unused2[24];
	tag_reference hud_strings;
	tag_block dashlights; /* s_new_hud_dashlight_definition */
	tag_block waypoint_arrows; /* s_new_hud_waypoint_arrow_definition */
	tag_block waypoints; /* s_new_hud_waypoint_definition */
	tag_block sounds; /* new_hud_sound_element_definition */
	tag_block player_training_data; /* s_player_training_entry_data */
	tag_reference primary_message_sound;
	tag_reference secondary_message_sound;
	string_id boot_griefer_string;
	string_id cannot_boot_griefer_string;
	tag_reference training_shader;
	tag_reference human_training_top_right;
	tag_reference human_training_top_center;
	tag_reference human_training_top_left;
	tag_reference human_training_middle;
	tag_reference elite_training_top_right;
	tag_reference elite_training_top_center;
	tag_reference elite_training_top_left;
	tag_reference elite_training_middle;
};

#ifdef TAG_BUILD
/* ---------- prototypes */

void postprocess_hud_placement(hud_placement_definition *placement);
bool postprocess_hud_sound(long tag_index, void *element, bool for_editing);
#endif

/* ---------- globals */

extern char const *global_hud_anchor_names[NUMBER_OF_HUD_ANCHORS];

#ifdef TAG_BUILD
extern enum_definition global_hud_anchor_enum_definition;
extern enum_definition global_hud_use_on_map_type_enum_definition;
extern enum_definition global_hud_blip_type_definition;
extern flags_definition global_hud_scaling_flags_definition;
extern flags_definition global_hud_number_flags_definition;
extern flags_definition global_hud_meter_flags_definition;
extern flags_definition global_hud_flash_flags_definition;
extern flags_definition global_hud_icon_flags_definition;
extern tag_block_definition global_hud_screen_effect_definition;
extern tag_block_definition global_hud_multitexture_overlay_effector_definition;
extern tag_block_definition global_hud_multitexture_overlay_definition;
extern tag_reference_definition global_hud_number_reference;
extern tag_reference_definition global_hud_globals_reference;
extern tag_reference_definition global_hud_sound_reference;

/* a block that never has elements */
extern tag_block_definition g_null_block;
#endif

#endif // __HUD_DEFINITIONS_H__
