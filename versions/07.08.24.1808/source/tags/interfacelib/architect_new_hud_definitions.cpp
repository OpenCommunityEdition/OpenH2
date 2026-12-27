/*
NEW_HUD_DEFINITIONS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "interface/hud_definitions.h"
#include "interface/hud_sounds.h"
#include "interface/new_hud_dashlights.h"
#include "interface/new_hud_definitions.h"
#include "interface/new_hud_waypoints.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\architect\\tags\\interfacelib\\architect_new_hud_definitions.cpp"

/* ---------- definitions of other files */

extern tag_reference_definition global_bitmap_reference;
extern tag_reference_definition global_screen_effect_reference;
extern tag_reference_definition global_shader_reference;
extern tag_reference_definition global_sound_reference;
extern tag_reference_definition global_multilingual_unicode_string_list_reference;
extern tag_block_definition player_training_entry_data_block;
extern tag_struct_definition scalar_function_struct;
extern bool g_cache_file_build_in_progress;

bool global_scenario_quick_load_get(void);
e_scenario_type global_scenario_type_get(void);

/* ---------- prototypes */

static wchar_t *format_hud_bitmap_widget(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static wchar_t *format_hud_text_widget(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static wchar_t *format_hud_screen_effect_widget(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size);
static wchar_t *format_hud_dashlight(long tag_index, tag_block *block, long dashlight_index, wchar_t *string, long string_size);
static wchar_t *format_hud_waypoint_arrow(long tag_index, tag_block *block, long waypoint_arrow_index, wchar_t *string, long string_size);
static wchar_t *format_hud_waypoint(long tag_index, tag_block *block, long waypoint_index, wchar_t *string, long string_size);
static bool postprocess_new_hud_definition(long tag_index, s_new_hud_definition *definition, bool for_editing);
static bool postprocess_new_hud(long tag_index, bool for_editing);

/* ---------- globals */

TAG_REFERENCE_DEFINITION(global_new_hud_definition_reference, NEW_HUD_DEFINITION_TAG);

TAG_ENUM(hud_widget_anchor_enum, k_hud_widget_anchor_count)
{
	"health and shield",
	"weapon hud",
	"motion sensor",
	"scoreboard",
	"crosshair",
	"lock-on target"
};

TAG_FLAGS(hud_widget_unit_flags, k_hud_widget_unit_flags_count)
{
	"default",
	"grenade type is NONE",
	"grenade type is frag",
	"grenade type is plasma",
	"unit is single wielding",
	"unit is dual wielding",
	"unit is unzoomed",
	"unit is zoomed (level 1)",
	"unit is zoomed (level 2)",
	"grenades disabled",
	"binoculars enabled",
	"motion sensor enabled",
	"shield enabled",
	"dervish"
};

TAG_FLAGS(hud_widget_extra_flags, k_hud_widget_extra_flags_count)
{
	"autoaim-friendly",
	"autoaim-plasma",
	"autoaim-headshot",
	"autoaim-vulnerable",
	"autoaim-invincible"
};

TAG_FLAGS(hud_widget_weapon_flags, k_hud_widget_weapon_flags_count)
{
	"primary weapon",
	"secondary weapon",
	"backpack weapon",
	"age below cutoff",
	"clip below cutoff",
	"total below cutoff",
	"overheated",
	"out of ammo",
	"lock target available",
	"locking",
	"locked"
};

TAG_FLAGS(hud_widget_game_engine_flags, k_hud_widget_game_engine_flags_count)
{
	"campaign solo",
	"campaign coop",
	"free-for-all",
	"team game",
	"user leading",
	"user not leading",
	"timed game",
	"untimed game",
	"other score valid",
	"other score invalid",
	"player is arming bomb",
	"player talking"
};

TAG_STRUCT(hud_widget_state_definition_struct, 'hwsd', "", sizeof(struct s_hud_widget_state_definition))
{
	FIELD_EXPLANATION("widget state", "this section is split up into YES and NO flags.\na widget will draw if any of it's YES flags are true,\nbut it will NOT draw if any of it's NO flags are true.\n"),
	{ _field_word_flags, "[Y] unit flags", &hud_widget_unit_flags },
	{ _field_word_flags, "[Y] extra flags", &hud_widget_extra_flags },
	{ _field_word_flags, "[Y] weapon flags", &hud_widget_weapon_flags },
	{ _field_word_flags, "[Y] game engine state flags", &hud_widget_game_engine_flags },
	FIELD_USELESS_PAD(8),
	{ _field_word_flags, "[N] unit flags", &hud_widget_unit_flags },
	{ _field_word_flags, "[N] extra flags", &hud_widget_extra_flags },
	{ _field_word_flags, "[N] weapon flags", &hud_widget_weapon_flags },
	{ _field_word_flags, "[N] game engine state flags", &hud_widget_game_engine_flags },
	FIELD_USELESS_PAD(8),
	{ _field_char_integer, "age cutoff" },
	{ _field_char_integer, "clip cutoff" },
	{ _field_char_integer, "total cutoff" },
	FIELD_PAD(1),
	FIELD_TERMINATOR
};

TAG_ENUM(hud_widget_input_enum, 81)
{
	"BASIC zero",
	"BASIC one",
	"BASIC time",
	"BASIC global hud fade",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"UNIT shield",
	"UNIT body",
	"UNIT autoaimed",
	"UNIT has no grenades",
	"UNIT frag gren cnt",
	"UNIT plasma gren cnt",
	"UNIT time on dpl shld",
	"UNIT zoom fraction",
	"UNIT camo value",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"PARENT shield",
	"PARENT body",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"WEAPON clip ammo",
	"WEAPON heat",
	"WEAPON battery",
	"WEAPON total_ammo",
	"WEAPON barrel spin",
	"WEAPON overheated",
	"WEAPON clip ammo fraction",
	"WEAPON time on overheat",
	"WEAPON battery fraction",
	"WEAPON locking fraction",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"user score fraction",
	"other user score fraction",
	"user winning",
	"bomb arming amount",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"...",
	"..."
};

static tag_field hud_widget_inputs_fields_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field hud_widget_inputs_fields_v2[] =
{
	FIELD_EXPLANATION("widget inputs", ""),
	{ _field_char_enum, "input 1", &hud_widget_input_enum },
	{ _field_char_enum, "input 2", &hud_widget_input_enum },
	{ _field_char_enum, "input 3", &hud_widget_input_enum },
	{ _field_char_enum, "input 4", &hud_widget_input_enum },
	FIELD_TERMINATOR
};

static tag_field_set hud_widget_inputs_struct_block_field_sets[] =
{
	TAG_FIELD_SET(hud_widget_inputs_fields_v1, 0, NULL, 0),
	TAG_FIELD_SET(hud_widget_inputs_fields_v2, 0, NULL, sizeof(s_hud_widget_inputs_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(hud_widget_inputs_struct_block, "hud_widget_inputs_struct", 1, hud_widget_inputs_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition hud_widget_inputs_struct = { "hud_widget_inputs_struct", 'hwis', "", &hud_widget_inputs_struct_block };

TAG_FLAGS(hud_widget_effect_flags, k_hud_widget_effect_flags_count)
{
	"apply scale",
	"apply theta",
	"apply offset"
};

TAG_STRUCT(hud_widget_effect_function_struct, 'hwef', "", sizeof(struct s_hud_widget_effect_function))
{
	{ _field_string_id, "input name" },
	{ _field_string_id, "range name" },
	{ _field_real, "time period in seconds" },
	{ _field_struct, "function", &scalar_function_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(hud_widget_effect_block, 1, sizeof(struct s_hud_widget_effect_definition), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("WIDGET EFFECTS", "allow the scaling, rotation, and offsetting of widgets"),
	{ _field_word_flags, "flags", &hud_widget_effect_flags },
	FIELD_PAD(2),
	FIELD_EXPLANATION("horizontal and vertical scale", ""),
	{ _field_struct, "your mom", &hud_widget_effect_function_struct },
	{ _field_struct, "your mom", &hud_widget_effect_function_struct },
	FIELD_EXPLANATION("theta", ""),
	{ _field_struct, "your mom", &hud_widget_effect_function_struct },
	FIELD_EXPLANATION("horizontal and vertical offset", ""),
	{ _field_struct, "your mom", &hud_widget_effect_function_struct },
	{ _field_struct, "your mom", &hud_widget_effect_function_struct },
	FIELD_TERMINATOR
};

TAG_FLAGS(hud_bitmap_widget_flags, k_hud_bitmap_widget_flags_count)
{
	"flip horizontally",
	"flip vertically",
	"(scope) mirror horizontally",
	"(scope) mirror vertically",
	"(scope) stretch"
};

TAG_ENUM(special_hud_type_enum, k_special_hud_type_count)
{
	"unspecial",
	"s.b. player emblem",
	"s.b. other player emblem",
	"s.b. player score meter",
	"s.b. other player score meter",
	"unit shield meter",
	"motion sensor",
	"territory meter"
};

TAG_BLOCK(hud_bitmap_widgets, k_maximum_hud_bitmap_widgets_per_tag, sizeof(struct s_hud_bitmap_widget_definition), NULL, format_hud_bitmap_widget, NULL)
{
	{ _field_string_id, "name" },
	{ _field_struct, "", &hud_widget_inputs_struct },
	{ _field_struct, "", &hud_widget_state_definition_struct },
	{ _field_enum, "anchor", &hud_widget_anchor_enum },
	{ _field_word_flags, "flags", &hud_bitmap_widget_flags },
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	{ _field_tag_reference, "shader", &global_shader_reference },
	{ _field_char_integer, "fullscreen sequence index" },
	{ _field_char_integer, "halfscreen sequence index" },
	{ _field_char_integer, "quarterscreen sequence index" },
	FIELD_PAD(1),
	{ _field_point2d, "fullscreen offset" },
	{ _field_point2d, "halfscreen offset" },
	{ _field_point2d, "quarterscreen offset" },
	{ _field_real_point2d, "fullscreen registration point" },
	{ _field_real_point2d, "halfscreen registration point" },
	{ _field_real_point2d, "quarterscreen registration point" },
	{ _field_block, "effect", &hud_widget_effect_block },
	{ _field_enum, "special hud type", &special_hud_type_enum },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_FLAGS(hud_text_widget_flags, k_hud_text_widget_flags_count)
{
	"string is a number",
	"force 2-digit number",
	"force 3-digit number",
	"talking player hack"
};

TAG_ENUM(hud_font_type_enum, k_hud_font_type_count)
{
	"defualt",
	"number font"
};

TAG_ENUM(hud_text_widget_justification_enum, k_hud_text_widget_justification_count)
{
	"left",
	"center",
	"right"
};

TAG_BLOCK(hud_text_widgets, k_maximum_hud_text_widgets_per_tag, sizeof(struct s_hud_text_widget_definition), NULL, format_hud_text_widget, NULL)
{
	{ _field_string_id, "name" },
	{ _field_struct, "", &hud_widget_inputs_struct },
	{ _field_struct, "", &hud_widget_state_definition_struct },
	{ _field_enum, "anchor", &hud_widget_anchor_enum },
	FIELD_EXPLANATION("FLAGS", "string is a number: treats the inputted string id as a function name, not a string name\n\nforce 2-digit number: when used in combination with above, forces output to be a 2-digit numberwith leading zeros if necessary\n\nforce 3-digit number: same as above, but with 3 digits instead of 2\n\n"),
	{ _field_word_flags, "flags", &hud_text_widget_flags },
	{ _field_tag_reference, "shader", &global_shader_reference },
	{ _field_string_id, "string" },
	{ _field_enum, "justification", &hud_text_widget_justification_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(12),
	{ _field_char_enum, "fullscreen font index", &hud_font_type_enum },
	{ _field_char_enum, "halfscreen font index", &hud_font_type_enum },
	{ _field_char_enum, "quarterscreen font index", &hud_font_type_enum },
	FIELD_PAD(1),
	{ _field_real, "fullscreen scale" },
	{ _field_real, "halfscreen scale" },
	{ _field_real, "quarterscreen scale" },
	{ _field_point2d, "fullscreen offset" },
	{ _field_point2d, "halfscreen offset" },
	{ _field_point2d, "quarterscreen offset" },
	{ _field_block, "effect", &hud_widget_effect_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(hud_screen_effect_widget_flags, 1)
{
	"unused"
};

static tag_field screen_effect_bonus_fields_v1[] =
{
	FIELD_TERMINATOR
};

static tag_field screen_effect_bonus_fields_v2[] =
{
	{ _field_tag_reference, "halfscreen screen effect", &global_screen_effect_reference },
	{ _field_tag_reference, "quarterscreen screen effect", &global_screen_effect_reference },
	FIELD_TERMINATOR
};

static tag_field_set screen_effect_bonus_struct_block_field_sets[] =
{
	TAG_FIELD_SET(screen_effect_bonus_fields_v1, 0, NULL, 0),
	TAG_FIELD_SET(screen_effect_bonus_fields_v2, 0, NULL, sizeof(struct tag_reference)*2)
};

static TAG_BLOCK_WITH_FIELD_SETS(screen_effect_bonus_struct_block, "screen_effect_bonus_struct", 1, screen_effect_bonus_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition screen_effect_bonus_struct = { "screen_effect_bonus_struct", 'sebs', "", &screen_effect_bonus_struct_block };

TAG_BLOCK(hud_screen_effect_widgets, k_maximum_hud_screen_effect_widgets_per_tag, sizeof(struct s_hud_screen_effect_widget_definition), NULL, format_hud_screen_effect_widget, NULL)
{
	{ _field_string_id, "name" },
	{ _field_struct, "", &hud_widget_inputs_struct },
	{ _field_struct, "", &hud_widget_state_definition_struct },
	{ _field_enum, "anchor", &hud_widget_anchor_enum },
	{ _field_word_flags, "flags", &hud_screen_effect_widget_flags },
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	{ _field_tag_reference, "fullscreen screen effect", &global_screen_effect_reference },
	{ _field_struct, "waa", &screen_effect_bonus_struct },
	{ _field_char_integer, "fullscreen sequence index" },
	{ _field_char_integer, "halfscreen sequence index" },
	{ _field_char_integer, "quarterscreen sequence index" },
	FIELD_PAD(1),
	{ _field_point2d, "fullscreen offset" },
	{ _field_point2d, "halfscreen offset" },
	{ _field_point2d, "quarterscreen offset" },
	FIELD_TERMINATOR
};

TAG_STRUCT(new_hud_dashlight_data_struct, 'nhd2', "", sizeof(struct s_new_hud_dashlight_data))
{
	FIELD_EXPLANATION("dashlight data", "only relevant to new hud tags for weapons"),
	{ _field_short_integer, "low clip cutoff#the cutoff for showing the reload dashlight" },
	{ _field_short_integer, "low ammo cutoff#the cutoff for showing the low ammo dashlight" },
	{ _field_real, "age cutoff#the age cutoff for showing the low battery dashlight" },
	FIELD_TERMINATOR
};

TAG_GROUP_FULL(new_hud_definition, NEW_HUD_DEFINITION_TAG, 1, sizeof(struct s_new_hud_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, postprocess_new_hud, postprocess_new_hud_definition, NULL, NULL, NULL)
{
	{ _field_tag_reference, "DO NOT USE", &global_new_hud_definition_reference },
	{ _field_block, "bitmap widgets", &hud_bitmap_widgets },
	{ _field_block, "text widgets", &hud_text_widgets },
	{ _field_struct, "dashlight data", &new_hud_dashlight_data_struct },
	{ _field_block, "screen effect widgets", &hud_screen_effect_widgets },
	FIELD_TERMINATOR
};

TAG_FLAGS(hud_dashlights_flags, 1)
{
	"don't scale when pulsing"
};

TAG_BLOCK(hud_dashlights_block, k_hud_dashlight_count, sizeof(struct s_new_hud_dashlight_definition), NULL, format_hud_dashlight, NULL)
{
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	{ _field_tag_reference, "shader", &global_shader_reference },
	{ _field_short_integer, "sequence index" },
	{ _field_word_flags, "flags", &hud_dashlights_flags },
	{ _field_tag_reference, "sound", &global_sound_reference },
	FIELD_TERMINATOR
};

TAG_ENUM(hud_waypoint_arrow_type_enum, k_hud_waypoint_arrow_type_count)
{
	"default",
	"friendly",
	"damage",
	"dead friendly"
};

TAG_BLOCK(hud_waypoint_arrow_block, k_hud_waypoint_arrow_type_count, sizeof(struct s_new_hud_waypoint_arrow_definition), NULL, format_hud_waypoint_arrow, NULL)
{
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	{ _field_tag_reference, "shader", &global_shader_reference },
	{ _field_short_integer, "sequence index" },
	FIELD_PAD(2),
	{ _field_real, "smallest size" },
	{ _field_real, "smallest distance" },
	{ _field_tag_reference, "border bitmap", &global_bitmap_reference },
	FIELD_TERMINATOR
};

TAG_ENUM(hud_waypoint_type_enum, k_hud_waypoint_type_count)
{
	"default",
	"ctf flag",
	"assault bomb",
	"ally",
	"dead ally",
	"oddball ball",
	"king hill",
	"territories territory"
};

TAG_BLOCK(hud_waypoint_block, k_hud_waypoint_type_count, sizeof(struct s_new_hud_waypoint_definition), NULL, format_hud_waypoint, NULL)
{
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	{ _field_tag_reference, "shader", &global_shader_reference },
	{ _field_short_integer, "onscreen sequence index" },
	{ _field_short_integer, "occluded sequence index" },
	{ _field_short_integer, "offscreen sequence index" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_FLAGS(new_hud_sound_latched_to_flags, k_hud_sound_flags_count)
{
	"shield recharging",
	"shield damaged",
	"shield low",
	"shield empty",
	"health low",
	"health empty",
	"health minor damage",
	"health major damage",
	"rocket locking",
	"rocket locked"
};

TAG_BLOCK(new_hud_sound_block, k_maximum_hud_sounds, sizeof(struct new_hud_sound_element_definition), NULL, NULL, NULL)
{
	{ _field_tag_reference, "chief sound^", &global_hud_sound_reference },
	{ _field_long_flags, "latched to", &new_hud_sound_latched_to_flags },
	{ _field_real, "scale" },
	{ _field_tag_reference, "dervish sound", &global_hud_sound_reference },
	FIELD_TERMINATOR
};

TAG_STRUCT(global_new_hud_globals_constants_struct, 'nhgs', "", sizeof(struct s_new_hud_globals_constants))
{
	{ _field_tag_reference, "primary message sound", &global_hud_sound_reference },
	{ _field_tag_reference, "secondary message sound", &global_hud_sound_reference },
	{ _field_string_id, "boot griefer string" },
	{ _field_string_id, "cannot boot griefer string" },
	{ _field_tag_reference, "training shader", &global_shader_reference },
	{ _field_tag_reference, "human training top right", &global_bitmap_reference },
	{ _field_tag_reference, "human training top center", &global_bitmap_reference },
	{ _field_tag_reference, "human training top left", &global_bitmap_reference },
	{ _field_tag_reference, "human training middle", &global_bitmap_reference },
	{ _field_tag_reference, "elite training top right", &global_bitmap_reference },
	{ _field_tag_reference, "elite training top center", &global_bitmap_reference },
	{ _field_tag_reference, "elite training top left", &global_bitmap_reference },
	{ _field_tag_reference, "elite training middle", &global_bitmap_reference },
	FIELD_TERMINATOR
};

GLOBAL_TAG_STRUCT(global_new_hud_globals_struct, 'nhgs', "", sizeof(struct s_new_hud_globals))
{
	{ _field_tag_reference, "hud text", &global_multilingual_unicode_string_list_reference },
	{ _field_block, "dashlights", &hud_dashlights_block },
	{ _field_block, "waypoint arrows", &hud_waypoint_arrow_block },
	{ _field_block, "waypoints", &hud_waypoint_block },
	{ _field_block, "hud sounds", &new_hud_sound_block },
	{ _field_block, "player training data", &player_training_entry_data_block },
	{ _field_struct, "constants", &global_new_hud_globals_constants_struct },
	FIELD_TERMINATOR
};

static char const *hud_dashlight_names[k_hud_dashlight_count] =
{
	"no grenades",
	"low ammo",
	"no ammo",
	"low battery",
	"no battery",
	"flag away",
	"flag stolen",
	"reload",
	"bomb on post"
};

/* ---------- private code */

static wchar_t *format_hud_bitmap_widget(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	s_hud_bitmap_widget_definition const *definition = &((s_hud_bitmap_widget_definition *)tag_block_get_address(block))[element_index];

	csnzprintf(string, string_size, L"%s", c_string_converter(string_id_get_string_const(definition->name)).get_wide());

	return string;
}

static wchar_t *format_hud_text_widget(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	s_hud_text_widget_definition const *definition = &((s_hud_text_widget_definition *)tag_block_get_address(block))[element_index];

	csnzprintf(string, string_size, L"%s", c_string_converter(string_id_get_string_const(definition->name)).get_wide());

	return string;
}

static wchar_t *format_hud_screen_effect_widget(long tag_index, tag_block *block, long element_index, wchar_t *string, long string_size)
{
	s_hud_screen_effect_widget_definition const *definition = &((s_hud_screen_effect_widget_definition *)tag_block_get_address(block))[element_index];

	csnzprintf(string, string_size, L"%s", c_string_converter(string_id_get_string_const(definition->name)).get_wide());

	return string;
}

static wchar_t *format_hud_dashlight(long tag_index, tag_block *block, long dashlight_index, wchar_t *string, long string_size)
{
	match_assert(THIS_FILE, 787, dashlight_index>=0 && dashlight_index<k_hud_dashlight_count);

	return csstrnzcpy(string, c_string_resource(hud_dashlight_names[dashlight_index]).c_str(), string_size);
}

static wchar_t *format_hud_waypoint_arrow(long tag_index, tag_block *block, long waypoint_arrow_index, wchar_t *string, long string_size)
{
	match_assert(THIS_FILE, 799, waypoint_arrow_index>=0 && waypoint_arrow_index<k_hud_waypoint_arrow_type_count);

	return csstrnzcpy(string, c_string_resource(hud_waypoint_arrow_type_enum_strings[waypoint_arrow_index]).c_str(), string_size);
}

static wchar_t *format_hud_waypoint(long tag_index, tag_block *block, long waypoint_index, wchar_t *string, long string_size)
{
	match_assert(THIS_FILE, 811, waypoint_index>=0 && waypoint_index<k_hud_waypoint_type_count);

	return csstrnzcpy(string, c_string_resource(hud_waypoint_type_enum_strings[waypoint_index]).c_str(), string_size);
}

static bool postprocess_new_hud(long tag_index, bool for_editing)
{
	return true;
}

static bool postprocess_new_hud_definition(long tag_index, s_new_hud_definition *definition, bool for_editing)
{
	if (!for_editing)
	{
		if (g_cache_file_build_in_progress)
		{
			bool hud_not_needed = global_scenario_type_get() == _scenario_type_main_menu || global_scenario_quick_load_get();

			if (hud_not_needed)
			{
				s_new_hud_definition *new_hud = definition;

				tag_block_delete_all_elements(&new_hud->bitmap_widgets);
				tag_block_delete_all_elements(&new_hud->text_widgets);
				tag_block_delete_all_elements(&new_hud->screen_effect_widgets);
			}
		}
	}

	return true;
}
