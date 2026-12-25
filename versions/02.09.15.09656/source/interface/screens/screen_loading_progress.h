#ifndef __SCREEN_LOADING_PROGRESS_H__
#define __SCREEN_LOADING_PROGRESS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

#define SCREEN_LOADING_PROGRESS_H "..\\..\\source\\interface\\screens\\screen_loading_progress.h"

/* the only mode there is */
enum e_loading_mode
{
	_loading_mode_campaign = 0
};

/* ---------- classes */

class c_screen_loading_progress : public c_screen_widget
{
public:
	c_screen_loading_progress(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_widget(_screen_loading_progress, channel, window_index, controller_mask),
		m_loading_mode(_loading_mode_campaign),
		m_error_dialog_displayed(false)
	{
	}

	virtual void dispose();
	virtual void update();
	virtual void render(rectangle2d const *bounds);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_loading_progress *screen = UI_NEW(SCREEN_LOADING_PROGRESS_H, 43) c_screen_loading_progress(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert(SCREEN_LOADING_PROGRESS_H, 44, screen!=NULL);

		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);

		return screen;
	}

	void set_loading_mode(e_loading_mode loading_mode)
	{
		m_loading_mode = loading_mode;
	}

protected:
	e_loading_mode m_loading_mode;
	bool m_error_dialog_displayed;
};

#endif // __SCREEN_LOADING_PROGRESS_H__
