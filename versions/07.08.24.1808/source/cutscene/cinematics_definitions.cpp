/* ---------- headers */

#include "cseries/cseries.h"
#include "cutscene/cinematics_definitions.h"
#include "editor/editor_stubs.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"

/* ---------- constants */

enum
{
	k_number_of_cutscene_title_fonts = 12
};

/* ---------- prototypes */

bool cutscene_title_postprocess(long tag_index, void *element, bool for_editing);

/* ---------- globals */

GLOBAL_TAG_FLAGS(scenario_cutscene_camera_flags, NUMBER_OF_SCENARIO_CUTSCENE_CAMERA_FLAGS)
{
	"edit as relative"
};

GLOBAL_TAG_ENUM(scenario_cutscene_camera_types, k_number_of_scenario_camera_types)
{
	"normal",
	"ignore target orientation",
	"dolly",
	"ignore target updates"
};

TAG_ENUM(cutscene_title_justification_enum_definition, k_text_justifications_count)
{
	"left",
	"right",
	"center",
	"custom_text_entry"
};

TAG_ENUM(cutscene_title_font_enum_definition, k_number_of_cutscene_title_fonts)
{
	"terminal font",
	"body text font",
	"title font",
	"super large font",
	"large body text font",
	"split screen hud message font",
	"full screen hud message font",
	"english body text font",
	"hud number font",
	"subtitle font",
	"main menu font",
	"text chat font"
};

GLOBAL_TAG_BLOCK(scenario_cutscene_title_block, k_maximum_scenario_cutscene_titles, sizeof(s_scenario_cutscene_title), cutscene_title_postprocess, NULL, NULL)
{
	{ _field_string_id, "name^" },
	{ _field_rectangle2d, "text bounds (on screen)" },
	{ _field_enum, "justification", &cutscene_title_justification_enum_definition },
	{ _field_enum, "font", &cutscene_title_font_enum_definition },
	{ _field_rgb_color, "text color" },
	{ _field_rgb_color, "shadow color" },
	{ _field_real, "fade in time [seconds]" },
	{ _field_real, "up time [seconds]" },
	{ _field_real, "fade out time [seconds]" },
	FIELD_TERMINATOR
};

/* ---------- code */

bool cutscene_title_postprocess(long tag_index, void *element, bool for_editing)
{
	bool success = true;

	if (!for_editing && !game_in_editor())
	{
		s_scenario_cutscene_title *title = (s_scenario_cutscene_title *)element;

		title->up_time += title->fade_in_time;
	}

	return success;
}
