/* ---------- headers */

#ifdef _XBOX

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#include "cache/sound_cache.h"
#include "cseries/profile.h"
#include "sound/sound_dsound_xbox_packet_controller_wma.h"
#include "sound/sound_dsound_xbox_source.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\sound\\sound_dsound_xbox_packet_controller_wma.cpp"

enum
{
	k_wma_format_tag = WAVE_FORMAT_PCM,
	k_wma_channel_count = 2,
	k_wma_sample_rate = 44100,
	k_wma_sample_bits = 16,
	k_wma_block_align = k_wma_channel_count * k_wma_sample_bits / 8,
	k_wma_bandwidth = k_wma_sample_rate * k_wma_block_align,
	k_wma_yield_rate = 1,

	k_wma_large_packet_size = 0x10000,
	k_wma_small_packet_size = 0x4000
};

/* ---------- globals */

static profile_section profile_section_wma_decode = { "wma_decode", NONE, true };

/* ---------- public code */

void c_platform_source_packet_controller_wma::initialize()
{
	m_owner = NULL;
	m_packet_storage = NULL;
	m_packet_size = k_wma_large_packet_size;
}

void c_platform_source_packet_controller_wma::create_decoder()
{
	WAVEFORMATEX wma_format;
	HRESULT hr;

	match_assert(THIS_FILE, 35, m_wma_stream==NULL);

	hr = WmaCreateInMemoryDecoderEx(wma_decoder_callback, this, k_wma_yield_rate, &wma_format, &m_wma_stream);
	match_assert(THIS_FILE, 45, SUCCEEDED(hr));
	match_assert(THIS_FILE, 46, wma_format.wFormatTag==k_wma_format_tag);
	match_assert(THIS_FILE, 47, wma_format.nChannels==k_wma_channel_count);
	match_assert(THIS_FILE, 48, wma_format.nSamplesPerSec==k_wma_sample_rate);
	match_assert(THIS_FILE, 49, wma_format.nAvgBytesPerSec==k_wma_bandwidth);
	match_assert(THIS_FILE, 50, wma_format.nBlockAlign==k_wma_block_align);
	match_assert(THIS_FILE, 51, wma_format.wBitsPerSample==k_wma_sample_bits);
}

void c_platform_source_packet_controller_wma::dispose()
{
	if (m_wma_stream != NULL)
	{
		match_assert(THIS_FILE, 61, m_owner->m_playing_sound_count>0);

		m_wma_stream->Release();
		m_wma_stream = NULL;

		m_owner->m_playing_sound_count = m_owner->m_queued_sound_count;
		while (m_owner->m_queued_sound_count > 0)
		{
			m_owner->dequeue_sound(m_owner->m_sound_queue[0]);
		}
	}
}

void c_platform_source_packet_controller_wma::initialize_memory()
{
	match_assert(THIS_FILE, 78, m_packet_storage==NULL);
	m_packet_storage = _physical_memory_malloc(_memory_stage_map_configuration, "wma packet buffer", k_packet_count * k_wma_large_packet_size, 0, THIS_FILE, 79);
	match_assert(THIS_FILE, 80, m_packet_storage!=NULL);
	m_packet_statuses.set_all(0);
}

void c_platform_source_packet_controller_wma::dispose_memory()
{
	physical_memory_free(m_packet_storage);
	m_packet_storage = NULL;
}

bool c_platform_source_packet_controller_wma::codec_available()
{
	return m_packet_storage != NULL;
}

void c_platform_source_packet_controller_wma::set_packet_size(bool use_large_size)
{
	if (use_large_size)
	{
		m_packet_size = k_wma_large_packet_size;
	}
	else
	{
		m_packet_size = k_wma_small_packet_size;
	}
}

void c_platform_source_packet_controller_wma::set_owner(c_platform_source_datum *owner)
{
	m_owner = owner;
}

void c_platform_source_packet_controller_wma::notify_first_packet(c_platform_source_datum *owner)
{
	match_assert(THIS_FILE, 126, owner->m_queued_sound_count>0);
	match_assert(THIS_FILE, 127, owner->m_playing_sound_count==0);

	dispose();
	owner->m_playing_sound_count += 1;
	create_decoder();
}

void c_platform_source_packet_controller_wma::debug_hardware_references(c_platform_source_datum *owner, c_sound_cache_debugger *debugger)
{
	match_assert(THIS_FILE, 140, owner==m_owner);
}

bool c_platform_source_packet_controller_wma::acquire_packet(c_platform_source_datum *owner, _XMEDIAPACKET *out_packet)
{
	match_assert(THIS_FILE, 148, owner==m_owner);

	bool success = false;
	long next_packet_index = NONE;

	for (long packet_index = 0; packet_index < k_packet_count; packet_index++)
	{
		if (m_packet_statuses[packet_index] != XMEDIAPACKET_STATUS_PENDING)
		{
			next_packet_index = packet_index;
			break;
		}
	}

	if (next_packet_index != NONE)
	{
		match_assert(THIS_FILE, 163, m_packet_statuses.valid(next_packet_index));

		unsigned long total_decoded_size = 0;
		void *packet_buffer = offset_pointer(m_packet_storage, next_packet_index * k_wma_large_packet_size);

		while (total_decoded_size < m_packet_size)
		{
			XMEDIAPACKET wma_packet;
			unsigned long decoded_size;
			HRESULT hr;

			wma_packet.pvBuffer = offset_pointer(packet_buffer, total_decoded_size);
			wma_packet.dwMaxSize = m_packet_size - total_decoded_size;
			wma_packet.pdwCompletedSize = &decoded_size;
			wma_packet.pdwStatus = NULL;
			wma_packet.pContext = NULL;
			wma_packet.prtTimestamp = NULL;

			profile_enter(profile_section_wma_decode);
			hr = m_wma_stream->Process(NULL, &wma_packet);
			profile_exit(profile_section_wma_decode);

			if (SUCCEEDED(hr))
			{
				m_decoded_size += decoded_size;
				total_decoded_size += decoded_size;

				if (decoded_size < wma_packet.dwMaxSize)
				{
					dispose();
					m_decoded_size = 0;
				}

				if (owner->m_playing_sound_count < owner->m_queued_sound_count && owner->m_playing_sound_count == 0)
				{
					owner->m_playing_sound_count += 1;
					create_decoder();
				}
				else
				{
					break;
				}
			}
			else
			{
				break;
			}
		}

		success = total_decoded_size > 0;
		if (success)
		{
			out_packet->pvBuffer = packet_buffer;
			out_packet->dwMaxSize = total_decoded_size;
			out_packet->pdwCompletedSize = NULL;
			out_packet->pdwStatus = &m_packet_statuses[next_packet_index];
			out_packet->pContext = NULL;
			out_packet->prtTimestamp = NULL;
		}
	}

	return success;
}

void c_platform_source_packet_controller_wma::success_packet(c_platform_source_datum *owner, _XMEDIAPACKET *packet)
{
	match_assert(THIS_FILE, 235, owner==m_owner);

	owner->m_start_offset = 0;
}

void c_platform_source_packet_controller_wma::failed_packet(c_platform_source_datum *owner, _XMEDIAPACKET *packet)
{
	match_assert(THIS_FILE, 245, owner==m_owner);
}

void c_platform_source_packet_controller_wma::finished_packet(c_platform_source_datum *owner, void *packet_context, unsigned long status)
{
	match_assert(THIS_FILE, 254, owner==m_owner);
}

void c_platform_source_packet_controller_wma::flush()
{
	dispose();
}

bool c_platform_source_packet_controller_wma::more_sound_data_available(c_platform_source_datum *owner, bool more_packets_queued)
{
	match_assert(THIS_FILE, 269, owner==m_owner);

	return m_wma_stream != NULL && !more_packets_queued;
}

unsigned long c_platform_source_packet_controller_wma::on_wma_decoder_request(unsigned long offset, unsigned long byte_count, void **out_data)
{
	match_assert(THIS_FILE, 279, m_owner!=NULL);
	match_assert(THIS_FILE, 280, m_owner->m_playing_sound_count>0);
	match_assert(THIS_FILE, 281, m_owner->m_playing_sound_count<=m_owner->m_queued_sound_count);

	long queue_index = m_owner->m_playing_sound_count - 1;
	s_sound_permutation_chunk *permutation = m_owner->m_sound_queue[queue_index];
	match_assert(THIS_FILE, 285, sound_cache_sound_loaded(permutation));

	void *sound_base_address = sound_cache_sound_hardware_lock(permutation);
	*out_data = offset <= permutation->get_sample_size() ? offset_pointer(sound_base_address, offset) : NULL;
	sound_cache_sound_hardware_unlock(permutation);

	return MAX(MIN(permutation->get_sample_size() - offset, byte_count), 0);
}

unsigned long __stdcall c_platform_source_packet_controller_wma::wma_decoder_callback(void *pContext, unsigned long offset, unsigned long byte_count, void **out_data)
{
	match_assert(THIS_FILE, 299, pContext);

	return ((c_platform_source_packet_controller_wma *)pContext)->on_wma_decoder_request(offset, byte_count, out_data);
}

#endif // _XBOX
