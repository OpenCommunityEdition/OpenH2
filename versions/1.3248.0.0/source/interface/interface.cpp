#include "mcc/vista.h"

/*
INTERFACE.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cutscene/cinematics.h"
#include "game/game_globals.h"
#include "input/controllers.h"
#include "interface/first_person_weapons.h"
#include "interface/hud.h"
#include "interface/interface.h"
#include "interface/user_interface.h"
#include "interface/user_interface_objectives.h"
#include "main/console.h"
#include "main/main_screenshot.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shell/shell.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"

#include "cseries/system_headers.h"
#include "ime/ime_interface.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\interface.cpp"

#define COLOR_TABLE_DEFINITION_TAG 'colo'

/* ---------- types */

struct color_table_color
{
	char name[32];
	real_argb_color real_color;
};

struct color_table
{
	tag_block colors; /* color_table_color */
};

/* ---------- globals */

/* the name is ours */
static c_ime_interface *ime_interface;

/* ---------- code */

void interface_initialize_for_new_map(void)
{
	hud_initialize_for_new_map();
	draw_string_initialize_for_new_map();
	first_person_weapons_initialize_for_new_map();
	user_interface_objectives_initialize_for_new_map();
	draw_string_set_draw_mode(_terminal_font, _text_style_plain, _text_justification_left, 0, global_real_argb_white, global_real_argb_black);
	console_close();
}

void interface_draw_screen(void)
{
	if (render.user_index != NONE && !screenshot_multiple_page_in_progress())
	{
		hud_draw_screen();
	}
}
