#ifndef __RECORDED_ANIMATION_COMPRESS_H__
#define __RECORDED_ANIMATION_COMPRESS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cutscene/recorded_animation_definitions.h"
#include "cutscene/recorded_animation_playback.h"
#include "sapien/utility_wrappers.h"
#include "units/unit_control.h"

/* ---------- macros */

#define DECLARE_WRITE_TO_STREAM(type) \
bool write_to_stream(type const &data) \
{ \
	m_successful = m_successful && grow_stream(sizeof(type)); \
	\
	if (m_successful) \
	{ \
		csmemcpy(&m_stream[m_stream_size], &data, sizeof(type)); \
		m_stream_size += sizeof(type); \
	} \
	\
	return m_successful; \
}

/* ---------- types */

/* Turns the control data of a unit, frame by frame, into the event stream of a recorded animation. */
class animation_compressor
{
public:
	void start_recording_stream(unit_control_data &control);
	void update_frame(unit_control_data &control);
	void end_recording();
	bool recording_successful();
	char *stream();
	long stream_size();

private:
	bool write_header(byte event_type);

	bool grow_stream(long size)
	{
		long new_size = m_stream_size + size;
		bool success = m_stream.count >= new_size;

		if (!success)
		{
			long new_count = m_stream.count;

			while (new_count <= new_size)
			{
				new_count = 2 * new_count + 1;
			}

			success = dynamic_array_resize(&m_stream, new_count);
		}

		return success;
	}

	DECLARE_WRITE_TO_STREAM(animation_playback_controller)
	DECLARE_WRITE_TO_STREAM(byte)
	DECLARE_WRITE_TO_STREAM(word)
	DECLARE_WRITE_TO_STREAM(animation_event_header)
	DECLARE_WRITE_TO_STREAM(animation_seat_event_data)
	DECLARE_WRITE_TO_STREAM(aiming_speed_event_data)
	DECLARE_WRITE_TO_STREAM(control_flags_event_data)
	DECLARE_WRITE_TO_STREAM(primary_weapon_index_event_data)
	DECLARE_WRITE_TO_STREAM(secondary_weapon_index_event_data)
	DECLARE_WRITE_TO_STREAM(throttle_event_data)
	DECLARE_WRITE_TO_STREAM(vector_char_difference_data)
	DECLARE_WRITE_TO_STREAM(vector_short_difference_data)

	dynamic_array_wrapper<char> m_stream;
	long m_stream_size;
	long m_time_delta;
	bool m_successful;
	unit_control_data m_control;
	animation_playback_controller m_controller;
};

#undef DECLARE_WRITE_TO_STREAM

#endif // __RECORDED_ANIMATION_COMPRESS_H__
