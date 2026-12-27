/* ---------- headers */

#include "cseries/cseries.h"
#include "debug/menu/debug_menu.h"
#include "debug/menu/debug_menu_item.h"
#include "debug/menu/debug_menu_main.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_text.h"
#include "text/draw_string.h"

/* ---------- constants */

#define THIS_FILE "..\\debug\\menu\\debug_menu_item.cpp"

/* ---------- public code */

c_debug_menu_item::c_debug_menu_item(c_debug_menu *menu, char const *name, c_debug_menu *child, bool active) :
	m_menu(menu),
	m_child(child)
{
	set_name(name ? name : "Item???");
	set_active(active);
	set_data(NONE);
}

c_debug_menu_item::~c_debug_menu_item()
{
	delete m_child;
	m_child = NULL;
}

void c_debug_menu_item::update()
{
}

real_argb_color const *c_debug_menu_item::get_enabled_color()
{
	return get_child() ? debug_real_argb_tv_green : debug_real_argb_grey;
}

real_argb_color const *c_debug_menu_item::get_background_color()
{
	if (get_is_selection())
	{
		static real_argb_color color;
		long const time = debug_menu_get_time();
		long const period = 80;
		real fade = (real)(time % period) / (real)(period - 1);

		fade = fade < 0.5f ? fade * 2.0f : 1.0f - 2.0f * (fade - 0.5f);
		fade = (fade * 0.4f) + 0.05f;

		color.alpha = 1.0f;
		color.red = (debug_real_argb_tv_white->red * fade) + (global_real_argb_black->red * (1.0f - fade));
		color.green = (debug_real_argb_tv_white->green * fade) + (global_real_argb_black->green * (1.0f - fade));
		color.blue = (debug_real_argb_tv_white->blue * fade) + (global_real_argb_black->blue * (1.0f - fade));

		return &color;
	}
	else
	{
		return debug_real_argb_tv_white;
	}
}

void c_debug_menu_item::render(point2d const &position)
{
	real_argb_color const *color = get_active() && get_menu()->get_enabled() ? get_enabled_color() : global_real_argb_black;
	rectangle2d bounds;

	set_rectangle2d(&bounds, position.x, position.y, 640, 480);
	draw_string_set_font(_terminal_font);
	draw_string_set_color(color);
	draw_string_set_shadow_color(global_real_argb_black);
	draw_string_set_format(_text_style_plain, _text_justification_left, 0);
	rasterizer_draw_string(&bounds, NULL, NULL, 0, get_name());
}

void c_debug_menu_item::set_name(char const *name)
{
	match_assert(THIS_FILE, 86, name);

	csstrnzcpy(m_name, name, sizeof(m_name));
}

char const *c_debug_menu_item::get_name()
{
	return m_name;
}

bool c_debug_menu_item::get_is_selection()
{
	return get_menu()->get_selection() == get_index();
}

short c_debug_menu_item::get_index()
{
	for (short item_index = 0; item_index < get_menu()->get_num_items(); item_index++)
	{
		c_debug_menu_item const *item = get_menu()->get_item(item_index);

		if (item == this)
		{
			return item_index;
		}
	}

	match_unreachable(THIS_FILE, 115);

	return 0;
}

void c_debug_menu_item::notify_selected()
{
	if (get_child())
	{
		debug_menu_set_active_menu(get_child(), false);
	}
}

void c_debug_menu_item::open()
{
	set_active(true);
}
