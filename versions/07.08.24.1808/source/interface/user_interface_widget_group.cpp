/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_hud_block.h"
#include "interface/user_interface_model_block.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_window.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- constants */

enum
{
	k_maximum_number_of_button_widget_blocks = 64,
	k_maximum_text_value_pairs_per_block = 100,
	k_maximum_number_of_table_view_list_cell_blocks = 8,
	k_maximum_number_of_table_view_list_row_blocks = 16,
	k_maximum_number_of_table_view_list_blocks = 1,
	k_maximum_number_of_text_blocks = 64,
	k_maximum_number_of_bitmap_blocks = 64,
	k_maximum_objects_per_ui_scene = 32,
	k_maximum_lights_per_ui_scene = 8,
	k_maximum_object_scenes_per_screen = 32,
	k_maximum_points_per_shape = 16,
	k_maximum_number_of_shape_blocks = 32,
	k_maximum_number_of_shapes_per_group = 64,
	k_maximum_number_of_hud_blocks = 64,
	k_maximum_number_of_player_blocks = 64,
	k_maximum_number_of_animation_keyframe_blocks = 64,
	k_maximum_number_of_widget_animations_per_screen = 64,
	k_maximum_number_of_single_animations = 7,
	k_maximum_number_of_list_item_skins = 32,
	k_maximum_number_of_window_pane_tag_blocks = 16,
	k_maximum_number_of_local_string_ids = 64,
	k_maximum_number_of_local_string_id_sections = 16,
	k_maximum_number_of_local_bitmaps = 16,
	k_maximum_number_of_screen_widgets = 256,
	k_maximum_number_of_persisant_animations = 100,
	k_ui_maximum_error_per_category_count = 100,
	k_maximum_error_category_count = 100
};

/* ---------- structures */

struct s_text_value_pair_reference_UNUSED
{
	short value_type;
	short boolean_value;
	long integer_value;
	real real_value;
	string_id text_value;
	string_id text_label;
};

struct s_text_value_pair_block_UNUSED
{
	char name[32];
	tag_block text_value_pairs;
};

struct s_table_view_list_cell_reference_OBSOLETE
{
	unsigned long text_flags;
	short cell_width;
	short pad;
	point2d bitmap_top_left;
	tag_reference bitmap;
	string_id text;
	short render_depth_bias;
	short pad1;
};

struct s_table_view_list_row_reference_OBSOLETE
{
	unsigned long flags;
	short row_height;
	short pad;
	tag_block row_cells;
};

struct s_table_view_list_reference_OBSOLETE
{
	unsigned long flags;
	short animation_index;
	short intro_animation_delay_milliseconds;
	short custom_font;
	short pad;
	real_argb_color text_color;
	point2d top_left;
	tag_block table_rows;
};

struct s_ui_object_reference
{
	char name[32];
};

struct s_ui_light_reference
{
	char name[32];
};

struct s_point_block_reference
{
	point2d coordinates;
};

struct s_shape_block_reference
{
	unsigned long flags;
	short animation_index;
	short intro_animation_delay_milliseconds;
	real_argb_color color;
	tag_block points;
	short render_depth_bias;
	byte pad[14];
};

struct s_shape_group_reference
{
	tag_block shapes;
	tag_block model_scenes;
	tag_block bitmaps;
};

struct s_animation_reference
{
	unsigned long flags;
	long intro_period_milliseconds;
	tag_block intro_keyframes;
	long outro_period_milliseconds;
	tag_block outro_keyframes;
	long ambient_period_milliseconds;
	short ambient_looping_style;
	short pad;
	tag_block ambient_keyframes;
};

struct s_user_interface_list_skin_reference
{
	tag_reference skin;
};

struct s_local_string_id_list_reference
{
	string_id id;
};

struct s_local_string_id_list_section_reference
{
	string_id section_name;
	tag_block strings;
};

struct s_local_bitmap_reference
{
	tag_reference bitmap;
};

struct s_user_interface_widget_reference
{
	tag_reference widget;
};

struct s_persistant_animation_reference
{
	long pad;
	long period_milliseconds;
	tag_block interpolated_keyframes;
};

struct s_ui_error
{
	long error;
	word flags;
	char default_button;
	byte pad;
	string_id title;
	string_id message;
	string_id ok;
	string_id cancel;
};

struct s_ui_error_category
{
	string_id name;
	word flags;
	char default_button;
	byte pad;
	tag_reference string_list;
	string_id default_title;
	string_id default_message;
	string_id default_ok;
	string_id default_cancel;
	tag_block errors;
};

struct s_skill_to_rank_mapping
{
	short minimum_skill;
	short maximum_skill;
};

/* ---------- prototypes */

static wchar_t *skill_to_rank_mapping_block_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long size);

/* ---------- tag definitions */

extern tag_reference_definition global_multiplayer_variant_settings_interface_reference;
extern tag_reference_definition global_shader_reference;
extern tag_reference_definition any_tag_reference;
extern tag_reference_definition global_bitmap_reference;
extern tag_reference_definition global_sound_reference;
extern tag_reference_definition global_looping_sound_reference;
extern tag_reference_definition global_multilingual_unicode_string_list_reference;

TAG_REFERENCE_DEFINITION(global_user_interface_screen_widget_reference, USER_INTERFACE_SCREEN_WIDGET_DEFINITION_TAG);
static TAG_REFERENCE_DEFINITION(list_skin_reference, USER_INTERFACE_LIST_SKIN_DEFINITION_TAG);
static TAG_REFERENCE_DEFINITION(mouse_cursor_definition_reference, 'mcsr');
TAG_REFERENCE_DEFINITION(global_user_interface_globals_reference, USER_INTERFACE_GLOBALS_DEFINITION_TAG);
static TAG_REFERENCE_DEFINITION(shared_globals_reference, USER_INTERFACE_SHARED_GLOBALS_DEFINITION_TAG);

TAG_ENUM(custom_font_enum, 12)
{
	"terminal",
	"body text",
	"title",
	"super large font",
	"large body text",
	"split screen hud message",
	"full screen hud message",
	"english body text",
	"HUD number text",
	"subtitle font",
	"main menu font",
	"text chat font"
};

TAG_FLAGS(text_flags, 5)
{
	"left justify text",
	"right justify text",
	"pulsating text",
	"callout text",
	"small (31 char) buffer"
};

TAG_ENUM(animation_index_enum, 65)
{
	"NONE",
	"00",
	"01",
	"02",
	"03",
	"04",
	"05",
	"06",
	"07",
	"08",
	"09",
	"10",
	"11",
	"12",
	"13",
	"14",
	"15",
	"16",
	"17",
	"18",
	"19",
	"20",
	"21",
	"22",
	"23",
	"24",
	"25",
	"26",
	"27",
	"28",
	"29",
	"30",
	"31",
	"32",
	"33",
	"34",
	"35",
	"36",
	"37",
	"38",
	"39",
	"40",
	"41",
	"42",
	"43",
	"44",
	"45",
	"46",
	"47",
	"48",
	"49",
	"50",
	"51",
	"52",
	"53",
	"54",
	"55",
	"56",
	"57",
	"58",
	"59",
	"60",
	"61",
	"62",
	"63"
};

TAG_FLAGS(button_widget_reference_button_flags, 2)
{
	"DOESN'T tab vertically",
	"DOESN'T tab horizontally"
};

TAG_BLOCK(button_widget_reference_block, k_maximum_number_of_button_widget_blocks, sizeof(s_button_widget_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "text flags", &text_flags },
	{ _field_enum, "animation index", &animation_index_enum },
	{ _field_short_integer, "intro animation delay milliseconds" },
	FIELD_PAD(2),
	{ _field_enum, "custom font", &custom_font_enum },
	{ _field_real_argb_color, "text color" },
	{ _field_rectangle2d, "bounds" },
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	{ _field_point2d, "bitmap offset#from top-left" },
	{ _field_string_id, "string id" },
	{ _field_short_integer, "render depth bias" },
	{ _field_short_integer, "mouse region top offset" },
	{ _field_long_flags, "button flags", &button_widget_reference_button_flags },
	FIELD_TERMINATOR
};

TAG_ENUM(s_text_value_pair_reference_block_UNUSED_boolean_value_enum, 2)
{
	"FALSE",
	"TRUE"
};

TAG_ENUM(s_text_value_pair_reference_block_UNUSED_value_type_enum, 4)
{
	"integer number",
	"floating point number",
	"boolean",
	"text string"
};

TAG_BLOCK(s_text_value_pair_reference_block_UNUSED, k_maximum_text_value_pairs_per_block, sizeof(s_text_value_pair_reference_UNUSED), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("OBSOLETE", "this is all obsolete"),
	{ _field_enum, "value type", &s_text_value_pair_reference_block_UNUSED_value_type_enum },
	FIELD_EXPLANATION("Value", "Enter the value in the box corresponding to the value type you specified above"),
	{ _field_enum, "boolean value", &s_text_value_pair_reference_block_UNUSED_boolean_value_enum },
	{ _field_long_integer, "integer value" },
	{ _field_real, "fp value" },
	{ _field_string_id, "text value string_id" },
	FIELD_EXPLANATION("Text Label", 
		"This is text string associated with data when it has the value specified above.\n"
		"The string comes from the screen's string list tag."),
	{ _field_string_id, "text label string_id" },
	FIELD_TERMINATOR
};

TAG_BLOCK(s_text_value_pair_blocks_block_UNUSED, k_maximum_text_value_pairs_per_block, sizeof(s_text_value_pair_block_UNUSED), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("OBSOLETE", "this is all obsolete"),
	{ _field_string, "name" },
	{ _field_block, "text value pairs", &s_text_value_pair_reference_block_UNUSED },
	FIELD_TERMINATOR
};

TAG_ENUM(list_reference_skin_index_enum, 32)
{
	"default",
	"squad lobby player list",
	"settings list",
	"playlist entry list",
	"variants",
	"game browser",
	"online player menu",
	"game setup menu",
	"playlist contents display",
	"player profile picker",
	"mp map selection",
	"main menu list",
	"color picker",
	"profile picker",
	"y menu recent list",
	"pcr team stats",
	"pcr player stats",
	"pcr kill stats",
	"pcr pvp stats",
	"pcr medal stats",
	"matchmaking progress",
	"default 5",
	"default 6",
	"advanced settings list",
	"live game browser",
	"default wide",
	"unused26",
	"unused27",
	"unused28",
	"unused29",
	"unused30",
	"unused31"
};

TAG_FLAGS(list_reference_flags, 2)
{
	"list wraps",
	"interactive"
};

TAG_BLOCK(list_reference_block, 1, sizeof(s_list_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &list_reference_flags },
	{ _field_enum, "skin index", &list_reference_skin_index_enum },
	{ _field_short_integer, "num. visible items" },
	{ _field_point2d, "bottom left" },
	{ _field_enum, "animation index", &animation_index_enum },
	{ _field_short_integer, "intro animation delay milliseconds" },
	FIELD_EXPLANATION("UNUSED", "This is unused"),
	{ _field_block, "UNUSED", &s_text_value_pair_reference_block_UNUSED },
	FIELD_TERMINATOR
};

TAG_BLOCK(table_view_list_item_reference_block, k_maximum_number_of_table_view_list_cell_blocks, sizeof(s_table_view_list_cell_reference_OBSOLETE), NULL, NULL, NULL)
{
	{ _field_long_flags, "text flags", &text_flags },
	{ _field_short_integer, "cell width" },
	FIELD_PAD(2),
	{ _field_point2d, "bitmap top-left:if there is a bitmap" },
	{ _field_tag_reference, "bitmap tag", &global_bitmap_reference },
	{ _field_string_id, "string id" },
	{ _field_short_integer, "render depth bias" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_FLAGS(table_view_list_row_reference_flags, 1)
{
	"unused"
};

TAG_BLOCK(table_view_list_row_reference_block, k_maximum_number_of_table_view_list_row_blocks, sizeof(s_table_view_list_row_reference_OBSOLETE), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &table_view_list_row_reference_flags },
	{ _field_short_integer, "row height" },
	FIELD_PAD(2),
	{ _field_block, "row cells", &table_view_list_item_reference_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(table_view_list_reference_flags, 1)
{
	"unused"
};

TAG_BLOCK(table_view_list_reference_block, k_maximum_number_of_table_view_list_blocks, sizeof(s_table_view_list_reference_OBSOLETE), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &table_view_list_reference_flags },
	{ _field_enum, "animation index", &animation_index_enum },
	{ _field_short_integer, "intro animation delay milliseconds" },
	{ _field_enum, "custom font", &custom_font_enum },
	FIELD_PAD(2),
	{ _field_real_argb_color, "text color" },
	{ _field_point2d, "top-left" },
	{ _field_block, "table rows", &table_view_list_row_reference_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(text_block_reference_block, k_maximum_number_of_text_blocks, sizeof(s_text_block_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "text flags", &text_flags },
	{ _field_enum, "animation index", &animation_index_enum },
	{ _field_short_integer, "intro animation delay milliseconds" },
	FIELD_PAD(2),
	{ _field_enum, "custom font", &custom_font_enum },
	{ _field_real_argb_color, "text color" },
	{ _field_rectangle2d, "text bounds" },
	{ _field_string_id, "string id" },
	{ _field_short_integer, "render depth bias" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

TAG_FLAGS(bitmap_block_reference_flags, 3)
{
	"ignore for list skin size calculation",
	"swap on relative list position",
	"render as progress bar"
};

TAG_ENUM(bitmap_block_reference_bitmap_blend_method_enum, 3)
{
	"standard",
	"multiply",
	"UNUSED"
};

TAG_BLOCK(bitmap_block_reference_block, k_maximum_number_of_bitmap_blocks, sizeof(s_bitmap_block_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &bitmap_block_reference_flags },
	{ _field_enum, "animation index", &animation_index_enum },
	{ _field_short_integer, "intro animation delay milliseconds" },
	{ _field_enum, "bitmap blend method", &bitmap_block_reference_bitmap_blend_method_enum },
	{ _field_short_integer, "initial sprite frame" },
	{ _field_point2d, "top-left" },
	{ _field_real, "horiz texture wraps/second" },
	{ _field_real, "vert texture wraps/second" },
	{ _field_tag_reference, "bitmap tag", &global_bitmap_reference },
	{ _field_short_integer, "render depth bias" },
	FIELD_PAD(2),
	{ _field_real, "sprite animation speed fps" },
	{ _field_point2d, "progress bottom-left" },
	{ _field_string_id, "string identifier" },
	FIELD_USELESS_PAD(12),
	FIELD_USELESS_PAD(12),
	{ _field_real_vector2d, "progress scale" },
	FIELD_USELESS_PAD(4),
	FIELD_USELESS_PAD(4),
	FIELD_TERMINATOR
};

TAG_FLAGS(ui_model_scene_reference_flags, 1)
{
	"unused"
};

TAG_BLOCK(ui_object_reference_block, k_maximum_objects_per_ui_scene, sizeof(s_ui_object_reference), NULL, NULL, NULL)
{
	{ _field_string, "name" },
	FIELD_TERMINATOR
};

TAG_BLOCK(ui_light_reference_block, k_maximum_lights_per_ui_scene, sizeof(s_ui_light_reference), NULL, NULL, NULL)
{
	{ _field_string, "name" },
	FIELD_TERMINATOR
};

TAG_BLOCK(ui_model_scene_reference_block, k_maximum_object_scenes_per_screen, sizeof(s_ui_model_scene_reference), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("NOTE on coordinate systems", 
		"Halo y-axis=ui z-axis, and Halo z-axis=ui y-axis.\n"
		"As a convention, let's always place objects in the ui scenario such that\n"
		"they are facing in the '-y' direction, and the camera such that is is\n"
		"facing the '+y' direction. This way the ui animation for models (which\n"
		"gets applied to the camera) will always be consisitent."),
	{ _field_long_flags, "flags", &ui_model_scene_reference_flags },
	{ _field_enum, "animation index", &animation_index_enum },
	{ _field_short_integer, "intro animation delay milliseconds" },
	{ _field_short_integer, "render depth bias" },
	FIELD_PAD(2),
	{ _field_block, "objects", &ui_object_reference_block },
	{ _field_block, "lights", &ui_light_reference_block },
	{ _field_real_vector3d, "animation scale factor" },
	{ _field_real_point3d, "camera position" },
	FIELD_USELESS_PAD(24),
	{ _field_real, "fov degress" },
	{ _field_rectangle2d, "ui viewport" },
	{ _field_string_id, "UNUSED intro anim" },
	{ _field_string_id, "UNUSED outro anim" },
	{ _field_string_id, "UNUSED ambient anim" },
	FIELD_TERMINATOR
};

TAG_FLAGS(shape_block_reference_flags, 1)
{
	"unused"
};

TAG_BLOCK(point_block_reference_block, k_maximum_points_per_shape, sizeof(s_point_block_reference), NULL, NULL, NULL)
{
	{ _field_point2d, "coordinates" },
	FIELD_TERMINATOR
};

TAG_BLOCK(shape_block_reference_block, k_maximum_number_of_shape_blocks, sizeof(s_shape_block_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &shape_block_reference_flags },
	{ _field_enum, "animation index", &animation_index_enum },
	{ _field_short_integer, "intro animation delay milliseconds" },
	{ _field_real_argb_color, "color" },
	{ _field_block, "points", &point_block_reference_block },
	{ _field_short_integer, "render depth bias" },
	FIELD_PAD(14),
	FIELD_TERMINATOR
};

TAG_BLOCK(shape_group_reference_block, k_maximum_number_of_shapes_per_group, sizeof(struct s_shape_group_reference), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("Unused Debug Geometry Shapes", "This is the old way"),
	{ _field_block, "shapes", &shape_block_reference_block },
	FIELD_EXPLANATION("Model-Light Groups", "Specify commonly used model/light groups here"),
	{ _field_block, "model scene blocks", &ui_model_scene_reference_block },
	FIELD_EXPLANATION("Bitmaps", "Specify more flavor bitmaps here"),
	{ _field_block, "bitmap blocks", &bitmap_block_reference_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(hud_block_reference_flags, 2)
{
	"ignore for list skin size",
	"needs valid rank"
};

TAG_BLOCK(hud_block_reference_block, k_maximum_number_of_hud_blocks, sizeof(s_hud_block_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &hud_block_reference_flags },
	{ _field_enum, "animation index", &animation_index_enum },
	{ _field_short_integer, "intro animation delay milliseconds" },
	{ _field_short_integer, "render depth bias" },
	{ _field_short_integer, "starting bitmap sequence index" },
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	{ _field_tag_reference, "shader", &global_shader_reference },
	{ _field_rectangle2d, "bounds" },
	FIELD_TERMINATOR
};

TAG_ENUM(player_block_reference_table_order_enum, 2)
{
	"row major",
	"column major"
};

TAG_BLOCK(player_block_reference_block, k_maximum_number_of_player_blocks, sizeof(s_player_block_reference), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	{ _field_tag_reference, "skin", &list_skin_reference },
	{ _field_point2d, "bottom-left" },
	{ _field_char_enum, "table order", &player_block_reference_table_order_enum },
	{ _field_char_integer, "maximum player count" },
	{ _field_char_integer, "row count" },
	{ _field_char_integer, "column count" },
	{ _field_short_integer, "row height" },
	{ _field_short_integer, "column width" },
	FIELD_TERMINATOR
};

TAG_BLOCK(screen_animation_keyframe_reference_block, k_maximum_number_of_animation_keyframe_blocks, sizeof(s_animation_keyframe_reference), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	{ _field_real, "alpha" },
	{ _field_real_point3d, "position" },
	FIELD_TERMINATOR
};

TAG_BLOCK(background_animation_keyframe_reference_block, k_maximum_number_of_animation_keyframe_blocks, sizeof(s_animation_keyframe_reference), NULL, NULL, NULL)
{
	{ _field_long_integer, "start transition index" },
	{ _field_real, "alpha" },
	{ _field_real_point3d, "position" },
	FIELD_TERMINATOR
};

TAG_FLAGS(animation_reference_flags, 1)
{
	"unused"
};

TAG_ENUM(animation_reference_ambient_animation_looping_style_enum, 4)
{
	"NONE",
	"reverse loop",
	"loop",
	"don't loop"
};

TAG_BLOCK(animation_reference_block, k_maximum_number_of_widget_animations_per_screen, sizeof(s_animation_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &animation_reference_flags },
	FIELD_EXPLANATION("Primary Intro Transition", "Defines the primary intro transitional animation"),
	{ _field_long_integer, "animation period:milliseconds" },
	{ _field_block, "keyframes", &screen_animation_keyframe_reference_block },
	FIELD_USELESS_PAD(4),
	FIELD_USELESS_PAD(12),
	FIELD_EXPLANATION("Primary Outro Transition", "Defines the primary outro transitional animation"),
	{ _field_long_integer, "animation period:milliseconds" },
	{ _field_block, "keyframes", &screen_animation_keyframe_reference_block },
	FIELD_USELESS_PAD(4),
	FIELD_USELESS_PAD(12),
	FIELD_EXPLANATION("Ambient Animation", "Defines the ambient animation"),
	{ _field_long_integer, "animation period:milliseconds" },
	{ _field_enum, "ambient animation looping style", &animation_reference_ambient_animation_looping_style_enum },
	FIELD_PAD(2),
	{ _field_block, "keyframes", &screen_animation_keyframe_reference_block },
	FIELD_USELESS_PAD(16),
	FIELD_TERMINATOR
};

TAG_FLAGS(single_animation_reference_flags, 1)
{
	"unused"
};

TAG_BLOCK(single_animation_reference_block, k_maximum_number_of_single_animations, sizeof(s_single_animation_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &single_animation_reference_flags },
	{ _field_long_integer, "animation period:milliseconds" },
	{ _field_block, "keyframes", &screen_animation_keyframe_reference_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(user_interface_list_skin_definition_list_flags, 1)
{
	"unused"
};

TAG_GROUP(user_interface_list_skin_definition, USER_INTERFACE_LIST_SKIN_DEFINITION_TAG, 1, sizeof(s_list_item_skin_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_long_flags, "list flags", &user_interface_list_skin_definition_list_flags },
	FIELD_USELESS_PAD(8),
	{ _field_tag_reference, "arrows bitmap", &global_bitmap_reference },
	{ _field_point2d, "up-arrows offset:from bot-left of 1st item" },
	{ _field_point2d, "down-arrows offset:from bot-left of 1st item" },
	FIELD_USELESS_PAD(32),
	FIELD_EXPLANATION("Item Animations", 
		"Animations ordered as follows:\n"
		"0) list item focused\n"
		"1) list item unfocused\n"
		"2) list item ambient\n"),
	{ _field_block, "item animations", &single_animation_reference_block },
	{ _field_block, "text blocks", &text_block_reference_block },
	FIELD_EXPLANATION("NOTE:", "the bitmap block top-left is actually bottom-left here in list skin land!"),
	{ _field_block, "bitmap blocks", &bitmap_block_reference_block },
	{ _field_block, "hud blocks", &hud_block_reference_block },
	{ _field_block, "player blocks", &player_block_reference_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(list_skin_reference_block, k_maximum_number_of_list_item_skins, sizeof(s_user_interface_list_skin_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "list item skins", &list_skin_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(window_pane_reference_block, k_maximum_number_of_window_pane_tag_blocks, sizeof(s_window_pane_reference), NULL, NULL, NULL)
{
	FIELD_PAD(2),
	{ _field_enum, "animation index", &animation_index_enum },
	FIELD_EXPLANATION("Button Definitions", "If the pane contains buttons, define them here"),
	{ _field_block, "buttons", &button_widget_reference_block },
	FIELD_EXPLANATION("List Definition", "If the pane contains a list, define it here"),
	{ _field_block, "list block", &list_reference_block },
	FIELD_EXPLANATION("OBSOLETE Table View Definition", "If the pane contains a table-view, define it here"),
	{ _field_block, "table view", &table_view_list_reference_block },
	FIELD_EXPLANATION("Flavor Item Blocks", "Define additional flavor items here"),
	{ _field_block, "text blocks", &text_block_reference_block },
	{ _field_block, "bitmap blocks", &bitmap_block_reference_block },
	{ _field_block, "model scene blocks", &ui_model_scene_reference_block },
	FIELD_EXPLANATION("UNUSED", "these are all OBSOLETE"),
	{ _field_block, "text-value blocks", &s_text_value_pair_blocks_block_UNUSED },
	{ _field_block, "hud blocks", &hud_block_reference_block },
	{ _field_block, "player blocks", &player_block_reference_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(local_string_id_list_string_reference_block, k_maximum_number_of_local_string_ids, sizeof(s_local_string_id_list_reference), NULL, NULL, NULL)
{
	{ _field_string_id, "string id" },
	FIELD_TERMINATOR
};

TAG_BLOCK(local_string_id_list_section_reference_block, k_maximum_number_of_local_string_id_sections, sizeof(s_local_string_id_list_section_reference), NULL, NULL, NULL)
{
	{ _field_string_id, "section name^" },
	{ _field_block, "local string section references", &local_string_id_list_string_reference_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(local_bitmap_reference_block, k_maximum_number_of_local_bitmaps, sizeof(s_local_bitmap_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	FIELD_TERMINATOR
};

TAG_FLAGS(user_interface_screen_widget_definition_flags, 6)
{
	"1/4 screen dialog",
	"multiple panes are for list flavor items",
	"no header text",
	"1/2 screen dialog",
	"large dialog",
	"disable overlay effect"
};

TAG_ENUM(user_interface_screen_widget_definition_screen_id_enum, 243)
{
	"Test #1",
	"Test #2",
	"Test #3",
	"Test #4",
	"Test #5",
	"Game Shell Background",
	"Main Menu",
	"Error Dialog OK Cancel",
	"Error Dialog OK",
	"Press Start Intro",
	"Player Profile Select",
	"SP Level Select",
	"SP Difficulty Select",
	"Network Squad Browser",
	"MP Pregame Lobby",
	"Custom Game Menu",
	"Postgame Stats",
	"MP Map Select",
	"SP Pause Game",
	"Settings",
	"Gamertag Select",
	"Gamertag Passcode Entry",
	"Multiplayer Protocol",
	"Squad Settings",
	"Squad Game Settings",
	"Squad Privacy Settings",
	"Y Menu-Gameshell",
	"Y Menu-Gameshell Collapsed",
	"Y Menu-InGame",
	"Y Menu-InGame Collapsed",
	"4way join screen",
	"Y Menu-Player Selected Options",
	"Player Selected Options",
	"Confirmation Dialog",
	"Live Feedback Menu Dialog",
	"Live Message Type Dialog",
	"Voice Msg Dialog",
	"Stereo Faceplate",
	"Player Profile Edit Menu",
	"PP Controller Settings",
	"PP Button Settings",
	"PP Thumbstick Settings",
	"PP Look Sensitivity Settings",
	"PP Invert Look Settings",
	"PP Autolevel Settings",
	"PP Handicap Settings",
	"PP High Score Rec Settings",
	"PP Multiplayer Settings Menu",
	"PP Profile Delete Confirmation Dlg",
	"PP Choose Foreground Emblem",
	"PP Choose Primary Color",
	"PP Choose Secondary Color",
	"PP Choose Model",
	"PP Voice Settings Menu",
	"PP Choose Voice Mask",
	"PP Voice thru TV",
	"PP Edit Rotation List",
	"PP XBL Status Menu",
	"PP Appear Offline",
	"PP Auto-Offline",
	"Game Engine Category Listing",
	"Edit Slayer Menu",
	"Edit KOTH Menu",
	"Edit Race Menu",
	"Edit Oddball Menu",
	"Edit Juggernaut Menu",
	"Edit Headhunter Menu",
	"Edit CTF Menu",
	"Edit Assault Menu",
	"Edit Slayer Score to Win",
	"Edit Slayer Time Limit",
	"Edit Slayer Teams",
	"Edit Slayer Score 4 Killing",
	"Edit Slayer Kill in Order",
	"Edit Slayer Death Pt Loss",
	"Edit Slayer Suicide Pt Loss",
	"Edit Slayer Dmg After Kill",
	"Edit Slayer Dmg After Death",
	"Edit Slayer Speed After Kill",
	"Edit Slayer Speed After Death",
	"Edit KOTH Score to Win",
	"Edit KOTH Time Limit",
	"Edit KOTH Teams",
	"Edit KOTH Moving Hills",
	"Edit KOTH Uncontesed Control",
	"Edit KOTH Xtra Dmg",
	"Edit Race Laps to Win",
	"Edit Race Time Limit",
	"Edit Race Teams",
	"Edit Race Team Scoring",
	"Edit Race Type",
	"Edit Race Flag Order",
	"Edit Race Game End Condition",
	"Edit Race Dmg with Laps",
	"Edit Race Speed with Laps",
	"Edit Oddball Time to Win",
	"Edit Oddball Time Limit",
	"Edit Oddball Teams",
	"Edit Oddball Ball Spawn Count",
	"Edit Oddball Ball Waypoints",
	"Edit Oddball Damage with Ball",
	"Edit Oddball Speed with Ball",
	"Edit Oddball Invisibility with Ball",
	"Edit Jug Score to Win",
	"Edit Jug Time Limit",
	"Edit Jug Pts for Killing Jugger",
	"Edit Jug Count",
	"Edit Jug Species",
	"Edit Jug Starting Equip",
	"Edit Jug Damage",
	"Edit Jug Health",
	"Edit Jug Speed",
	"Edit Jug Regeneration",
	"Edit Jug Waypoints",
	"Edit HH Score to Win",
	"Edit HH Time Limit",
	"Edit HH Teams",
	"Edit HH Death Pt Loss",
	"Edit HH Suicide Pt Loss",
	"Edit HH Speed with Token",
	"Edit HH Dropped Token Lifetime",
	"Edit HH Score Multiplier",
	"Edit CTF Score to Win",
	"Edit CTF Time Limit",
	"Edit CTF Tie Resolution",
	"Edit CTF Single Flag",
	"Edit CTF Role Swapping",
	"Edit CTF Flag at Home to Score",
	"Edit CTF Flag Must Reset",
	"Edit CTF Dmg with Flag",
	"Edit CTF Speed with Flag",
	"Edit Assault Score to Win",
	"Edit Assault Time Limit",
	"Edit Assault Tie Resolution",
	"Edit Assault Single Flag",
	"Edit Assault Role Swapping",
	"Edit Assault Enemy Flag at Home to Score",
	"Edit Assault Flag Must Reset",
	"Edit Assault Dmg with Flag",
	"Edit Assault Speed with Flag",
	"Edit Player Number of Lives",
	"Edit Player Max Health",
	"Edit Player Shields",
	"Edit Player Respawn Time",
	"Edit Player Count",
	"Edit Player Invisibility",
	"Edit Player Suicide Penalty",
	"Edit Player Friendly Fire",
	"Edit Item Respawn Grenades",
	"Edit Item Powerups",
	"Edit Item Weapon Set",
	"Edit Item Starting Equipment",
	"Edit Item Warthogs",
	"Edit Item Ghosts",
	"Edit Item Scorpions",
	"Edit Item Banshees",
	"Edit Item Mongeese",
	"Edit Item Shadows",
	"Edit Item Wraiths",
	"Edit Indicator Objectives",
	"Edit Indicator Players on Motion Sensor",
	"Edit Indicator Invisible Players on Motion Sensor",
	"Edit Indicator Friends",
	"Edit Indicator Enemies",
	"Edit Player Options",
	"Edit Item Options",
	"Edit Indicator Options",
	"Virtual Keyboard",
	"Custom Game Menu",
	"Slayer Quick Options",
	"KOTH Quick Options",
	"Race Quick Options",
	"Oddball Quick Options",
	"Jugger Quick Options",
	"HH Quick Options",
	"CTF Quick Options",
	"Assault Quick Options",
	"Pick New Squad Leader",
	"Variant Editing Options Menu",
	"Playlist List-Settings",
	"Playlist Contents",
	"Playlist Selected Options",
	"Xbox Live Task Progress",
	"PP Vibration Settings",
	"Boot Player Dialog",
	"Postgame Stats-Lobby",
	"XBox Live Main Menu",
	"Edit Terries Menu",
	"Edit Terries Score to Win",
	"Edit Terries Time Limit",
	"Edit Terries Teams",
	"Terries Quick Options",
	"XBox Live Notification Beeper",
	"Player Profile Select-Fancy",
	"Saved Game File Actions Dialog",
	"MP Start Menu",
	"MP Start Player Settings",
	"MP Start Handicap Settings",
	"MP Start Change Teams",
	"MP Start Admin Settings",
	"MP Start Controller Settings",
	"MP Start Voice Settings",
	"MP Start Online Status",
	"MPAlpha Legal Warning",
	"Squad Join Progress Dialog",
	"MP Alpha Postgame Legal Warning",
	"MP Map Select-Lobby",
	"MP Variant Type-Lobby",
	"MP Variant List-Lobby",
	"Loading Progress",
	"Matchmaking Progress",
	"Live Message Display",
	"Fade-in From Black",
	"Live Player Profile",
	"Live Clan Profile",
	"Live Message Send",
	"Friends Options Dialog",
	"Clan Options Dialog",
	"Campaign Options Dialog",
	"Optimatch Hoppers Fullscreen",
	"Playlist List-dialog",
	"Variant Editing Format",
	"Variant Quick Options Format",
	"Variant Param Setting Format",
	"Vehicle Options",
	"Match Options",
	"Player Options",
	"Team Options",
	"Game Options",
	"Equipment Options",
	"Multiple Choice Dialog",
	"Network Transition Progress",
	"Xbox Live Stats",
	"PP Choose Background Emblem",
	"PP Buttons Qtr",
	"PP Stix Qtr",
	"Clan Member Privs",
	"Optimatch Hoppers Lobby",
	"Saved game file dialog",
	"XYZZY",
	"Error OK Cancel Large",
	"YZZYX",
	"Subtitle Display"
};

TAG_ENUM(user_interface_screen_widget_definition_button_key_type_enum, 23)
{
	"NONE",
	"A=SELECT B=BACK",
	"A=SELECT B=CANCEL",
	"A=ENTER B=CANCEL",
	"Y=XBOX LIVE PLAYERS",
	"X=FRIENDS OPTIONS",
	"X=CLAN OPTIONS",
	"X=RECENT PLAYERS OPTIONS",
	"X=OPTIONS",
	"A=SELECT",
	"X=SETTINGS A=SELECT B=BACK",
	"X=DELETE A=SELECT B=DONE",
	"A=ACCEPT",
	"B=CANCEL",
	"Y=XBOX_LIVE_PLAYERS A=SELECT B=BACK",
	"Y=XBOX_LIVE_PLAYERS A=SELECT B=CANCEL",
	"Y=XBOX_LIVE_PLAYERS A=ENTER B=CANCEL",
	"Y=XBOX_LIVE_PLAYERS A=SELECT",
	"Y=XBOX_LIVE_PLAYERS A=SELECT B=DONE",
	"Y=XBOX_LIVE_PLAYERS A=ACCEPT",
	"Y=XBOX_LIVE_PLAYERS B=CANCEL",
	"X=DELETE A=SELECT B=BACK",
	"A=OK"
};

TAG_ENUM(user_interface_screen_widget_definition_shape_group_enum, 33)
{
	"NONE",
	"00",
	"01",
	"02",
	"03",
	"04",
	"05",
	"06",
	"07",
	"08",
	"09",
	"10",
	"11",
	"12",
	"13",
	"14",
	"15",
	"16",
	"17",
	"18",
	"19",
	"20",
	"21",
	"22",
	"23",
	"24",
	"25",
	"26",
	"27",
	"28",
	"29",
	"30",
	"31"
};

TAG_GROUP(user_interface_screen_widget_definition, USER_INTERFACE_SCREEN_WIDGET_DEFINITION_TAG, 898, sizeof(s_user_interface_screen_widget_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	FIELD_EXPLANATION("Notes on screen widgets:", 
		"- the widget coordinate system is a left-handed system (+x to the right, +y up, +z into the screen)\n"
		"  with the origin centered in the display (regardless of display size)\n"
		"- for widget component placement, all coordinates you define in the tag specifiy the object's\n"
		"  placement prior to the application of any animation\n"
		"- all coordinates you define are local to that object\n"
		"- all text specific to objects in the screen comes from the screen's string list tag\n"
		"  all of the string indices you may need to specify will refer to the screen's string list tag\n"
		"- a pane may contain either buttons OR a list OR a table-view, but never a combination of those\n"
		"  (widget won't function correctly if you try that)\n"
		"- all text is centered unless you specify otherwise"),
	FIELD_EXPLANATION("Flags", "Set misc. screen behavior here"),
	{ _field_long_flags, "flags", &user_interface_screen_widget_definition_flags },
	{ _field_enum, "screen ID", &user_interface_screen_widget_definition_screen_id_enum },
	FIELD_USELESS_PAD(2),
	FIELD_USELESS_PAD(2),
	FIELD_EXPLANATION("Button Key", 
		"The labels here are just a guide; the actual string used comes from the Nth position\n"
		"of this button key entry as found in the ui globals button key string list tag"),
	{ _field_enum, "button key type", &user_interface_screen_widget_definition_button_key_type_enum },
	FIELD_EXPLANATION("Default Text Color", "Any ui elements that don't explicitly set a text color will use this color"),
	{ _field_real_argb_color, "text color" },
	FIELD_EXPLANATION("Screen Text", "All text specific to this screen"),
	{ _field_tag_reference, "string list tag", &global_multilingual_unicode_string_list_reference },
	FIELD_EXPLANATION("Panes", "Define the screen's panes here (normal screens have 1 pane, tab-view screens have 2+ panes)"),
	{ _field_block, "panes", &window_pane_reference_block },
	FIELD_EXPLANATION("Shape Group", "If the screen is to have a shape group, specify it here (references group in user interface globals tag)"),
	{ _field_enum, "shape group", &user_interface_screen_widget_definition_shape_group_enum },
	FIELD_PAD(2),
	FIELD_EXPLANATION("More Screen Parameters", "These are down here because they got added on later. Have a nice day."),
	{ _field_string_id, "header string id" },
	FIELD_EXPLANATION("Local strings", "String IDs here allow defining new string ids that are visible only to this screen."),
	{ _field_block, "local strings", &local_string_id_list_section_reference_block },
	FIELD_EXPLANATION("Local bitmaps", "Bitmaps here allow adding a bitmap that's accessible in code for use in this screen."),
	{ _field_block, "local bitmaps", &local_bitmap_reference_block },
	FIELD_EXPLANATION("LEVEL LOAD PROGRESS FIELDS", "These are used only for level load progress bitmaps"),
	{ _field_real_rgb_color, "source color" },
	{ _field_real_rgb_color, "destination color" },
	{ _field_real, "accumulate zoom scale x" },
	{ _field_real, "accumulate zoom scale y" },
	{ _field_real, "refraction scale x" },
	{ _field_real, "refraction scale y" },
	FIELD_EXPLANATION("Mouse cursors", ""),
	{ _field_tag_reference, "mouse cursor definition", &mouse_cursor_definition_reference },
	FIELD_USELESS_PAD(40),
	FIELD_TERMINATOR
};

TAG_BLOCK(user_interface_widget_reference_block, k_maximum_number_of_screen_widgets, sizeof(s_user_interface_widget_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "widget tag", &global_user_interface_screen_widget_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(persistent_background_animation_block, k_maximum_number_of_persisant_animations, sizeof(s_persistant_animation_reference), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	{ _field_long_integer, "animation period:milliseconds" },
	{ _field_block, "interpolated keyframes", &background_animation_keyframe_reference_block },
	FIELD_TERMINATOR
};

TAG_ENUM(ui_error_enum, 192)
{
	"error_unknown",
	"error_generic",
	"error_generic_networking",
	"error_system_link_generic_join_failure",
	"error_system_link_no_network_connection",
	"error_system_link_connection_lost",
	"error_network_game_oos",
	"error_xbox_live_sign_out_confirmation",
	"error_confirm_revert_to_last_save",
	"error_confirm_quit_without_save",
	"error_confirm_delete_player_profile",
	"error_confirm_delete_variant_file",
	"error_player_profile_creation_failed",
	"error_variant_profile_creation_failed",
	"error_playlist_creation_failed",
	"error_core_file_load_failed",
	"error_mu_removed_during_player_profile_save",
	"error_mu_removed_during_variant_save",
	"error_mu_removed_during_playlist_save",
	"error_message_saving_to_mu",
	"error_message_saving_file",
	"error_message_creating_player_profile",
	"error_message_creating_variant_profile",
	"error_message_saving_checkpoint",
	"error_failed_to_load_player_profile",
	"error_failed_to_load_variant",
	"error_failed_to_load_playlist",
	"error_failed_to_load_save_game",
	"error_controller1_removed",
	"error_controller2_removed",
	"error_controller3_removed",
	"error_controller4_removed",
	"error_need_more_free_blocks_to_save",
	"error_maximum_saved_game_files_already_exist",
	"error_dirty_disk",
	"error_xblive_cannot_access_service",
	"error_xblive_title_update_required",
	"error_xblive_servers_too_busy",
	"error_xblive_duplicate_logon",
	"error_xblive_account_management_required",
	"error_warning_xblive_recommended_messages_available",
	"error_xblive_invalid_match_session",
	"error_warning_xblive_poor_network_performance",
	"error_not_enough_open_slots_to_join_match_session",
	"error_xblive_corrupt_download_content",
	"error_confirm_xblive_corrupt_saved_game_file_removal",
	"error_xblive_invalid_user_account",
	"error_confirm_boot_clan_member",
	"error_confirm_controller_sign_out",
	"error_beta_xblive_service_qos_report",
	"error_beta_feature_disabled",
	"error_beta_network_connection_required",
	"error_confirm_friend_removal",
	"error_confirm_boot_to_dash",
	"error_confirm_launch_xdemos",
	"error_confirm_exit_game_session",
	"error_xblive_connection_to_xbox_live_lost",
	"error_xblive_message_send_failure",
	"error_network_link_lost",
	"error_network_link_required",
	"error_xblive_invalid_passcode",
	"error_join_aborted",
	"error_join_session_not_found",
	"error_join_qos_failure",
	"error_join_data_decode_failure",
	"error_join_game_full",
	"error_join_game_closed",
	"error_join_version_mismatch",
	"error_join_failed_unknown_reason",
	"error_join_failed_friend_in_matchmade_game",
	"error_player_profile_name_must_be_unique",
	"error_variant_name_must_be_unique",
	"error_playlist_name_must_be_unique",
	"error_saved_film_name_must_be_unique",
	"error_no_free_slots_player_profile",
	"error_no_free_slots_variant",
	"error_no_free_slots_playlist",
	"error_no_free_slots_saved_film",
	"error_need_more_space_for_player_profile",
	"error_need_more_space_for_variant",
	"error_need_more_space_for_playlist",
	"error_need_more_space_for_saved_film",
	"error_cannot_set_privileges_on_member_whose_data_not_known",
	"error_cant_delete_default_profile",
	"error_cant_delete_default_variant",
	"error_cant_delete_default_playlist",
	"error_cant_delete_default_saved_film",
	"error_cant_delete_profile_in_use",
	"error_player_profile_name_must_have_alphanumeric_characters",
	"error_variant_name_must_have_alphanumeric_characters",
	"error_playlist_name_must_have_alphanumeric_characters",
	"error_saved_film_name_must_have_alphanumeric_characters",
	"error_teams_not_a_member",
	"error_teams_insufficient_privileges",
	"error_teams_server_busy",
	"error_teams_team_full",
	"error_teams_member_pending",
	"error_teams_too_many_requests",
	"error_teams_user_already_exists",
	"error_teams_user_not_found",
	"error_teams_user_teams_full",
	"error_teams_no_task",
	"error_teams_too_many_teams",
	"error_teams_team_already_exists",
	"error_teams_team_not_found",
	"error_teams_name_contains_bad_words",
	"error_teams_description_contains_bad_words",
	"error_teams_motto_contains_bad_words",
	"error_teams_url_contains_bad_words",
	"error_teams_no_admin",
	"error_teams_cannot_set_privileges_on_member_whose_data_not_known",
	"error_live_unknown",
	"error confirm_delete_profile",
	"error confirm_delete_playlist",
	"error confirm_delete_saved_film",
	"error confirm_live_sign_out",
	"error confirm_confirm_friend_removal",
	"error confirm_promotion_to_superuser",
	"error warn_no_more_clan_superusers",
	"error confirm_corrupt_profile",
	"error confirm_xbox_live_sign_out",
	"error confirm_corrupt_game_variant",
	"error confirm_leave_clan",
	"error confirm_corrupt_playlist",
	"error_cant_join_gameinvite_without_signon",
	"error confirm_proceed_to_crossgame_invite",
	"error confirm_decline_crossgame_invite",
	"error warn_insert_cd_for_crossgame_invite",
	"error need more space for saved game",
	"error saved game cannot be loaded",
	"error confirm controller signout with guests",
	"error warning party closed",
	"error warning party required",
	"error warning party full",
	"error warning player in mm game",
	"error xblive failed to sign in",
	"error cant sign out master with guests",
	"error obsolete dot command",
	"error not unlocked",
	"confirm leave lobby",
	"error confirm party leader leave matchmaking",
	"error confirm single box leave matchmaking",
	"error invalid clan name",
	"error player list full",
	"error blocked by player",
	"error friend pending",
	"error too many requests",
	"error player already in list",
	"error gamertag not found",
	"error cannot message self",
	"error warning last overlord cant leave clan",
	"error confirm boot player",
	"error confirm party member leave pcr",
	"error cannot sign in during countdown",
	"error xbl invalid user",
	"error xbl user not authorized",
	"OBSOLETE",
	"OBSOLETE2",
	"error xbl banned xbox",
	"error xbl banned user",
	"error xbl banned title",
	"error confirm exit game session leader",
	"error message objectionable content",
	"error confirm enter downloader",
	"error confirm block user",
	"error confirm negative feedback",
	"error confirm change clan member level",
	"error blank gamertag",
	"confirm save & quit game",
	"error cant join during matchmaking",
	"error confirm restart level",
	"matchmaking failure generic",
	"matchmaking failure missing content",
	"matchmaking failure aborted",
	"matchmaking failure membership changed",
	"confirm end game session",
	"confirm exit game session only player",
	"confirm exit game session xbox live ranked leader",
	"confirm exit game session xbox live ranked",
	"confirm exit game session xbox live leader",
	"confirm exit game session xbox live only player",
	"confirm exit game session xbox live",
	"recipient's list full",
	"confirm quit campaign (no save)",
	"xblive connection to xbox live lost save and quit",
	"booted from session",
	"confirm_exit_game_session_xbox_live_guest",
	"confirm_exit_game_session_xbox_live_ranked_only_player",
	"confirm_exit_game_session_xbox_live_unranked_only_player",
	"confirm_exit_game_session_xbox_live_unranked_leader",
	"confirm_exit_game_session_xbox_live_unranked",
	"cant join friend while in matchmade game"
};

TAG_ENUM(ui_error_default_button_enum, 3)
{
	"no default",
	"default ok",
	"default cancel"
};

TAG_FLAGS(ui_error_flags, 1)
{
	"use large dialog"
};

TAG_BLOCK(ui_error_block, k_ui_maximum_error_per_category_count, sizeof(s_ui_error), NULL, NULL, NULL)
{
	{ _field_long_enum, "error", &ui_error_enum },
	{ _field_word_flags, "flags", &ui_error_flags },
	{ _field_char_enum, "default button", &ui_error_default_button_enum },
	FIELD_PAD(1),
	{ _field_string_id, "title" },
	{ _field_string_id, "message" },
	{ _field_string_id, "ok" },
	{ _field_string_id, "cancel" },
	FIELD_TERMINATOR
};

TAG_BLOCK(ui_error_category_block, k_maximum_error_category_count, sizeof(s_ui_error_category), NULL, NULL, NULL)
{
	{ _field_string_id, "category name^" },
	{ _field_word_flags, "flags", &ui_error_flags },
	{ _field_char_enum, "default button", &ui_error_default_button_enum },
	FIELD_PAD(1),
	{ _field_tag_reference, "string tag", &global_multilingual_unicode_string_list_reference },
	{ _field_string_id, "default title" },
	{ _field_string_id, "default message" },
	{ _field_string_id, "default ok" },
	{ _field_string_id, "default cancel" },
	{ _field_block, "error block", &ui_error_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(skill_to_rank_mapping_block, UNSIGNED_SHORT_MAX, sizeof(s_skill_to_rank_mapping), NULL, skill_to_rank_mapping_block_format, NULL)
{
	{ _field_short_integer_bounds, "skill bounds" },
	FIELD_TERMINATOR
};

TAG_GROUP(user_interface_shared_globals_definition, USER_INTERFACE_SHARED_GLOBALS_DEFINITION_TAG, 1, sizeof(s_user_interface_shared_globals), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	FIELD_PAD(2),
	FIELD_PAD(2),
	FIELD_PAD(16),
	FIELD_PAD(8),
	FIELD_PAD(8),
	FIELD_PAD(16),
	FIELD_PAD(8),
	FIELD_PAD(8),
	FIELD_EXPLANATION("UI Rendering Globals", "miscellaneous rendering globals, more below..."),
	{ _field_real, "overlayed screen alpha mod" },
	{ _field_short_integer, "inc. text update period:milliseconds" },
	{ _field_short_integer, "inc. text block character:ASCII code" },
	{ _field_real, "callout text scale" },
	{ _field_real_argb_color, "progress bar color" },
	{ _field_real, "near clip plane distance:objects closer than this are not drawn" },
	{ _field_real, "projection plane distance:distance at which objects are rendered when z=0 (normal size)" },
	{ _field_real, "far clip plane distance:objects farther than this are not drawn" },
	FIELD_EXPLANATION("Overlayed UI Color", "This is the color of the overlayed ui effect; the alpha component is the maximum opacity"),
	{ _field_real_argb_color, "overlayed interface color" },
	FIELD_PAD(12),
	FIELD_EXPLANATION("Displayed Errors", "For each error condition displayed in the UI, set the title and description string ids here"),
	{ _field_block, "errors", &ui_error_category_block },
	FIELD_EXPLANATION("Cursor Sound", "This is the sound that plays as you tab through items"),
	{ _field_tag_reference, "sound tag", &global_sound_reference },
	FIELD_EXPLANATION("Selection Sound", "This is the sound that plays when an item is selected"),
	{ _field_tag_reference, "sound tag", &global_sound_reference },
	FIELD_EXPLANATION("Error Sound", "This is the sound that plays to alert the user that something went wrong"),
	{ _field_tag_reference, "sound tag", &global_sound_reference },
	FIELD_EXPLANATION("Advancing Sound", "This is the sound that plays when advancing to a new screen"),
	{ _field_tag_reference, "sound tag", &global_sound_reference },
	FIELD_EXPLANATION("Retreating Sound", "This is the sound that plays when retreating to a previous screen"),
	{ _field_tag_reference, "sound tag", &global_sound_reference },
	FIELD_EXPLANATION("Initial Login Sound", "This is the sound that plays when advancing past the initial login screen"),
	{ _field_tag_reference, "sound tag", &global_sound_reference },
	FIELD_EXPLANATION("VKBD Cursor Sound", "This is the sound that plays when cursoring in the vkeyboard"),
	{ _field_tag_reference, "sound tag", &global_sound_reference },
	FIELD_EXPLANATION("VKBD Character Insertion Sound", "This is the sound that plays when selecting buttons in the vkeyboard"),
	{ _field_tag_reference, "sound tag", &global_sound_reference },
	FIELD_EXPLANATION("Online Notification Sound", "This is the sound that plays when you receive an online notification"),
	{ _field_tag_reference, "sound tag", &global_sound_reference },
	FIELD_EXPLANATION("Tabbed View Pane Tabbing Sound", "This is the sound that plays when tabbing thru views in a tabbed view pane (eg, online menu)"),
	{ _field_tag_reference, "sound tag", &global_sound_reference },
	FIELD_EXPLANATION("Pregame Countdown Timer Sound", "This is the sound that plays as the countdown timer progresses"),
	{ _field_tag_reference, "sound tag", &global_sound_reference },
	{ _field_tag_reference, "", &global_sound_reference },
	FIELD_EXPLANATION("Matchmaking Advance Sound", "This is the sound that plays as matchmaking enters the final stage"),
	{ _field_tag_reference, "sound tag", &global_sound_reference },
	{ _field_tag_reference, "", &global_sound_reference },
	{ _field_tag_reference, "", &global_sound_reference },
	{ _field_tag_reference, "", &global_sound_reference },
	FIELD_EXPLANATION("Global Bitmaps", 
		"Sprite sequences for global ui bitmaps, as follows:\n"
		"1) vkeyboard cursor\n"),
	{ _field_tag_reference, "global bitmaps tag", &global_bitmap_reference },
	FIELD_EXPLANATION("Global Text Strings", "Global UI Text goes here"),
	{ _field_tag_reference, "unicode string list tag", &global_multilingual_unicode_string_list_reference },
	FIELD_EXPLANATION("Screen Animations", "Animations used by screen definitions for transitions and ambient animating"),
	{ _field_block, "screen animations", &animation_reference_block },
	FIELD_EXPLANATION("Polygonal Shape Groups", "Define the various groups of shape-objects for use on any ui screens here"),
	{ _field_block, "shape groups", &shape_group_reference_block },
	FIELD_EXPLANATION("Persistant Background Animations", "These are the animations used by elements that live in the persistant background"),
	{ _field_block, "animations", &persistent_background_animation_block },
	FIELD_EXPLANATION("List Skins", 
		"These define the visual appearances (skins) available for UI lists\n"
		"They are expected to be entered in the following order:\n"
		"0) default\n"
		"1) squad lobby player list\n"
		"2) settings list\n"
		"3) playlist entry list\n"
		"4) variants list\n"
		"5) game browser list\n"
		"6) online player menu\n"
		"7) game setup menu\n"
		"8) playlist contents display\n"
		"9) profile picker\n"
		"10) mp map list\n"
		"11) main menu\n"),
	{ _field_block, "list item skins", &list_skin_reference_block },
	FIELD_EXPLANATION("Additional UI Strings", "These are for specific purposes as noted"),
	{ _field_tag_reference, "button key type strings", &global_multilingual_unicode_string_list_reference },
	{ _field_tag_reference, "game type strings", &global_multilingual_unicode_string_list_reference },
	{ _field_tag_reference, "", &any_tag_reference },
	FIELD_EXPLANATION("Skill to rank mapping table", ""),
	{ _field_block, "skill mappings", &skill_to_rank_mapping_block },
	FIELD_EXPLANATION("WINDOW PARAMETERS", "Various settings for different sized UI windows"),
	{ _field_enum, "full screen header text font", &custom_font_enum },
	{ _field_enum, "large dialog header text font", &custom_font_enum },
	{ _field_enum, "half dialog header text font", &custom_font_enum },
	{ _field_enum, "qtr dialog header text font", &custom_font_enum },
	{ _field_real_argb_color, "default text color" },
	{ _field_rectangle2d, "full screen header text bounds" },
	{ _field_rectangle2d, "full screen button key text bounds" },
	{ _field_rectangle2d, "large dialog header text bounds" },
	{ _field_rectangle2d, "large dialog button key text bounds" },
	{ _field_rectangle2d, "half dialog header text bounds" },
	{ _field_rectangle2d, "half dialog button key text bounds" },
	{ _field_rectangle2d, "qtr dialog header text bounds" },
	{ _field_rectangle2d, "qtr dialog button key text bounds" },
	FIELD_EXPLANATION("Main menu music", "Looping sound that plays while the main menu is active"),
	{ _field_tag_reference, "main menu music", &global_looping_sound_reference },
	{ _field_long_integer, "music fade time:milliseconds" },
	FIELD_TERMINATOR
};

TAG_GROUP(user_interface_globals_definition, USER_INTERFACE_GLOBALS_DEFINITION_TAG, 3, sizeof(s_user_interface_tag_globals), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	FIELD_EXPLANATION("Shared Globals", "This is a reference to the ui shared globals tag"),
	{ _field_tag_reference, "shared globals", &shared_globals_reference },
	FIELD_EXPLANATION("Screen Widgets", "These are the screen widgets"),
	{ _field_block, "screen widgets", &user_interface_widget_reference_block },
	FIELD_EXPLANATION("Multiplayer Variant Settings Interface", "This blob defines the ui for setting multiplayer game variant parameters"),
	{ _field_tag_reference, "mp variant settings ui", &global_multiplayer_variant_settings_interface_reference },
	FIELD_EXPLANATION("Game Hopper Localization Strings", "This is for the loc game hopper strings"),
	{ _field_tag_reference, "game hopper descriptions", &global_multilingual_unicode_string_list_reference },
	FIELD_TERMINATOR
};

#endif

/* ---------- public code */

long user_interface_widget_definition_load(char const *name)
{
#ifdef TAG_BUILD
	return tag_load(USER_INTERFACE_SCREEN_WIDGET_DEFINITION_TAG, name, 0);
#else
	return NONE;
#endif
}

long user_interface_widget_definition_loaded(char const *name)
{
	return tag_loaded(USER_INTERFACE_SCREEN_WIDGET_DEFINITION_TAG, name);
}

s_user_interface_screen_widget_definition const *user_interface_widget_definition_get(long index)
{
	return (s_user_interface_screen_widget_definition const *)tag_get(USER_INTERFACE_SCREEN_WIDGET_DEFINITION_TAG, index);
}

s_list_item_skin_definition const *user_interface_list_skin_definition_get(long index)
{
	return (s_list_item_skin_definition const *)tag_get(USER_INTERFACE_LIST_SKIN_DEFINITION_TAG, index);
}

s_user_interface_tag_globals const *user_interface_globals_definition_get(long index)
{
	return (s_user_interface_tag_globals const *)tag_get(USER_INTERFACE_GLOBALS_DEFINITION_TAG, index);
}

s_user_interface_shared_globals const *user_interface_shared_globals_definition_get(long index)
{
	return (s_user_interface_shared_globals const *)tag_get(USER_INTERFACE_SHARED_GLOBALS_DEFINITION_TAG, index);
}

void user_interface_screen_tag_missing(e_screen_id screen_id)
{
#ifdef TAG_BUILD
	error(_error_silent, "screen tag for screen id #%d (%s) is missing", screen_id, user_interface_screen_widget_definition_screen_id_enum_strings[screen_id]);
#else
	error(_error_silent, "screen tag for screen id #%d is missing", screen_id);
#endif
}

#ifdef TAG_BUILD

/* ---------- private code */

static wchar_t *skill_to_rank_mapping_block_format(long tag_index, tag_block *block, long element_index, wchar_t *string, long size)
{
	s_skill_to_rank_mapping *mapping = TAG_BLOCK_GET_ELEMENT(block, element_index, s_skill_to_rank_mapping);

	csnzprintf(string, size, L"Rank %d: Skill %d to %d", element_index, mapping->minimum_skill, mapping->maximum_skill);

	return string;
}

#endif
