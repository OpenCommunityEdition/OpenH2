/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "interface/gameshell_background_channel.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_callout_block.h"
#include "interface/user_interface_model_block.h"
#include "interface/user_interface_shape_block.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_table_view.h"
#include "interface/user_interface_widget_table_view_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/font_group.h"
#include "text/text_group.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_widget_group.cpp"

enum
{
	k_number_of_screen_ids = 23
};

/* ---------- prototypes */

static bool user_interface_globals_definition_postprocess(long tag_index, s_user_interface_tag_globals *globals, bool for_editing);

/* ---------- globals */

TAG_REFERENCE_DEFINITION(g_user_interface_widget_reference, USER_INTERFACE_SCREEN_WIDGET_DEFINITION_TAG);

TAG_REFERENCE_DEFINITION(g_user_interface_list_skin_reference, USER_INTERFACE_LIST_SKIN_DEFINITION_TAG);

TAG_REFERENCE_DEFINITION(g_user_interface_globals_reference, USER_INTERFACE_GLOBALS_DEFINITION_TAG);

TAG_ENUM(user_interface_font_enum, PUBLIC_FONT_ID_COUNT)
{
	"terminal font",
	"small ui font",
	"large ui font",
	"huge ui font",
	"sp hud font",
	"mp hud font"
};

TAG_FLAGS(user_interface_text_flags, 3)
{
	"left justify text",
	"right justify text",
	"pulsating text"
};

TAG_ENUM(user_interface_animation_index_enum, k_maximum_number_of_widget_animations_per_screen + 1)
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

TAG_BLOCK(button_widget_reference_block, k_maximum_number_of_button_widget_blocks, sizeof(s_button_widget_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "text flags", &user_interface_text_flags },
	{ _field_enum, "animation index", &user_interface_animation_index_enum },
	{ _field_short_integer, "intro animation delay milliseconds" },
	{ _field_short_integer, "string index:set to -1 if there is no text label" },
	{ _field_enum, "custom font", &user_interface_font_enum },
	{ _field_real_argb_color, "text color" },
	{ _field_rectangle2d, "bounds" },
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	FIELD_PAD(16),
	{ _field_terminator }
};

TAG_ENUM(list_skin_index_enum, k_maximum_number_of_list_item_skins)
{
	"default",
	"unused01",
	"unused02",
	"unused03",
	"unused04",
	"unused05",
	"unused06",
	"unused07",
	"unused08",
	"unused09",
	"unused10",
	"unused11",
	"unused12",
	"unused13",
	"unused14",
	"unused15",
	"unused16",
	"unused17",
	"unused18",
	"unused19",
	"unused20",
	"unused21",
	"unused22",
	"unused23",
	"unused24",
	"unused25",
	"unused26",
	"unused27",
	"unused28",
	"unused29",
	"unused30",
	"unused31"
};

TAG_BLOCK(list_reference_block, 1, sizeof(s_list_reference), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	{ _field_enum, "skin index", &list_skin_index_enum },
	{ _field_short_integer, "num. visible items" },
	{ _field_point2d, "bottom left" },
	FIELD_PAD(16),
	{ _field_terminator }
};

TAG_BLOCK(table_view_list_item_reference_block, k_maximum_number_of_table_view_list_cell_blocks, sizeof(s_table_view_list_cell_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "text flags", &user_interface_text_flags },
	{ _field_short_integer, "cell width" },
	{ _field_short_integer, "string index:set to -1 if there is no tag-based text" },
	{ _field_point2d, "bitmap top-left:if there is a bitmap" },
	{ _field_tag_reference, "bitmap tag", &global_bitmap_reference },
	{ _field_terminator }
};

TAG_FLAGS(table_view_list_row_reference_flags, 1)
{
	"unused"
};

TAG_BLOCK(table_view_list_row_reference_block, k_maximum_number_of_table_view_list_row_blocks, sizeof(s_table_view_list_row_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &table_view_list_row_reference_flags },
	{ _field_short_integer, "row height" },
	FIELD_PAD(2),
	{ _field_block, "row cells", &table_view_list_item_reference_block },
	{ _field_terminator }
};

TAG_FLAGS(table_view_list_reference_flags, 1)
{
	"unused"
};

TAG_BLOCK(table_view_list_reference_block, k_maximum_number_of_table_view_list_blocks, sizeof(s_table_view_list_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &table_view_list_reference_flags },
	{ _field_enum, "animation index", &user_interface_animation_index_enum },
	{ _field_short_integer, "intro animation delay milliseconds" },
	{ _field_enum, "custom font", &user_interface_font_enum },
	FIELD_PAD(2),
	{ _field_real_argb_color, "text color" },
	{ _field_point2d, "top-left" },
	{ _field_block, "table rows", &table_view_list_row_reference_block },
	{ _field_terminator }
};

TAG_BLOCK(text_block_reference_block, k_maximum_number_of_text_blocks, sizeof(s_text_block_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "text flags", &user_interface_text_flags },
	{ _field_enum, "animation index", &user_interface_animation_index_enum },
	{ _field_short_integer, "intro animation delay milliseconds" },
	{ _field_short_integer, "string index:set to -1 if there is no tag-based text" },
	{ _field_enum, "custom font", &user_interface_font_enum },
	{ _field_real_argb_color, "text color" },
	{ _field_rectangle2d, "text bounds" },
	{ _field_terminator }
};

TAG_FLAGS(bitmap_block_reference_flags, 1)
{
	"unused"
};

TAG_BLOCK(bitmap_block_reference_block, k_maximum_number_of_bitmap_blocks, sizeof(s_bitmap_block_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &bitmap_block_reference_flags },
	{ _field_enum, "animation index", &user_interface_animation_index_enum },
	{ _field_short_integer, "intro animation delay milliseconds" },
	{ _field_short_integer, "sprite animation speed fps" },
	FIELD_PAD(2),
	{ _field_point2d, "top-left" },
	{ _field_real, "horiz texture wraps/second" },
	{ _field_real, "vert texture wraps/second" },
	{ _field_tag_reference, "bitmap tag", &global_bitmap_reference },
	FIELD_PAD(16),
	{ _field_terminator }
};

TAG_FLAGS(shape_block_reference_flags, 1)
{
	"unused"
};

TAG_BLOCK(point_block_reference_block, k_maximum_points_per_shape, sizeof(point2d), NULL, NULL, NULL)
{
	{ _field_point2d, "coordinates" },
	{ _field_terminator }
};

TAG_BLOCK(shape_block_reference_block, k_maximum_number_of_shape_blocks, sizeof(s_shape_block_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &shape_block_reference_flags },
	{ _field_enum, "animation index", &user_interface_animation_index_enum },
	{ _field_short_integer, "intro animation delay milliseconds" },
	{ _field_real_argb_color, "color" },
	{ _field_block, "points", &point_block_reference_block },
	FIELD_PAD(16),
	{ _field_terminator }
};

TAG_BLOCK(shape_group_reference_block, k_maximum_number_of_shapes_per_group, sizeof(s_shape_group_reference), NULL, NULL, NULL)
{
	{ _field_block, "shapes", &shape_block_reference_block },
	{ _field_terminator }
};

TAG_FLAGS(model_block_reference_flags, 1)
{
	"unused"
};

TAG_ENUM(model_block_reference_model_type_enum, 3)
{
	"character",
	"xbox",
	"xbox controller"
};

TAG_BLOCK(model_block_reference_block, k_maximum_number_of_model_blocks_per_screen, sizeof(s_model_block_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &model_block_reference_flags },
	{ _field_enum, "animation index", &user_interface_animation_index_enum },
	{ _field_short_integer, "intro animation delay milliseconds" },
	{ _field_enum, "model type", &model_block_reference_model_type_enum },
	FIELD_PAD(2),
	{ _field_real_point3d, "centroid" },
	{ _field_real, "scale" },
	FIELD_PAD(16),
	{ _field_terminator }
};

TAG_BLOCK(callout_block_reference_block, k_maximum_number_of_callout_blocks, sizeof(s_callout_block_reference), NULL, NULL, NULL)
{
	{ _field_long_flags, "text flags", &user_interface_text_flags },
	{ _field_enum, "animation index", &user_interface_animation_index_enum },
	{ _field_short_integer, "intro animation delay milliseconds" },
	{ _field_real_argb_color, "text color" },
	{ _field_rectangle2d, "text bounds" },
	{ _field_point2d, "leader target" },
	FIELD_PAD(16),
	{ _field_terminator }
};

TAG_FLAGS(animation_keyframe_reference_flags, 1)
{
	"unused"
};

TAG_BLOCK(screen_animation_keyframe_reference_block, k_maximum_number_of_animation_keyframe_blocks, sizeof(s_animation_keyframe_reference), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	{ _field_real, "alpha" },
	{ _field_real_point3d, "position" },
	{ _field_terminator }
};

TAG_BLOCK(background_animation_keyframe_reference_block, k_maximum_number_of_animation_keyframe_blocks, sizeof(s_gameshell_background_keyframe_definition), NULL, NULL, NULL)
{
	{ _field_long_integer, "start transition index" },
	{ _field_real, "alpha" },
	{ _field_real_point3d, "position" },
	{ _field_terminator }
};

TAG_FLAGS(animation_reference_flags, 1)
{
	"unused"
};

TAG_ENUM(ambient_animation_looping_style_enum, 4)
{
	"NONE",
	"reverse loop",
	"loop",
	"don't loop"
};

TAG_BLOCK(animation_reference_block, k_maximum_number_of_widget_animations_per_screen, sizeof(s_widget_animation_definition), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &animation_reference_flags },
	FIELD_EXPLANATION("Primary Intro Transition", "Defines the primary intro transitional animation"),
	{ _field_long_integer, "animation period:milliseconds" },
	{ _field_block, "keyframes", &screen_animation_keyframe_reference_block },
	FIELD_EXPLANATION("Unused Transition", "this animation isn't used anywhere"),
	{ _field_long_integer, "animation period:milliseconds" },
	{ _field_block, "keyframes", &screen_animation_keyframe_reference_block },
	FIELD_EXPLANATION("Primary Outro Transition", "Defines the primary outro transitional animation"),
	{ _field_long_integer, "animation period:milliseconds" },
	{ _field_block, "keyframes", &screen_animation_keyframe_reference_block },
	FIELD_EXPLANATION("Unused Transition", "this animation isn't used anywhere"),
	{ _field_long_integer, "animation period:milliseconds" },
	{ _field_block, "keyframes", &screen_animation_keyframe_reference_block },
	FIELD_EXPLANATION("Ambient Animation", "Defines the ambient animation"),
	{ _field_long_integer, "animation period:milliseconds" },
	{ _field_enum, "ambient animation looping style", &ambient_animation_looping_style_enum },
	FIELD_PAD(2),
	{ _field_block, "keyframes", &screen_animation_keyframe_reference_block },
	FIELD_PAD(16),
	{ _field_terminator }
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
	{ _field_terminator }
};

TAG_FLAGS(list_skin_flags, 1)
{
	"unused"
};

TAG_GROUP(user_interface_list_skin_definition, USER_INTERFACE_LIST_SKIN_DEFINITION_TAG, 1, sizeof(s_list_item_skin_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_long_flags, "list flags", &list_skin_flags },
	FIELD_PAD(8),
	{ _field_tag_reference, "arrows bitmap", &global_bitmap_reference },
	{ _field_point2d, "up-arrows offset:from bot-left of 1st item" },
	{ _field_point2d, "down-arrows offset:from bot-left of 1st item" },
	FIELD_PAD(32),
	FIELD_EXPLANATION("Item Animations", "Animations ordered as follows:\n0) list item focused\n1) list item unfocused\n2) list item ambient\n"),
	{ _field_block, "item animations", &single_animation_reference_block },
	{ _field_block, "text blocks", &text_block_reference_block },
	FIELD_EXPLANATION("NOTE:", "the bitmap block top-left is actually bottom-left here in list skin land!"),
	{ _field_block, "bitmap blocks", &bitmap_block_reference_block },
	{ _field_terminator }
};

TAG_BLOCK(list_skin_reference_block, k_maximum_number_of_list_item_skins, sizeof(tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "list item skins", &g_user_interface_list_skin_reference },
	{ _field_terminator }
};

TAG_BLOCK(window_pane_reference_block, k_maximum_number_of_window_panes, sizeof(s_window_pane_reference), NULL, NULL, NULL)
{
	{ _field_short_integer, "header text string index:set to -1 if there is no header text" },
	{ _field_enum, "animation index", &user_interface_animation_index_enum },
	FIELD_EXPLANATION("Button Definitions", "If the pane contains buttons, define them here"),
	{ _field_block, "buttons", &button_widget_reference_block },
	FIELD_EXPLANATION("List Definition", "If the pane contains a list, define it here"),
	{ _field_block, "list block", &list_reference_block },
	FIELD_EXPLANATION("Table View Definition", "If the pane contains a table-view, define it here"),
	{ _field_block, "table view", &table_view_list_reference_block },
	FIELD_EXPLANATION("Flavor Item Blocks", "Define additional flavor items here"),
	{ _field_block, "text blocks", &text_block_reference_block },
	{ _field_block, "bitmap blocks", &bitmap_block_reference_block },
	{ _field_block, "model blocks", &model_block_reference_block },
	{ _field_block, "callout blocks", &callout_block_reference_block },
	{ _field_terminator }
};

TAG_FLAGS(screen_widget_flags, 1)
{
	"screen is dialog"
};

TAG_ENUM(screen_id_enum, k_number_of_screen_ids)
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
	"Multiplayer Protocol"
};

TAG_FLAGS(window_pane_reference_flags, 1)
{
	"unused"
};

TAG_ENUM(button_key_type_enum, 17)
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
	"unused",
	"unused",
	"unused",
	"unused",
	"unused",
	"unused",
	"unused"
};

TAG_ENUM(shape_group_index_enum, 33)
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
	{ _field_long_flags, "flags", &screen_widget_flags },
	{ _field_enum, "screen ID", &screen_id_enum },
	FIELD_PAD(2),
	{ _field_short_integer, "header text string index:set to -1 if there is no header text" },
	{ _field_enum, "button key type", &button_key_type_enum },
	FIELD_EXPLANATION("Default Text Color", "Any ui elements that don't explicitly set a text color will use this color"),
	{ _field_real_argb_color, "text color" },
	FIELD_EXPLANATION("Screen Text", "All text specific to this screen"),
	{ _field_tag_reference, "string list tag", &global_unicode_string_list_reference },
	FIELD_EXPLANATION("Panes", "Define the screen's panes here (normal screens have 1 pane, tab-view screens have 2+ panes)"),
	{ _field_block, "panes", &window_pane_reference_block },
	FIELD_EXPLANATION("Shape Group", "If the screen is to have a shape group, specify it here (references group in user interface globals tag)"),
	{ _field_enum, "shape group", &shape_group_index_enum },
	FIELD_PAD(2),
	FIELD_PAD(124),
	{ _field_terminator }
};

TAG_BLOCK(user_interface_widget_reference_block, k_maximum_number_of_screen_widgets, sizeof(tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "widget tag", &g_user_interface_widget_reference },
	{ _field_terminator }
};

static TAG_REFERENCE_DEFINITION(animated_model_model_reference, 'mode');

static TAG_REFERENCE_DEFINITION(animated_model_animations_reference, 'antr');

TAG_BLOCK(animated_model_reference_block, k_maximum_number_of_model_blocks, sizeof(s_animated_model_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "model tag", &animated_model_model_reference },
	{ _field_tag_reference, "animation tag", &animated_model_animations_reference },
	{ _field_terminator }
};

TAG_BLOCK(persistent_background_animation_block, k_maximum_number_of_persisant_animations, sizeof(s_gameshell_background_animation_definition), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	{ _field_long_integer, "animation period:milliseconds" },
	{ _field_block, "interpolated keyframes", &background_animation_keyframe_reference_block },
	{ _field_terminator }
};

TAG_GROUP_FULL(user_interface_globals_definition, USER_INTERFACE_GLOBALS_DEFINITION_TAG, 2, sizeof(s_user_interface_tag_globals), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, user_interface_globals_definition_postprocess, NULL, NULL, NULL)
{
	FIELD_EXPLANATION("Screen Widgets", "These are the screen widgets (will need to be in some sort of order)"),
	{ _field_block, "screen widgets", &user_interface_widget_reference_block },
	FIELD_EXPLANATION("Animated Models", "These will have to come in some sort of order"),
	{ _field_block, "models", &animated_model_reference_block },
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
	FIELD_PAD(176),
	FIELD_EXPLANATION("Basic UI Bitmaps", "These bitmaps are used for the basic UI elements"),
	{ _field_tag_reference, "bitmap tag", &global_bitmap_reference },
	FIELD_EXPLANATION("Global Text Strings", "Global UI Text goes here"),
	{ _field_tag_reference, "unicode string list tag", &global_unicode_string_list_reference },
	FIELD_PAD(12),
	FIELD_EXPLANATION("Screen Animations", "Animations used by screen definitions for transitions and ambient animating"),
	{ _field_block, "screen animations", &animation_reference_block },
	FIELD_EXPLANATION("Polygonal Shape Groups", "Define the various groups of shape-objects for use on any ui screens here"),
	{ _field_block, "shape groups", &shape_group_reference_block },
	FIELD_EXPLANATION("Persistant Background Animations", "These are the animations used by elements that live in the persistant background"),
	{ _field_block, "animations", &persistent_background_animation_block },
	FIELD_EXPLANATION("List Skins", "These define the visual appearances (skins) available for UI lists"),
	{ _field_block, "list item skins", &list_skin_reference_block },
	FIELD_PAD(160),
	FIELD_PAD(164),
	FIELD_EXPLANATION("UI Rendering Globals", "Parameters that control the UI rendering"),
	{ _field_real, "overlayed screen alpha mod" },
	FIELD_EXPLANATION("Header Text", "Parameters that control the screen header text"),
	{ _field_enum, "large header text font", &user_interface_font_enum },
	{ _field_enum, "small header text font", &user_interface_font_enum },
	{ _field_real_argb_color, "header text color" },
	{ _field_rectangle2d, "std screen header text bounds" },
	{ _field_rectangle2d, "dialog screen header text bounds" },
	FIELD_PAD(16),
	{ _field_rectangle2d, "std screen button key bounds" },
	{ _field_rectangle2d, "dialog screen button key bounds" },
	FIELD_EXPLANATION("More Rendering Globals", "I saw a guy at the gym blowdrying his nutsack, that was nasty"),
	{ _field_short_integer, "inc. text update period:milliseconds" },
	{ _field_short_integer, "inc. text block character:ASCII code" },
	{ _field_enum, "callout text font", &user_interface_font_enum },
	FIELD_PAD(2),
	{ _field_real, "callout text scale" },
	{ _field_real_argb_color, "text highlight color" },
	{ _field_real, "near clip plane distance:objects closer than this are not drawn" },
	{ _field_real, "projection plane distance:distance at which objects are rendered when z=0 (normal size)" },
	{ _field_real, "far clip plane distance:objects farther than this are not drawn" },
	{ _field_terminator }
};

/* ---------- private code */

static bool user_interface_globals_definition_postprocess(long tag_index, s_user_interface_tag_globals *globals, bool for_editing)
{
	bool screen_defined[k_number_of_screen_ids] = { false };
	long i;

	for (i = 0; i < globals->screen_widgets.count; i++)
	{
		tag_reference *reference = &((tag_reference *)globals->screen_widgets.address)[i];

		if (reference->index != NONE)
		{
			s_user_interface_screen_widget_definition *definition = (s_user_interface_screen_widget_definition *)tag_get(USER_INTERFACE_SCREEN_WIDGET_DEFINITION_TAG, reference->index);

			screen_defined[definition->screen_id] = true;
		}
	}

	for (i = 0; i < globals->screen_widgets.count; i++)
	{
		tag_reference *reference = &((tag_reference *)globals->screen_widgets.address)[i];

		if (reference->index != NONE)
		{
			s_user_interface_screen_widget_definition *definition = (s_user_interface_screen_widget_definition *)tag_get(USER_INTERFACE_SCREEN_WIDGET_DEFINITION_TAG, reference->index);

			if (screen_defined[definition->screen_id])
			{
				char path[_MAX_PATH];

				tag_get_path(tag_index, path);
				error(_error_silent, "###WARNING there are multiple instances of the ui screen '%s' defined in the user_interface_globals tag '%s'", screen_id_enum.strings[definition->screen_id], path);
			}
		}
	}

	return true;
}
