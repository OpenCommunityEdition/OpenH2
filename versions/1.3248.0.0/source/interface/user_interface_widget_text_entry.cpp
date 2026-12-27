#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "game/game.h"
#include "ime/ime_font.h"
#include "ime/ime_interface.h"
#include "input/controllers.h"
#include "interface/new_hud.h"
#include "interface/new_hud_definitions.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_chat_receiver.h"
#include "interface/user_interface_text_chat_sender.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_text_entry.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"

#include <string.h>
#include <wctype.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_widget_text_entry.cpp"

/* a variable in the program, not a literal; the name is ours */
static wchar_t const empty_string[] = L"";

enum
{
	k_maximum_text_entry_length = 120,
	k_text_entry_buffer_length = k_maximum_text_entry_length + 1,
	k_text_entry_draw_buffer_length = 1024,
	k_precached_character_count = 256,

	k_text_chat_visible_milliseconds = 5000,
	k_text_chat_faded_milliseconds = 18000
};

enum e_text_chat_command
{
	_text_chat_command_all = 0,
	_text_chat_command_team,
	_text_chat_command_propose,
	_text_chat_command_vote,
	k_text_chat_command_count
};

/* ---------- prototypes */

/* user_interface_text.cpp */
long user_interface_text_get_emoticon_length(wchar_t const *string, long count);

long pin_long(long value, long minimum, long maximum); /* game_results.cpp */

/* ---------- globals */

extern shader_extern_info g_shader_extern_info;

wchar_t const *g_text_chat_commands[k_text_chat_command_count] =
{
	L"all",
	L"team",
	L"propose",
	L"vote"
};

bool c_text_entry_widget_in_game::m_input_hidden;
bool c_text_entry_widget_in_game::m_without_unit;

long g_text_entry_widget_count;

static long g_next_completed_player_index;
static wchar_t g_text_entry_draw_buffer[k_text_entry_draw_buffer_length];
static long g_tab_count;

/* ---------- public code */

void c_text_entry_widget::clear()
{
	get_text()->set_string(empty_string);
	m_caret_index = 0;
}

void c_text_entry_widget::setup_from_tag_block()
{
	c_button_widget::setup_from_tag_block();

	real_rgb_color color = m_text.get_color();
	m_entry_text.initialize(
		m_text.get_string(),
		NONE,
		m_text.get_font(),
		&color,
		m_text.get_flags(),
		(e_text_style)m_text.get_style(),
		_text_justification_custom_text_entry,
		k_no_controller);

	wchar_t characters[k_precached_character_count];

	for (long character = 1; character < k_precached_character_count; character++)
	{
		characters[character - 1] = (wchar_t)character;
	}

	characters[k_precached_character_count - 1] = L'\0';
	precache_wchar_string_for_font(characters, m_text.get_font());
}

/* the name is ours */
inline s_player_configuration const *user_interface_squad_get_first_local_player_data(void)
{
	return user_interface_squad_get_player_data(user_interface_squad_get_player_at_local_controller(_controller0));
}

/* The mask of the players of a team, of our own with NONE. */
long c_text_entry_widget::get_team_player_mask(char team_index)
{
	long player_mask = 0;

	if (team_index == NONE)
	{
		team_index = user_interface_squad_get_first_local_player_data()->team_index;
	}

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (user_interface_squad_is_player_valid(player_index))
		{
			s_player_configuration const *net_player = user_interface_squad_get_player_data(player_index);

			if (net_player != NULL)
			{
				SET_FLAG(player_mask, player_index, net_player->team_index == team_index);
			}
		}
	}

	return player_mask;
}

/* What follows the slash at the beginning of the line, for the caller to delete. */

/* The players whose names stand in the string, separated by @. */

/* The player with the longest name that the string begins with. */

/* Nothing calls it: goes from slash to slash over pairs of # and gives the place where that ends. */

void c_text_entry_widget::unknown23()
{
}

void c_text_entry_widget_for_pregame_lobby::unknown23()
{
	static_cast<c_screen_multiplayer_pregame_lobby *>(m_parent)->text_entry_finished();
}

void c_text_entry_widget_in_game::set_definitions(s_hud_text_widget_definition *input_definition, s_hud_text_widget_definition *display_definition)
{
	m_input_definition = input_definition;
	m_display_definition = display_definition;
}

void c_text_entry_widget_in_game::set_user_state(s_new_hud_temporary_user_state *user_state, long user_index)
{
	m_user_index = user_index;
	m_user_state = user_state;
}

void c_text_entry_widget_in_game::set_prompt_size(long width, long height)
{
	rectangle2d bounds;

	bounds.y0 = 0;
	bounds.x0 = 0;
	bounds.y1 = (short)height;
	bounds.x1 = (short)width;
	m_prompt.set_bounds(&bounds);
}

c_text_entry_widget::~c_text_entry_widget()
{
	g_text_entry_widget_count--;
}

/* Tells the sender whom the command names and returns the message that follows it, for the caller to delete. */

/* The tab key: completes the name behind the last @ or slash, every further time with the next player that fits. */

bool text_entry_scenario_is_multiplayer(void)
{
	scenario *scenario = global_scenario_try_and_get();

	return scenario != NULL && scenario->type == _scenario_type_multiplayer;
}

c_text_entry_widget::c_text_entry_widget(short button_index, short controller_mask) :
	c_button_widget(button_index, controller_mask),
	m_entry_text(),
	m_caret_index(0)
{
	g_text_entry_widget_count++;
}

bool c_text_entry_widget_for_pregame_lobby::handle_event(s_event_record *event)
{
	if (event->type == _event_type_tab_left || event->type == _event_type_tab_right)
	{
		bool handled = c_text_entry_widget::handle_event(event);
		wchar_t const *string = get_text()->get_string();

		if (!handled && string == NULL)
		{
			c_button_widget::handle_event(event);

			if (has_focus(_user_interface_focus_controller))
			{
				unknown23();
			}
		}

		return true;
	}
	else if (event->type == _event_type_tab_down || event->type == _event_type_tab_up)
	{
		return m_parent->handle_event(event);
	}
	else
	{
		return c_text_entry_widget::handle_event(event);
	}
}
