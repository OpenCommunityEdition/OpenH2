#ifndef __SCREEN_VOICE_MESSAGE_RECORD_H__
#define __SCREEN_VOICE_MESSAGE_RECORD_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_window.h"
#include "memory/static_arrays.h"
#include "networking/online/voice.h"

/* ---------- classes */

class c_voice_record_button : public c_button_widget
{
public:
	c_voice_record_button(short button_index, short controller_mask) :
		c_button_widget(button_index, controller_mask)
	{
	}

	virtual void transfer_focus_to_next_sibling();
	virtual void transfer_focus_to_previous_sibling();
};

class c_screen_voice_message_record : public c_screen_widget
{
public:
	enum e_recording_mode
	{
		_mode_ready_to_record = 0,
		_mode_recording_in_progress,
		_mode_recording_finished,
		_mode_playback_in_progress,
		NUMBER_OF_RECORDING_MODES
	};

	c_screen_voice_message_record(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual ~c_screen_voice_message_record();
	virtual void dispose();
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_voice_message_record::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

	void update_button_key();
	void update_progress_bar();
	bool recording_begin(s_event_record *event);
	void recording_stop_for_controller(e_controller_index controller);
	bool recording_stop(s_event_record *event);
	bool recording_playback_begin(s_event_record *event);
	bool recording_playback_end(s_event_record *event);
	bool recording_reset(s_event_record *event);
	bool recording_attach_to_active_message(s_event_record *event);
	bool recording_cancel(s_event_record *event);
	void display_current_recording_mode();
	void record_button_pressed(s_event_record *const &event, short const &button_index);
	void stop_record_button_pressed(s_event_record *const &event, short const &button_index);
	void play_button_pressed(s_event_record *const &event, short const &button_index);
	void stop_play_button_pressed(s_event_record *const &event, short const &button_index);
	void done_button_pressed(s_event_record *const &event, short const &button_index);

	void set_message_buffer(byte *message_buffer, dword message_buffer_size, dword *recorded_size, dword *recorded_duration_milliseconds)
	{
		m_message_buffer = message_buffer;
		m_message_buffer_size = message_buffer_size;
		m_recorded_size = recorded_size;
		m_recorded_duration_milliseconds = recorded_duration_milliseconds;
	}

private:
	e_recording_mode m_recording_mode;
	dword m_recording_start_time;
	dword m_recording_end_time;
	byte *m_message_buffer;
	dword m_message_buffer_size;
	dword *m_recorded_size;
	dword *m_recorded_duration_milliseconds;
	e_voice_processing_mode m_previous_voice_processing_mode;
	c_voice_record_button m_record_button;
	c_voice_record_button m_stop_record_button;
	c_voice_record_button m_play_button;
	c_voice_record_button m_stop_play_button;
	c_voice_record_button m_done_button;
	c_slot2<c_screen_voice_message_record, s_event_record *, short> m_record_button_slot;
	c_slot2<c_screen_voice_message_record, s_event_record *, short> m_stop_record_button_slot;
	c_slot2<c_screen_voice_message_record, s_event_record *, short> m_play_button_slot;
	c_slot2<c_screen_voice_message_record, s_event_record *, short> m_stop_play_button_slot;
	c_slot2<c_screen_voice_message_record, s_event_record *, short> m_done_button_slot;
	c_static_array<bool, k_number_of_controllers> m_recording;
};

#endif // __SCREEN_VOICE_MESSAGE_RECORD_H__
