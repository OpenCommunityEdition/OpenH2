/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/sound_cache.h"
#include "sound/sound_definitions.h"
#include "sound/sound_dsound_pc_source.h"
#include "sound/sound_dsound_pc_source_wma.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_preferences.h"
#ifdef TAG_BUILD
#include <new>
#endif

/* A source of the sounds that plays through the Miles Sound System. */

/* ---------- constants */

#define THIS_FILE "..\\sound\\sound_dsound_pc_source.cpp"

/* ---------- macros */

/* Miles has the y axis upwards. In the original y and z are expressions, no plain members (in update_3d x too): the comma is a guess. */
#define MILES_X(x, y, z) (x)
#define MILES_Y(x, y, z) ((y), (z))
#define MILES_Z(x, y, z) ((z), (y))

/* ---------- globals */

static real g_gain_block_mix = 1.0f;

/* ---------- private code */

/* not a member: the game leaves out its two unused parameters, which cl does only for a function of the file */
static void debug_print(c_dsound_source const *source, char const *format, ...)
{
}

static void point_to_miles(real_vector3d *result, real_point3d const *point)
{
	result->i = MILES_X(point->x, point->y, point->z);
	result->j = MILES_Y(point->x, point->y, point->z);
	result->k = MILES_Z(point->x, point->y, point->z);
}

static void vector_to_miles(real_vector3d *result, real_vector3d const *vector)
{
	result->i = MILES_X(vector->i, vector->j, vector->k);
	result->j = MILES_Y(vector->i, vector->j, vector->k);
	result->k = MILES_Z(vector->i, vector->j, vector->k);
}

/* ---------- public code */

void c_dsound_source::reset_properties()
{
	m_gain_db = k_unity_sound_gain_db;
	m_current_gain_db = m_gain_db;
	m_pitch = -501.0f;
	m_reverb_gain_db = k_minimum_sound_gain_db;
	m_current_reverb_gain_db = m_reverb_gain_db;
	set_speaker_mode(_dsound_source_speaker_mode_none);
	m_low_pass_filter_set = false;
	m_channel_levels_valid = false;
	m_start_offset = 0;
	m_weapon_sound = false;
}

void c_dsound_source::initialize_3d()
{
	m_3d_ready = false;
	m_position = *global_origin3d;
	m_current_position = *global_origin3d;
	m_obstruction = 0.0f;
	m_current_obstruction = 0.0f;
	m_occlusion = 0.0f;
	m_current_occlusion = 0.0f;
	m_occlusion_speed = 0.0f;
	m_obstruction_speed = 0.0f;
}

void c_dsound_source::signal_complete()
{
	m_complete = true;
}

void c_dsound_source::update_3d(bool force)
{
	if (!is_mono() && !m_weapon_sound)
	{
		return;
	}

	if (force
		|| !(fabs(m_position.x - m_current_position.x) < 0.05f)
		|| !(fabs(m_position.y - m_current_position.y) < 0.05f)
		|| !(fabs(m_position.z - m_current_position.z) < 0.05f))
	{
		if (platform_sound_surround_sound_enabled() && !m_weapon_sound)
		{
			real_vector3d src_pos;
			real_vector3d src_up;

			point_to_miles(&src_pos, &m_position);
			vector_to_miles(&src_up, &dsound_get_listener()->up);
			AIL_calculate_3D_channel_levels(*dsound_get_mono_driver(), m_channel_levels, &src_pos, global_forward3d, global_up3d, 360.0f, 360.0f, 1.0f, k_real_max, k_real_max,
				(real_vector3d const *)&dsound_get_listener()->position, &dsound_get_listener()->forward, &src_up, 0.0f);
			m_channel_levels_valid = true;
		}
		else
		{
			AIL_set_sample_3D_position(m_sample, (m_position.y, m_position.x), MILES_Y(m_position.x, m_position.y, m_position.z), MILES_Z(m_position.x, m_position.y, m_position.z));
		}

		m_current_position = m_position;
	}

	if (force || !(fabs(m_obstruction - m_current_obstruction) < 0.001f) || !(fabs(m_occlusion - m_current_occlusion) < 0.001f))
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

void c_dsound_source::update_volume(bool force)
{
	if (force || !(fabs(m_gain_db.to_real() - m_current_gain_db.to_real()) < 0.1f))
	{
		real level = m_gain_db.to_real();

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

	if (force || !(fabs(m_reverb_gain_db.to_real() - m_current_reverb_gain_db.to_real()) < 0.1f))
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

void c_dsound_source::set_low_pass_filter(long frequency)
{
	s_sound_preferences const *preferences;

	read_sound_preferences(&preferences);

	if (!m_low_pass_filter_set && preferences->low_pass_enable)
	{
		real mix = 1.0f;
		real low_pass_frequency = (real)frequency;

		AIL_set_sample_processor(m_sample, _miles_sample_stage_low_pass, m_low_pass_filter);

		if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_low_pass, "Lowpass Cutoff", NULL, &low_pass_frequency, NULL))
		{
			match_vassert(THIS_FILE, 230, false, "cannot AIL_sample_stage_property");
		}
		else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_low_pass, "Mix", NULL, &mix, NULL))
		{
			match_vassert(THIS_FILE, 236, false, "cannot AIL_sample_stage_property");
		}
		else
		{
			m_low_pass_filter_set = true;
		}
	}
}

void c_dsound_source::set_speaker_mode(long speaker_mode)
{
	if (speaker_mode == _dsound_source_speaker_mode_none)
	{
		m_speaker_mode = speaker_mode;
	}
	else if (m_weapon_sound)
	{
		long level_count = dsound_get_speaker_count();

		if (level_count == 6)
		{
			real level_array[k_maximum_sound_source_channel_levels];

			level_array[0] = 1.0f;
			level_array[1] = 1.0f;
			level_array[2] = 0.0f;
			level_array[3] = 0.1f;
			level_array[4] = 1.0f;
			level_array[5] = 1.0f;
			AIL_set_sample_channel_levels(m_sample, level_array, level_count);
		}
	}
	else if (m_channel_levels_valid || (platform_sound_surround_sound_enabled() && m_speaker_mode == _dsound_source_speaker_mode_none))
	{
		long n_levels = dsound_get_speaker_count();
		long back_left_index = n_levels == 6 ? 4 : 2;
		long back_right_index = n_levels == 6 ? 5 : 3;
		real level_array[k_maximum_sound_source_channel_levels] = { 0.0f };
		real const *current_levels = NULL;

		if (m_sample)
		{
			current_levels = AIL_sample_channel_levels(m_sample, &n_levels);

			if (current_levels)
			{
				if (n_levels == 6)
				{
					level_array[3] = 0.1f;
				}

				switch (speaker_mode)
				{
				case _dsound_source_speaker_mode_front:
					if (m_channel_levels_valid)
					{
						level_array[0] = m_channel_levels[0];
						level_array[1] = m_channel_levels[1];
					}
					else
					{
						level_array[0] = current_levels[0];
						level_array[1] = current_levels[1];
					}
					break;

				case _dsound_source_speaker_mode_all:
					if (m_channel_levels_valid)
					{
						level_array[0] = m_channel_levels[0];
						level_array[1] = m_channel_levels[1];
						level_array[back_left_index] = m_channel_levels[back_left_index];
						level_array[back_right_index] = m_channel_levels[back_right_index];
					}
					else
					{
						level_array[0] = current_levels[0];
						level_array[1] = current_levels[1];
						level_array[back_left_index] = current_levels[back_left_index];
						level_array[back_right_index] = current_levels[back_right_index];
					}
					break;

				case _dsound_source_speaker_mode_center:
					if (n_levels == 6)
					{
						level_array[2] = 1.0f;
						level_array[0] = m_channel_levels[0] * 0.35f + 0.5f;
						level_array[1] = m_channel_levels[1] * 0.35f + 0.5f;
						level_array[back_left_index] = m_channel_levels[back_left_index] * 0.35f;
						level_array[back_right_index] = m_channel_levels[back_right_index] * 0.35f;
					}
					else
					{
						level_array[0] = 1.0f;
						level_array[1] = 1.0f;
						level_array[back_left_index] = m_channel_levels[back_left_index] / 2.0f;
						level_array[back_right_index] = m_channel_levels[back_right_index] / 2.0f;
					}
					break;

				case _dsound_source_speaker_mode_rear:
					if (m_channel_levels_valid)
					{
						level_array[back_left_index] = m_channel_levels[back_left_index];
						level_array[back_right_index] = m_channel_levels[back_right_index];
					}
					else
					{
						level_array[back_left_index] = current_levels[back_left_index];
						level_array[back_right_index] = current_levels[back_right_index];
					}
					break;

				case _dsound_source_speaker_mode_ambient:
					if (m_channel_levels_valid)
					{
						level_array[0] = m_channel_levels[0];
						level_array[1] = m_channel_levels[1];
						level_array[back_left_index] = m_channel_levels[0] * 0.5f;
						level_array[back_right_index] = m_channel_levels[1] * 0.5f;
					}
					else
					{
						level_array[0] = current_levels[0];
						level_array[1] = current_levels[1];
						level_array[back_left_index] = current_levels[0] * 0.5f;
						level_array[back_right_index] = current_levels[1] * 0.5f;
					}
					break;
				}

				AIL_set_sample_channel_levels(m_sample, level_array, n_levels);
			}
		}

		m_speaker_mode = speaker_mode;
	}
	else if (!platform_sound_surround_sound_enabled() && speaker_mode == _dsound_source_speaker_mode_center && is_mono())
	{
		AIL_set_sample_3D_position(m_sample, 0.0f, 0.0f, 0.0f);
	}
}

void c_dsound_source::set_parametric_eq(real center_frequency, real gain, long q_coefficient)
{
	real mix = 1.0f;

	match_assert(THIS_FILE, 396, center_frequency >= 30.0f && center_frequency <= 8000.0f);

	if (IN_RANGE(center_frequency, 30.0f, 8000.0f))
	{
		real miles_compat_q_coefficient = 1.0f / FLAG(q_coefficient);

		gain = PIN(gain, -18.0, 18.0);
		AIL_set_sample_processor(m_sample, _miles_sample_stage_parametric_eq, m_parametric_eq_filter);

		if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_parametric_eq, "ParmEQ Center", NULL, &center_frequency, NULL))
		{
			match_vassert(THIS_FILE, 412, false, "cannot AIL_sample_stage_property");
		}
		else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_parametric_eq, "ParmEQ Q", NULL, &miles_compat_q_coefficient, NULL))
		{
			match_vassert(THIS_FILE, 417, false, "cannot AIL_sample_stage_property");
		}
		else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_parametric_eq, "ParmEQ Gain", NULL, &gain, NULL))
		{
			match_vassert(THIS_FILE, 422, false, "cannot AIL_sample_stage_property");
		}
		else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_parametric_eq, "Mix", NULL, &mix, NULL))
		{
			match_vassert(THIS_FILE, 427, false, "cannot AIL_sample_stage_property");
		}
	}
}

void c_dsound_source::set_gain_block(real const *rail_gain, real const *midpoint_gain, real const *base_gain)
{
	AIL_set_sample_processor(m_sample, _miles_sample_stage_gain_block, m_gain_block_filter);

	if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_gain_block, "Rail Gain", NULL, rail_gain, NULL))
	{
		match_vassert(THIS_FILE, 442, false, "cannot AIL_sample_stage_property");
	}
	else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_gain_block, "Midpoint Gain", NULL, midpoint_gain, NULL))
	{
		match_vassert(THIS_FILE, 447, false, "cannot AIL_sample_stage_property");
	}
	else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_gain_block, "Base Gain", NULL, base_gain, NULL))
	{
		match_vassert(THIS_FILE, 452, false, "cannot AIL_sample_stage_property");
	}
	else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_gain_block, "Mix", NULL, &g_gain_block_mix, NULL))
	{
		match_vassert(THIS_FILE, 457, false, "cannot AIL_sample_stage_property");
	}
}

void c_dsound_source::set_band_pass_filter(real filter_frequency_center, real filter_frequency_width)
{
	real mix = 1.0f;

	match_assert(THIS_FILE, 471, filter_frequency_center >= 20.0f && filter_frequency_center <= 22050.0f);
	match_assert(THIS_FILE, 472, filter_frequency_width >= 20.0f && filter_frequency_width <= 22050.0f);

	filter_frequency_center = PIN(filter_frequency_center, 20.0f, 22050.0f);
	filter_frequency_width = PIN(filter_frequency_width, 20.0f, 22050.0f);
	AIL_set_sample_processor(m_sample, _miles_sample_stage_band_pass, m_band_pass_filter);

	if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_band_pass, "Mix", NULL, &mix, NULL))
	{
		match_vassert(THIS_FILE, 481, false, "cannot AIL_sample_stage_property");
	}
	else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_band_pass, "Bandpass Center", NULL, &filter_frequency_center, NULL))
	{
		match_vassert(THIS_FILE, 486, false, "cannot AIL_sample_stage_property");
	}
	else if (!AIL_sample_stage_property(m_sample, _miles_sample_stage_band_pass, "Bandpass Width", NULL, &filter_frequency_width, NULL))
	{
		match_vassert(THIS_FILE, 491, false, "cannot AIL_sample_stage_property");
	}
}

long c_dsound_source::get_state()
{
	return m_state;
}

void c_dsound_source::stop()
{
	debug_print(this, "stop(): begin\n");
	AIL_end_sample(m_sample);

	for (unsigned long buffer_index = 0; buffer_index < k_sound_source_buffer_count; buffer_index++)
	{
		if (m_loaded_chunk[buffer_index])
		{
			sound_cache_sound_hardware_unlock(m_loaded_chunk[buffer_index]);
			m_loaded_chunk[buffer_index] = NULL;
		}
	}

	if (m_playing_chunk_locked)
	{
		match_assert(THIS_FILE, 522, m_channel_type==_sound_channel_source_codec);
		sound_cache_sound_hardware_unlock(m_playing_chunk);
		m_playing_chunk_locked = false;
	}

	if (m_queued_chunk_locked)
	{
		match_assert(THIS_FILE, 529, m_channel_type==_sound_channel_source_codec);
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
	m_ready_buffer_index = NONE;
	m_complete = false;
	AIL_init_sample(m_sample, m_format.nChannels == 1 ? _miles_sample_mono_16 : _miles_sample_stereo_16, 2);

	AILSOUNDINFO info = { 0 };

	info.format = m_format.wFormatTag;
	info.rate = m_format.nSamplesPerSec;
	info.bits = m_format.wBitsPerSample;
	info.channels = m_format.nChannels;

	if (!AIL_set_sample_info(m_sample, &info))
	{
		match_vassert(THIS_FILE, 563, false, "cannot AIL_set_sample_info");
	}

	reset_properties();
	initialize_3d();
	debug_print(this, "stop(): end\n");
}

void c_dsound_source::queue_sound(s_sound_permutation_chunk const *sound)
{
	debug_print(this, "queue_sound(%8p): begin\n", sound);

	switch (m_state)
	{
	case _sound_source_idle:
		debug_print(this, "... was idle\n");
		match_assert(THIS_FILE, 582, m_queued_chunk==NULL);
		match_assert(THIS_FILE, 583, m_playing_chunk==NULL);
		m_state = _sound_source_playing;
		break;

	case _sound_source_playing:
		debug_print(this, "... already playing, so queued\n");
		match_assert(THIS_FILE, 590, m_playing_chunk!=NULL);
		match_assert(THIS_FILE, 591, m_queued_chunk==NULL);
		m_state = _sound_source_full;
		break;

	case _sound_source_full:
		match_vassert(THIS_FILE, 596, false, "cannot queue into a full sound source");
		break;

	default:
		match_vwarn(THIS_FILE, 600, false, "bad DirectSound source state.");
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

	debug_print(this, "queue_sound(%8p): end\n", sound);
}

void c_dsound_source::dequeue_sound(s_sound_permutation_chunk *finished_sound)
{
	debug_print(this, "dequeue_sound: begin\n");
	match_assert(THIS_FILE, 623, m_playing_chunk==finished_sound);
	sound_cache_sound_finished(finished_sound);
	m_playing_chunk = m_queued_chunk;
	m_queued_chunk = NULL;

	if (!m_playing_chunk)
	{
		debug_print(this, "source going idle\n");
		m_state = _sound_source_idle;
	}
	else
	{
		debug_print(this, "kicking off next queued sound\n");
		m_state = _sound_source_playing;
	}

	debug_print(this, "dequeue_sound: end\n");
}

bool c_dsound_source::verify_sounds(s_sound_permutation_chunk const *playing_chunk, s_sound_permutation_chunk const *queued_chunk)
{
	return playing_chunk == m_playing_chunk && queued_chunk == m_queued_chunk;
}

bool c_dsound_source::initialize(WAVEFORMATEX const *format, short channel_type)
{
	bool success = false;
	c_decompress_wma *decompress_wma = NULL;
	HDIGDRIVER *driver = NULL;
	long samples_per_second = 44100;
	long bytes_per_sample = 2;
	WAVEFORMATEX wfex_out = { 0 };

	wfex_out.wFormatTag = WAVE_FORMAT_PCM;
	wfex_out.nChannels = format->nChannels;
	wfex_out.nSamplesPerSec = 44100;
	wfex_out.wBitsPerSample = 16;
	wfex_out.nBlockAlign = wfex_out.nChannels * 2;
	wfex_out.nAvgBytesPerSec = wfex_out.nBlockAlign * wfex_out.nSamplesPerSec;

	byte *first_buffer = NULL;
	byte *second_buffer = NULL;

	m_decompress_wma = NULL;
	m_sample = NULL;
	m_channel_type = (char)channel_type;
	m_playing_chunk = NULL;
	m_queued_chunk = NULL;
	m_loaded_chunk[0] = NULL;
	m_loaded_chunk[1] = NULL;
	m_ready_buffer_index = NONE;
	m_complete = false;
	m_playing_chunk_locked = false;
	m_queued_chunk_locked = false;

	if (wfex_out.nChannels == 1)
	{
		driver = dsound_get_mono_driver();
	}
	else
	{
		driver = dsound_get_stereo_driver();
	}

	if (m_channel_type == _sound_channel_source_codec)
	{
		decompress_wma = new c_decompress_wma;

		if (!decompress_wma)
		{
			goto done;
		}

		if (!decompress_wma->initialize(format, &wfex_out))
		{
			goto done;
		}

		m_decompressed_buffer_size = MAX((unsigned long)AIL_minimum_sample_buffer_size(*driver, wfex_out.nSamplesPerSec, _miles_sample_stereo_16), wfex_out.nAvgBytesPerSec / 2);

		unsigned long remainder = m_decompressed_buffer_size % wfex_out.nBlockAlign;

		if (remainder)
		{
			m_decompressed_buffer_size += wfex_out.nBlockAlign - remainder;
		}

		first_buffer = new byte[m_decompressed_buffer_size];

		if (!first_buffer)
		{
			goto done;
		}

		second_buffer = new byte[m_decompressed_buffer_size];

		if (!second_buffer)
		{
			goto done;
		}
	}
	else
	{
		decompress_wma = NULL;
	}

	if (!driver)
	{
		match_vassert(THIS_FILE, 750, false, "false");
		goto done;
	}

	m_sample = AIL_allocate_sample_handle(*driver);

	if (!m_sample)
	{
		match_vassert(THIS_FILE, 758, false, "cannot AIL_allocate_sample_handle");
		goto done;
	}

	{
		AILSOUNDINFO info = { 0 };

		info.format = wfex_out.wFormatTag;
		info.rate = wfex_out.nSamplesPerSec;
		info.bits = wfex_out.wBitsPerSample;
		info.channels = wfex_out.nChannels;

		if (!AIL_set_sample_info(m_sample, &info))
		{
			match_vassert(THIS_FILE, 771, false, "cannot AIL_set_sample_info");
			goto done;
		}
	}

	reset_properties();
	initialize_3d();

	if (wfex_out.nChannels == 1)
	{
		update_3d(true);
	}

	if (!AIL_find_filter("Parametric EQ Filter", &m_parametric_eq_filter))
	{
		match_vassert(THIS_FILE, 785, false, "cannot find parametric EQ filter provider");
		goto done;
	}

	if (!AIL_find_filter("BandPass Filter", &m_band_pass_filter))
	{
		match_vassert(THIS_FILE, 791, false, "cannot find BandPass filter provider");
		goto done;
	}

	if (!AIL_find_filter("Gain Block Filter", &m_gain_block_filter))
	{
		match_vassert(THIS_FILE, 797, false, "cannot find Gain Block filter provider");
		goto done;
	}

	if (!AIL_find_filter("LowPass Filter", &m_low_pass_filter))
	{
		match_vassert(THIS_FILE, 803, false, "cannot find LowPass filter provider");
		goto done;
	}

	m_format = wfex_out;
	m_decompress_wma = decompress_wma;
	decompress_wma = NULL;
	m_decompressed_buffers[0] = first_buffer;
	first_buffer = NULL;
	m_decompressed_buffers[1] = second_buffer;
	second_buffer = NULL;
	success = true;

done:
	if (first_buffer)
	{
		delete[] first_buffer;
		first_buffer = NULL;
	}

	if (second_buffer)
	{
		delete[] second_buffer;
		second_buffer = NULL;
	}

	if (!success && m_sample)
	{
		AIL_release_sample_handle(m_sample);
		m_sample = NULL;
	}

	if (decompress_wma)
	{
		delete decompress_wma;
		decompress_wma = NULL;
	}

	return success;
}

long c_dsound_source::get_channel_type()
{
	return m_channel_type;
}

void c_dsound_source::dispose()
{
	if (m_decompress_wma)
	{
		delete m_decompress_wma;
		m_decompress_wma = NULL;
	}

	if (m_sample)
	{
		AIL_release_sample_handle(m_sample);
		m_sample = NULL;
	}

	if (m_decompressed_buffers[0])
	{
		delete[] m_decompressed_buffers[0];
		m_decompressed_buffers[0] = NULL;
	}

	if (m_decompressed_buffers[1])
	{
		delete[] m_decompressed_buffers[1];
		m_decompressed_buffers[1] = NULL;
	}
}

void c_dsound_source::pause_channel()
{
	debug_print(this, "pause_channel: begin\n");
	stop();
	debug_print(this, "pause_channel: end\n");
}

void c_dsound_source::prepare_for_unpause(long start_offset)
{
	m_start_offset = MAX(start_offset, 0);
	debug_print(this, "prepare_for_unpause(%ld)\n", start_offset);
}

void c_dsound_source::verify()
{
	switch (m_state)
	{
	case _sound_source_idle:
		match_assert(THIS_FILE, 908, m_queued_chunk==NULL);
		match_assert(THIS_FILE, 909, m_playing_chunk==NULL);
		break;

	case _sound_source_playing:
		match_assert(THIS_FILE, 913, m_queued_chunk==NULL);
		match_assert(THIS_FILE, 914, m_playing_chunk!=NULL);
		break;

	case _sound_source_full:
		match_assert(THIS_FILE, 918, m_queued_chunk!=NULL);
		match_assert(THIS_FILE, 919, m_playing_chunk!=NULL);
		break;

	default:
		match_vassert(THIS_FILE, 923, false, "bad DirectSound source state.");
		break;
	}
}

void c_dsound_source::release_loaded_chunk(long n)
{
	match_assert(THIS_FILE, 931, m_loaded_chunk[n]!=NULL);

	if (m_loaded_chunk[n])
	{
		match_assert(THIS_FILE, 935, m_loaded_chunk[n]==m_playing_chunk);
		sound_cache_sound_hardware_unlock(m_loaded_chunk[n]);
		dequeue_sound(m_loaded_chunk[n]);
		m_loaded_chunk[n] = NULL;
	}
}

bool c_dsound_source::load_decompressed_buffer(long buffer_index, bool start)
{
	match_assert(THIS_FILE, 944, m_decompress_wma!=NULL);

	unsigned long size = m_decompress_wma->get_data(m_decompressed_buffer_size, m_decompressed_buffers[buffer_index]);

	if (size > 0)
	{
		AIL_load_sample_buffer(m_sample, buffer_index, m_decompressed_buffers[buffer_index], size);

		if (start && AIL_sample_status(m_sample) != _miles_sample_status_playing)
		{
			AIL_start_sample(m_sample);
		}

		return true;
	}
	else
	{
		return false;
	}
}

void c_dsound_source::load_empty_buffer(long buffer_index)
{
	AIL_load_sample_buffer(m_sample, buffer_index, NULL, 0);
}

void c_dsound_source::load_chunk(s_sound_permutation_chunk *chunk, long n, bool start)
{
	match_assert(THIS_FILE, 980, m_loaded_chunk[n]==NULL);

	if (chunk)
	{
		match_assert(THIS_FILE, 984, sound_cache_sound_loaded(chunk));

		void *samples = sound_cache_sound_hardware_lock(chunk);

		m_loaded_chunk[n] = chunk;

		if (m_start_offset)
		{
			long offset = (long)((real)m_start_offset / 36.0f * 128.0f);

			offset &= ~3;

			long size = chunk->get_decompressed_size();

			offset = MIN(offset, size);
			samples = offset_pointer(samples, offset);
			m_start_offset = 0;
			AIL_load_sample_buffer(m_sample, n, samples, size - offset);
		}
		else
		{
			AIL_load_sample_buffer(m_sample, n, samples, chunk->get_decompressed_size());
		}
	}
	else
	{
		AIL_load_sample_buffer(m_sample, n, NULL, 0);
	}

	if (start && AIL_sample_status(m_sample) != _miles_sample_status_playing)
	{
		AIL_start_sample(m_sample);
	}
}

void c_dsound_source::update()
{
	if (m_state == _sound_source_idle)
	{
		return;
	}

	if (m_channel_type == _sound_channel_source_codec)
	{
		bool started = false;
		bool stopped = false;
		long previous_state;

		do
		{
			previous_state = m_buffer_state;

			if (m_buffer_state != _sound_source_buffer_finishing && m_ready_buffer_index < 0)
			{
				m_ready_buffer_index = AIL_sample_buffer_ready(m_sample);
			}

			switch (m_buffer_state)
			{
			case _sound_source_buffer_starting:
				m_decompress_wma->reset();
				m_decompress_wma->attach(sound_cache_sound_hardware_lock(m_playing_chunk), m_playing_chunk->get_sample_size());
				m_playing_chunk_locked = true;
				m_queued_chunk_locked = false;

				if (load_decompressed_buffer(m_ready_buffer_index, true))
				{
					started = true;
					m_ready_buffer_index = NONE;
					m_buffer_state = _sound_source_buffer_playing;
				}
				else
				{
					m_decompress_wma->detach();
					sound_cache_sound_hardware_unlock(m_playing_chunk);
					m_playing_chunk_locked = false;
					dequeue_sound(m_playing_chunk);

					if (!m_playing_chunk)
					{
						stop();
						m_ready_buffer_index = NONE;
						stopped = true;
					}
				}
				break;

			case _sound_source_buffer_playing:
			case _sound_source_buffer_queued:
				if (m_ready_buffer_index >= 0)
				{
					if (load_decompressed_buffer(m_ready_buffer_index, !started))
					{
						m_ready_buffer_index = NONE;
						m_buffer_state = _sound_source_buffer_queued;
					}
					else
					{
						m_decompress_wma->detach();
						sound_cache_sound_hardware_unlock(m_playing_chunk);
						m_playing_chunk_locked = false;

						if (!m_queued_chunk && m_complete)
						{
							load_empty_buffer(m_ready_buffer_index);
							m_ready_buffer_index = NONE;
							m_buffer_state = _sound_source_buffer_finishing;
						}
						else
						{
							m_buffer_state = _sound_source_buffer_changing_chunk;
						}
					}
				}
				break;

			case _sound_source_buffer_changing_chunk:
				if (m_ready_buffer_index >= 0)
				{
					if (m_queued_chunk)
					{
						m_decompress_wma->reset();
						m_decompress_wma->attach(sound_cache_sound_hardware_lock(m_queued_chunk), m_queued_chunk->get_sample_size());
						m_queued_chunk_locked = true;

						if (load_decompressed_buffer(m_ready_buffer_index, !started))
						{
							m_ready_buffer_index = NONE;
							m_buffer_state = _sound_source_buffer_changed_chunk;
						}
						else
						{
							m_decompress_wma->detach();
							sound_cache_sound_hardware_unlock(m_queued_chunk);
							m_queued_chunk_locked = false;
							load_empty_buffer(m_ready_buffer_index);
							m_ready_buffer_index = NONE;
							m_buffer_state = _sound_source_buffer_finishing;
						}
					}
					else if (m_complete)
					{
						load_empty_buffer(m_ready_buffer_index);
						m_ready_buffer_index = NONE;
						m_buffer_state = _sound_source_buffer_finishing;
					}
				}
				break;

			case _sound_source_buffer_changed_chunk:
				if (m_ready_buffer_index >= 0)
				{
					dequeue_sound(m_playing_chunk);
					match_assert(THIS_FILE, 1165, !m_playing_chunk_locked);
					m_playing_chunk_locked = m_queued_chunk_locked;
					m_queued_chunk_locked = false;
					match_assert(THIS_FILE, 1169, m_playing_chunk!=NULL);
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
	else
	{
		bool started = false;
		bool stopped = false;
		long previous_state;

		do
		{
			previous_state = m_buffer_state;

			if (m_buffer_state != _sound_source_buffer_finishing && m_ready_buffer_index < 0)
			{
				m_ready_buffer_index = AIL_sample_buffer_ready(m_sample);
			}

			switch (m_buffer_state)
			{
			case _sound_source_buffer_starting:
				load_chunk(m_playing_chunk, m_ready_buffer_index, true);
				started = true;
				m_ready_buffer_index = NONE;
				m_buffer_state = _sound_source_buffer_playing;
				break;

			case _sound_source_buffer_playing:
				if (m_ready_buffer_index >= 0)
				{
					if (m_queued_chunk)
					{
						load_chunk(m_queued_chunk, m_ready_buffer_index, !started);
						m_ready_buffer_index = NONE;
						m_buffer_state = _sound_source_buffer_queued;
					}
					else if (m_complete)
					{
						load_chunk(NULL, m_ready_buffer_index, !started);
						m_ready_buffer_index = NONE;
						m_buffer_state = _sound_source_buffer_finishing;
					}
				}
				break;

			case _sound_source_buffer_queued:
				if (m_ready_buffer_index >= 0)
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
