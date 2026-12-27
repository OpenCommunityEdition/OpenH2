/* ---------- headers */

#include "cseries/cseries.h"
#include "debug/menu/debug_menu.h"
#include "debug/menu/debug_menu_item_type.h"
#include "debug/menu/debug_menu_main.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_text.h"
#include "text/draw_string.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\debug\\menu\\debug_menu_item_type.cpp"

/* ---------- public code */

c_debug_menu_item_type::c_debug_menu_item_type(c_debug_menu *menu, char const *name, bool readonly, c_debug_menu_value *value) :
	c_debug_menu_item_numbered(menu, name, NULL),
	m_readonly(readonly),
	m_value(value)
{
	match_assert(THIS_FILE, 20, m_value != NULL);
}

c_debug_menu_item_type::~c_debug_menu_item_type()
{
	match_assert(THIS_FILE, 26, m_value != NULL);

	delete m_value;
}

c_debug_menu_value *c_debug_menu_item_type::get_value()
{
	match_assert(THIS_FILE, 34, m_value != NULL);

	return m_value;
}

void c_debug_menu_item_type::update()
{
	if (get_active())
	{
		get_value()->get();
	}

	c_debug_menu_item::update();
}

void c_debug_menu_item_type::render(point2d const &position)
{
	point2d render_value_position;
	point2d render_number_position;
	point2d super_class_render_position;

	set_point2d(&render_value_position, position.x - 60 - get_indent(), position.y);
	set_point2d(&render_number_position, position.x, position.y);
	set_point2d(&super_class_render_position, position.x + get_indent(), position.y);
	render_value(render_value_position);
	render_number(render_number_position);
	c_debug_menu_item::render(super_class_render_position);
}

void c_debug_menu_item_type::render_value(point2d const &position)
{
	char buffer[1025];
	rectangle2d bounds;

	to_string(buffer, sizeof(buffer) - 1);
	set_rectangle2d(&bounds, position.x + 2, position.y, position.x + 60, position.y + get_menu()->get_item_height());
	if (get_active())
	{
		real const alpha = get_menu()->get_enabled() ? 0.7f : 0.1f;

		debug_menu_draw_rect(position.x, position.y + 2, position.x + 60, position.y + get_menu()->get_item_height() - 4, alpha, get_background_color());
	}

	draw_string_set_font(_terminal_font);
	draw_string_set_color(get_active() && !get_readonly() ? debug_real_argb_grey : global_real_argb_black);
	draw_string_set_shadow_color(global_real_argb_black);
	draw_string_set_format(_text_style_plain, _text_justification_left, 0);
	rasterizer_draw_string(&bounds, NULL, NULL, 0, buffer);
}

c_debug_menu_item_type_bool::c_debug_menu_item_type_bool(c_debug_menu *menu, char const *name, bool readonly, c_debug_menu_value *value) :
	c_debug_menu_item_type(menu, name, readonly, value)
{
}

void c_debug_menu_item_type_bool::notify_left()
{
	c_debug_menu_item::notify_left();

	bool value = debug_value_to_type<bool>(get_value()->get());

	if (!get_readonly())
	{
		get_value()->set(debug_type_to_value<bool>(!value));
	}
}

void c_debug_menu_item_type_bool::notify_right()
{
	c_debug_menu_item::notify_right();

	bool value = debug_value_to_type<bool>(get_value()->get());

	if (!get_readonly())
	{
		get_value()->set(debug_type_to_value<bool>(!value));
	}
}

c_debug_menu_item_type_short::c_debug_menu_item_type_short(c_debug_menu *menu, char const *name, bool readonly, c_debug_menu_value *value, short min, short max, short inc) :
	c_debug_menu_item_type(menu, name, readonly, value),
	m_min(min),
	m_max(max),
	m_inc(inc)
{
}

void c_debug_menu_item_type_short::notify_left()
{
	c_debug_menu_item::notify_left();

	short value = debug_value_to_type<short>(get_value()->get());

	value = PIN(value - m_inc, m_min, m_max);
	if (!get_readonly())
	{
		get_value()->set(debug_type_to_value<short>(value));
	}
}

void c_debug_menu_item_type_short::notify_right()
{
	c_debug_menu_item::notify_right();

	short value = debug_value_to_type<short>(get_value()->get());

	value = PIN(value + m_inc, m_min, m_max);
	if (!get_readonly())
	{
		get_value()->set(debug_type_to_value<short>(value));
	}
}

c_debug_menu_item_type_long::c_debug_menu_item_type_long(c_debug_menu *menu, char const *name, bool readonly, c_debug_menu_value *value, long min, long max, long inc) :
	c_debug_menu_item_type(menu, name, readonly, value),
	m_min(min),
	m_max(max),
	m_inc(inc)
{
}

void c_debug_menu_item_type_long::notify_left()
{
	c_debug_menu_item::notify_left();

	long value = debug_value_to_type<long>(get_value()->get());

	value = PIN(value - m_inc, m_min, m_max);
	if (!get_readonly())
	{
		get_value()->set(debug_type_to_value<long>(value));
	}
}

void c_debug_menu_item_type_long::notify_right()
{
	c_debug_menu_item::notify_right();

	long value = debug_value_to_type<long>(get_value()->get());

	value = PIN(value + m_inc, m_min, m_max);
	if (!get_readonly())
	{
		get_value()->set(debug_type_to_value<long>(value));
	}
}

c_debug_menu_item_type_real::c_debug_menu_item_type_real(c_debug_menu *menu, char const *name, bool readonly, c_debug_menu_value *value, real min, real max, real inc) :
	c_debug_menu_item_type(menu, name, readonly, value),
	m_min(min),
	m_max(max),
	m_inc(inc)
{
}

void c_debug_menu_item_type_real::notify_left()
{
	c_debug_menu_item::notify_left();

	real value = debug_value_to_type<real>(get_value()->get());

	value = PIN(value - m_inc, m_min, m_max);
	if (!get_readonly())
	{
		get_value()->set(debug_type_to_value<real>(value));
	}
}

void c_debug_menu_item_type_real::notify_right()
{
	real value = debug_value_to_type<real>(get_value()->get());

	value = PIN(value + m_inc, m_min, m_max);
	if (!get_readonly())
	{
		get_value()->set(debug_type_to_value<real>(value));
	}
}
