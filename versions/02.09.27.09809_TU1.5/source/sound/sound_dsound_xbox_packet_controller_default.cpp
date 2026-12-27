/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/sound_cache.h"
#include "sound/sound_dsound_xbox_packet_controller_default.h"
#include "sound/sound_dsound_xbox_source.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\sound\\sound_dsound_xbox_packet_controller_default.cpp"

enum
{
	/* an ADPCM block of a stereo sound */
	k_minimum_packet_size = 72
};

/* ---------- public code */

void c_platform_source_packet_controller_default::set_owner(c_platform_source_datum *owner)
{
	match_assert(THIS_FILE, 18, owner);
}

void c_platform_source_packet_controller_default::notify_first_packet(c_platform_source_datum *owner)
{
	match_assert(THIS_FILE, 25, owner);
}

void c_platform_source_packet_controller_default::debug_hardware_references(c_platform_source_datum *owner, c_sound_cache_debugger *debugger)
{
	match_assert(THIS_FILE, 33, owner);
	match_assert(THIS_FILE, 34, debugger);

	for (long queue_index = 0; queue_index < owner->m_queued_sound_count; queue_index++)
	{
		if (queue_index < owner->m_playing_sound_count)
		{
			debugger->lock_sound(owner->m_sound_queue[queue_index]);
		}
	}
}

bool c_platform_source_packet_controller_default::acquire_packet(c_platform_source_datum *owner, _XMEDIAPACKET *out_packet)
{
	match_assert(THIS_FILE, 51, owner);
	match_assert(THIS_FILE, 52, out_packet);

	long queue_index = owner->m_playing_sound_count;
	s_sound_permutation_chunk *permutation = owner->m_sound_queue[queue_index];
	match_assert(THIS_FILE, 56, sound_cache_sound_loaded(permutation));

	void *sound_base_address = sound_cache_sound_hardware_lock(permutation);
	long start_offset = MIN(owner->m_start_offset, MAX(permutation->get_sample_size() - k_minimum_packet_size, 0));

	out_packet->pdwCompletedSize = NULL;
	out_packet->pdwStatus = NULL;
	out_packet->pvBuffer = offset_pointer(sound_base_address, start_offset);
	out_packet->pContext = permutation;
	out_packet->prtTimestamp = NULL;
	out_packet->dwMaxSize = permutation->get_sample_size() - start_offset;

	return true;
}

void c_platform_source_packet_controller_default::success_packet(c_platform_source_datum *owner, _XMEDIAPACKET *packet)
{
	match_assert(THIS_FILE, 75, owner);
	match_assert(THIS_FILE, 76, packet);

	owner->m_playing_sound_count += 1;
	owner->m_start_offset = 0;
}

void c_platform_source_packet_controller_default::failed_packet(c_platform_source_datum *owner, _XMEDIAPACKET *packet)
{
	match_assert(THIS_FILE, 88, owner);
	match_assert(THIS_FILE, 89, packet);

	long queue_index = owner->m_playing_sound_count;
	s_sound_permutation_chunk *permutation = owner->m_sound_queue[queue_index];
	sound_cache_sound_hardware_unlock(permutation);
}

void c_platform_source_packet_controller_default::finished_packet(c_platform_source_datum *owner, void *packet_context, unsigned long status)
{
	match_assert(THIS_FILE, 102, owner);
	match_assert(THIS_FILE, 103, packet_context);

	s_sound_permutation_chunk *permutation = (s_sound_permutation_chunk *)packet_context;
	owner->dequeue_sound(permutation);
	sound_cache_sound_hardware_unlock(permutation);
}

void c_platform_source_packet_controller_default::flush()
{
}

bool c_platform_source_packet_controller_default::more_sound_data_available(c_platform_source_datum *owner, bool more_packets_queued)
{
	match_assert(THIS_FILE, 124, owner->m_playing_sound_count<=owner->m_queued_sound_count);

	return owner->m_queued_sound_count > owner->m_playing_sound_count;
}
