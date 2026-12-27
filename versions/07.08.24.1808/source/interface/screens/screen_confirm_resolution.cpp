/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "input/controllers.h"
#include "interface/screens/screen_confirm_resolution.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_window.h"
#include "rasterizer/rasterizer_settings.h"
#include "text/draw_string.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_confirm_resolution.cpp"

enum
{
	k_confirm_resolution_milliseconds = 15000
};

/* ---------- globals */

long c_screen_confirm_resolution::m_start_time;
long c_screen_confirm_resolution::m_seconds_remaining;
long c_screen_confirm_resolution::m_old_resolution;
long c_screen_confirm_resolution::m_old_refresh_rate;
long c_screen_confirm_resolution::m_old_display_mode = _rasterizer_settings_display_mode_windowed;

/* ---------- public code */

c_screen_widget *c_screen_confirm_resolution::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_confirm_resolution *screen = UI_NEW(THIS_FILE, 19)
		c_screen_confirm_resolution(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 20, screen!=NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_confirm_resolution::c_screen_confirm_resolution(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(_screen_confirm_resolution, channel, window_index, controller_mask)
{
	m_start_time = NONE;
}

void c_screen_confirm_resolution::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map =
	{
		NULL,
		1,
		{
			{ 0, NULL, NULL, 0 },
		},
	};

	setup_from_tag(tag_index, &layout_map);
	c_user_interface_widget::initialize();

	/* the countdown must not wait for its digits */
	precache_wchar_string_for_font(L"0123456789", try_and_get_nth_text_widget(2)->get_text()->get_font());
}

void c_screen_confirm_resolution::accept()
{
	user_interface_go_back(get_channel(), get_render_window());
}

void c_screen_confirm_resolution::revert()
{
	rasterizer_settings_set_display_mode(&m_old_display_mode);
	rasterizer_settings_set_refresh_rate(&m_old_refresh_rate);
	rasterizer_settings_set_resolution(&m_old_resolution);
	rasterizer_settings_apply(false, false);
	user_interface_go_back(get_channel(), get_render_window());
}

void c_screen_confirm_resolution::update()
{
	if (m_start_time == NONE)
	{
		m_start_time = system_milliseconds();
	}

	long current_time = system_milliseconds();
	m_seconds_remaining = (m_start_time - current_time + k_confirm_resolution_milliseconds) / 1000 + 1;
	if (m_seconds_remaining <= 0)
	{
		revert();
	}

	c_user_interface_widget::update();
}

bool c_screen_confirm_resolution::handle_event(s_event_record *event)
{
	bool handled = false;

	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_a:
		case _controller_component_button_start:
			accept();
			handled = true;
			break;
		case _controller_component_button_b:
		case _controller_component_button_back:
			revert();
			handled = true;
			break;
		}
	}

	return handled;
}

void c_screen_confirm_resolution::save_current_settings()
{
	m_old_display_mode = rasterizer_settings_get_display_mode();
	match_assert(
		THIS_FILE,
		141,
		"how did you get into this state?  Please give repro steps" && m_old_display_mode != _rasterizer_settings_display_mode_funky_full_screen);
	if (m_old_display_mode == _rasterizer_settings_display_mode_funky_full_screen)
	{
		m_old_display_mode = _rasterizer_settings_display_mode_fullscreen;
	}
	m_old_refresh_rate = rasterizer_settings_get_refresh_rate();
	m_old_resolution = rasterizer_settings_get_resolution();
}
