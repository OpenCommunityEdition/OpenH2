#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_text_entry.h"
#include "interface/user_interface_widget_window.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_widget_button.cpp"

/* ---------- public code */

c_button_widget::c_button_widget(short button_index, short controller_mask) :
	c_user_interface_widget(_widget_type_button, controller_mask),
	m_flags(0),
	m_button_index(button_index)
{
}

void c_button_widget::set_string(wchar_t const *string)
{
	get_text()->set_string(string);
}

void c_button_widget::set_string_from_string_id(string_id id)
{
	c_screen_widget *parent_screen = get_parent_screen();

	if (parent_screen != NULL)
	{
		c_static_wchar_string<512> string;

		parent_screen->get_string_by_string_id(id, &string);
		set_string(string);
	}
}

bool c_button_widget::can_receive_mouse_focus()
{
	return true;
}
