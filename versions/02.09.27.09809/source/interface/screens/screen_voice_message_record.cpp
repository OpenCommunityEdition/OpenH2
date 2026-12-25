/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "input/controllers.h"
#include "interface/screens/screen_voice_message_record.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "main/console.h"
#include "networking/online/voice_xbox.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\screens\\screen_voice_message_record.cpp"

enum
{
	_voice_message_record_mode_text = 1,
	_voice_message_record_progress_bitmap = 5
};

enum
{
	_voice_message_record_button_record = 0,
	_voice_message_record_button_stop_record,
	_voice_message_record_button_play,
	_voice_message_record_button_stop_play,
	_voice_message_record_button_done
};

/* ---------- public code */

void c_voice_record_button::transfer_focus_to_next_sibling()
{
	match_assert(THIS_FILE, 25, can_handle_events());

	for (c_user_interface_widget *widget = (get_next() != NULL) ? get_next() : get_head_linked_widget();
		widget != NULL;
		widget = (widget->get_next() != NULL) ? widget->get_next() : widget->get_head_linked_widget())
	{
		if (widget->can_handle_events() && widget->get_visible())
		{
			set_focus(false);
			widget->set_focus(true);
			break;
		}
	}
}

void c_voice_record_button::transfer_focus_to_previous_sibling()
{
	match_assert(THIS_FILE, 45, can_handle_events());

	for (c_user_interface_widget *widget = (get_previous() != NULL) ? get_previous() : get_tail_linked_widget();
		widget != NULL;
		widget = (widget->get_previous() != NULL) ? widget->get_previous() : widget->get_tail_linked_widget())
	{
		if (widget->can_handle_events() && widget->get_visible())
		{
			set_focus(false);
			widget->set_focus(true);
			break;
		}
	}
}

c_screen_widget *c_screen_voice_message_record::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_voice_message_record *screen = UI_NEW(THIS_FILE, 68) c_screen_voice_message_record(
		parameters->m_channel,
		parameters->m_window_index,
		parameters->m_controller_mask);
	match_assert(THIS_FILE, 69, screen!=NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_voice_message_record::c_screen_voice_message_record(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(_screen_voice_message_record, channel, window_index, controller_mask),
	m_recording_mode(_mode_ready_to_record),
	m_recording_start_time(0),
	m_recording_end_time(0),
	m_message_buffer(NULL),
	m_message_buffer_size(0),
	m_recorded_size(NULL),
	m_recorded_duration_milliseconds(NULL),
	m_previous_voice_processing_mode(_voice_processing_mode_inactive),
	m_record_button(_voice_message_record_button_record, controller_mask),
	m_stop_record_button(_voice_message_record_button_stop_record, controller_mask),
	m_play_button(_voice_message_record_button_play, controller_mask),
	m_stop_play_button(_voice_message_record_button_stop_play, controller_mask),
	m_done_button(_voice_message_record_button_done, controller_mask),
	m_record_button_slot(this, &c_screen_voice_message_record::record_button_pressed),
	m_stop_record_button_slot(this, &c_screen_voice_message_record::stop_record_button_pressed),
	m_play_button_slot(this, &c_screen_voice_message_record::play_button_pressed),
	m_stop_play_button_slot(this, &c_screen_voice_message_record::stop_play_button_pressed),
	m_done_button_slot(this, &c_screen_voice_message_record::done_button_pressed)
{
	for (long controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
	{
		m_controller_recording[controller_index] = false;
	}
}

c_screen_voice_message_record::~c_screen_voice_message_record()
{
	for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
	{
		if (m_controller_recording[controller_index])
		{
			recording_stop_for_controller(controller_index);
		}
	}
}

void c_screen_voice_message_record::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	c_button_widget *buttons[] =
	{
		&m_record_button,
		&m_stop_record_button,
		&m_play_button,
		&m_stop_play_button,
		&m_done_button
	};
	s_screen_layout_map layout_map = { NULL, 1, { { NUMBEROF(buttons), buttons, NULL, 0 } } };
	setup_from_tag(tag_index, &layout_map);
	c_user_interface_widget::initialize();

	if (m_record_button.get_parent() == this)
	{
		transfer_focus_to_child(&m_record_button);
		m_previous_voice_processing_mode = voice_device_get_processing_mode(get_first_responding_controller());
		voice_device_set_processing_mode(get_first_responding_controller(), _voice_processing_mode_voicemail);
		connect(&m_record_button.m_pressed_signal, &m_record_button_slot);
		connect(&m_stop_record_button.m_pressed_signal, &m_stop_record_button_slot);
		connect(&m_play_button.m_pressed_signal, &m_play_button_slot);
		connect(&m_stop_play_button.m_pressed_signal, &m_stop_play_button_slot);
		connect(&m_done_button.m_pressed_signal, &m_done_button_slot);
		display_current_recording_mode();
	}
	else
	{
		console_printf("Failed layout for c_screen_voice_message_record, probably missing tag files");
		transition_out();
	}
}

void c_screen_voice_message_record::dispose()
{
	voice_device_set_processing_mode(get_first_responding_controller(), m_previous_voice_processing_mode);
	c_user_interface_widget::dispose();
}

void c_screen_voice_message_record::update()
{
	if (m_recording_mode == _mode_playback_in_progress && !voice_mail_active(get_first_responding_controller()))
	{
		m_recording_mode = _mode_recording_finished;
		m_recording_end_time = user_interface_milliseconds();
		display_current_recording_mode();
	}
	else if (m_recording_mode == _mode_recording_in_progress && !voice_mail_active(get_first_responding_controller()))
	{
		csmemset(m_controller_recording, 0, sizeof(m_controller_recording));
		m_recording_mode = _mode_recording_finished;
		m_recording_end_time = user_interface_milliseconds();
		display_current_recording_mode();
	}

	update_button_key();
	update_progress_bar();
	c_user_interface_widget::update();
}

void c_screen_voice_message_record::update_button_key()
{
	c_text_widget *text_widget = try_and_get_nth_text_widget(_voice_message_record_mode_text);
	if (text_widget != NULL)
	{
		string_id text_id = _string_id_empty_string;
		switch (m_recording_mode)
		{
		case _mode_ready_to_record:
			text_id = _string_id_key_ready_to_record;
			break;
		case _mode_recording_in_progress:
			text_id = _string_id_key_recording_in_progress;
			break;
		case _mode_recording_finished:
			text_id = _string_id_key_recording_complete;
			break;
		case _mode_playback_in_progress:
			text_id = _string_id_key_playback_in_progress;
			break;
		}
		if (text_id != _string_id_empty_string)
		{
			text_widget->set_string_from_string_id(text_id);
		}
	}
}

void c_screen_voice_message_record::update_progress_bar()
{
	c_bitmap_widget *bitmap_widget = try_and_get_nth_bitmap_widget(_voice_message_record_progress_bitmap);
	if (bitmap_widget != NULL)
	{
		dword elapsed = 0;
		switch (m_recording_mode)
		{
		case _mode_recording_in_progress:
			elapsed = user_interface_milliseconds() - m_recording_start_time;
			break;
		case _mode_recording_finished:
			elapsed = m_recording_end_time - m_recording_start_time;
			break;
		case _mode_playback_in_progress:
			elapsed = user_interface_milliseconds() - m_recording_start_time;
			break;
		}
		real progress = (real)elapsed / (real)k_maximum_voice_message_duration_milliseconds;
		progress = PIN(progress, 0.0f, 1.0f);
		bitmap_widget->set_progress(progress);
	}
}

bool c_screen_voice_message_record::handle_event(s_event_record *event)
{
	bool handled = false;
	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			handled = recording_cancel(event);
			break;
		}
	}
	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}
	return handled;
}

bool c_screen_voice_message_record::recording_begin(s_event_record *event)
{
	if (m_recording_mode == _mode_ready_to_record)
	{
		match_assert(THIS_FILE, 302, m_message_buffer!=NULL && m_message_buffer_size>0);
		if (m_recorded_size != NULL)
		{
			*m_recorded_size = 0;
		}
		if (m_recorded_duration_milliseconds != NULL)
		{
			*m_recorded_duration_milliseconds = 0;
		}
		voice_mail_recording_start(
			event->controller,
			k_maximum_voice_message_duration_milliseconds,
			m_message_buffer,
			m_message_buffer_size,
			m_recorded_size,
			m_recorded_duration_milliseconds);
		m_recording_mode = _mode_recording_in_progress;
		m_recording_start_time = user_interface_milliseconds();
		m_recording_end_time = 0;
		m_controller_recording[event->controller] = true;
	}
	display_current_recording_mode();
	return true;
}

void c_screen_voice_message_record::recording_stop_for_controller(e_controller_index controller_index)
{
	if (m_recording_mode == _mode_recording_in_progress)
	{
		voice_mail_recording_stop(controller_index);

		c_stop_watch stop_watch;
		stop_watch.start();
		while (voice_mail_active(controller_index))
		{
			voice_update_engine();
		}
		stop_watch.hold();
		console_printf("recording stop time = %.2f", stop_watch.total_elapsed_time_in_seconds());

		m_recording_mode = _mode_recording_finished;
		m_recording_end_time = user_interface_milliseconds();
		m_controller_recording[controller_index] = false;
	}
}

bool c_screen_voice_message_record::recording_stop(s_event_record *event)
{
	recording_stop_for_controller(event->controller);
	display_current_recording_mode();
	return true;
}

bool c_screen_voice_message_record::recording_playback_begin(s_event_record *event)
{
	if (m_recording_mode == _mode_recording_finished)
	{
		dword playback_size = (m_recorded_size != NULL) ? *m_recorded_size : m_message_buffer_size;
		match_assert(THIS_FILE, 373, m_message_buffer!=NULL && m_message_buffer_size>0);
		voice_mail_playback_begin(event->controller, m_message_buffer, playback_size);
		m_recording_mode = _mode_playback_in_progress;
		m_recording_start_time = user_interface_milliseconds();
		m_recording_end_time = 0;
	}
	display_current_recording_mode();
	return true;
}

bool c_screen_voice_message_record::recording_playback_end(s_event_record *event)
{
	if (m_recording_mode == _mode_playback_in_progress)
	{
		voice_mail_playback_end(event->controller);
		m_recording_mode = _mode_recording_finished;
		m_recording_end_time = user_interface_milliseconds();
	}
	display_current_recording_mode();
	return true;
}

bool c_screen_voice_message_record::recording_reset(s_event_record *event)
{
	if (m_recording_mode == _mode_playback_in_progress)
	{
		recording_playback_end(event);
	}
	else if (m_recording_mode == _mode_recording_in_progress)
	{
		recording_stop(event);
	}
	m_recording_mode = _mode_ready_to_record;
	m_recording_start_time = 0;
	m_recording_end_time = 0;
	if (m_recorded_size != NULL)
	{
		*m_recorded_size = 0;
	}
	if (m_recorded_duration_milliseconds != NULL)
	{
		*m_recorded_duration_milliseconds = 0;
	}
	if (m_message_buffer != NULL && m_message_buffer_size > 0)
	{
		csmemset(m_message_buffer, 0, m_message_buffer_size);
	}
	display_current_recording_mode();
	return true;
}

bool c_screen_voice_message_record::recording_attach_to_active_message(s_event_record *event)
{
	transition_out();
	return true;
}

bool c_screen_voice_message_record::recording_cancel(s_event_record *event)
{
	recording_reset(event);
	transition_out();
	return true;
}

void c_screen_voice_message_record::display_current_recording_mode()
{
	switch (m_recording_mode)
	{
	case _mode_ready_to_record:
	case _mode_recording_finished:
		m_record_button.set_visible(true);
		m_stop_record_button.set_visible(false);
		if (m_stop_record_button.has_focus())
		{
			m_record_button.set_focus(true);
		}
		m_play_button.set_visible(true);
		m_stop_play_button.set_visible(false);
		if (m_stop_play_button.has_focus())
		{
			m_play_button.set_focus(true);
		}
		break;
	case _mode_recording_in_progress:
		m_record_button.set_visible(false);
		if (m_record_button.has_focus())
		{
			m_stop_record_button.set_focus(true);
		}
		m_stop_record_button.set_visible(true);
		m_play_button.set_visible(true);
		m_stop_play_button.set_visible(false);
		if (m_stop_play_button.has_focus())
		{
			m_play_button.set_focus(true);
		}
		break;
	case _mode_playback_in_progress:
		m_record_button.set_visible(true);
		m_stop_record_button.set_visible(false);
		if (m_stop_record_button.has_focus())
		{
			/* an original bug: must be set_focus, as above; without effect, because playback only begins after a finished recording,
			   where the focus has already left this button */
			m_record_button.set_visible(true);
		}
		m_play_button.set_visible(false);
		if (m_play_button.has_focus())
		{
			m_stop_play_button.set_focus(true);
		}
		m_stop_play_button.set_visible(true);
		break;
	}

#ifdef DEBUG
	char const *const mode_names[NUMBER_OF_RECORDING_MODES] =
	{
		"_mode_ready_to_record",
		"_mode_recording_in_progress",
		"_mode_recording_finished",
		"_mode_playback_in_progress"
	};
	console_printf(csnzprintf(temporary, sizeof(temporary), "current voice mail recording mode: %s",
		(m_recording_mode >= 0 && m_recording_mode < NUMBER_OF_RECORDING_MODES) ? mode_names[m_recording_mode] : "<unknown>"));
#endif
}

void c_screen_voice_message_record::record_button_pressed(s_event_record *const &event, short const &button_index)
{
	switch (m_recording_mode)
	{
	case _mode_recording_finished:
		recording_reset(event);
		recording_begin(event);
		break;
	case _mode_ready_to_record:
		recording_begin(event);
		break;
	case _mode_recording_in_progress:
		recording_stop(event);
		break;
	}
}

void c_screen_voice_message_record::stop_record_button_pressed(s_event_record *const &event, short const &button_index)
{
	switch (m_recording_mode)
	{
	case _mode_recording_in_progress:
		recording_stop(event);
		break;
	case _mode_playback_in_progress:
		recording_playback_end(event);
		break;
	}
}

void c_screen_voice_message_record::play_button_pressed(s_event_record *const &event, short const &button_index)
{
	switch (m_recording_mode)
	{
	case _mode_recording_finished:
		recording_playback_begin(event);
		break;
	case _mode_playback_in_progress:
		recording_playback_end(event);
		break;
	}
}

void c_screen_voice_message_record::stop_play_button_pressed(s_event_record *const &event, short const &button_index)
{
	switch (m_recording_mode)
	{
	case _mode_recording_in_progress:
		recording_stop(event);
		break;
	case _mode_playback_in_progress:
		recording_playback_end(event);
		break;
	}
}

void c_screen_voice_message_record::done_button_pressed(s_event_record *const &event, short const &button_index)
{
	switch (m_recording_mode)
	{
	case _mode_ready_to_record:
		recording_cancel(event);
		break;
	case _mode_recording_in_progress:
		recording_stop(event);
		break;
	case _mode_recording_finished:
		recording_attach_to_active_message(event);
		break;
	case _mode_playback_in_progress:
		recording_playback_end(event);
		break;
	}
}
