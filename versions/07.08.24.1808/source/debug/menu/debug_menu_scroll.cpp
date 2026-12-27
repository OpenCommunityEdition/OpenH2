/* ---------- headers */

#include "cseries/cseries.h"
#include "debug/menu/debug_menu_main.h"
#include "debug/menu/debug_menu_scroll.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_text.h"
#include "text/draw_string.h"

/* ---------- constants */

#define THIS_FILE "..\\debug\\menu\\debug_menu_scroll.cpp"

enum
{
	k_screen_width = 640,
	k_screen_height = 480
};

/* ---------- public code */

c_debug_menu_scroll::c_debug_menu_scroll(c_debug_menu *parent, short num_visible, char const *name) :
	c_debug_menu(parent, name)
{
	set_num_visible(num_visible);
	set_first(0);
}

void c_debug_menu_scroll::update()
{
	c_debug_menu::update();

	if (get_selection() + 1 >= get_first() + get_num_visible())
	{
		set_first(_tmpl_CEILING(get_first() + 1, _tmpl_FLOOR(get_num_items(), get_num_visible()) - get_num_visible()));
	}

	if (get_selection() - 1 < get_first())
	{
		set_first(_tmpl_FLOOR(get_first() - 1, 0));
	}
}

void c_debug_menu_scroll::render(point2d const &position)
{
	rectangle2d bounds;

	render_background(position);
	render_title(position);
	render_caption(position);
	render_global_caption(position);

	if (get_num_visible() > 0)
	{
		render_items(position, get_first(), get_first() + get_num_visible() - 1);
	}

	draw_string_set_format(_text_style_plain, _text_justification_left, 0);
	draw_string_set_font(_terminal_font);
	draw_string_set_color(debug_real_argb_tv_magenta);
	draw_string_set_shadow_color(global_real_argb_black);

	if (get_first() > 0)
	{
		set_rectangle2d(&bounds, position.x, position.y + get_title_height(), k_screen_width, k_screen_height);
		rasterizer_draw_string(&bounds, NULL, NULL, 0, "^");
		bounds.y0 += get_item_height();
		rasterizer_draw_string(&bounds, NULL, NULL, 0, "|");
	}

	if (get_num_items() - get_first() > get_num_visible())
	{
		set_rectangle2d(
			&bounds,
			position.x,
			position.y + get_title_height() + (get_num_visible() - 2) * get_item_height(),
			k_screen_width,
			k_screen_height);
		rasterizer_draw_string(&bounds, NULL, NULL, 0, "|");
		bounds.y0 += get_item_height();
		rasterizer_draw_string(&bounds, NULL, NULL, 0, "v");
	}
}

short c_debug_menu_scroll::get_num_visible()
{
	return m_num_visible;
}

void c_debug_menu_scroll::set_num_visible(short num_visible)
{
	match_assert(THIS_FILE, 83, num_visible >= 0);

	m_num_visible = num_visible;
}

short c_debug_menu_scroll::get_first()
{
	return m_first;
}

void c_debug_menu_scroll::set_first(short first)
{
	match_assert(THIS_FILE, 96, first >= 0 && first <= _tmpl_FLOOR(get_num_items(), get_num_visible()) - get_num_visible());

	m_first = first;
}

void c_debug_menu_scroll::open()
{
	c_debug_menu::open();
	set_first(0);
}
