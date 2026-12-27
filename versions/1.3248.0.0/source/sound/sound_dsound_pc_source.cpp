#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "cache/sound_cache.h"
#include "sound/sound_definitions.h"
#include "sound/miles_sound_system.h"
#include "sound_dsound_pc_source.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_preferences.h"
#include "sound/sound_environment_definitions.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_dsound_pc_source.cpp"

void c_dsound_source::signal_complete()
{
	m_complete = true;
}

long c_dsound_source::get_state()
{
	return m_state;
}

void c_dsound_source::prepare_for_unpause(long start_offset)
{
	m_start_offset = MAX(start_offset, 0);
}

void c_dsound_source::pause_channel()
{
	stop();
}

void c_dsound_source::initialize_3d()
{
	m_position = *global_origin3d;
	m_current_position = *global_origin3d;
	m_obstruction = 0.0f;
	m_current_obstruction = 0.0f;
	m_occlusion = 0.0f;
	m_current_occlusion = 0.0f;
	m_occlusion_speed = 0.0f;
	m_obstruction_speed = 0.0f;
	m_3d_ready = false;
}

void c_dsound_source::verify()
{
	switch (m_state)
	{
	case _sound_source_idle:
		match_assert(THIS_FILE, 965, m_queued_chunk==NULL);
		match_assert(THIS_FILE, 966, m_playing_chunk==NULL);
		break;

	case _sound_source_playing:
		match_assert(THIS_FILE, 970, m_queued_chunk==NULL);
		match_assert(THIS_FILE, 971, m_playing_chunk!=NULL);
		break;

	case _sound_source_full:
		match_assert(THIS_FILE, 975, m_queued_chunk!=NULL);
		match_assert(THIS_FILE, 976, m_playing_chunk!=NULL);
		break;

	default:
		match_vassert(THIS_FILE, 980, false, "bad DirectSound source state.");
		break;
	}
}

void c_dsound_source::queue_sound(s_sound_permutation_chunk const *sound)
{
	switch (m_state)
	{
	case _sound_source_idle:
		match_assert(THIS_FILE, 741, m_queued_chunk==NULL);
		match_assert(THIS_FILE, 742, m_playing_chunk==NULL);
		m_state = _sound_source_playing;
		break;

	case _sound_source_playing:
		match_assert(THIS_FILE, 749, m_playing_chunk!=NULL);
		match_assert(THIS_FILE, 750, m_queued_chunk==NULL);
		m_state = _sound_source_full;
		break;

	case _sound_source_full:
		match_vassert(THIS_FILE, 755, false, "cannot queue into a full sound source");
		break;

	default:
		match_vwarn(THIS_FILE, 759, false, "bad DirectSound source state.");
		break;
	}

	sound_cache_sound_add_reference((s_sound_permutation_chunk *)sound);

	if (!m_playing_chunk)
	{
		m_playing_chunk = (s_sound_permutation_chunk *)sound;
		m_buffer_state = _sound_source_buffer_starting;
	}
	else if (!m_queued_chunk)
	{
		m_queued_chunk = (s_sound_permutation_chunk *)sound;
	}
}

bool c_dsound_source::verify_sounds(s_sound_permutation_chunk const *playing_chunk, s_sound_permutation_chunk const *queued_chunk)
{
	return playing_chunk == m_playing_chunk && queued_chunk == m_queued_chunk;
}

void c_dsound_source::dequeue_sound(s_sound_permutation_chunk *finished_sound)
{
	match_assert(THIS_FILE, 782, m_playing_chunk==finished_sound);
	sound_cache_sound_finished(finished_sound);
	m_playing_chunk = m_queued_chunk;
	m_queued_chunk = NULL;

	if (!m_playing_chunk)
	{
		m_state = _sound_source_idle;
	}
	else
	{
		m_state = _sound_source_playing;
	}
}

void c_dsound_source::release_loaded_chunk(long n)
{
	match_assert(THIS_FILE, 988, m_loaded_chunk[n]!=NULL);

	if (m_loaded_chunk[n])
	{
		match_assert(THIS_FILE, 992, m_loaded_chunk[n]==m_playing_chunk);
		sound_cache_sound_hardware_unlock(m_loaded_chunk[n]);
		dequeue_sound(m_loaded_chunk[n]);
		m_loaded_chunk[n] = NULL;
	}
}

void c_dsound_source::dispose()
{
	if (m_sample)
	{
		AIL_release_sample_handle(m_sample);
		m_sample = NULL;
	}
}

long c_dsound_source::get_channel_type()
{
	return m_channel_type;
}

void c_dsound_source::debug_sound_cache(c_sound_cache_debugger *debugger)
{
	if (m_playing_chunk)
	{
		debugger->add_reference(m_playing_chunk);
	}

	if (m_queued_chunk)
	{
		debugger->add_reference(m_queued_chunk);
	}
}

long sound_cache_get_uncompressed_sample_size(s_sound_permutation_chunk *chunk);

void c_dsound_source::load_chunk(s_sound_permutation_chunk *chunk, long n, bool start)
{
	match_assert(THIS_FILE, 1001, m_loaded_chunk[n]==NULL);

	if (chunk)
	{
		match_assert(THIS_FILE, 1005, sound_cache_sound_loaded(chunk));

		void *samples = sound_cache_sound_hardware_lock(chunk);

		m_loaded_chunk[n] = chunk;

		if (m_start_offset)
		{
			long offset = m_start_offset;
			long size = sound_cache_get_uncompressed_sample_size(chunk);

			offset = MIN(offset, size);
			samples = offset_pointer(samples, offset);
			m_start_offset = 0;
			AIL_load_sample_buffer(m_sample, NONE, samples, size - offset);
		}
		else
		{
			AIL_load_sample_buffer(m_sample, NONE, samples, sound_cache_get_uncompressed_sample_size(chunk));
		}
	}
	else
	{
		byte empty = 0;
		AIL_load_sample_buffer(m_sample, NONE, &empty, 0);
	}

	if (start && AIL_sample_status(m_sample) != _miles_sample_status_playing)
	{
		AIL_start_sample(m_sample);
	}
}

void c_dsound_source::set_low_pass_filter(long frequency)
{
	s_sound_preferences const *preferences;

	read_sound_preferences(&preferences);

	if (!m_low_pass_filter_set && preferences->low_pass_enable)
	{
		real mix = 1.0f;
		real dry = 0.0f;
		real low_pass_frequency = (real)frequency;

		AIL_set_sample_processor(m_sample, _miles_sample_stage_low_pass, m_low_pass_filter);

		if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_low_pass, "Lowpass Cutoff", NONE, NULL, &low_pass_frequency, NULL))
		{
			match_vassert(THIS_FILE, 260, false, "cannot AIL_sample_stage_property");
			return;
		}
		else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_low_pass, "Wet Level", NONE, NULL, &mix, NULL))
		{
			match_vassert(THIS_FILE, 266, false, "cannot AIL_sample_stage_property");
			return;
		}
		else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_low_pass, "Dry Level", NONE, NULL, &dry, NULL))
		{
			match_vassert(THIS_FILE, 272, false, "cannot AIL_sample_stage_property");
			return;
		}
		else
		{
			m_low_pass_filter_set = true;
		}
	}
}

void c_dsound_source::set_parametric_eq(real center_frequency, real gain, long q_coefficient)
{
	real mix = 1.0f;
	real dry = 0.0f;

	match_assert(THIS_FILE, 468, center_frequency >= 30.0f && center_frequency <= 8000.0f);

	if (IN_RANGE(center_frequency, 30.0f, 8000.0f))
	{
		real miles_compat_q_coefficient = 1.0f / FLAG(q_coefficient);

		gain = PIN(gain, -18.0, 18.0);
		if (!m_filters_set[0])
		{
			AIL_set_sample_processor(m_sample, _miles_sample_stage_parametric_eq, m_parametric_eq_filter);
		}

		if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_parametric_eq, "ParmEQ Center", NONE, NULL, &center_frequency, NULL))
		{
			match_vassert(THIS_FILE, 485, false, "cannot AIL_sample_stage_property");
			return;
		}
		else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_parametric_eq, "ParmEQ Q", NONE, NULL, &miles_compat_q_coefficient, NULL))
		{
			match_vassert(THIS_FILE, 490, false, "cannot AIL_sample_stage_property");
			return;
		}
		else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_parametric_eq, "ParmEQ Gain", NONE, NULL, &gain, NULL))
		{
			match_vassert(THIS_FILE, 495, false, "cannot AIL_sample_stage_property");
			return;
		}
		else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_parametric_eq, "Wet Level", NONE, NULL, &mix, NULL))
		{
			match_vassert(THIS_FILE, 500, false, "cannot AIL_sample_stage_property");
			return;
		}
		else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_parametric_eq, "Dry Level", NONE, NULL, &dry, NULL))
		{
			match_vassert(THIS_FILE, 505, false, "cannot AIL_sample_stage_property");
			return;
		}
		else
		{
			m_filters_set[0] = true;
		}
	}
}

void c_dsound_source::set_gain_block(real const *rail_gain, real const *midpoint_gain, real const *base_gain)
{
	real mix = 0.319f;
	real dry = 0.681f;

	if (!m_filters_set[2])
	{
		AIL_set_sample_processor(m_sample, _miles_sample_stage_gain_block, m_gain_block_filter);
	}

	if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_gain_block, "Rail Gain", NONE, NULL, rail_gain, NULL))
	{
		match_vassert(THIS_FILE, 523, false, "cannot AIL_sample_stage_property");
		return;
	}
	else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_gain_block, "Midpoint Gain", NONE, NULL, midpoint_gain, NULL))
	{
		match_vassert(THIS_FILE, 528, false, "cannot AIL_sample_stage_property");
		return;
	}
	else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_gain_block, "Base Gain", NONE, NULL, base_gain, NULL))
	{
		match_vassert(THIS_FILE, 533, false, "cannot AIL_sample_stage_property");
		return;
	}
	else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_gain_block, "Wet Level", NONE, NULL, &mix, NULL))
	{
		match_vassert(THIS_FILE, 538, false, "cannot AIL_sample_stage_property");
		return;
	}
	else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_gain_block, "Dry Level", NONE, NULL, &dry, NULL))
	{
		match_vassert(THIS_FILE, 543, false, "cannot AIL_sample_stage_property");
		return;
	}
	else
	{
		m_filters_set[2] = true;
	}
}

void c_dsound_source::set_band_pass_filter(real filter_frequency_center, real filter_frequency_width, real mix)
{
	real dry = 1.0f - mix;
	real wet = mix;

	match_assert(THIS_FILE, 560, filter_frequency_center >= 20.0f && filter_frequency_center <= 22050.0f);
	match_assert(THIS_FILE, 561, filter_frequency_width >= 20.0f && filter_frequency_width <= 22050.0f);

	filter_frequency_center = PIN(filter_frequency_center, 20.0f, 22050.0f);
	filter_frequency_width = PIN(filter_frequency_width, 20.0f, 22050.0f);
	if (!m_filters_set[1])
	{
		AIL_set_sample_processor(m_sample, _miles_sample_stage_band_pass, m_band_pass_filter);
	}

	if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_band_pass, "Wet Level", NONE, NULL, &wet, NULL))
	{
		match_vassert(THIS_FILE, 571, false, "cannot AIL_sample_stage_property");
		return;
	}
	else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_band_pass, "Dry Level", NONE, NULL, &dry, NULL))
	{
		match_vassert(THIS_FILE, 576, false, "cannot AIL_sample_stage_property");
		return;
	}
	else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_band_pass, "Bandpass Center", NONE, NULL, &filter_frequency_center, NULL))
	{
		match_vassert(THIS_FILE, 581, false, "cannot AIL_sample_stage_property");
		return;
	}
	else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_band_pass, "Bandpass Width", NONE, NULL, &filter_frequency_width, NULL))
	{
		match_vassert(THIS_FILE, 586, false, "cannot AIL_sample_stage_property");
		return;
	}
	else
	{
		m_filters_set[1] = true;
	}
}

void c_dsound_source::advance_buffer()
{
	m_buffer_pending = false;
	m_ready_buffer_index = (m_ready_buffer_index + 1) % k_sound_source_buffer_count;
}

void c_dsound_source::update()
{
	if (m_state == _sound_source_idle)
	{
		return;
	}

	bool started = false;
	bool stopped = false;
	long previous_state;

	do
	{
		previous_state = m_buffer_state;

		if (m_buffer_state != _sound_source_buffer_finishing && !m_buffer_pending)
		{
			m_buffer_pending = AIL_sample_buffer_available(m_sample) != 0;
		}

		switch (m_buffer_state)
		{
		case _sound_source_buffer_starting:
			load_chunk(m_playing_chunk, m_ready_buffer_index, true);
			started = true;
			advance_buffer();
			m_buffer_state = _sound_source_buffer_playing;
			break;

		case _sound_source_buffer_playing:
			if (m_buffer_pending)
			{
				if (m_queued_chunk)
				{
					load_chunk(m_queued_chunk, m_ready_buffer_index, !started);
					advance_buffer();
					m_buffer_state = _sound_source_buffer_queued;
				}
				else if (m_complete)
				{
					load_chunk(NULL, m_ready_buffer_index, !started);
					m_buffer_pending = false;
					m_buffer_state = _sound_source_buffer_finishing;
				}
			}
			break;

		case _sound_source_buffer_queued:
			if (m_buffer_pending)
			{
				release_loaded_chunk(m_ready_buffer_index);
				m_buffer_state = _sound_source_buffer_playing;
			}
			break;

		case _sound_source_buffer_finishing:
			if (!started && AIL_sample_status(m_sample) != _miles_sample_status_playing)
			{
				stop();
				stopped = true;
			}
			break;
		}
	}
	while (m_buffer_state != previous_state && !stopped);
}

void c_dsound_source::reset_sample()
{
	AILSOUNDINFO info = { 0 };

	info.format = m_format.wFormatTag;
	info.rate = m_format.nSamplesPerSec;
	info.bits = m_format.wBitsPerSample;
	info.channels = m_format.nChannels;
	info.channel_mask = NONE;
	if (info.channels == 4)
	{
		info.channel_mask = 0x33;
	}

	if (!AIL_set_sample_info(m_sample, &info))
	{
		match_vassert(THIS_FILE, 615, false, "cannot AIL_set_sample_info");
	}

	long speaker_count = dsound_get_speaker_count();
	long speakers[] = { 0, 1, 2, 3, 4, 5, 9, 10 };

	if (m_format.nChannels == 4)
	{
		if (speaker_count > 2)
		{
			long channels[] = { 0, 1, 2, 3, 2, 3, 0, 0 };
			real levels[] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
			levels[2] = 0.0f;
			levels[3] = 0.0f;

			AIL_set_sample_channel_levels(m_sample, channels, speakers, levels, 6);
		}
		else
		{
			long outputs[] = { 0, 1, 1, 0, 0, 1, 1, 0 };
			long channels[] = { 0, 1, 0, 1, 2, 3, 2, 3 };
			real levels[] = { 1.0f, 1.0f, 0.0f, 0.0f, 0.70710678f, 0.70710678f, 0.0f, 0.0f };

			AIL_set_sample_channel_levels(m_sample, channels, outputs, levels, 8);
		}
	}
	else if (m_format.nChannels == 2)
	{
		real left[] = { 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f };
		real right[] = { 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f };
		long channels_left[] = { 0, 0, 0, 0, 0, 0, 0, 0 };
		long channels_right[] = { 1, 1, 1, 1, 1, 1, 1, 1 };

		AIL_set_sample_channel_levels(m_sample, channels_left, speakers, left, speaker_count);
		AIL_set_sample_channel_levels(m_sample, channels_right, speakers, right, speaker_count);
	}
	else
	{
		real levels[] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
		long channels[] = { 0, 0, 0, 0, 0, 0, 0, 0 };

		AIL_set_sample_channel_levels(m_sample, channels, speakers, levels, speaker_count);
	}
}

#undef memcpy
extern "C" void *memcpy(void *, void const *, size_t);

void c_dsound_source::update_3d(bool force)
{
	if (!is_mono() && !is_weapon_sound())
	{
		return;
	}

	if (force
		|| !((real)fabs(m_position.x - m_current_position.x) < 0.05f)
		|| !((real)fabs(m_position.y - m_current_position.y) < 0.05f)
		|| !((real)fabs(m_position.z - m_current_position.z) < 0.05f))
	{
		real_vector3d src_pos;
		real_vector3d src_up;
		real levels[10];
		long speaker_count;

		src_pos.i = m_position.x;
		src_pos.j = m_position.z;
		src_pos.k = m_position.y;
		real_vector3d const *up = &dsound_get_listener()->up;

		src_up.i = up->i;
		src_up.j = up->k;
		src_up.k = up->j;
		AIL_calculate_3D_channel_levels(*dsound_get_mono_driver(), levels, &speaker_count, &src_pos, global_forward3d, global_up3d, 360.0f, 360.0f, 1.0f, k_real_max, k_real_max,
			(real_vector3d const *)&dsound_get_listener()->position, &dsound_get_listener()->forward, &src_up, 0.0f, NULL, NULL);
		m_channel_levels_valid = true;
		memcpy(m_channel_levels, levels, sizeof(m_channel_levels));

		m_current_position = m_position;
	}

	if (force || !((real)fabs(m_obstruction - m_current_obstruction) < 0.001f) || !((real)fabs(m_occlusion - m_current_occlusion) < 0.001f))
	{
		if (force || m_obstruction_speed <= 0.0f)
		{
			m_current_obstruction = m_obstruction;
		}
		else
		{
			interpolate_scalar(&m_current_obstruction, m_obstruction, m_obstruction_speed);
		}

		AIL_set_sample_obstruction(m_sample, m_current_obstruction);

		if (force || m_occlusion_speed <= 0.0f)
		{
			m_current_occlusion = m_occlusion;
		}
		else
		{
			interpolate_scalar(&m_current_occlusion, m_occlusion, m_occlusion_speed);
		}

		AIL_set_sample_occlusion(m_sample, m_current_occlusion);
	}
}

inline void c_dsound_source::reset_gain()
{
	m_gain_db = k_maximum_sound_gain_db;
	m_current_gain_db = m_gain_db;
	m_pitch = -501.0f;
}

inline void c_dsound_source::reset_reverb_and_speaker_mode(real_decibel gain_db)
{
	m_reverb_gain_db = gain_db;
	m_current_reverb_gain_db = m_reverb_gain_db;
	set_speaker_mode(_dsound_source_speaker_mode_none, 0);
}

inline void c_dsound_source::reset_playback()
{
	m_low_pass_filter_set = false;
	m_filters_set[0] = false;
	m_filters_set[1] = false;
	m_filters_set[2] = false;
	m_channel_levels_valid = false;
	m_start_offset = 0;
}

void c_dsound_source::reset_properties()
{
	reset_gain();
	reset_reverb_and_speaker_mode(k_minimum_sound_gain_db);
	reset_playback();
}

extern real g_sound_stereo_gain_db;
extern real g_sound_mono_gain_db;

void c_dsound_source::update_volume(bool force)
{
	if (force || !((real)fabs(m_gain_db.to_real() - m_current_gain_db.to_real()) < 0.1f))
	{
		real level = m_gain_db.to_real();

		if (is_mono() || is_weapon_sound())
		{
			level += g_sound_mono_gain_db;
		}
		else
		{
			level += g_sound_stereo_gain_db;
		}

		if (level > -64.0f)
		{
			level = level > 0.0f ? 0.0f : level;
			level = power_10(level * 0.05f);
			AIL_set_sample_volume_levels(m_sample, level, level);
		}
		else
		{
			AIL_set_sample_volume_levels(m_sample, 0.0f, 0.0f);
		}

		m_current_gain_db = m_gain_db;
	}

	if (force || !((real)fabs(m_reverb_gain_db.to_real() - m_current_reverb_gain_db.to_real()) < 0.1f))
	{
		real level = m_reverb_gain_db.to_real();

		if (level > -64.0f)
		{
			level = power_10(level * 0.05f);
			AIL_set_sample_reverb_levels(m_sample, 1.0f, level);
		}
		else
		{
			AIL_set_sample_reverb_levels(m_sample, 1.0f, 0.0f);
		}

		m_current_reverb_gain_db = m_reverb_gain_db;
	}

	if (m_channel_levels_valid)
	{
		m_channel_levels_valid = false;
	}
}

#undef memset
extern "C" void *memset(void *, int, size_t);

extern real g_weapon_left_gain;
extern real g_weapon_right_gain;

void c_dsound_source::set_speaker_mode(long speaker_mode, long lfe_mode)
{
	if (speaker_mode == _dsound_source_speaker_mode_none)
	{
		m_speaker_mode = speaker_mode;
	}
	else if (m_channel_levels_valid || m_speaker_mode == _dsound_source_speaker_mode_none)
	{
		long speaker_count = dsound_get_speaker_count();
		real levels[k_maximum_sound_source_channel_levels] = { 0 };
		long speakers[] = { 0, 1, 2, 3, 4, 5, 9, 10 };
		long mono[] = { 0, 0, 0, 0, 0, 0, 0, 0 };
		long stereo[] = { 0, 1, 0, 1, 0, 1, 0, 1 };
		bool use_mono = is_mono() || is_weapon_sound();
		long *channels = use_mono ? mono : stereo;

		if (m_sample && m_format.nChannels != 4)
		{
			real current_levels[9] = { 0 };
			AIL_sample_channel_levels(m_sample, channels, speakers, current_levels, speaker_count);
			long back_left_index = platform_sound_surround_sound_enabled() ? 4 : 0;
			long back_right_index = platform_sound_surround_sound_enabled() ? 5 : 1;

			switch (speaker_mode)
			{
			case _dsound_source_speaker_mode_front:
			case _dsound_source_speaker_mode_ambient:
			{
				real left;
				real right;
				if (m_channel_levels_valid)
				{
					left = m_channel_levels[0];
					right = m_channel_levels[1];
				}
				else
				{
					right = current_levels[1];
					left = current_levels[0];
				}
				levels[1] = right;
				levels[0] = left;
				break;
			}

			case _dsound_source_speaker_mode_all:
				if (m_channel_levels_valid)
				{
					memcpy(levels, m_channel_levels, sizeof(levels));
				}
				else
				{
					memcpy(levels, current_levels, sizeof(levels));
				}
				break;

			case _dsound_source_speaker_mode_center:
				if (platform_sound_surround_sound_enabled())
				{
					levels[2] = 1.0f;
				}
				else
				{
					levels[0] = 0.70710678f;
					levels[1] = 0.70710678f;
				}
				break;

			case _dsound_source_speaker_mode_rear:
			{
				real left_gain;
				real right_gain;
				if (m_channel_levels_valid)
				{
					right_gain = m_channel_levels[back_right_index];
					left_gain = m_channel_levels[back_left_index];
				}
				else
				{
					right_gain = current_levels[back_right_index];
					left_gain = current_levels[back_left_index];
				}
				levels[back_left_index] = left_gain;
				levels[back_right_index] = right_gain;
				break;
			}
			}

			if (speaker_count == 6 || speaker_count == 8)
			{
				if (lfe_mode == 0)
				{
					levels[3] = 0.0f;
				}
				else if (lfe_mode == 1)
				{
					memset(levels, 0, sizeof(levels));
					levels[3] = 1.0f;
				}
				else
				{
					levels[3] = 0.1f;
				}
			}

			if (m_format.nChannels == 2 && is_weapon_sound() && speaker_mode == _dsound_source_speaker_mode_all)
			{
				real left[] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
				real right[] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
				long left_channels[] = { 0, 0, 0, 0, 0, 0, 0, 0 };
				long right_channels[] = { 1, 1, 1, 1, 1, 1, 1, 1 };
				for (long i = 0; i < k_maximum_sound_source_channel_levels; i++)
				{
					left[i] *= levels[i] * g_weapon_left_gain;
					right[i] *= levels[i] * g_weapon_right_gain;
				}
				AIL_set_sample_channel_levels(m_sample, left_channels, speakers, left, speaker_count);
				AIL_set_sample_channel_levels(m_sample, right_channels, speakers, right, speaker_count);
			}
			else
			{
				AIL_set_sample_channel_levels(m_sample, channels, speakers, levels, speaker_count);
			}
		}

		m_speaker_mode = speaker_mode;
	}
}

bool c_dsound_source::initialize(WAVEFORMATEX const *format, short channel_type)
{
	bool success = false;
	HDIGDRIVER *driver;

	m_format.wFormatTag = 1;
	m_format.nChannels = format->nChannels;
	m_format.nSamplesPerSec = 44100;
	m_format.wBitsPerSample = 16;
	m_format.nBlockAlign = m_format.nChannels * 2;
	m_format.nAvgBytesPerSec = m_format.nBlockAlign * m_format.nSamplesPerSec;

	m_sample = NULL;
	m_channel_type = (char)channel_type;
	m_playing_chunk = NULL;
	m_queued_chunk = NULL;
	m_loaded_chunk[0] = NULL;
	m_loaded_chunk[1] = NULL;
	m_buffer_pending = false;
	m_ready_buffer_index = 0;
	m_complete = false;
	m_playing_chunk_locked = false;
	m_queued_chunk_locked = false;
	m_buffer_state = _sound_source_buffer_starting;
	m_state = _sound_source_idle;
	reset_properties();

	if (1 == m_format.nChannels)
	{
		driver = dsound_get_mono_driver();
	}
	else
	{
		driver = dsound_get_stereo_driver();
	}

	if (!driver)
	{
		match_vassert(THIS_FILE, 862, false, "false");
		goto done;
	}

	m_sample = AIL_allocate_sample_handle(*driver);

	if (!m_sample)
	{
		match_vassert(THIS_FILE, 870, false, "cannot AIL_allocate_sample_handle");
		goto done;
	}

	reset_sample();

	if (1 == m_format.nChannels)
	{
		initialize_3d();
		update_3d(true);
	}

	if (!AIL_find_filter("Parametric EQ Filter", &m_parametric_eq_filter))
	{
		match_vassert(THIS_FILE, 887, false, "cannot find parametric EQ filter provider");
		goto done;
	}

	if (!AIL_find_filter("BandPass Filter", &m_band_pass_filter))
	{
		match_vassert(THIS_FILE, 893, false, "cannot find BandPass filter provider");
		goto done;
	}

	if (!AIL_find_filter("Gain Block Filter", &m_gain_block_filter))
	{
		match_vassert(THIS_FILE, 899, false, "cannot find Gain Block filter provider");
		goto done;
	}

	if (!AIL_find_filter("LowPass Filter", &m_low_pass_filter))
	{
		match_vassert(THIS_FILE, 905, false, "cannot find LowPass filter provider");
		goto done;
	}

	success = true;

done:
	if (!success && m_sample)
	{
		AIL_release_sample_handle(m_sample);
		m_sample = NULL;
	}

	return success;
}

void c_dsound_source::set_speaker_levels(c_static_array<real_decibel, k_number_of_positional_speakers> const *gain_db)
{
	if (!is_mono() && !is_weapon_sound())
	{
		set_speaker_mode(_dsound_source_speaker_mode_all, 2);
		return;
	}

	long speakers[] = { 0, 1, 2, 3, 4, 5, 9, 10 };
	long channels[] = { 0, 0, 0, 0, 0, 0, 0, 0 };
	long speaker_count = dsound_get_speaker_count();
	real levels[k_maximum_sound_source_channel_levels] = { 0 };

	if (speaker_count == 2)
	{
		levels[0] = PIN(real_decibels_to_gain((*gain_db)[0]) + real_decibels_to_gain((*gain_db)[2]) * 0.70710678f, 0.0f, 1.0f);
		levels[1] = PIN(real_decibels_to_gain((*gain_db)[1]) + real_decibels_to_gain((*gain_db)[3]) * 0.70710678f, 0.0f, 1.0f);
	}
	else
	{
		levels[0] = real_decibels_to_gain((*gain_db)[0]);
		levels[1] = real_decibels_to_gain((*gain_db)[1]);
		levels[4] = real_decibels_to_gain((*gain_db)[2]);
		levels[5] = real_decibels_to_gain((*gain_db)[3]);
	}

	AIL_set_sample_channel_levels(m_sample, channels, speakers, levels, speaker_count);
}

void c_dsound_source::stop()
{
	AIL_end_sample(m_sample);

	for (long buffer_index = 0; buffer_index < NUMBEROF(m_loaded_chunk); buffer_index++)
	{
		if (m_loaded_chunk[buffer_index])
		{
			sound_cache_sound_hardware_unlock(m_loaded_chunk[buffer_index]);
			m_loaded_chunk[buffer_index] = NULL;
		}
	}

	if (m_playing_chunk_locked)
	{
		match_assert(THIS_FILE, 693, false);
		sound_cache_sound_hardware_unlock(m_playing_chunk);
		m_playing_chunk_locked = false;
	}

	if (m_queued_chunk_locked)
	{
		match_assert(THIS_FILE, 700, false);
		sound_cache_sound_hardware_unlock(m_queued_chunk);
		m_queued_chunk_locked = false;
	}

	if (m_playing_chunk)
	{
		sound_cache_sound_finished(m_playing_chunk);
		m_playing_chunk = NULL;
	}

	if (m_queued_chunk)
	{
		sound_cache_sound_finished(m_queued_chunk);
		m_queued_chunk = NULL;
	}

	m_state = _sound_source_idle;
	m_buffer_state = _sound_source_buffer_starting;
	m_buffer_pending = false;
	m_ready_buffer_index = 0;
	m_complete = false;
	reset_sample();
	reset_gain();
	real_decibel const reverb_gain_db = k_minimum_sound_gain_db;
	reset_playback();
	reset_reverb_and_speaker_mode(reverb_gain_db);
	initialize_3d();
}
