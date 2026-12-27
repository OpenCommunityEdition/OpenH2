#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "debug/menu/debug_menu.h"
#include "debug/menu/debug_menu_item.h"
#include "debug/menu/debug_menu_main.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_text.h"
#include "text/draw_string.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\debug\\menu\\debug_menu.cpp"

enum
{
	k_title_height = 20,
	k_item_height = 20,
	k_item_width = 400,
	k_item_indent_x = 10,
	k_item_indent_y = 2,
	k_item_margin = 10,
	k_value_margin = 60,
	k_screen_height = 480
};

/* ---------- public code */

c_debug_menu::c_debug_menu(c_debug_menu *parent_ref, char const *name_ptr) :
	m_parent_ref(parent_ref)
{
	set_name(name_ptr ? name_ptr : "Menu???");
	set_caption("");
	set_num_items(0);
	set_selection(0);
	set_enabled(true);
}

c_debug_menu::~c_debug_menu()
{
	clear();
}

void c_debug_menu::update()
{
	if (get_selection() >= 0 && get_selection() < get_num_items() && !get_item(get_selection())->get_active())
	{
		short old_selection = get_selection();

		for (short item_index = 1; item_index < get_num_items(); item_index++)
		{
			short index = (item_index + old_selection) % get_num_items();

			if (get_item(index)->get_active())
			{
				set_selection(index);
				break;
			}
		}
	}

	for (short item_index = 0; item_index < get_num_items(); item_index++)
	{
		get_item(item_index)->update();
	}

	gamepad_state const &state = debug_menu_get_gamepad_state();
	gamepad_state const &last_state = debug_menu_get_last_gamepad_state();

	if (get_enabled())
	{
		if (input_key_frames_down(_key_up_arrow) == 1 || state.button_frames[_gamepad_binary_button_dpad_up])
		{
			notify_up();
		}
		else if (input_key_frames_down(_key_down_arrow) == 1 || state.button_frames[_gamepad_binary_button_dpad_down])
		{
			notify_down();
		}
		else if (input_key_frames_down(_key_left_arrow) == 1 || state.button_frames[_gamepad_binary_button_dpad_left])
		{
			try_left();
		}
		else if (input_key_frames_down(_key_right_arrow) == 1 || state.button_frames[_gamepad_binary_button_dpad_right])
		{
			try_right();
		}
		else
		{
			m_last_up = 0;
			m_last_down = 0;
			m_last_left = 0;
			m_last_right = 0;
		}
	}

	if (get_enabled()
		&& get_num_items() > 0
		&& get_item(get_selection())->get_active()
		&& (state.button_frames[_gamepad_analog_button_a] == 1
			|| input_key_frames_down(_keypad_enter) == 1
			|| input_key_frames_down(_key_return) == 1))
	{
		get_item(get_selection())->notify_selected();
		notify_selected(get_selection());
	}
	else if ((!state.button_frames[_gamepad_analog_button_b] && last_state.button_frames[_gamepad_analog_button_b])
		|| input_key_frames_down(_key_end) == 1)
	{
		close(false);
	}
	else
	{
		short seleted_item = NONE;

		for (short key = _key_0; key <= _key_9; key++)
		{
			if (input_key_frames_down(key) == 1)
			{
				seleted_item = key == _key_0 ? 9 : key - _key_1;
				break;
			}
		}

		for (short key = _keypad_0; key <= _keypad_9; key++)
		{
			if (input_key_frames_down(key) == 1)
			{
				seleted_item = key == _keypad_0 ? 9 : key - _keypad_1;
				break;
			}
		}

		if (seleted_item != NONE && seleted_item < get_num_items())
		{
			set_selection(seleted_item);
			get_item(get_selection())->notify_selected();
			notify_selected(get_selection());
		}
	}
}

void c_debug_menu::try_left()
{
	match_assert(THIS_FILE, 159, get_selection()>=0);

	if (debug_menu_get_time() - m_last_left >= get_menu_rate())
	{
		if (get_num_items())
		{
			m_last_left = debug_menu_get_time();

			notify_left();

			if (get_selection() < get_num_items())
			{
				get_item(get_selection())->notify_left();
			}
		}
	}
}

void c_debug_menu::try_right()
{
	match_assert(THIS_FILE, 177, get_selection() >=0);

	if (debug_menu_get_time() - m_last_right >= get_menu_rate())
	{
		if (get_num_items())
		{
			m_last_right = debug_menu_get_time();

			notify_right();

			if (get_selection() < get_num_items())
			{
				get_item(get_selection())->notify_right();
			}
		}
	}
}

void c_debug_menu::open()
{
	for (short item = 0; item < get_num_items(); item++)
	{
		get_item(item)->open();
	}

	set_selection(0);
	set_enabled(true);
}

void c_debug_menu::close(bool selected)
{
	debug_menu_set_active_menu(get_parent(), false);

	notify_closed();

	if (get_parent())
	{
		selected ? get_parent()->notify_selection_closed() : get_parent()->notify_selection_exited();
	}
}

void c_debug_menu::notify_selected(short selection)
{
}

short c_debug_menu::get_menu_rate()
{
	return 5;
}

void c_debug_menu::notify_up()
{
	if (is_active_menu())
	{
		if (debug_menu_get_time() - m_last_up >= get_menu_rate())
		{
			if (get_num_items())
			{
				short old_selection = get_selection();

				m_last_up = debug_menu_get_time();

				do
				{
					if (get_selection() > 0)
					{
						set_selection(get_selection() - 1);
					}
					else
					{
						set_selection(get_num_items() - 1);
					}
				}
				while (!get_item(get_selection())->get_active());

				if (!get_item(get_selection())->get_active())
				{
					set_selection(old_selection);
				}
			}
		}
	}
}

void c_debug_menu::notify_down()
{
	if (is_active_menu())
	{
		if (debug_menu_get_time() - m_last_down >= get_menu_rate())
		{
			if (get_num_items())
			{
				short old_selection = get_selection();

				m_last_down = debug_menu_get_time();

				do
				{
					if (get_selection() < get_num_items() - 1)
					{
						set_selection(get_selection() + 1);
					}
					else
					{
						set_selection(0);
					}
				}
				while (!get_item(get_selection())->get_active());

				if (!get_item(get_selection())->get_active())
				{
					set_selection(old_selection);
				}
			}
		}
	}
}

short c_debug_menu::get_max_active_captions()
{
	short max = 0;

	if (get_caption()[0])
	{
		max = 1;
	}

	for (short caption = 0; caption < DEBUG_MENU_NUM_GLOBAL_CAPTIONS; caption++)
	{
		if (debug_menu_get_caption(caption)[0])
		{
			max = caption + 2;
		}
	}

	return max;
}

bool c_debug_menu::is_active_menu()
{
	bool active_menu = false;

	for (long item_index = 0; item_index < get_num_items(); item_index++)
	{
		if (get_item((short)item_index)->get_active())
		{
			active_menu = true;
			break;
		}
	}

	return active_menu;
}

void c_debug_menu::set_name(char const *name_ptr)
{
	match_assert(THIS_FILE, 441, name_ptr != NULL);

	csstrnzcpy(m_name, name_ptr, sizeof(m_name));
}

short c_debug_menu::get_num_items()
{
	match_assert(THIS_FILE, 477, m_num_items >= 0 && m_num_items <= k_max_items);

	return m_num_items;
}

void c_debug_menu::set_num_items(short num_items)
{
	match_assert(THIS_FILE, 485, num_items >= 0 && num_items <= k_max_items);

	m_num_items = num_items;
}

void c_debug_menu::add_item(c_debug_menu_item *item_ref)
{
	match_assert(THIS_FILE, 493, get_num_items() < k_max_items);

	m_items[get_num_items()] = item_ref;
	set_num_items(get_num_items() + 1);
}

c_debug_menu_item *c_debug_menu::get_item(short item_index)
{
	match_assert(THIS_FILE, 502, get_num_items() >= 0 && get_num_items() < k_max_items);
	match_assert(THIS_FILE, 503, m_items[item_index] != NULL);
	match_assert(THIS_FILE, 504, _tmpl_IN_RANGE<int>(item_index, 0, get_num_items()));

	return m_items[item_index];
}

short c_debug_menu::get_selection()
{
	return m_selection;
}

void c_debug_menu::set_selection(short selection)
{
	match_assert(THIS_FILE, 518, selection >= 0 && (get_num_items() == 0 || selection < get_num_items()));

	m_selection = selection;
}

void c_debug_menu::set_caption(char const *caption_ptr)
{
	csstrnzcpy(m_caption, caption_ptr, sizeof(m_caption));
}

char const *c_debug_menu::get_caption()
{
	return m_caption;
}

void c_debug_menu::clear()
{
	for (short item_index = 0; item_index < get_num_items(); item_index++)
	{
		delete m_items[item_index];
		m_items[item_index] = NULL;
	}

	set_num_items(0);
}
