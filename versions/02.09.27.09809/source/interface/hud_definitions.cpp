/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/cseries_errors.h"
#include "input/input.h"
#include "interface/hud_definitions.h"
#include "interface/hud_messaging_definitions.h"
#include "interface/weapon_hud_interface_definition.h"
#include "math/periodic_functions.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\hud_definitions.cpp"

#ifdef TAG_BUILD
/* ---------- definitions of other files */

extern enum_definition global_periodic_functions_enum;
extern enum_definition shader_framebuffer_blend_functions_enum;
extern tag_reference_definition global_bitmap_reference;
extern tag_reference_definition global_screen_effect_reference;
extern tag_reference_definition global_sound_reference;
extern tag_reference_definition global_multilingual_unicode_string_list_reference;
extern tag_struct_definition global_new_hud_globals_struct;

/* ---------- prototypes */

static bool hud_multitexture_overlay_effector_postprocess(long tag_index, multitexture_overlay_hud_element_effector_definition *effector, bool for_editing);
static char *format_hud_icon(long tag_index, tag_block *block, long element_index, char *string, long string_size);
static bool postprocess_waypoint(long tag_index, hud_waypoint_arrow *waypoint, bool for_editing);
static bool postprocess_hud_globals(long tag_index, bool for_editing);
#endif

/* ---------- globals */

char const *global_hud_anchor_names[NUMBER_OF_HUD_ANCHORS] =
{
	"top_left",
	"top_right",
	"bottom_left",
	"bottom_right",
	"center"
};

#ifdef TAG_BUILD
static char const *global_hud_anchor_enum_definition_strings[] =
{
	"top left",
	"top right",
	"bottom left",
	"bottom right",
	"center",
	"crosshair"
};

enum_definition global_hud_anchor_enum_definition = { NUMBER_OF_HUD_ANCHORS, global_hud_anchor_enum_definition_strings };

static char const *global_hud_use_on_map_type_enum_definition_strings[] =
{
	"any",
	"solo",
	"multiplayer"
};

enum_definition global_hud_use_on_map_type_enum_definition = { NUMBER_OF_HUD_USE_ON_MAP_TYPES, global_hud_use_on_map_type_enum_definition_strings };

static char const *global_hud_blip_type_definition_strings[] =
{
	"medium",
	"small",
	"large"
};

enum_definition global_hud_blip_type_definition = { NUMBER_OF_HUD_BLIP_TYPES, global_hud_blip_type_definition_strings };

static char const *global_hud_scaling_flags_definition_strings[] =
{
	"don't scale offset",
	"don't scale size"
};

flags_definition global_hud_scaling_flags_definition = { NUMBER_OF_HUD_SCALING_FLAGS, global_hud_scaling_flags_definition_strings };

static char const *global_hud_number_flags_definition_strings[] =
{
	"show leading zeros",
	"only show when zoomed",
	"draw a trailing m"
};

flags_definition global_hud_number_flags_definition = { NUMBER_OF_HUD_NUMBER_FLAGS, global_hud_number_flags_definition_strings };

static char const *global_hud_meter_flags_definition_strings[] =
{
	"use min/max for state changes",
	"interpolate between min/max flash colors as state changes",
	"interpolate color along hsv space",
	"...more colors for hsv interpolation",
	"invert interpolation"
};

flags_definition global_hud_meter_flags_definition = { NUMBER_OF_HUD_METER_FLAGS, global_hud_meter_flags_definition_strings };

TAG_FLAGS(hud_screen_effect_mask_flags, NUMBER_OF_HUD_SCREEN_EFFECT_MASK_FLAGS)
{
	"only when zoomed",
	"mirror horizontally",
	"mirror vertically",
	"use new hotness"
};

TAG_FLAGS(hud_screen_effect_convolution_flags, NUMBER_OF_HUD_SCREEN_EFFECT_CONVOLUTION_FLAGS)
{
	"only when zoomed"
};

TAG_FLAGS(hud_screen_effect_light_enhancement_flags, NUMBER_OF_HUD_SCREEN_EFFECT_LIGHT_ENHANCEMENT_FLAGS)
{
	"only when zoomed",
	"connect to flashlight",
	"masked"
};

TAG_FLAGS(hud_screen_effect_desaturation_flags, NUMBER_OF_HUD_SCREEN_EFFECT_DESATURATION_FLAGS)
{
	"only when zoomed",
	"connect to flashlight",
	"additive",
	"masked"
};

TAG_FLAGS(hud_screen_effect_flags, NUMBER_OF_HUD_SCREEN_EFFECT_FLAGS)
{
	"only when zoomed"
};

GLOBAL_TAG_BLOCK(global_hud_screen_effect_definition, MAXIMUM_NUMBER_OF_HUD_SCREEN_EFFECTS, sizeof(struct hud_screen_effect_definition), NULL, NULL, NULL)
{
	FIELD_PAD(4),
	FIELD_EXPLANATION("Mask", "Mask bitmap overlay. Use either a 2D bitmap or an interface bitmap."),
	{ _field_word_flags, "flags", &hud_screen_effect_mask_flags },
	FIELD_PAD(2),
	FIELD_PAD(16),
	{ _field_tag_reference, "mask (fullscreen)", &global_bitmap_reference },
	{ _field_tag_reference, "mask (splitscreen)", &global_bitmap_reference },
	FIELD_PAD(8),
	FIELD_PAD(20),
	FIELD_PAD(24),
	FIELD_PAD(8),
	FIELD_PAD(24),
	FIELD_PAD(20),
	FIELD_PAD(24),
	FIELD_EXPLANATION("Screen effect (fullscreen)", ""),
	{ _field_long_flags, "screen effect flags", &hud_screen_effect_flags },
	FIELD_PAD(32),
	{ _field_tag_reference, "screen effect", &global_screen_effect_reference },
	FIELD_PAD(32),
	FIELD_EXPLANATION("Screen effect (splitscreen)", ""),
	{ _field_long_flags, "screen effect flags", &hud_screen_effect_flags },
	FIELD_PAD(32),
	{ _field_tag_reference, "screen effect", &global_screen_effect_reference },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

TAG_ENUM(hud_multitexture_overlay_effector_type_enum, NUMBER_OF_HUD_MULTITEXTURE_OVERLAY_EFFECTOR_TYPES)
{
	"tint [0,1]",
	"horizontal offset",
	"vertical offset",
	"fade [0,1]"
};

TAG_ENUM(hud_multitexture_overlay_effector_destination_enum, NUMBER_OF_HUD_MULTITEXTURE_OVERLAY_EFFECTOR_DESTINATIONS)
{
	"geometry offset",
	"primary map",
	"secondary map",
	"tertiary map"
};

TAG_ENUM(hud_multitexture_overlay_effector_source_enum, NUMBER_OF_HUD_MULTITEXTURE_OVERLAY_EFFECTOR_SOURCES)
{
	"player pitch",
	"player pitch tangent",
	"player yaw",
	"weapon rounds (loaded)",
	"weapon rounds (inventory)",
	"weapon heat",
	"explicit (uses low bound)",
	"weapon zoom level"
};

TAG_ENUM(hud_multitexture_overlay_blend_function_enum, NUMBER_OF_HUD_MULTITEXTURE_OVERLAY_BLEND_MODES)
{
	"add",
	"subtract",
	"multiply",
	"multiply2x",
	"dot"
};

TAG_ENUM(hud_multitexture_overlay_anchor_enum, NUMBER_OF_HUD_MULTITEXTURE_OVERLAY_ANCHORS)
{
	"texture",
	"screen"
};

TAG_ENUM(hud_multitexture_overlay_wrap_mode_enum, NUMBER_OF_HUD_MULTITEXTURE_OVERLAY_WRAP_MODES)
{
	"clamp",
	"wrap"
};

GLOBAL_TAG_BLOCK(global_hud_multitexture_overlay_effector_definition, MAXIMUM_NUMBER_OF_MULTITEXTURE_OVERLAY_EFFECTORS, sizeof(struct multitexture_overlay_hud_element_effector_definition), hud_multitexture_overlay_effector_postprocess, NULL, NULL)
{
	FIELD_PAD(64),
	FIELD_EXPLANATION("source/destination",
		"These describe the relationship that causes the effect.\n"
		"* destination type is the type of variable you want to be effected\n"
		"* destination tells which texture map (or geometry offset) to apply it to\n"
		"* source says which value to look at when computing the effect"),
	{ _field_enum, "destination type", &hud_multitexture_overlay_effector_type_enum },
	{ _field_enum, "destination", &hud_multitexture_overlay_effector_destination_enum },
	{ _field_enum, "source", &hud_multitexture_overlay_effector_source_enum },
	FIELD_PAD(2),
	FIELD_EXPLANATION("in/out bounds", "When the source is at the lower inbound, the destination ends up the lower outbound and vice-versa applies for the upper values."),
	{ _field_real_bounds, "in bounds:source units" },
	{ _field_real_bounds, "out bounds:pixels" },
	FIELD_PAD(64),
	FIELD_EXPLANATION("tint color bounds", "If destination is tint, these values are used instead of the out bounds."),
	{ _field_real_rgb_color, "tint color lower bound" },
	{ _field_real_rgb_color, "tint color upper bound" },
	FIELD_EXPLANATION("periodic functions", "If you use a periodic function as the source, this lets you tweak it."),
	{ _field_enum, "periodic function", &global_periodic_functions_enum },
	FIELD_PAD(2),
	{ _field_real, "function period:seconds" },
	{ _field_real, "function phase:seconds" },
	FIELD_PAD(32),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(global_hud_multitexture_overlay_definition, MAXIMUM_NUMBER_OF_MULTITEXTURE_OVERLAYS, sizeof(struct multitexture_overlay_hud_element_definition), NULL, NULL, NULL)
{
	FIELD_PAD(2),
	{ _field_short_integer, "type" },
	{ _field_enum, "framebuffer blend func", &shader_framebuffer_blend_functions_enum },
	FIELD_PAD(2),
	FIELD_PAD(32),
	FIELD_EXPLANATION("anchors",
		"where you want the origin of the texture.\n"
		"*\"texture\" uses the texture coordinates supplied\n"
		"*\"screen\" uses the origin of the screen as the origin of the texture"),
	{ _field_enum, "primary anchor", &hud_multitexture_overlay_anchor_enum },
	{ _field_enum, "secondary anchor", &hud_multitexture_overlay_anchor_enum },
	{ _field_enum, "tertiary anchor", &hud_multitexture_overlay_anchor_enum },
	FIELD_EXPLANATION("blending function", "how to blend the textures together"),
	{ _field_enum, "0 to 1 blend func", &hud_multitexture_overlay_blend_function_enum },
	{ _field_enum, "1 to 2 blend func", &hud_multitexture_overlay_blend_function_enum },
	FIELD_PAD(2),
	FIELD_EXPLANATION("map scales", "how much to scale the textures"),
	{ _field_real_point2d, "primary scale" },
	{ _field_real_point2d, "secondary scale" },
	{ _field_real_point2d, "tertiary scale" },
	FIELD_EXPLANATION("map offsets", "how much to offset the origin of the texture"),
	{ _field_real_point2d, "primary offset" },
	{ _field_real_point2d, "secondary offset" },
	{ _field_real_point2d, "tertiary offset" },
	FIELD_EXPLANATION("map", "which maps to use"),
	{ _field_tag_reference, "primary", &global_bitmap_reference },
	{ _field_tag_reference, "secondary", &global_bitmap_reference },
	{ _field_tag_reference, "tertiary", &global_bitmap_reference },
	{ _field_enum, "primary wrap mode", &hud_multitexture_overlay_wrap_mode_enum },
	{ _field_enum, "secondary wrap mode", &hud_multitexture_overlay_wrap_mode_enum },
	{ _field_enum, "tertiary wrap mode", &hud_multitexture_overlay_wrap_mode_enum },
	FIELD_PAD(2),
	FIELD_PAD(184),
	{ _field_block, "effectors", &global_hud_multitexture_overlay_effector_definition },
	FIELD_PAD(128),
	FIELD_TERMINATOR
};

static char const *global_hud_flash_flags_definition_strings[] =
{
	"reverse default/flashing colors"
};

flags_definition global_hud_flash_flags_definition = { NUMBER_OF_HUD_FLASH_FLAGS, global_hud_flash_flags_definition_strings };

TAG_FLAGS(hud_waypoint_arrow_flags, NUMBER_OF_WAYPOINT_FLAGS)
{
	"don't rotate when pointing offscreen"
};

static char const *global_hud_icon_flags_definition_strings[] =
{
	"use text from string_list instead",
	"override default color",
	"width offset is absolute icon width"
};

flags_definition global_hud_icon_flags_definition = { NUMBER_OF_ICON_FLAGS, global_hud_icon_flags_definition_strings };

TAG_REFERENCE_DEFINITION(global_hud_number_reference, HUD_NUMBER_DEFINITION_TAG);

TAG_REFERENCE_DEFINITION(global_hud_globals_reference, HUD_GLOBALS_DEFINITION_TAG);

static unsigned long global_hud_sound_reference_group_tags[] =
{
	SOUND_DEFINITION_TAG,
	LOOPING_SOUND_DEFINITION_TAG,
	NONE
};

tag_reference_definition global_hud_sound_reference = { 0, NONE, global_hud_sound_reference_group_tags };

TAG_GROUP(hud_number, HUD_NUMBER_DEFINITION_TAG, 1, sizeof(struct hud_number_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_tag_reference, "digits bitmap", &global_bitmap_reference },
	{ _field_char_integer, "bitmap digit width" },
	{ _field_char_integer, "screen digit width" },
	{ _field_char_integer, "x offset" },
	{ _field_char_integer, "y offset" },
	{ _field_char_integer, "decimal point width" },
	{ _field_char_integer, "colon width" },
	FIELD_PAD(2),
	FIELD_PAD(76),
	FIELD_TERMINATOR
};

TAG_BLOCK(hud_button_icon_block, NUMBER_OF_GAMEPAD_BUTTONS+NUMBER_OF_GAMEPAD_STICKS, sizeof(struct icon_hud_element_definition), NULL, format_hud_icon, NULL)
{
	ICON_HUD_ELEMENT_FIELDS,
	FIELD_TERMINATOR
};

TAG_BLOCK(hud_waypoint_arrow_block, MAXIMUM_NUMBER_OF_WAYPOINTS, sizeof(struct hud_waypoint_arrow), postprocess_waypoint, NULL, NULL)
{
	{ _field_string, "name^" },
	FIELD_PAD(8),
	{ _field_rgb_color, "color" },
	{ _field_real, "opacity" },
	{ _field_real, "translucency" },
	{ _field_short_integer, "on screen sequence index" },
	{ _field_short_integer, "off screen sequence index" },
	{ _field_short_integer, "occluded sequence index" },
	FIELD_PAD(2),
	FIELD_PAD(16),
	{ _field_long_flags, "flags", &hud_waypoint_arrow_flags },
	FIELD_PAD(24),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(hud_globals_hud_messages_reference, HUD_STATE_MESSAGES_TAG);

TAG_GROUP(hud_globals, HUD_GLOBALS_DEFINITION_TAG, 1, sizeof(struct hud_globals_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, postprocess_hud_globals)
{
	FIELD_EXPLANATION("Messaging parameters", ""),
	HUD_ABSOLUTE_PLACEMENT_FIELDS,
	HUD_PLACEMENT_FIELDS,
	{ _field_tag_reference, "obsolete1", &global_bitmap_reference },
	{ _field_tag_reference, "obsolete2", &global_bitmap_reference },
	{ _field_real, "up time" },
	{ _field_real, "fade time" },
	{ _field_real_argb_color, "icon color" },
	{ _field_real_argb_color, "text color" },
	{ _field_real, "text spacing" },
	{ _field_tag_reference, "item message text", &global_multilingual_unicode_string_list_reference },
	{ _field_tag_reference, "icon bitmap", &global_bitmap_reference },
	{ _field_tag_reference, "alternate icon text", &global_multilingual_unicode_string_list_reference },
	{ _field_block, "button icons", &hud_button_icon_block },
	FIELD_EXPLANATION("HUD HELP TEXT COLOR", ""),
	HUD_COLOR_FIELDS,
	FIELD_PAD(4),
	FIELD_EXPLANATION("Other hud messaging data", ""),
	{ _field_tag_reference, "hud messages", &hud_globals_hud_messages_reference },
	FIELD_EXPLANATION("Objective colors", ""),
	HUD_COLOR_FIELDS,
	{ _field_short_integer, "uptime ticks" },
	{ _field_short_integer, "fade ticks" },
	FIELD_EXPLANATION("Waypoint parameters", "The offset values are how much the waypoint rectangle border is offset from the safe camera bounds"),
	{ _field_real, "top offset" },
	{ _field_real, "bottom offset" },
	{ _field_real, "left offset" },
	{ _field_real, "right offset" },
	FIELD_PAD(32),
	{ _field_tag_reference, "arrow bitmap", &global_bitmap_reference },
	{ _field_block, "waypoint arrows", &hud_waypoint_arrow_block },
	FIELD_PAD(80),
	FIELD_EXPLANATION("Multiplayer parameters", ""),
	{ _field_real, "hud scale in multiplayer" },
	FIELD_PAD(256),
	FIELD_EXPLANATION("Hud globals", ""),
	FIELD_PAD(16),
	{ _field_real, "motion sensor range" },
	{ _field_real, "motion sensor velocity sensitivity#how fast something moves to show up on the motion sensor" },
	{ _field_real, "motion sensor scale [DON'T TOUCH EVER]*" },
	{ _field_rectangle2d, "default chapter title bounds" },
	FIELD_PAD(44),
	FIELD_EXPLANATION("Hud damage indicators", ""),
	{ _field_short_integer, "top offset" },
	{ _field_short_integer, "bottom offset" },
	{ _field_short_integer, "left offset" },
	{ _field_short_integer, "right offset" },
	FIELD_PAD(32),
	{ _field_tag_reference, "indicator bitmap", &global_bitmap_reference },
	{ _field_short_integer, "sequence index" },
	{ _field_short_integer, "multiplayer sequence index" },
	{ _field_argb_color, "color" },
	FIELD_PAD(16),
	FIELD_EXPLANATION("Hud timer definitions", ""),
	FIELD_EXPLANATION("Not much time left flash color", ""),
	HUD_COLOR_FIELDS,
	FIELD_PAD(4),
	FIELD_EXPLANATION("Time out flash color", ""),
	HUD_COLOR_FIELDS,
	FIELD_PAD(4),
	FIELD_PAD(40),
	{ _field_tag_reference, "carnage report bitmap", &global_bitmap_reference },
	FIELD_EXPLANATION("Hud crap that wouldn't fit anywhere else", ""),
	{ _field_short_integer, "loading begin text" },
	{ _field_short_integer, "loading end text" },
	{ _field_short_integer, "checkpoint begin text" },
	{ _field_short_integer, "checkpoint end text" },
	{ _field_tag_reference, "checkpoint sound", &global_sound_reference },
	FIELD_PAD(96),
	{ _field_struct, "new globals", &global_new_hud_globals_struct },
	FIELD_TERMINATOR
};

static char const *hud_button_names[] =
{
	"a button",
	"b button",
	"x button",
	"y button",
	"black button",
	"white button",
	"left trigger",
	"right trigger",
	"dpad up",
	"dpad down",
	"dpad left",
	"dpad right",
	"start button",
	"back button",
	"left thumb button",
	"right thumb button",
	"left stick (not a button)",
	"right stick (not a button)"
};

/* ---------- code */

void postprocess_hud_placement(hud_placement_definition *placement)
{
	if (placement->scale.i <= 0.0f)
	{
		placement->scale.i = 1.0f;
	}

	if (placement->scale.j <= 0.0f)
	{
		placement->scale.j = 1.0f;
	}
}

bool postprocess_hud_sound(long tag_index, void *element, bool for_editing)
{
	match_assert(THIS_FILE, 719, element);

	return true;
}

/* ---------- private code */

static bool hud_multitexture_overlay_effector_postprocess(long tag_index, multitexture_overlay_hud_element_effector_definition *effector, bool for_editing)
{
	if (!for_editing)
	{
		if (effector->destination_type == _hud_multitexture_overlay_effector_type_tint || effector->destination_type == _hud_multitexture_overlay_effector_type_alpha)
		{
			if (effector->out_bounds[0] < 0.0f || effector->out_bounds[0] > 1.0f || effector->out_bounds[1] < 0.0f || effector->out_bounds[1] > 1.0f)
			{
				error(_error_silent, "### ERROR multitexture_overlay does not respect [0,1] bounds\r\n### tell Bernie or Adrian IMMEDIATELY!! (call Bernie @206-280-3764 if after hours)");
				effector->out_bounds[0] = 0.0f;
				effector->out_bounds[1] = 0.0f;
			}
		}
	}

	return true;
}

static char *format_hud_icon(long tag_index, tag_block *block, long element_index, char *string, long string_size)
{
	if (element_index >= 0 && element_index < NUMBEROF(hud_button_names))
	{
		csstrnzcpy(string, hud_button_names[element_index], string_size);
	}
	else
	{
		csstrnzcpy(string, "invalid button", string_size);
	}

	return string;
}

static bool postprocess_waypoint(long tag_index, hud_waypoint_arrow *waypoint, bool for_editing)
{
	return waypoint != NULL;
}

static bool postprocess_hud_globals(long tag_index, bool for_editing)
{
	return true;
}
#endif
