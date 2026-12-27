/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "cseries/system_headers.h"
#include "game/game_globals.h"
#include "ime/ime_interface.h"
#include "input/controllers.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/screens/screen_player_profile_edit_menu.h"
#include "interface/screens/screen_variant_editing_options.h"
#include "interface/screens/screen_xbox_live_task_progress_dialog.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/text_group.h"
#include "text/unicode.h"
#include <string.h>

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\virtual_keyboard.cpp"

enum
{
	k_number_of_virtual_keyboard_rows = 5,
	k_number_of_virtual_keyboard_columns = 11,
	k_max_short_buffer_length = 17,
	k_max_buffer_length = 150,
	k_revert_buffer_length = 256,
	k_escaped_buffer_length = 1024,
	k_gamertag_length = 16
};

/* the keys of _event_type_character; the names are ours, the numbers are those of Windows */
enum
{
	_virtual_keyboard_key_backspace = 0x08,
	_virtual_keyboard_key_return = 0x0D,
	_virtual_keyboard_key_escape = 0x1B,
	_virtual_keyboard_key_left = 0x25,
	_virtual_keyboard_key_up,
	_virtual_keyboard_key_right,
	_virtual_keyboard_key_down,
	_virtual_keyboard_key_delete = 0x2E
};

enum
{
	_virtual_keyboard_buffer_text = 2,
	_virtual_keyboard_instructions_text = 3
};

enum e_validation_result
{
	_validation_result_ok = 0,
	_validation_result_invalid_string,
	_validation_result_duplicate_name
};

enum e_keyboard_button
{
	_keyboard_button_one = 0,
	_keyboard_button_two,
	_keyboard_button_three,
	_keyboard_button_four,
	_keyboard_button_five,
	_keyboard_button_six,
	_keyboard_button_seven,
	_keyboard_button_eight,
	_keyboard_button_nine,
	_keyboard_button_zero,
	_keyboard_button_a,
	_keyboard_button_b,
	_keyboard_button_c,
	_keyboard_button_d,
	_keyboard_button_e,
	_keyboard_button_f,
	_keyboard_button_g,
	_keyboard_button_h,
	_keyboard_button_i,
	_keyboard_button_j,
	_keyboard_button_k,
	_keyboard_button_l,
	_keyboard_button_m,
	_keyboard_button_n,
	_keyboard_button_o,
	_keyboard_button_p,
	_keyboard_button_q,
	_keyboard_button_r,
	_keyboard_button_s,
	_keyboard_button_t,
	_keyboard_button_u,
	_keyboard_button_v,
	_keyboard_button_w,
	_keyboard_button_x,
	_keyboard_button_y,
	_keyboard_button_z,
	_keyboard_button_backspace,
	_keyboard_button_space,
	_keyboard_button_left_arrow,
	_keyboard_button_right_arrow,
	_keyboard_button_done,
	_keyboard_button_shift,
	_keyboard_button_caps,
	_keyboard_button_accents,
	_keyboard_button_symbols,
	_keyboard_button_accents_unavailable,
	_keyboard_button_symbols_unavailable,
	k_keyboard_button_count
};

enum e_keyboard_modifier
{
	_modifier_shift_bit = 0,
	_modifier_caps_bit,
	_modifier_accents_bit,
	_modifier_symbols_bit
};

enum e_context_validation_flags
{
	_validation_flag_require_alnum_bit = 0,
	_validation_flag_require_alnum_or_space_bit,
	_validation_flag_allow_empty_bit,
	_validation_flag_gamertag_bit
};

/* ---------- classes */

class c_virtual_keyboard_button : public c_button_widget
{
public:
	c_virtual_keyboard_button() :
		c_button_widget(NONE, 0)
	{
	}

	virtual bool handle_event(s_event_record *event);
	virtual short get_bitmap_sprite_index();
};

class c_screen_virtual_keyboard : public c_screen_widget
{
public:
	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

	c_screen_virtual_keyboard(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual ~c_screen_virtual_keyboard();

	virtual void update();
	virtual void render(rectangle2d const *bounds);
	virtual bool handle_event(s_event_record *event);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_virtual_keyboard::load;
	}

	e_virtual_keyboard_context get_context()
	{
		return m_context;
	}

	void set_context(e_virtual_keyboard_context context)
	{
		m_context = context;
	}

	bool get_shift_state()
	{
		return (m_modifiers & FLAG(_modifier_shift_bit)) ? true : false;
	}

	bool get_caps_state()
	{
		return (m_modifiers & FLAG(_modifier_caps_bit)) ? true : false;
	}

	bool get_accents_state()
	{
		return (m_modifiers & FLAG(_modifier_accents_bit)) ? true : false;
	}

	bool get_symbols_state()
	{
		return (m_modifiers & FLAG(_modifier_symbols_bit)) ? true : false;
	}

	void activate_ime();
	void reset_keyboard_state();
	void cancel();
	char get_next_key(e_event_type event_type);
	e_validation_result validate_buffer_for_context();
	void set_insertion_point(wchar_t *insertion_point);
	void set_text_buffer(wchar_t *buffer, short length);
	void set_variant_saved_game_file_type(e_saved_game_file_type variant_type);
	void button_selected(short button_index);
	void done();
	bool done_context_new_player_profile_name();
	bool done_context_new_player_profile_name_from_start_screen();
	bool done_context_new_player_profile_name_from_controller_sign_in();
	bool done_context_new_player_profile_name_from_solo_campaign_start();
	bool done_context_edit_player_profile_name();
	bool done_context_new_variant_name();
	bool done_context_edit_variant_name();
	bool done_context_new_playlist_name();
	bool done_context_edit_playlist_name();
	bool done_context_new_saved_film_name();
	bool done_context_edit_saved_film_name();
	bool done_context_name_network_squad();
	bool done_context_dot_command();
	bool done_context_search_description();
	bool done_context_text_message();
	bool done_context_text_chat_message();
	bool insert_character(wchar_t character);
	void backspace();
	void move_insertion_point(int direction);
	void shift_selected();
	void caps_selected();
	void accents_selected();
	void symbols_selected();
	void set_characters_according_to_modifiers();

	static bool rename_default_variant_name_is_unique(c_screen_virtual_keyboard *screen);
	static bool profile_name_is_unique(c_screen_virtual_keyboard *screen);
	static bool variant_name_is_unique(c_screen_virtual_keyboard *screen);
	static void message_verification_update(c_screen_xbox_live_task_progress_dialog *dialog);

protected:
	void clear_selected_text();
	void update_text_buffer();
	void precache_button_set(string_id const *button_set, long count);

private:
	e_virtual_keyboard_context m_context;
	e_saved_game_file_type m_variant_saved_game_file_type;
	wchar_t m_revert_buffer[k_revert_buffer_length];
	wchar_t *m_buffer;
	wchar_t *m_insertion_point;
	short m_buffer_length;
	short m_row;
	short m_column;
	short m_modifiers;
	bool m_text_selected;
	c_virtual_keyboard_button m_buttons[k_keyboard_button_count];
	long m_text_verification_task_index;
	bool m_insertion_point_moved; /* nothing reads these two but the destructor; the names are ours */
	bool m_ime_activated;
};

struct s_context_validation_entry
{
	unsigned long flags;
	bool (*unique_check)(c_screen_virtual_keyboard *screen);
};

/* ---------- prototypes */

static bool valid_gamertag_string(wchar_t const *string);
static bool virtual_keyboard_context_allows_ime(e_virtual_keyboard_context context);

/* ---------- globals */

static string_id const k_caps_buttons[k_keyboard_button_count] =
{
	_string_id_numeral_one, _string_id_numeral_two, _string_id_numeral_three, _string_id_numeral_four, _string_id_numeral_five, _string_id_numeral_six, _string_id_numeral_seven, _string_id_numeral_eight,
	_string_id_numeral_nine, _string_id_numeral_zero, _string_id_uppercase_a, _string_id_uppercase_b, _string_id_uppercase_c, _string_id_uppercase_d, _string_id_uppercase_e, _string_id_uppercase_f,
	_string_id_uppercase_g, _string_id_uppercase_h, _string_id_uppercase_i, _string_id_uppercase_j, _string_id_uppercase_k, _string_id_uppercase_l, _string_id_uppercase_m, _string_id_uppercase_n,
	_string_id_uppercase_o, _string_id_uppercase_p, _string_id_uppercase_q, _string_id_uppercase_r, _string_id_uppercase_s, _string_id_uppercase_t, _string_id_uppercase_u, _string_id_uppercase_v,
	_string_id_uppercase_w, _string_id_uppercase_x, _string_id_uppercase_y, _string_id_uppercase_z, _string_id_backspace, _string_id_space, _string_id_left_arrow, _string_id_right_arrow,
	_string_id_done, _string_id_shift, _string_id_caps_lock, _string_id_accents, _string_id_symbols, _string_id_accents, _string_id_symbols
};

static string_id const k_accents_buttons[k_keyboard_button_count] =
{
	_string_id_accent_one, _string_id_accent_two, _string_id_accent_three, _string_id_accent_four, _string_id_accent_five, _string_id_accent_six, _string_id_accent_seven, _string_id_accent_eight,
	_string_id_accent_nine, _string_id_accent_zero, _string_id_accent_a, _string_id_accent_b, _string_id_accent_c, _string_id_accent_d, _string_id_accent_e, _string_id_accent_f,
	_string_id_accent_g, _string_id_accent_h, _string_id_accent_i, _string_id_accent_j, _string_id_accent_k, _string_id_accent_l, _string_id_accent_m, _string_id_accent_n,
	_string_id_accent_o, _string_id_accent_p, _string_id_accent_q, _string_id_accent_r, _string_id_accent_s, _string_id_accent_t, _string_id_accent_u, _string_id_accent_v,
	_string_id_accent_w, _string_id_accent_x, _string_id_accent_y, _string_id_accent_z, _string_id_backspace, _string_id_space, _string_id_left_arrow, _string_id_right_arrow,
	_string_id_done, _string_id_shift, _string_id_caps_lock, _string_id_accents, _string_id_symbols, _string_id_accents, _string_id_symbols
};

static string_id const k_accents_shift_buttons[k_keyboard_button_count] =
{
	_string_id_shift_accent_one, _string_id_shift_accent_two, _string_id_shift_accent_three, _string_id_shift_accent_four, _string_id_shift_accent_five, _string_id_shift_accent_six, _string_id_shift_accent_seven, _string_id_shift_accent_eight,
	_string_id_shift_accent_nine, _string_id_shift_accent_zero, _string_id_shift_accent_a, _string_id_shift_accent_b, _string_id_shift_accent_c, _string_id_shift_accent_d, _string_id_shift_accent_e, _string_id_shift_accent_f,
	_string_id_shift_accent_g, _string_id_shift_accent_h, _string_id_shift_accent_i, _string_id_shift_accent_j, _string_id_shift_accent_k, _string_id_shift_accent_l, _string_id_shift_accent_m, _string_id_shift_accent_n,
	_string_id_shift_accent_o, _string_id_shift_accent_p, _string_id_shift_accent_q, _string_id_shift_accent_r, _string_id_shift_accent_s, _string_id_shift_accent_t, _string_id_shift_accent_u, _string_id_shift_accent_v,
	_string_id_shift_accent_w, _string_id_shift_accent_x, _string_id_shift_accent_y, _string_id_shift_accent_z, _string_id_backspace, _string_id_space, _string_id_left_arrow, _string_id_right_arrow,
	_string_id_done, _string_id_shift, _string_id_caps_lock, _string_id_accents, _string_id_symbols, _string_id_accents, _string_id_symbols
};

static string_id const k_symbols_buttons[k_keyboard_button_count] =
{
	_string_id_symbol_numeral_one, _string_id_symbol_numeral_two, _string_id_symbol_numeral_three, _string_id_symbol_numeral_four, _string_id_symbol_numeral_five, _string_id_symbol_numeral_six, _string_id_symbol_numeral_seven, _string_id_symbol_numeral_eight,
	_string_id_symbol_numeral_nine, _string_id_symbol_numeral_zero, _string_id_symbol_a, _string_id_symbol_b, _string_id_symbol_c, _string_id_symbol_d, _string_id_symbol_e, _string_id_symbol_f,
	_string_id_symbol_g, _string_id_symbol_h, _string_id_symbol_i, _string_id_symbol_j, _string_id_symbol_k, _string_id_symbol_l, _string_id_symbol_m, _string_id_symbol_n,
	_string_id_symbol_o, _string_id_symbol_p, _string_id_symbol_q, _string_id_symbol_r, _string_id_symbol_s, _string_id_symbol_t, _string_id_symbol_u, _string_id_symbol_v,
	_string_id_symbol_w, _string_id_symbol_x, _string_id_symbol_y, _string_id_symbol_z, _string_id_backspace, _string_id_space, _string_id_left_arrow, _string_id_right_arrow,
	_string_id_done, _string_id_shift, _string_id_caps_lock, _string_id_accents, _string_id_symbols, _string_id_accents, _string_id_symbols
};

static string_id const k_shift_buttons[k_keyboard_button_count] =
{
	_string_id_shift_one, _string_id_shift_two, _string_id_shift_three, _string_id_shift_four, _string_id_shift_five, _string_id_shift_six, _string_id_shift_seven, _string_id_shift_eight,
	_string_id_shift_nine, _string_id_shift_zero, _string_id_uppercase_a, _string_id_uppercase_b, _string_id_uppercase_c, _string_id_uppercase_d, _string_id_uppercase_e, _string_id_uppercase_f,
	_string_id_uppercase_g, _string_id_uppercase_h, _string_id_uppercase_i, _string_id_uppercase_j, _string_id_uppercase_k, _string_id_uppercase_l, _string_id_uppercase_m, _string_id_uppercase_n,
	_string_id_uppercase_o, _string_id_uppercase_p, _string_id_uppercase_q, _string_id_uppercase_r, _string_id_uppercase_s, _string_id_uppercase_t, _string_id_uppercase_u, _string_id_uppercase_v,
	_string_id_uppercase_w, _string_id_uppercase_x, _string_id_uppercase_y, _string_id_uppercase_z, _string_id_backspace, _string_id_space, _string_id_left_arrow, _string_id_right_arrow,
	_string_id_done, _string_id_shift, _string_id_caps_lock, _string_id_accents, _string_id_symbols, _string_id_accents, _string_id_symbols
};

static string_id const k_normal_buttons[k_keyboard_button_count] =
{
	_string_id_numeral_one, _string_id_numeral_two, _string_id_numeral_three, _string_id_numeral_four, _string_id_numeral_five, _string_id_numeral_six, _string_id_numeral_seven, _string_id_numeral_eight,
	_string_id_numeral_nine, _string_id_numeral_zero, _string_id_lowercase_a, _string_id_lowercase_b, _string_id_lowercase_c, _string_id_lowercase_d, _string_id_lowercase_e, _string_id_lowercase_f,
	_string_id_lowercase_g, _string_id_lowercase_h, _string_id_lowercase_i, _string_id_lowercase_j, _string_id_lowercase_k, _string_id_lowercase_l, _string_id_lowercase_m, _string_id_lowercase_n,
	_string_id_lowercase_o, _string_id_lowercase_p, _string_id_lowercase_q, _string_id_lowercase_r, _string_id_lowercase_s, _string_id_lowercase_t, _string_id_lowercase_u, _string_id_lowercase_v,
	_string_id_lowercase_w, _string_id_lowercase_x, _string_id_lowercase_y, _string_id_lowercase_z, _string_id_backspace, _string_id_space, _string_id_left_arrow, _string_id_right_arrow,
	_string_id_done, _string_id_shift, _string_id_caps_lock, _string_id_accents, _string_id_symbols, _string_id_accents, _string_id_symbols
};

static char const k_button_matrix[k_number_of_virtual_keyboard_rows][k_number_of_virtual_keyboard_columns] =
{
	{
		_keyboard_button_one, _keyboard_button_two, _keyboard_button_three, _keyboard_button_four, _keyboard_button_five, _keyboard_button_six, _keyboard_button_seven, _keyboard_button_eight, _keyboard_button_nine, _keyboard_button_zero, _keyboard_button_symbols
	},
	{
		_keyboard_button_a, _keyboard_button_b, _keyboard_button_c, _keyboard_button_d, _keyboard_button_e, _keyboard_button_f, _keyboard_button_g, _keyboard_button_h, _keyboard_button_i, _keyboard_button_j, _keyboard_button_shift
	},
	{
		_keyboard_button_k, _keyboard_button_l, _keyboard_button_m, _keyboard_button_n, _keyboard_button_o, _keyboard_button_p, _keyboard_button_q, _keyboard_button_r, _keyboard_button_s, _keyboard_button_t, _keyboard_button_caps
	},
	{
		_keyboard_button_u, _keyboard_button_v, _keyboard_button_w, _keyboard_button_x, _keyboard_button_y, _keyboard_button_z, _keyboard_button_backspace, _keyboard_button_backspace, _keyboard_button_backspace, _keyboard_button_backspace, _keyboard_button_accents
	},
	{
		_keyboard_button_space, _keyboard_button_space, _keyboard_button_space, _keyboard_button_space, _keyboard_button_space, _keyboard_button_space, _keyboard_button_left_arrow, _keyboard_button_left_arrow, _keyboard_button_right_arrow, _keyboard_button_right_arrow, _keyboard_button_done
	}
};

static s_context_validation_entry const k_context_validation_entries[k_context_count] =
{
	{ FLAG(_validation_flag_require_alnum_or_space_bit), &c_screen_virtual_keyboard::profile_name_is_unique },
	{ FLAG(_validation_flag_require_alnum_or_space_bit), &c_screen_virtual_keyboard::profile_name_is_unique },
	{ FLAG(_validation_flag_require_alnum_or_space_bit), &c_screen_virtual_keyboard::profile_name_is_unique },
	{ FLAG(_validation_flag_require_alnum_or_space_bit), &c_screen_virtual_keyboard::profile_name_is_unique },
	{ FLAG(_validation_flag_require_alnum_or_space_bit), &c_screen_virtual_keyboard::profile_name_is_unique },
	{ FLAG(_validation_flag_require_alnum_or_space_bit), &c_screen_virtual_keyboard::variant_name_is_unique },
	{ FLAG(_validation_flag_require_alnum_or_space_bit), &c_screen_virtual_keyboard::variant_name_is_unique },
	{ FLAG(_validation_flag_require_alnum_or_space_bit), &c_screen_virtual_keyboard::rename_default_variant_name_is_unique },
	{ FLAG(_validation_flag_require_alnum_bit), NULL },
	{ FLAG(_validation_flag_require_alnum_bit), NULL },
	{ FLAG(_validation_flag_require_alnum_bit), NULL },
	{ FLAG(_validation_flag_require_alnum_bit), NULL },
	{ FLAG(_validation_flag_allow_empty_bit), NULL },
	{ FLAG(_validation_flag_allow_empty_bit), NULL },
	{ FLAG(_validation_flag_allow_empty_bit), NULL },
	{ FLAG(_validation_flag_allow_empty_bit), NULL },
	{ FLAG(_validation_flag_allow_empty_bit), NULL }
};

/* ---------- code */

bool c_virtual_keyboard_button::handle_event(s_event_record *event)
{
	bool handled = false;
	bool selected = false;
	bool cancelled = false;
	c_screen_virtual_keyboard *screen = static_cast<c_screen_virtual_keyboard *>(get_parent_screen());

	if (event->type == _event_type_button_press)
	{
		if (event->component == _controller_component_button_a)
		{
			selected = true;
		}
		else if (event->component == _controller_component_button_b || event->component == _controller_component_button_back)
		{
			cancelled = true;
		}
	}

	if (event->type == _event_type_character && event->component == _virtual_keyboard_key_escape)
	{
		cancelled = true;
	}

	if (cancelled)
	{
		if (screen->get_context() == _context_rename_default_variant_name ||
			screen->get_context() == _context_new_variant_name)
		{
			long index = user_interface_get_edit_variant_index();
			if (index != NONE)
			{
				delete_enumerated_saved_game_file(index);
			}
		}
	}

	if (event->type == _event_type_mouse_click)
	{
		if (has_focus(_user_interface_focus_controller))
		{
			selected = true;
		}
		else
		{
			match_assert(THIS_FILE, 471, screen);

			if (screen->get_focused_child())
			{
				match_assert_return(THIS_FILE, 474, screen->get_focused_child())->set_focus(_user_interface_focus_controller, false);
			}

			set_focus(_user_interface_focus_controller, true);
			selected = true;
			handled = true;
		}
	}

	if (selected)
	{
		match_assert(THIS_FILE, 487, screen->get_id()==_screen_virtual_keyboard);
		screen->button_selected(m_button_index);
		handled = true;
	}

	if (!handled)
	{
		handled = c_user_interface_widget::handle_event(event);
	}

	return handled;
}

short c_virtual_keyboard_button::get_bitmap_sprite_index()
{
	c_screen_virtual_keyboard *parent_screen = static_cast<c_screen_virtual_keyboard *>(get_parent_screen());
	match_assert(THIS_FILE, 506, parent_screen->get_id()==_screen_virtual_keyboard);

	short sprite_index;
	switch (m_button_index)
	{
	case _keyboard_button_shift:
		sprite_index = parent_screen->get_shift_state() ? 1 : c_button_widget::get_bitmap_sprite_index();
		break;
	case _keyboard_button_caps:
		sprite_index = parent_screen->get_caps_state() ? 1 : c_button_widget::get_bitmap_sprite_index();
		break;
	case _keyboard_button_accents:
		sprite_index = parent_screen->get_accents_state() ? 1 : c_button_widget::get_bitmap_sprite_index();
		break;
	case _keyboard_button_symbols:
		sprite_index = parent_screen->get_symbols_state() ? 1 : c_button_widget::get_bitmap_sprite_index();
		break;
	default:
		sprite_index = c_button_widget::get_bitmap_sprite_index();
		break;
	}

	return sprite_index;
}

c_screen_widget *c_screen_virtual_keyboard::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_virtual_keyboard *screen = UI_NEW(THIS_FILE, 545)
		c_screen_virtual_keyboard(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 546, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_virtual_keyboard::c_screen_virtual_keyboard(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask) :
	c_screen_widget(_screen_virtual_keyboard, channel, window_index, controller_mask),
	m_context(_context_none),
	m_variant_saved_game_file_type(static_cast<e_saved_game_file_type>(NONE)),
	m_revert_buffer(),
	m_buffer(NULL),
	m_insertion_point(NULL),
	m_buffer_length(0),
	m_row(4),
	m_column(10),
	m_modifiers(0),
	m_text_selected(false),
	m_buttons(),
	m_text_verification_task_index(NONE),
	m_insertion_point_moved(true),
	m_ime_activated(false)
{
	for (short index = 0; index < NUMBEROF(m_buttons); index++)
	{
		m_buttons[index].set_button_index(index);
		m_buttons[index].set_controller_mask(controller_mask);
	}

	user_interface_controller_set_virtual_keyboard_active(true);
}

c_screen_virtual_keyboard::~c_screen_virtual_keyboard()
{
	if (m_ime_activated && m_context != _context_text_chat_message && c_ime_interface::exists())
	{
		c_ime_interface::get()->deactivate();
	}

	user_interface_controller_set_virtual_keyboard_active(false);
}

/* Names of players and variants are not entered with an input method editor. */
static bool virtual_keyboard_context_allows_ime(e_virtual_keyboard_context context)
{
	switch (context)
	{
	case _context_new_player_profile_name:
	case _context_new_player_profile_name_from_start_screen:
	case _context_new_player_profile_name_from_controller_sign_in:
	case _context_new_player_profile_name_from_solo_campaign_start:
	case _context_edit_player_profile_name:
	case _context_new_variant_name:
	case _context_edit_variant_name:
	case _context_search_description:
		return get_current_language() != _language_japanese &&
			get_current_language() != _language_korean &&
			get_current_language() != _language_traditional_chinese;
	}

	return true;
}

void c_screen_virtual_keyboard::activate_ime()
{
	if (c_ime_interface::exists())
	{
		c_ime_interface::get()->activate(get_channel(), get_render_window());
	}

	m_ime_activated = true;
}

void c_screen_virtual_keyboard::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	if (tag_index != NONE)
	{
		c_button_widget *widgets[k_keyboard_button_count];
		s_screen_layout_map layout_map = { NULL, 1, { { k_keyboard_button_count, widgets, NULL, 0 } } };

		for (unsigned long index = 0; index < k_keyboard_button_count; index++)
		{
			widgets[index] = &m_buttons[index];
		}

		setup_from_tag(tag_index, &layout_map);
	}
	else
	{
		console_printf("sorry, virtual keyboard requires a tag");
	}

	c_user_interface_widget::initialize();

	precache_button_set(k_normal_buttons, k_keyboard_button_count);
	precache_button_set(k_caps_buttons, k_keyboard_button_count);
	precache_button_set(k_symbols_buttons, k_keyboard_button_count);
	precache_button_set(k_accents_buttons, k_keyboard_button_count);

	reset_keyboard_state();

	if (TEST_FLAG(k_context_validation_entries[m_context].flags, _validation_flag_require_alnum_or_space_bit) ||
		TEST_FLAG(k_context_validation_entries[m_context].flags, _validation_flag_gamertag_bit))
	{
		m_buttons[_keyboard_button_symbols].set_visible(false);
		m_buttons[_keyboard_button_accents].set_visible(false);
	}
	else
	{
		m_buttons[_keyboard_button_symbols_unavailable].set_visible(false);
		m_buttons[_keyboard_button_accents_unavailable].set_visible(false);
	}
}

void c_screen_virtual_keyboard::reset_keyboard_state()
{
	c_text_widget *instructions_text = try_and_get_nth_text_widget(_virtual_keyboard_instructions_text);
	string_id title = _string_id_empty_string;
	string_id instructions = _string_id_empty_string;

	switch (m_context)
	{
	case _context_new_player_profile_name:
	case _context_new_player_profile_name_from_start_screen:
	case _context_new_player_profile_name_from_controller_sign_in:
	case _context_edit_player_profile_name:
		title = _string_id_header_player_profile_name_entry;
		instructions = _string_id_player_profile_name_help_text;
		break;
	case _context_new_player_profile_name_from_solo_campaign_start:
		title = _string_id_header_player_profile_name_entry;
		instructions = _string_id_player_profile_for_solo_campaign_help;
		break;
	case _context_new_variant_name:
	case _context_edit_variant_name:
		title = _string_id_variant_name_entry;
		instructions = _string_id_variant_name_help_text;
		break;
	case _context_rename_default_variant_name:
		title = _string_id_variant_name_entry;
		instructions = _string_id_variant_name_rename_default_help_text;
		break;
	case _context_new_playlist_name:
	case _context_edit_playlist_name:
		title = _string_id_playlist_name;
		instructions = _string_id_playlist_help_text;
		break;
	case _context_new_saved_film_name:
	case _context_edit_saved_film_name:
		title = _string_id_saved_film_name;
		instructions = _string_id_saved_film_help_text;
		break;
	case _context_text_message:
	case _context_text_chat_message:
		title = _string_id_message_entry;
		instructions = _string_id_message_help_text;
		break;
	case _context_name_network_squad:
		title = _string_id_squad_name_entry;
		instructions = _string_id_squad_name_help_text;
		break;
	case _context_search_description:
		title = _string_id_search_description_text;
		instructions = _string_id_search_description_help;
		break;
	default:
		error(_error_silent, "unknown virtual keyboard context (#%d)!", m_context);
		break;
	}

	m_header_text.set_string_from_string_id(title);
	if (instructions_text != NULL)
	{
		instructions_text->set_string_from_string_id(instructions);
	}

	try_and_get_nth_text_widget(_virtual_keyboard_buffer_text)->disable_escape_characters();
	transfer_focus_to_child(&m_buttons[_keyboard_button_done]);
}

void c_screen_virtual_keyboard::update()
{
	c_user_interface_widget::update();
}

void c_screen_virtual_keyboard::render(rectangle2d const *bounds)
{
	c_text_widget *edit_text = try_and_get_nth_text_widget(_virtual_keyboard_buffer_text);
	c_ime_interface *ime = c_ime_interface::get();

	if (ime != NULL)
	{
		match_assert(THIS_FILE, 763, edit_text);

		real_rectangle2d projected_bounds;
		RECT edit_box_rect;

		edit_text->get_real_projected_bounds(bounds, &projected_bounds);
		edit_box_rect.left = (long)projected_bounds.x0;
		edit_box_rect.top = (long)projected_bounds.y0;
		edit_box_rect.right = (long)projected_bounds.x1;
		edit_box_rect.bottom = (long)projected_bounds.y1;

		real_rgb_color text_color = edit_text->get_text()->get_color();
		real_argb_color color;

		color.red = text_color.red;
		color.green = text_color.green;
		color.blue = text_color.blue;
		color.alpha = 1.0f;
		color_reduce_overbright(&color);

		if (c_ime_interface::exists())
		{
			ImeUi_SetCompStringAppearance(
				ime->get_font(),
				((unsigned long)(color.alpha * 255.0) << 24) + ((unsigned long)(color.red * 255.0) << 16) + ((unsigned long)(color.green * 255.0) << 8) + (unsigned long)(color.blue * 255.0),
				&edit_box_rect);
		}

		ime_font *font = ime->get_font();

		font->set_font(edit_text->get_text()->get_font());
		font->set_format(
			(e_text_style)edit_text->get_text()->get_style(),
			(e_text_justification)edit_text->get_text()->get_justification(),
			edit_text->get_text()->get_flags());
		font->set_window_bounds(bounds);
		font->set_depth(edit_text->get_rendered_depth());
		font->set_scale(edit_text->get_text()->get_scale());

		if (m_buffer != NULL && edit_text->get_text() != NULL)
		{
			bool escape_characters_enabled = unicode_get_escape_characters_enabled();
			rectangle2d caret_bounds;

			unicode_set_escape_characters_enabled(false);
			caret_bounds.y0 = 0;
			caret_bounds.x0 = 0;
			caret_bounds.y1 = 0;
			caret_bounds.x1 = 0;
			edit_text->compute_caret_bounds(bounds, (short)(m_insertion_point - m_buffer), &caret_bounds, false);

			if (c_ime_interface::exists())
			{
				ImeUi_SetCaretPosition(caret_bounds.x0, edit_box_rect.top);
			}

			m_insertion_point_moved = false;
			unicode_set_escape_characters_enabled(escape_characters_enabled);
		}
	}

	update_text_buffer();

	if (edit_text != NULL &&
		m_buffer != NULL &&
		!edit_text->widget_animation_delay_in_effect() &&
		!edit_text->get_current_animation_transitioning_out())
	{
		if (m_text_selected && m_buffer[0] != 0)
		{
			bool escape_characters_enabled = unicode_get_escape_characters_enabled();

			unicode_set_escape_characters_enabled(false);

			s_game_globals *game_globals = scenario_get_game_globals();
			s_game_globals_rasterizer_data *rasterizer_game_globals = GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, rasterizer_data, 0, s_game_globals_rasterizer_data);
			match_assert(THIS_FILE, 842, rasterizer_game_globals);
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(
				&_assert_return(bitmap_group_get(rasterizer_game_globals->default_textures[_bitmap_type_2d].index), "((struct bitmap_group *)tag_get((BITMAP_GROUP_TAG), ((rasterizer_game_globals->default_textures[_bitmap_type_2d].index))))", THIS_FILE, 843)->bitmaps,
				1,
				bitmap_data);

			rectangle2d selection_bounds;
			edit_text->compute_text_bounds(bounds, &selection_bounds);

			real_rectangle2d source_rectangle;
			source_rectangle.x0 = source_rectangle.y0 = 0.0f;
			source_rectangle.x1 = (real)bitmap->width;
			source_rectangle.y1 = (real)bitmap->height;

			real_rectangle2d destination_rectangle;
			destination_rectangle.x0 = (real)selection_bounds.x0;
			destination_rectangle.x1 = (real)selection_bounds.x1;
			destination_rectangle.y0 = (real)selection_bounds.y0;
			destination_rectangle.y1 = (real)selection_bounds.y1;

			draw_bitmap(bitmap, &source_rectangle, &destination_rectangle, 0xffffffff, true, 0);
			unicode_set_escape_characters_enabled(escape_characters_enabled);
		}

		if (c_ime_interface::exists() ? ImeUi_GetCaretStatus() : true)
		{
			bool escape_characters_enabled = unicode_get_escape_characters_enabled();

			unicode_set_escape_characters_enabled(false);
			edit_text->render_caret(bounds, (long)(m_insertion_point - m_buffer), 0, false);
			unicode_set_escape_characters_enabled(escape_characters_enabled);
		}
	}

	c_user_interface_widget::render(bounds);
}

char c_screen_virtual_keyboard::get_next_key(e_event_type event_type)
{
	match_assert(THIS_FILE, 885, m_row >= 0 && m_row < k_number_of_virtual_keyboard_rows && m_column >= 0 && m_column < k_number_of_virtual_keyboard_columns);

	char current_key = k_button_matrix[m_row][m_column];

	switch (event_type)
	{
	case _event_type_tab_up:
		while (true)
		{
			match_assert(THIS_FILE, 890, m_row >= 0 && m_row < k_number_of_virtual_keyboard_rows && m_column >= 0 && m_column < k_number_of_virtual_keyboard_columns);

			if (k_button_matrix[m_row][m_column] != current_key)
			{
				break;
			}

			m_row--;
			if (m_row < 0)
			{
				m_row = k_number_of_virtual_keyboard_rows - 1;
			}
		}
		break;
	case _event_type_tab_left:
		while (true)
		{
			match_assert(THIS_FILE, 896, m_row >= 0 && m_row < k_number_of_virtual_keyboard_rows && m_column >= 0 && m_column < k_number_of_virtual_keyboard_columns);

			if (k_button_matrix[m_row][m_column] != current_key)
			{
				break;
			}

			m_column--;
			if (m_column < 0)
			{
				m_column = k_number_of_virtual_keyboard_columns - 1;
			}
		}
		break;
	case _event_type_tab_down:
		while (true)
		{
			match_assert(THIS_FILE, 902, m_row >= 0 && m_row < k_number_of_virtual_keyboard_rows && m_column >= 0 && m_column < k_number_of_virtual_keyboard_columns);

			if (k_button_matrix[m_row][m_column] != current_key)
			{
				break;
			}

			m_row++;
			if (m_row == k_number_of_virtual_keyboard_rows)
			{
				m_row = 0;
			}
		}
		break;
	case _event_type_tab_right:
		while (true)
		{
			match_assert(THIS_FILE, 908, m_row >= 0 && m_row < k_number_of_virtual_keyboard_rows && m_column >= 0 && m_column < k_number_of_virtual_keyboard_columns);

			if (k_button_matrix[m_row][m_column] != current_key)
			{
				break;
			}

			m_column++;
			if (m_column == k_number_of_virtual_keyboard_columns)
			{
				m_column = 0;
			}
		}
		break;
	}

	match_assert(THIS_FILE, 915, m_row >= 0 && m_row < k_number_of_virtual_keyboard_rows && m_column >= 0 && m_column < k_number_of_virtual_keyboard_columns);

	return k_button_matrix[m_row][m_column];
}

bool c_screen_virtual_keyboard::handle_event(s_event_record *event)
{
	bool handled = false;
	s_event_record new_event = *event;

	if (event->type == _event_type_tab_up ||
		event->type == _event_type_tab_left ||
		event->type == _event_type_tab_down ||
		event->type == _event_type_tab_right)
	{
		string_id const *button_set = NULL;
		char key = get_next_key(event->type);

		switch (key)
		{
		case _keyboard_button_caps:
			if (!TEST_FLAG(m_modifiers, _modifier_caps_bit))
			{
				button_set = k_caps_buttons;
			}
			else
			{
				button_set = k_normal_buttons;
			}
			break;
		case _keyboard_button_shift:
			if (!TEST_FLAG(m_modifiers, _modifier_shift_bit))
			{
				button_set = k_shift_buttons;
			}
			else
			{
				button_set = k_normal_buttons;
			}
			break;
		case _keyboard_button_accents:
			if (!TEST_FLAG(m_modifiers, _modifier_accents_bit))
			{
				button_set = k_accents_buttons;
			}
			else
			{
				button_set = k_normal_buttons;
			}
			break;
		case _keyboard_button_symbols:
			if (!TEST_FLAG(m_modifiers, _modifier_symbols_bit))
			{
				button_set = k_symbols_buttons;
			}
			else
			{
				button_set = k_normal_buttons;
			}
			break;
		}

		if (button_set != NULL)
		{
			precache_button_set(button_set, k_keyboard_button_count);
		}

		if (TEST_FLAG(k_context_validation_entries[m_context].flags, _validation_flag_require_alnum_or_space_bit) ||
			TEST_FLAG(k_context_validation_entries[m_context].flags, _validation_flag_gamertag_bit))
		{
			if (key == _keyboard_button_accents || key == _keyboard_button_symbols)
			{
				key = get_next_key(event->type);
			}
		}

		transfer_focus_to_child(&m_buttons[key]);
		handled = true;
	}
	else if (event->type == _event_type_button_press)
	{
		if (event->component == _controller_component_button_b || event->component == _controller_component_button_back)
		{
			cancel();
		}
		else if (event->component == _controller_component_button_left_trigger)
		{
			move_insertion_point(-1);
			handled = true;
		}
		else if (event->component == _controller_component_button_right_trigger)
		{
			move_insertion_point(1);
			handled = true;
		}
		else if (event->component == _controller_component_button_x)
		{
			backspace();
			handled = true;
		}
		else if (event->component == _controller_component_button_left_thumb || event->component == _controller_component_button_right_thumb)
		{
			shift_selected();
			handled = true;
		}
		else if (event->component == _controller_component_button_white)
		{
			insert_character(L' ');
			handled = true;
		}
		else if (event->component == _controller_component_button_start)
		{
			button_selected(_keyboard_button_done);
			handled = true;
		}
	}
	else if (event->type == _event_type_character)
	{
		switch (event->component)
		{
		case _virtual_keyboard_key_backspace:
			backspace();
			handled = true;
			break;
		case _virtual_keyboard_key_return:
			button_selected(_keyboard_button_done);
			handled = true;
			break;
		case _virtual_keyboard_key_escape:
			cancel();
			new_event.type = _event_type_button_press;
			new_event.component = _controller_component_button_b;
			break;
		case _virtual_keyboard_key_left:
			move_insertion_point(-1);
			handled = true;
			break;
		case _virtual_keyboard_key_right:
			move_insertion_point(1);
			handled = true;
			break;
		case _virtual_keyboard_key_up:
		case _virtual_keyboard_key_down:
			handled = true;
			break;
		case _virtual_keyboard_key_delete:
			clear_selected_text();
			if (*m_insertion_point != 0)
			{
				move_insertion_point(1);
				backspace();
				handled = true;
			}
			break;
		default:
			if ((wchar_t)event->event_value != (wchar_t)NONE &&
				!uiscntrl(event->event_value) &&
				!is_private_use_character(event->event_value))
			{
				insert_character(event->event_value);
				handled = true;
			}
			break;
		}
	}

	if (!handled)
	{
		handled = c_screen_widget::handle_event(&new_event);
	}

	return handled;
}

void c_screen_virtual_keyboard::cancel()
{
	if (m_buffer != NULL)
	{
		ustrnzcpy(m_buffer, m_revert_buffer, m_buffer_length);
	}

	switch (m_context)
	{
	case _context_new_saved_film_name:
		console_printf("delete newly created saved film here (saved film?!?)");
		break;
	}
}

bool c_screen_virtual_keyboard::rename_default_variant_name_is_unique(c_screen_virtual_keyboard *screen)
{
	return saved_game_file_name_unique(screen->m_variant_saved_game_file_type, screen->m_buffer);
}

bool c_screen_virtual_keyboard::profile_name_is_unique(c_screen_virtual_keyboard *screen)
{
	return saved_game_file_name_unique(_saved_game_file_type_player_profile, screen->m_buffer);
}

bool c_screen_virtual_keyboard::variant_name_is_unique(c_screen_virtual_keyboard *screen)
{
	return (ustrcmp(screen->m_buffer, screen->m_revert_buffer) != 0 &&
		!saved_game_file_name_unique(screen->m_variant_saved_game_file_type, screen->m_buffer)) ? 0 : 1;
}

e_validation_result c_screen_virtual_keyboard::validate_buffer_for_context()
{
	match_assert(THIS_FILE, 1163, IN_RANGE(m_context, 0, k_context_count - 1));

	s_context_validation_entry const *rules = &k_context_validation_entries[m_context];
	bool has_alnum = false;
	bool string_is_empty;
	bool no_invalid_characters;
	bool valid;
	no_invalid_characters = true;
	string_is_empty = m_buffer[0] == 0;
	valid = true;
	e_validation_result result = _validation_result_ok;

	for (long index = 0; m_buffer[index] != 0; index++)
	{
		if (uisalnum(m_buffer[index]))
		{
			has_alnum = true;
		}
		else if (!uisspace(m_buffer[index]))
		{
			no_invalid_characters = false;
		}
	}

	if (TEST_FLAG(rules->flags, _validation_flag_require_alnum_bit) && !has_alnum)
	{
		valid = false;
	}
	else if (TEST_FLAG(rules->flags, _validation_flag_require_alnum_or_space_bit) && !no_invalid_characters)
	{
		valid = false;
	}
	else if (!TEST_FLAG(rules->flags, _validation_flag_allow_empty_bit) && string_is_empty)
	{
		valid = false;
	}
	else if (TEST_FLAG(rules->flags, _validation_flag_gamertag_bit) && !valid_gamertag_string(m_buffer))
	{
		valid = false;
	}

	if (valid)
	{
		if (rules->unique_check != NULL && !rules->unique_check(this))
		{
			result = _validation_result_duplicate_name;
		}
	}
	else
	{
		result = _validation_result_invalid_string;
	}

	return result;
}

void c_screen_virtual_keyboard::set_insertion_point(wchar_t *insertion_point)
{
	m_insertion_point = insertion_point;
	m_insertion_point_moved = true;
}

void c_screen_virtual_keyboard::set_text_buffer(wchar_t *buffer, short length)
{
	match_assert(THIS_FILE, 1240, buffer!=NULL);
	match_assert(THIS_FILE, 1241, 0<length && length<=NUMBEROF(m_revert_buffer));

	ustrnzcpy(m_revert_buffer, buffer, NUMBEROF(m_revert_buffer));
	m_buffer = buffer;

	/* a doubled escape character is entered as one, done() doubles it again */
	for (long source_index = 0, destination_index = 0; source_index < length; source_index++, destination_index++)
	{
		m_buffer[destination_index] = m_revert_buffer[source_index];
		if (source_index < length - 1 && m_revert_buffer[source_index + 1] == L'|')
		{
			source_index++;
		}
	}

	long current_length = ustrlen(m_buffer);
	if (m_context == _context_rename_default_variant_name && current_length > 2)
	{
		m_buffer[current_length - 2] = 0;
	}

	switch (m_context)
	{
	case _context_new_player_profile_name:
	case _context_new_player_profile_name_from_start_screen:
	case _context_new_player_profile_name_from_controller_sign_in:
	case _context_new_player_profile_name_from_solo_campaign_start:
	case _context_edit_player_profile_name:
	case _context_new_variant_name:
	case _context_edit_variant_name:
	case _context_rename_default_variant_name:
	case _context_new_playlist_name:
	case _context_edit_playlist_name:
	case _context_new_saved_film_name:
	case _context_edit_saved_film_name:
	case _context_name_network_squad:
		m_buffer_length = MIN(length, k_max_short_buffer_length);
		if (length > k_max_short_buffer_length)
		{
			m_buffer[m_buffer_length - 1] = 0;
		}
		break;
	default:
		m_buffer_length = length;
		break;
	}

	m_buffer_length = MIN(m_buffer_length, k_max_buffer_length);
	current_length = ustrlen(m_buffer);
	m_insertion_point = &m_buffer[current_length];
	m_text_selected = true;
}

void c_screen_virtual_keyboard::set_variant_saved_game_file_type(e_saved_game_file_type variant_type)
{
	match_assert(THIS_FILE, 1316, IN_RANGE(variant_type, k_first_game_variant_saved_game_file_type, k_last_game_variant_saved_game_file_type));
	m_variant_saved_game_file_type = variant_type;
}

void c_screen_virtual_keyboard::button_selected(short button_index)
{
	if (m_context == _context_text_message && m_text_verification_task_index != NONE)
	{
		return;
	}

	switch (button_index)
	{
	case _keyboard_button_one:
	case _keyboard_button_two:
	case _keyboard_button_three:
	case _keyboard_button_four:
	case _keyboard_button_five:
	case _keyboard_button_six:
	case _keyboard_button_seven:
	case _keyboard_button_eight:
	case _keyboard_button_nine:
	case _keyboard_button_zero:
	case _keyboard_button_a:
	case _keyboard_button_b:
	case _keyboard_button_c:
	case _keyboard_button_d:
	case _keyboard_button_e:
	case _keyboard_button_f:
	case _keyboard_button_g:
	case _keyboard_button_h:
	case _keyboard_button_i:
	case _keyboard_button_j:
	case _keyboard_button_k:
	case _keyboard_button_l:
	case _keyboard_button_m:
	case _keyboard_button_n:
	case _keyboard_button_o:
	case _keyboard_button_p:
	case _keyboard_button_q:
	case _keyboard_button_r:
	case _keyboard_button_s:
	case _keyboard_button_t:
	case _keyboard_button_u:
	case _keyboard_button_v:
	case _keyboard_button_w:
	case _keyboard_button_x:
	case _keyboard_button_y:
	case _keyboard_button_z:
		{
			wchar_t const *text = m_buttons[button_index].get_text()->get_string();
			unsigned long index = 0;

			while (text[index] != 0)
			{
				wchar_t character = text[index];
				if (is_private_use_character(character))
				{
					character = 0x25a1;
				}

				if (insert_character(character))
				{
					index++;
				}
				else
				{
					break;
				}
			}
		}
		break;
	case _keyboard_button_backspace:
		backspace();
		break;
	case _keyboard_button_space:
		insert_character(L' ');
		break;
	case _keyboard_button_left_arrow:
		move_insertion_point(-1);
		break;
	case _keyboard_button_right_arrow:
		move_insertion_point(1);
		break;
	case _keyboard_button_done:
		{
			e_validation_result result = _validation_result_ok;
			if (m_context != _context_none)
			{
				e_ui_error error_code = _ui_error_unknown;
				result = validate_buffer_for_context();

				if (result != _validation_result_ok)
				{
					switch (m_context)
					{
					case _context_new_player_profile_name:
					case _context_new_player_profile_name_from_start_screen:
					case _context_new_player_profile_name_from_controller_sign_in:
					case _context_new_player_profile_name_from_solo_campaign_start:
					case _context_edit_player_profile_name:
						if (result == _validation_result_invalid_string)
						{
							error_code = _ui_error_player_profile_name_must_have_alphanumeric_characters;
						}
						else if (result == _validation_result_duplicate_name)
						{
							error_code = _ui_error_player_profile_name_must_be_unique;
						}
						break;
					case _context_new_variant_name:
					case _context_edit_variant_name:
					case _context_rename_default_variant_name:
						if (result == _validation_result_invalid_string)
						{
							error_code = _ui_error_variant_name_must_have_alphanumeric_characters;
						}
						else if (result == _validation_result_duplicate_name)
						{
							error_code = _ui_error_variant_name_must_be_unique;
						}
						break;
					case _context_new_playlist_name:
					case _context_edit_playlist_name:
						match_vassert(THIS_FILE, 1449, false, "should never get here - playlist code is disabled!");
						break;
					case _context_new_saved_film_name:
					case _context_edit_saved_film_name:
						match_vassert(THIS_FILE, 1464, false, "should never get here - film code is removed everywhere else!");
						break;
					default:
						match_unreachable(THIS_FILE, 1478);
					}

					display_error_dialog_ok(
						_user_interface_channel_game_error,
						error_code,
						_console_window,
						get_controller_mask(),
						NULL,
						NULL);
				}
			}

			if (result == _validation_result_ok)
			{
				done();
			}
		}
		break;
	case _keyboard_button_shift:
		shift_selected();
		break;
	case _keyboard_button_caps:
		caps_selected();
		break;
	case _keyboard_button_accents:
		if (m_context == _context_text_message || m_context == _context_text_chat_message || m_context == _context_search_description)
		{
			accents_selected();
		}
		break;
	case _keyboard_button_symbols:
		if (m_context == _context_text_message || m_context == _context_text_chat_message || m_context == _context_search_description)
		{
			symbols_selected();
		}
		break;
	default:
		match_unreachable(THIS_FILE, 1519);
	}
}

void c_screen_virtual_keyboard::done()
{
	bool should_transition_out = true;

	if (m_context != _context_text_chat_message)
	{
		wchar_t tmp[k_escaped_buffer_length];

		match_assert(THIS_FILE, 1535, m_buffer_length < NUMBEROF(tmp));
		wchar_string_escape(tmp, NUMBEROF(tmp), m_buffer, m_buffer_length);
		wcscpy_s(m_buffer, m_buffer_length, tmp);
	}

	switch (m_context)
	{
	case _context_new_player_profile_name:
		should_transition_out = done_context_new_player_profile_name();
		break;
	case _context_new_player_profile_name_from_start_screen:
		should_transition_out = done_context_new_player_profile_name_from_start_screen();
		break;
	case _context_new_player_profile_name_from_controller_sign_in:
		should_transition_out = done_context_new_player_profile_name_from_controller_sign_in();
		break;
	case _context_new_player_profile_name_from_solo_campaign_start:
		should_transition_out = done_context_new_player_profile_name_from_solo_campaign_start();
		break;
	case _context_edit_player_profile_name:
		should_transition_out = done_context_edit_player_profile_name();
		break;
	case _context_new_variant_name:
	case _context_rename_default_variant_name:
		should_transition_out = done_context_new_variant_name();
		break;
	case _context_edit_variant_name:
		should_transition_out = done_context_edit_variant_name();
		break;
	case _context_new_playlist_name:
		should_transition_out = done_context_new_playlist_name();
		break;
	case _context_edit_playlist_name:
		should_transition_out = done_context_edit_playlist_name();
		break;
	case _context_new_saved_film_name:
		should_transition_out = done_context_new_saved_film_name();
		break;
	case _context_edit_saved_film_name:
		should_transition_out = done_context_edit_saved_film_name();
		break;
	case _context_name_network_squad:
		should_transition_out = done_context_name_network_squad();
		break;
	case _context_dot_command:
		should_transition_out = done_context_dot_command();
		break;
	case _context_text_chat_message:
		should_transition_out = done_context_text_chat_message();
		break;
	case _context_text_message:
		should_transition_out = done_context_text_message();
		break;
	case _context_search_description:
		should_transition_out = done_context_search_description();
		break;
	case _context_none:
		break;
	default:
		match_unreachable(THIS_FILE, 1565);
	}

	if (should_transition_out)
	{
		transition_out();
	}
}

bool c_screen_virtual_keyboard::done_context_text_chat_message()
{
	c_screen_multiplayer_pregame_lobby::set_text_chat_message_entered();
	return true;
}

bool c_screen_virtual_keyboard::done_context_new_player_profile_name()
{
	c_screen_widget_setup_parameters parameters;
	bool success = true;
	long profile_index = player_profile_new(get_first_responding_controller(), m_buffer);

	if (profile_index != NONE)
	{
		s_player_profile profile;
		player_profile_get(profile_index, &profile);
		user_interface_begin_player_profile_editing(get_first_responding_controller(), profile_index, &profile);

		user_interface_controller_sign_in_profile(get_first_responding_controller(), profile_index, false);

		parameters.initialize(
			get_controller_mask(),
			_user_interface_channel_gameshell_screen,
			_console_window,
			&c_screen_player_profile_edit::load);
		parameters.load();
	}
	else
	{
		e_saved_game_file_error error = saved_game_files_get_last_error();
		user_interface_handle_player_profile_file_error(get_controller_mask(), error);
	}

	return success;
}

bool c_screen_virtual_keyboard::done_context_new_player_profile_name_from_start_screen()
{
	long profile_index = player_profile_new(get_first_responding_controller(), m_buffer);
	bool success = true;

	if (profile_index != NONE)
	{
		s_player_profile profile;
		player_profile_get(profile_index, &profile);
		user_interface_begin_player_profile_editing(get_first_responding_controller(), profile_index, &profile);
		user_interface_controller_sign_in_profile(get_first_responding_controller(), profile_index, false);
	}
	else
	{
		e_saved_game_file_error error = saved_game_files_get_last_error();
		user_interface_handle_player_profile_file_error(get_controller_mask(), error);
	}

	return success;
}

bool c_screen_virtual_keyboard::done_context_new_player_profile_name_from_controller_sign_in()
{
	bool success = true;
	long profile_index = player_profile_new(get_first_responding_controller(), m_buffer);

	if (profile_index != NONE)
	{
		s_player_profile profile;
		player_profile_get(profile_index, &profile);
		user_interface_begin_player_profile_editing(get_first_responding_controller(), profile_index, &profile);

		c_screen_widget_setup_parameters parameters;
		parameters.initialize(
			get_controller_mask(),
			_user_interface_channel_gameshell_screen,
			_console_window,
			&c_screen_player_profile_edit::load);
		parameters.load();
	}
	else
	{
		e_saved_game_file_error error = saved_game_files_get_last_error();
		user_interface_handle_player_profile_file_error(get_controller_mask(), error);
	}

	return success;
}

bool c_screen_virtual_keyboard::done_context_new_player_profile_name_from_solo_campaign_start()
{
	bool success = true;
	long profile_index = player_profile_new(get_first_responding_controller(), m_buffer);

	if (profile_index != NONE)
	{
		s_player_profile profile;
		player_profile_get(profile_index, &profile);
		user_interface_begin_player_profile_editing(get_first_responding_controller(), profile_index, &profile);

		user_interface_controller_sign_in_profile(get_first_responding_controller(), profile_index, false);
		user_interface_end_player_profile_editing_nonblocking();
	}
	else
	{
		e_saved_game_file_error error = saved_game_files_get_last_error();
		user_interface_handle_player_profile_file_error(get_controller_mask(), error);
	}

	return success;
}

bool c_screen_virtual_keyboard::done_context_edit_player_profile_name()
{
	long profile_index = user_interface_get_edit_player_profile_index();
	s_player_profile *profile = user_interface_get_edit_player_profile();
	e_controller_index first_controller = get_first_responding_controller();
	bool success = true;

	match_assert(THIS_FILE, 1716, profile_index!=NONE);

	if (!saved_game_is_default_from_saved_game_file_index(profile_index))
	{
		ustrnzcpy(profile->name, m_buffer, NUMBEROF(profile->name));
	}

	if (first_controller != k_no_controller)
	{
		long last_index;
		global_preferences_get_last_used_player_profile(first_controller, &last_index);
		if (last_index == profile_index)
		{
			global_preferences_set_last_used_player_profile(first_controller, profile->name);
		}
	}

	user_interface_end_player_profile_editing_nonblocking();
	return success;
}

bool c_screen_virtual_keyboard::done_context_new_variant_name()
{
	s_game_variant *variant = user_interface_get_edit_variant();
	long index = user_interface_get_edit_variant_index();
	bool result = true;

	if (variant != NULL)
	{
		c_screen_widget_setup_parameters parameters;
		match_assert(THIS_FILE, 1752, index!=NONE);

		if (!saved_game_is_default_from_saved_game_file_index(index))
		{
			ustrnzcpy(variant->name, m_buffer, NUMBEROF(variant->name));
		}
		else
		{
			console_printf("cannot rename default profiles");
		}

		parameters.initialize(
			get_controller_mask(),
			_user_interface_channel_gameshell_screen,
			_console_window,
			&c_screen_variant_editing_options::load);
		if (parameters.m_load_function != NULL)
		{
			parameters.load();
		}
	}
	else
	{
		error(_error_silent, "not editing a variant, but we should be!");
	}

	return result;
}

bool c_screen_virtual_keyboard::done_context_edit_variant_name()
{
	s_game_variant *variant = user_interface_get_edit_variant();
	long index = user_interface_get_edit_variant_index();
	bool result = true;

	if (variant != NULL)
	{
		match_assert(THIS_FILE, 1791, index!=NONE);

		if (!saved_game_is_default_from_saved_game_file_index(index))
		{
			ustrnzcpy(variant->name, m_buffer, NUMBEROF(variant->name));
			user_interface_end_variant_editing();
		}
		else
		{
			console_printf("cannot rename default profiles");
		}
	}

	return result;
}

bool c_screen_virtual_keyboard::done_context_new_playlist_name()
{
	return true;
}

bool c_screen_virtual_keyboard::done_context_edit_playlist_name()
{
	bool result = true;
	return result;
}

bool c_screen_virtual_keyboard::done_context_new_saved_film_name()
{
	bool result = true;
	return result;
}

bool c_screen_virtual_keyboard::done_context_edit_saved_film_name()
{
	bool result = true;
	return result;
}

bool c_screen_virtual_keyboard::done_context_name_network_squad()
{
	bool result = true;
	user_interface_set_squad_name(NULL, m_buffer);
	return result;
}

bool c_screen_virtual_keyboard::done_context_dot_command()
{
	bool result = true;
	return result;
}

bool c_screen_virtual_keyboard::done_context_search_description()
{
	s_player_profile *profile = user_interface_get_edit_player_profile();

	if (profile != NULL)
	{
		wcscpy_s(profile->search.description, NUMBEROF(profile->search.description), m_buffer);
	}

	return true;
}

/* nothing is left of it */
void c_screen_virtual_keyboard::message_verification_update(c_screen_xbox_live_task_progress_dialog *dialog)
{
}

bool c_screen_virtual_keyboard::done_context_text_message()
{
	return m_text_verification_task_index == NONE;
}

bool c_screen_virtual_keyboard::insert_character(wchar_t character)
{
	bool inserted = false;
	clear_selected_text();

	if (m_buffer != NULL)
	{
		long new_length = ustrlen(m_buffer) + 1;
		if (new_length < m_buffer_length)
		{
			long bytes_to_move = (new_length - (long)(m_insertion_point - m_buffer)) * sizeof(wchar_t);
			if (bytes_to_move > 0)
			{
				memmove_guarded(
					m_insertion_point + 1,
					m_insertion_point,
					bytes_to_move,
					m_buffer,
					m_buffer_length * sizeof(wchar_t));
			}

			*m_insertion_point = character;
			m_insertion_point++;

			if (TEST_FLAG(m_modifiers, _modifier_shift_bit))
			{
				shift_selected();
			}

			user_interface_play_sound(_user_interface_sound_effect_virtual_keyboard_character_insertion);
			inserted = true;
		}
		else
		{
			if (c_ime_interface::exists())
			{
				ImeUi_FinalizeString(inserted);
			}

			user_interface_play_sound(_user_interface_sound_effect_error);
		}
	}

	return inserted;
}

void c_screen_virtual_keyboard::clear_selected_text()
{
	if (m_text_selected)
	{
		if (m_buffer != NULL)
		{
			ustrnzcpy(m_buffer, L"", m_buffer_length);
		}
		m_insertion_point = m_buffer;
		m_text_selected = false;
	}
}

void c_screen_virtual_keyboard::backspace()
{
	clear_selected_text();

	if (m_insertion_point > m_buffer)
	{
		long bytes_to_move = (m_buffer_length - (long)(m_insertion_point - m_buffer)) * sizeof(wchar_t);
		wchar_t const *possible_emoticon = m_insertion_point - 2;
		long characters_to_delete = 1;

		/* an emoticon goes away as a whole */
		if ((long)wcslen(m_buffer) >= 2)
		{
			characters_to_delete = user_interface_text_get_emoticon_length(possible_emoticon, 2);
			if (characters_to_delete == 0)
			{
				characters_to_delete = user_interface_text_get_emoticon_length(m_insertion_point - 3, 3);
				if (characters_to_delete == 0)
				{
					characters_to_delete = 1;
				}
			}
		}

		if (bytes_to_move > 0)
		{
			memmove_guarded(
				m_insertion_point - characters_to_delete,
				m_insertion_point,
				bytes_to_move,
				m_buffer,
				m_buffer_length * sizeof(wchar_t));
		}

		m_buffer[m_buffer_length - characters_to_delete] = 0;
		m_insertion_point -= characters_to_delete;
	}

	user_interface_play_sound(_user_interface_sound_effect_virtual_keyboard_cursor);
}

void c_screen_virtual_keyboard::move_insertion_point(int direction)
{
	m_text_selected = false;

	if (direction > 0)
	{
		if (*m_insertion_point != 0)
		{
			m_insertion_point++;
		}
	}
	else if (direction < 0)
	{
		if (m_insertion_point > m_buffer)
		{
			m_insertion_point--;
		}
	}

	user_interface_play_sound(_user_interface_sound_effect_virtual_keyboard_cursor);
}

void c_screen_virtual_keyboard::shift_selected()
{
	if (TEST_FLAG(m_modifiers, _modifier_shift_bit))
	{
		SET_FLAG(m_modifiers, _modifier_shift_bit, false);
	}
	else
	{
		SET_FLAG(m_modifiers, _modifier_shift_bit, true);
	}

	SET_FLAG(m_modifiers, _modifier_caps_bit, false);
	SET_FLAG(m_modifiers, _modifier_symbols_bit, false);
	set_characters_according_to_modifiers();
}

void c_screen_virtual_keyboard::caps_selected()
{
	if (TEST_FLAG(m_modifiers, _modifier_caps_bit))
	{
		SET_FLAG(m_modifiers, _modifier_caps_bit, false);
	}
	else
	{
		SET_FLAG(m_modifiers, _modifier_caps_bit, true);
	}

	SET_FLAG(m_modifiers, _modifier_shift_bit, false);
	SET_FLAG(m_modifiers, _modifier_accents_bit, false);
	SET_FLAG(m_modifiers, _modifier_symbols_bit, false);
	set_characters_according_to_modifiers();
}

void c_screen_virtual_keyboard::accents_selected()
{
	if (TEST_FLAG(m_modifiers, _modifier_accents_bit))
	{
		SET_FLAG(m_modifiers, _modifier_accents_bit, false);
	}
	else
	{
		SET_FLAG(m_modifiers, _modifier_accents_bit, true);
	}

	SET_FLAG(m_modifiers, _modifier_caps_bit, false);
	SET_FLAG(m_modifiers, _modifier_symbols_bit, false);
	set_characters_according_to_modifiers();
}

void c_screen_virtual_keyboard::symbols_selected()
{
	if (TEST_FLAG(m_modifiers, _modifier_symbols_bit))
	{
		SET_FLAG(m_modifiers, _modifier_symbols_bit, false);
	}
	else
	{
		SET_FLAG(m_modifiers, _modifier_symbols_bit, true);
	}

	SET_FLAG(m_modifiers, _modifier_shift_bit, false);
	SET_FLAG(m_modifiers, _modifier_caps_bit, false);
	SET_FLAG(m_modifiers, _modifier_accents_bit, false);
	set_characters_according_to_modifiers();
}

void c_screen_virtual_keyboard::set_characters_according_to_modifiers()
{
	bool caps = TEST_FLAG(m_modifiers, _modifier_caps_bit);
	bool accents = TEST_FLAG(m_modifiers, _modifier_accents_bit);
	bool symbols_active = TEST_FLAG(m_modifiers, _modifier_symbols_bit);
	bool shift = TEST_FLAG(m_modifiers, _modifier_shift_bit);
	string_id string;

	for (long index = 0; index < k_keyboard_button_count; index++)
	{
		if (caps)
		{
			string = k_caps_buttons[index];
		}
		else if (accents)
		{
			if (shift)
			{
				string = k_accents_shift_buttons[index];
			}
			else
			{
				string = k_accents_buttons[index];
			}
		}
		else if (symbols_active)
		{
			string = k_symbols_buttons[index];
		}
		else if (shift)
		{
			string = k_shift_buttons[index];
		}
		else
		{
			string = k_normal_buttons[index];
		}

		m_buttons[index].set_string_from_string_id(string);
	}
}

void virtual_keyboard_invoke(
	e_controller_index controller_index,
	e_virtual_keyboard_context context,
	wchar_t *buffer,
	short buffer_length)
{
	c_screen_widget_setup_parameters parameters;
	parameters.initialize_with_flags(
		0,
		FLAG(controller_index),
		_user_interface_channel_virtual_keyboard,
		_console_window,
		&c_screen_virtual_keyboard::load);

	c_screen_virtual_keyboard *screen = static_cast<c_screen_virtual_keyboard *>(parameters.load());
	match_assert(THIS_FILE, 2207, screen!=NULL);

	screen->set_context(context);
	screen->set_text_buffer(buffer, buffer_length);

	if (virtual_keyboard_context_allows_ime(context))
	{
		screen->activate_ime();
	}
}

void virtual_keyboard_invoke_for_variant_name(
	e_controller_index controller_index,
	e_virtual_keyboard_context context,
	e_saved_game_file_type variant_type,
	wchar_t *buffer,
	short buffer_length)
{
	c_screen_widget_setup_parameters parameters;
	parameters.initialize_with_flags(
		0,
		FLAG(controller_index),
		_user_interface_channel_virtual_keyboard,
		_console_window,
		&c_screen_virtual_keyboard::load);

	c_screen_virtual_keyboard *screen = static_cast<c_screen_virtual_keyboard *>(parameters.load());
	match_assert(THIS_FILE, 2240, screen!=NULL);

	screen->set_context(context);
	screen->set_text_buffer(buffer, buffer_length);
	screen->set_variant_saved_game_file_type(variant_type);
}

bool virtual_keyboard_active()
{
	return user_interface_active_on_channel_in_window(_user_interface_channel_virtual_keyboard, _console_window);
}

void c_screen_virtual_keyboard::update_text_buffer()
{
	c_text_widget *text_widget = try_and_get_nth_text_widget(_virtual_keyboard_buffer_text);
	if (text_widget != NULL && m_buffer != NULL)
	{
		text_widget->set_string(m_buffer);
	}
}

static bool valid_gamertag_string(wchar_t const *string)
{
	bool valid = true;
	short index = 0;
	short next_character_index = 1;
	wchar_t const *alpha = L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
	wchar_t const *numeric = L"0123456789";

	if (string[index] == 0 || string[index] == L' ' || ustrchr(alpha, string[index]) == NULL)
	{
		error(_error_silent, "gamertag must be 1+ characters, cannot start with space, must begin with alphabet character");
		valid = false;
	}
	else
	{
		while (index < k_gamertag_length && string[index] != 0 && valid)
		{
			if (string[index] == L' ' || ustrchr(alpha, string[index]) != NULL || ustrchr(numeric, string[index]) != NULL)
			{
				if (uisspace(string[index]) && next_character_index < k_gamertag_length && uisspace(string[next_character_index]))
				{
					error(_error_silent, "gamertag cannot have multiple contiguous space characters");
					valid = false;
				}
				else if (next_character_index < k_gamertag_length && uisspace(string[index]) && string[next_character_index] == 0)
				{
					error(_error_silent, "gamertag cannot end with space characters");
					valid = false;
				}
			}
			else
			{
				error(_error_silent, "gamertag must be A-Z, a-z, 0-9 or space characters");
				valid = false;
			}

			index++;
			next_character_index++;
		}

		if (valid)
		{
			valid = index < k_gamertag_length;
			if (!valid)
			{
				error(_error_silent, "gamertag must be %d or fewer characters", k_gamertag_length - 1);
			}
		}
	}

	return valid;
}

void c_screen_virtual_keyboard::precache_button_set(string_id const *button_set, long count)
{
	c_static_wchar_string<512> button_string;

	for (long index = 0; index < count; index++)
	{
		string_list_get_normal_string(match_assert_return(THIS_FILE, 2357, get_screen_definition())->string_list.index, button_set[index], &button_string);
		user_interface_parse_normal_string(&button_string);
		precache_wchar_string_for_font(button_string, _body_text_font);
	}
}
