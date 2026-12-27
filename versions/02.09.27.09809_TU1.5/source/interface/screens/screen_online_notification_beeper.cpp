/*
SCREEN_ONLINE_NOTIFICATION_BEEPER.CPP

*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_online_notification_beeper.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_online_notification_beeper.cpp"

/* ---------- public code */

c_screen_widget *c_screen_online_notification_beeper::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_online_notification_beeper *screen = UI_NEW(THIS_FILE, 22)
		c_screen_online_notification_beeper(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);

	if (screen != NULL)
	{
		screen->set_allocated(true);
		screen->initialize(parameters);
	}

	return screen;
}

c_screen_online_notification_beeper::c_screen_online_notification_beeper(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask) :
	c_screen_widget(_screen_online_notification_beeper, channel, window_index, controller_mask)
{
	m_sender_gamertag[0] = 0;
}

void c_screen_online_notification_beeper::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map = { NULL, 1, { { 0, NULL, NULL, 0 } } };

	setup_from_tag(tag_index, &layout_map);
	c_user_interface_widget::initialize();
	user_interface_play_sound(_user_interface_sound_effect_online_notification);
}

void c_screen_online_notification_beeper::set_sender_gamertag(char const *gamertag)
{
	ascii_string_to_wchar_string(gamertag, m_sender_gamertag, XONLINE_GAMERTAG_SIZE);
}

void c_screen_online_notification_beeper::set_icon(long icon_index)
{
	c_bitmap_widget *bitmap = try_and_get_nth_bitmap_widget(0);
	if (bitmap != NULL)
	{
		bitmap->set_current_sprite_frame((short)icon_index);
	}
}

void c_screen_online_notification_beeper::update()
{
	c_user_interface_widget::update();

	if (m_sender_gamertag[0] != 0)
	{
		c_text_widget *text = try_and_get_nth_text_widget(1);
		if (text != NULL)
		{
			text->set_string(m_sender_gamertag);
		}
	}
}
