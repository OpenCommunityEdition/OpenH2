/* ---------- headers */

#include "cseries/cseries.h"
#include "debug/menu/debug_menu_item.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_text.h"
#include "text/draw_string.h"
#include "text/font_group.h"

#include <stdlib.h>

/* ---------- public code */

c_debug_menu_item_numbered::c_debug_menu_item_numbered(c_debug_menu *menu, char const *name, c_debug_menu *child) :
	c_debug_menu_item(menu, name, child, true)
{
}

void c_debug_menu_item_numbered::render_number(point2d const &position)
{
	char buffer[64];
	rectangle2d bounds;

	_itoa_s(get_index() + 1, buffer, sizeof(buffer), 10);
	set_rectangle2d(&bounds, position.x - 3, position.y, 640, 480);
	draw_string_set_font(_terminal_font);
	draw_string_set_color(get_active() ? get_enabled_color() : global_real_argb_black);
	draw_string_set_shadow_color(global_real_argb_black);
	draw_string_set_format(_text_style_plain, _text_justification_left, 0);
	rasterizer_draw_string(&bounds, NULL, NULL, 0, buffer);
}

void c_debug_menu_item_numbered::render(point2d const &position)
{
	point2d super_class_render_position;

	render_number(position);
	set_point2d(&super_class_render_position, position.x + get_indent(), position.y);
	c_debug_menu_item::render(super_class_render_position);
}

short c_debug_menu_item_numbered::get_indent()
{
	return 15;
}
