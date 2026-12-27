/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/sound_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_platform.h"
#include "memory/static_arrays.h"
#include "sound/platform_sound.h"
#include "sound/platform_sound_effect_postprocess_xbox.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_preferences.h"

#include <mmsystem.h>
#include <mmreg.h>
#include <msacm.h>

/* Sound for the tools: every source is a wave device of Windows, without position or effects. */

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\sound\\sound_dsound_pc.cpp"

#define WAVE_FORMAT_XBOX_ADPCM 0x0069

enum
{
	k_maximum_platform_sources = 128,
	k_source_queue_count = 2
};

/* ---------- types */

struct s_xbox_adpcm_wave_format
{
	WAVEFORMATEX wfx;
	byte extra[32];
};

class c_simple_sound_source
{
public:
	bool initialize(long sample_rate);
	void dispose();
	void reset();
	void update();
	bool queue_sound(s_sound_permutation_chunk const *sound);
	void initialize_properties(s_platform_sound_source_properties const *source_properties);
	void update_properties(s_platform_sound_source_properties const *source_properties, bool gain_only);
	void debug_sound_cache(c_sound_cache_debugger *debugger) const;

	struct s_queued_sound
	{
		s_sound_permutation_chunk *sound;
		long header_index;
	};

	long allocate_header();
	void release_header(long header_index);

	HWAVEOUT m_wave_out;
	WAVEHDR m_headers[k_source_queue_count];
	unsigned long m_free_header_flags;
	s_queued_sound m_sound_queue[k_source_queue_count];
	long m_state;
	long m_sound_queue_count;
	bool m_muted;
	long m_sample_rate;
	long m_source_type;
};

struct s_simple_sound_globals
{
	short platform_source_count;
	c_simple_sound_source sources[k_maximum_platform_sources];
	short source_first_indices[k_number_of_sound_channel_source_types];
	short source_last_indices[k_number_of_sound_channel_source_types];
};

/* ---------- prototypes */

static BOOL CALLBACK xbox_adpcm_format_enum_callback(HACMDRIVERID driver, LPACMFORMATDETAILS format_details, DWORD_PTR instance, DWORD support);
static c_simple_sound_source *simple_sound_source_get(short source_index);

/* ---------- globals */

bool enable_pc_sound;
static s_simple_sound_globals g_simple_sound_globals;

/* ---------- private code */

long c_simple_sound_source::allocate_header()
{
	long free_header_index = NONE;

	for (long header_index = 0; header_index < k_source_queue_count; header_index++)
	{
		if (TEST_BIT(m_free_header_flags, header_index))
		{
			m_free_header_flags &= ~FLAG(header_index);
			free_header_index = header_index;
			break;
		}
	}

	return free_header_index;
}

void c_simple_sound_source::release_header(long header_index)
{
	match_assert(THIS_FILE, 65, IN_RANGE(header_index, 0, k_source_queue_count-1));

	m_free_header_flags |= FLAG(header_index);
}

bool c_simple_sound_source::queue_sound(s_sound_permutation_chunk const *sound)
{
	bool success = false;

	match_assert(THIS_FILE, 74, IN_RANGE(m_sound_queue_count, 0, k_source_queue_count));

	switch (m_state)
	{
	case _sound_source_idle:
	case _sound_source_stopping:
		match_assert(THIS_FILE, 80, m_sound_queue_count==0);
		break;

	case _sound_source_playing:
		match_assert(THIS_FILE, 85, m_sound_queue_count==1);
		break;

	case _sound_source_full:
		match_vassert(THIS_FILE, 89, false, "cannot queue into a full sound source");
		break;

	default:
		match_vwarn(THIS_FILE, 93, false, "bad DirectSound source state.");
		break;
	}

	if (m_sound_queue_count < k_source_queue_count)
	{
		long new_header_index = allocate_header();

		match_assert(THIS_FILE, 100, IN_RANGE(new_header_index, 0, k_source_queue_count-1));

		WAVEHDR *header = &m_headers[new_header_index];

		csmemset(header, 0, sizeof(WAVEHDR));
		header->lpData = (LPSTR)sound_cache_sound_hardware_lock((s_sound_permutation_chunk *)sound);
		header->dwBufferLength = sound->get_sample_size();
		header->dwFlags = 0;
		header->dwLoops = 0;

		if (!m_muted)
		{
			if (waveOutPrepareHeader(m_wave_out, header, sizeof(WAVEHDR)) == MMSYSERR_NOERROR)
			{
				success = waveOutWrite(m_wave_out, header, sizeof(WAVEHDR)) == MMSYSERR_NOERROR;
			}
		}
		else
		{
			header->dwFlags = WHDR_DONE;
			success = true;
		}

		if (success)
		{
			long queue_index = m_sound_queue_count++;

			m_sound_queue[queue_index].header_index = new_header_index;
			m_sound_queue[queue_index].sound = (s_sound_permutation_chunk *)sound;
		}
		else
		{
			waveOutUnprepareHeader(m_wave_out, header, sizeof(WAVEHDR));
			release_header(new_header_index);
			sound_cache_sound_hardware_unlock((s_sound_permutation_chunk *)sound);
		}
	}

	switch (m_sound_queue_count)
	{
	case 1:
		m_state = _sound_source_playing;
		break;

	case 2:
		m_state = _sound_source_full;
		break;
	}

	return success;
}

static BOOL CALLBACK xbox_adpcm_format_enum_callback(HACMDRIVERID driver, LPACMFORMATDETAILS format_details, DWORD_PTR instance, DWORD support)
{
	return FALSE;
}

bool c_simple_sound_source::initialize(long sample_rate)
{
	WAVEFORMATEX pcm_format;
	s_xbox_adpcm_wave_format format;
	ACMFORMATDETAILS format_details;

	m_sound_queue_count = 0;
	m_state = _sound_source_idle;
	m_free_header_flags = MASK(k_source_queue_count + 1);

	pcm_format.wFormatTag = WAVE_FORMAT_PCM;
	pcm_format.nChannels = m_source_type == 1 ? 2 : 1;
	pcm_format.wBitsPerSample = 16;
	pcm_format.nBlockAlign = pcm_format.nChannels * 2;
	pcm_format.nSamplesPerSec = sound_samples_per_second((short)sample_rate);
	pcm_format.nAvgBytesPerSec = pcm_format.nBlockAlign * pcm_format.nSamplesPerSec;
	pcm_format.cbSize = 0;

	format.wfx = pcm_format;
	csmemset(&format_details, 0, sizeof(format_details));
	format_details.cbStruct = sizeof(format_details);
	format_details.dwFormatIndex = 1;
	format_details.dwFormatTag = WAVE_FORMAT_XBOX_ADPCM;
	format_details.pwfx = &format.wfx;
	format_details.cbwfx = sizeof(format);
	format.wfx.wFormatTag = WAVE_FORMAT_XBOX_ADPCM;
	format.wfx.cbSize = sizeof(format.extra);

	if (acmFormatEnum(NULL, &format_details, xbox_adpcm_format_enum_callback, 0, ACM_FORMATENUMF_WFORMATTAG | ACM_FORMATENUMF_NCHANNELS | ACM_FORMATENUMF_NSAMPLESPERSEC))
	{
		error(_error_silent, "acmFormatEnum failed!");
	}

	if (waveOutOpen(&m_wave_out, WAVE_MAPPER, &format.wfx, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
	{
		error(_error_silent, "Failed to open waveform output device.");
	}

	m_muted = false;
	m_sample_rate = sample_rate;

	return true;
}

void c_simple_sound_source::dispose()
{
	reset();
	waveOutClose(m_wave_out);
	m_wave_out = NULL;
}

void c_simple_sound_source::reset()
{
	waveOutReset(m_wave_out);
	update();
}

void c_simple_sound_source::update()
{
	switch (m_state)
	{
	case _sound_source_idle:
	case _sound_source_stopping:
		match_assert(THIS_FILE, 231, m_sound_queue_count==0);
		break;

	case _sound_source_playing:
		match_assert(THIS_FILE, 235, m_sound_queue_count==1);
		break;

	case _sound_source_full:
		match_assert(THIS_FILE, 239, m_sound_queue_count==2);
		break;

	default:
		match_vassert(THIS_FILE, 243, false, "unreachable");
		break;
	}

	switch (m_state)
	{
	case _sound_source_idle:
		break;

	case _sound_source_stopping:
		m_state = _sound_source_idle;
		break;

	case _sound_source_playing:
	case _sound_source_full:
		while (TEST_MASK(m_headers[m_sound_queue[0].header_index].dwFlags, WHDR_DONE) && m_state >= _sound_source_playing)
		{
			waveOutUnprepareHeader(m_wave_out, &m_headers[m_sound_queue[0].header_index], sizeof(WAVEHDR));
			release_header(m_sound_queue[0].header_index);
			sound_cache_sound_hardware_unlock(m_sound_queue[0].sound);
			m_sound_queue_count--;
			memmove_guarded(&m_sound_queue[0], &m_sound_queue[1], m_sound_queue_count * sizeof(s_queued_sound), m_sound_queue, sizeof(m_sound_queue));
			csmemset(&m_sound_queue[m_sound_queue_count], 0, (k_source_queue_count - m_sound_queue_count) * sizeof(s_queued_sound));
			m_state--;
		}
		break;

	default:
		match_vassert(THIS_FILE, 273, false, "unreachable");
		break;
	}
}

void c_simple_sound_source::initialize_properties(s_platform_sound_source_properties const *source_properties)
{
	if (source_properties->sample_rate != m_sample_rate)
	{
		dispose();
		initialize(source_properties->sample_rate);
	}

	update_properties(source_properties, false);
}

void c_simple_sound_source::update_properties(s_platform_sound_source_properties const *source_properties, bool gain_only)
{
	bool was_muted = m_muted;

	m_muted = sound_class_get_gain_db(source_properties->sound_class_index) <= k_minimum_sound_gain_db;

	if (!was_muted && m_muted)
	{
		reset();
	}
}

void c_simple_sound_source::debug_sound_cache(c_sound_cache_debugger *debugger) const
{
	for (long queue_index = 0; queue_index < m_sound_queue_count; queue_index++)
	{
		debugger->lock_sound(m_sound_queue[queue_index].sound);
	}
}

static c_simple_sound_source *simple_sound_source_get(short source_index)
{
	match_assert(THIS_FILE, 366, IN_RANGE(source_index, 0, g_simple_sound_globals.platform_source_count-1));

	return &g_simple_sound_globals.sources[source_index];
}

/* ---------- public code */

bool platform_sound_initialize(s_sound_preferences const *preferences)
{
	bool success = false;
	HMODULE codec_module = LoadLibraryA("bin\\xbadpcm.acm");

	if (codec_module)
	{
		FARPROC driver_proc = GetProcAddress(codec_module, "DriverProc");

		if (driver_proc)
		{
			HACMDRIVERID driver = NULL;

			success = acmDriverAddA(&driver, codec_module, (LPARAM)driver_proc, 0, ACM_DRIVERADDF_FUNCTION) == 0;
		}

		if (success)
		{
			for (long source_type = 0; source_type < k_number_of_sound_channel_source_types; source_type++)
			{
				long first_source_index = g_simple_sound_globals.platform_source_count;

				g_simple_sound_globals.source_first_indices[source_type] = g_simple_sound_globals.platform_source_count;
				g_simple_sound_globals.platform_source_count += preferences->physical_source_counts[source_type];

				for (long source_index = 0; success && source_index < preferences->physical_source_counts[source_type]; source_index++)
				{
					simple_sound_source_get((short)(first_source_index + source_index))->m_source_type = source_type;
					success = success && simple_sound_source_get((short)(first_source_index + source_index))->initialize(_sound_sample_rate_44k);
				}

				g_simple_sound_globals.source_last_indices[source_type] = g_simple_sound_globals.platform_source_count - 1;
			}
		}
	}

	return success;
}

void platform_sound_dispose(void)
{
	for (long source_index = 0; source_index < g_simple_sound_globals.platform_source_count; source_index++)
	{
		simple_sound_source_get((short)source_index)->dispose();
	}

	g_simple_sound_globals.platform_source_count = 0;
}

void platform_sound_codec_initialize(e_map_memory_configuration configuration)
{
}

void platform_sound_codec_dispose(void)
{
}

bool platform_sound_codec_available(void)
{
	return false;
}

void platform_sound_codec_set_memory_size(bool use_large_size)
{
}

void platform_sound_debug_sound_cache(c_sound_cache_debugger *debugger)
{
	for (long source_index = 0; source_index < g_simple_sound_globals.platform_source_count; source_index++)
	{
		simple_sound_source_get((short)source_index)->debug_sound_cache(debugger);
	}
}

void platform_sound_listener_set_properties(platform_sound_listener_properties const *properties)
{
}

void platform_sound_begin_scene(void)
{
	for (long source_index = 0; source_index < g_simple_sound_globals.platform_source_count; source_index++)
	{
		simple_sound_source_get((short)source_index)->update();
	}
}

void platform_sound_end_scene(void)
{
}

void platform_sound_flush(void)
{
}

void platform_sound_synch_playback(long hardware_synch_id)
{
}

void platform_sound_get_status(s_platform_sound_status *out_platform_status)
{
	match_assert(THIS_FILE, 491, out_platform_status);
	csmemset(out_platform_status, 0, sizeof(s_platform_sound_status));

	if (enable_pc_sound)
	{
		for (long source_index = 0; source_index < g_simple_sound_globals.platform_source_count; source_index++)
		{
			c_simple_sound_source const *source = simple_sound_source_get((short)source_index);

			match_assert(THIS_FILE, 500, IN_RANGE(source->m_state, 0, k_number_of_sound_source_states-1));

			out_platform_status->sources_by_state[source->m_state].set(source_index, true);
		}

		csmemset(&out_platform_status->available_voices, 0xFF, sizeof(out_platform_status->available_voices));
	}

	for (long source_type = 0; source_type < k_number_of_sound_channel_source_types; source_type++)
	{
		out_platform_status->source_first_indices[source_type] = g_simple_sound_globals.source_first_indices[source_type];
		out_platform_status->source_last_indices[source_type] = g_simple_sound_globals.source_last_indices[source_type];
	}
}

bool platform_sound_source_is_playing(long source_index)
{
	return false;
}

real platform_sound_source_get_bend(long source_index, e_sound_sample_rate reference_sample_rate)
{
	return 1.0f;
}

short platform_sound_source_get_state(long source_index)
{
	return (short)simple_sound_source_get((short)source_index)->m_state;
}

void platform_sound_source_queue_sound(long source_index, s_sound_permutation_chunk const *sound)
{
	c_simple_sound_source *source = simple_sound_source_get((short)source_index);

	source->queue_sound(sound);
}

void platform_sound_source_stop(long source_index)
{
	simple_sound_source_get((short)source_index)->reset();
}

void platform_sound_source_pause(long source_index)
{
	simple_sound_source_get((short)source_index)->reset();
}

void platform_sound_source_initialize_properties(long source_index, s_platform_sound_source_properties const *source_properties, s_platform_sound_playback_submit_parameters const *playback)
{
	simple_sound_source_get((short)source_index)->initialize_properties(source_properties);
}

void platform_sound_source_update_properties(long source_index, s_platform_sound_source_properties const *source_properties, s_platform_sound_playback_submit_parameters const *playback, bool gain_only)
{
	c_simple_sound_source *source = simple_sound_source_get((short)source_index);

	source->update_properties(source_properties, true);
}

bool platform_sound_source_verify_sounds(long source_index, s_sound_permutation_chunk const *sound, s_sound_permutation_chunk const *queued_sound)
{
	return true;
}

bool platform_sound_voice_is_idle_async(long voice_index)
{
	return true;
}

void platform_sound_voice_update_properties(long voice_index, s_platform_sound_voice_update_definition const *update_properties)
{
}

/* blam.exe has this function here. Nothing calls it and no map names it: name and parameters are unknown. In May 2003 platform_sound_voice_set_properties
	stood in front of platform_sound_voice_initialize_properties, which the game no longer has. */
void platform_sound_unknown0(void)
{
}

void platform_sound_voice_initialize_properties(long voice_index)
{
}

void platform_sound_source_signal_complete(long source_index)
{
}

void platform_sound_source_prepare_for_unpause(long source_index, long start_offset)
{
}

void platform_sound_set_global_doppler_factor(real doppler_factor)
{
}

void platform_sound_set_global_mixbin_headroom(long mixbin, long headroom_bits)
{
}

void platform_sound_postprocess_sound_impulse_definition(long definition_index, s_sound_impulse_definition *impulse_definition)
{
}

void platform_sound_build_playback_submit_parameters(long definition_index, long playback_designator, s_platform_sound_effect_input_parameters const *input_parameters, s_platform_sound_playback_submit_parameters *submit_parameters)
{
}

void platform_sound_build_global_playback_submit_parameters(long playback_designator, s_platform_sound_effect_input_parameters const *input_parameters, s_platform_sound_global_effect_submit_parameters *submit_parameters)
{
}

void platform_sound_build_low_frequency_output(long definition_index, long playback_designator, s_platform_sound_low_frequency_output_definition *low_frequency_output)
{
}

void platform_sound_set_low_frequency_effect_input(s_platform_sound_low_frequency_output_definition const *low_frequency_output)
{
}

void platform_sound_set_global_environment_parameters(s_sound_global_environment_parameters const *global_environment)
{
}

void platform_sound_debug_render(void)
{
}

void platform_sound_set_global_playback_parameters(s_platform_sound_global_effect_submit_parameters const *playback)
{
}

void platform_sound_set_global_mixes(s_sound_surround_mix_definition const *first_person_mix, s_sound_surround_mix_definition const *stereo_mix, s_sound_global_mix_configuration const *global_mix)
{
}

void platform_sound_pause(void)
{
}

void platform_sound_unpause(void)
{
}

void platform_sound_reset(void)
{
}

void platform_sound_set_sound_environment_source_parameter(long parameter_index, real parameter_value)
{
}

bool platform_sound_surround_sound_enabled(void)
{
	return false;
}

void platform_sound_set_debug_sound_environment_parameter(long parameter_index, real new_value)
{
}
