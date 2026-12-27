/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/sound_cache.h"
#include "sound/platform_sound.h"
#include "sound/sound_definitions.h"
#include "sound/sound_dsound_xbox_packets.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\sound\\sound_dsound_xbox_packets.cpp"

enum
{
	k_packet_offset_bits = 24,
	k_packet_salt_count = 256,
	k_packet_channel_sample_size = 36 * SOUND_COMPRESSION_BLOCK_SIZE
};

/* ---------- inline code */

inline unsigned long salt_from_packet_id(unsigned long packet_id)
{
	return packet_id >> k_packet_offset_bits;
}

inline unsigned long offset_from_packet_id(unsigned long packet_id)
{
	return packet_id & MASK(k_packet_offset_bits);
}

inline unsigned long packet_id_from_salt_and_offset(byte salt, unsigned long offset)
{
	return (salt << k_packet_offset_bits) | offset;
}

inline byte increment_packet_salt(byte salt, unsigned long increment)
{
	return (byte)((salt + increment) % k_packet_salt_count);
}

/* ---------- public code */

long c_sound_packet_manager::sound_index_from_salt(byte salt) const
{
	return (salt + k_packet_salt_count - m_first_sound_salt) % k_packet_salt_count;
}

unsigned long c_sound_packet_manager::packet_sample_count() const
{
	return m_channel_count * k_packet_channel_sample_size;
}

void c_sound_packet_manager::queue_sound_permutation(sound_permutation const *sound, short source_state)
{
	match_assert(THIS_FILE, 59, sound);
	match_assert(THIS_FILE, 60, IN_RANGE(m_sound_count, 0, k_sound_packet_manager_permutation_count));
	match_assert(THIS_FILE, 61, !TEST_FLAG_RANGE(m_freed_sound_set, 0, k_sound_packet_manager_permutation_count-1));

	long next_write_index = m_sound_count;

	switch (source_state)
	{
		case _sound_source_full:
		{
			match_assert(THIS_FILE, 69, m_sound_count>=1);
			next_write_index--;
			m_sound_count -= 1;

			match_assert(THIS_FILE, 73, m_sound_refcounts[next_write_index]==0);
			sound_cache_sound_finished((sound_permutation *)m_sounds[next_write_index]);
			m_sounds[next_write_index] = NULL;
			break;
		}
		case _sound_source_playing:
		{
			match_assert(THIS_FILE, 81, m_sound_count<=k_sound_packet_manager_permutation_count-1);
			break;
		}
		case _sound_source_idle:
		{
			match_assert(THIS_FILE, 87, m_sound_count==0 || m_sound_refcounts[m_sound_count-1]>0);
			break;
		}
		case _sound_source_stopping:
		{
			match_assert(THIS_FILE, 92, false);
		}
		default:
		{
			match_vwarn(THIS_FILE, 95, false, "invalid sound source state");
			break;
		}
	}

	if (IN_RANGE(m_sound_count, 0, k_sound_packet_manager_permutation_count - 1))
	{
		sound_cache_sound_add_reference((sound_permutation *)sound);
		m_sounds[next_write_index] = sound;
		m_sound_refcounts[next_write_index] = 0;
		m_sound_count += 1;
	}

	match_assert(THIS_FILE, 103, IN_RANGE(m_sound_count, 0, k_sound_packet_manager_permutation_count));
}

void c_sound_packet_manager::initialize(char channel_count)
{
	csmemset(this, 0, sizeof(*this));
	m_channel_count = channel_count;
}

bool c_sound_packet_manager::verify_sound_permutations(sound_permutation const *sound, sound_permutation const *queued_sound)
{
	bool result = false;

	switch (m_sound_count)
	{
		case 0:
		{
			match_warn(THIS_FILE, 134, sound==NULL);
			match_warn(THIS_FILE, 135, queued_sound==NULL);
			result = !sound && !queued_sound;
			break;
		}
		case 1:
		{
			match_warn(THIS_FILE, 140, queued_sound==NULL);
			match_warn(THIS_FILE, 141, (sound==NULL) || (sound==m_sounds[0]));
			result = !queued_sound && (!sound || sound == m_sounds[0]);
			break;
		}
		case 2:
		{
			if (queued_sound)
			{
				match_warn(THIS_FILE, 148, sound!=NULL);
				match_warn(THIS_FILE, 149, sound==m_sounds[0]);
				match_warn(THIS_FILE, 150, queued_sound!=NULL);
				match_warn(THIS_FILE, 151, queued_sound==m_sounds[1]);
				result = sound && sound == m_sounds[0] && queued_sound && queued_sound == m_sounds[1];
			}
			else
			{
				match_warn(THIS_FILE, 159, sound!=NULL);
				match_warn(THIS_FILE, 160, sound==m_sounds[1]);
				result = sound && sound == m_sounds[1];
			}

			break;
		}
		default:
		{
			if (sound)
			{
				if (queued_sound)
				{
					match_warn(THIS_FILE, 170, sound==m_sounds[m_sound_count-2]);
					match_warn(THIS_FILE, 171, queued_sound==m_sounds[m_sound_count-1]);
					result = sound == m_sounds[m_sound_count - 2] && queued_sound == m_sounds[m_sound_count - 1];
				}
				else
				{
					match_warn(THIS_FILE, 176, sound==m_sounds[m_sound_count-1]);
					result = sound == m_sounds[m_sound_count - 1];
				}
			}

			break;
		}
	}

	return result;
}

bool c_sound_packet_manager::verify_sound_playing(sound_permutation const *sound)
{
	bool result = false;

	for (long sound_index = 0; sound_index < m_sound_count; sound_index++)
	{
		if (sound == m_sounds[sound_index] && m_sound_refcounts[sound_index] > 0)
		{
			result = true;
		}
	}

	return result;
}

void c_sound_packet_manager::reset()
{
	for (long sound_index = 0; sound_index < k_sound_packet_manager_permutation_count; sound_index++)
	{
		if (m_sounds[sound_index])
		{
			match_assert(THIS_FILE, 211, m_sound_refcounts[sound_index]==0);
			sound_cache_sound_finished((sound_permutation *)m_sounds[sound_index]);
		}
	}

	initialize(m_channel_count);
}

bool c_sound_packet_manager::packet_id_is_last(unsigned long packet_id)
{
	bool result = false;
	byte packet_salt = (byte)salt_from_packet_id(packet_id);
	unsigned long offset = offset_from_packet_id(packet_id);
	long sound_index = sound_index_from_salt(packet_salt);

	match_vassert(THIS_FILE, 230, IN_RANGE(sound_index, 0, k_sound_packet_manager_permutation_count - 1), "packet sound index out of range");

	if (sound_index == m_sound_count - 1 && offset + packet_sample_count() >= (unsigned long)m_sounds[sound_index]->samples.size)
	{
		result = true;
	}

	return result;
}

unsigned long c_sound_packet_manager::request_first_packet_id()
{
	return packet_id_from_salt_and_offset(m_first_sound_salt, 0);
}

unsigned long c_sound_packet_manager::request_previous_packet_id(unsigned long packet_id)
{
	unsigned long result = NONE;
	byte packet_salt = (byte)salt_from_packet_id(packet_id);
	unsigned long offset = offset_from_packet_id(packet_id);
	long sound_index = sound_index_from_salt(packet_salt);

	match_vassert(THIS_FILE, 255, IN_RANGE(sound_index, 0, m_sound_count - 1), "acquiring invalid sound packet");

	if (offset > 0)
	{
		result = packet_id_from_salt_and_offset(packet_salt, offset + packet_sample_count());
	}
	else
	{
		result = packet_id_from_salt_and_offset(packet_salt, 0);
	}

	return result;
}

unsigned long c_sound_packet_manager::request_next_packet_id(unsigned long packet_id)
{
	unsigned long next_packet_id = NONE;
	byte packet_salt = (byte)salt_from_packet_id(packet_id);
	unsigned long offset = offset_from_packet_id(packet_id) + packet_sample_count();
	long sound_index = sound_index_from_salt(packet_salt);

	match_vassert(THIS_FILE, 278, IN_RANGE(sound_index, 0, m_sound_count - 1), "acquiring invalid sound packet");

	while (IN_RANGE(sound_index, 0, m_sound_count - 1))
	{
		sound_permutation const *sound = m_sounds[sound_index];

		if (offset < (unsigned long)sound->samples.size)
		{
			next_packet_id = packet_id_from_salt_and_offset(packet_salt, offset);
			break;
		}

		sound_index++;
		packet_salt = increment_packet_salt(packet_salt, 1);
		offset = 0;
	}

	return next_packet_id;
}

bool c_sound_packet_manager::packet_is_available(unsigned long packet_id)
{
	return true;
}

void c_sound_packet_manager::lock_sound(long sound_index, sound_permutation const *sound)
{
	match_assert(THIS_FILE, 310, m_sounds[sound_index]==sound);

	sound_cache_sound_hardware_lock((sound_permutation *)sound);
	m_sound_refcounts[sound_index] += 1;

	match_assert(THIS_FILE, 315, m_sound_refcounts[sound_index]>0);
}

void c_sound_packet_manager::unlock_sound(long sound_index, sound_permutation const *sound)
{
	match_assert(THIS_FILE, 324, m_sounds[sound_index]==sound);

	sound_cache_sound_hardware_unlock((sound_permutation *)sound);
	m_sound_refcounts[sound_index] -= 1;

	match_vassert(THIS_FILE, 328, m_sound_refcounts[sound_index]>=0, "internal refcount underflowed");
}

void c_sound_packet_manager::acquire_sound_packet(unsigned long packet_id, s_sound_packet *out_packet)
{
	byte packet_salt = (byte)salt_from_packet_id(packet_id);
	unsigned long offset = offset_from_packet_id(packet_id);
	long sound_index = sound_index_from_salt(packet_salt);

	match_vassert(THIS_FILE, 341, IN_RANGE(sound_index, 0, m_sound_count - 1), "acquiring invalid sound packet");

	if (IN_RANGE(sound_index, 0, m_sound_count - 1))
	{
		sound_permutation const *sound = m_sounds[sound_index];

		out_packet->data = offset_pointer(sound->cache_base_address, offset);
		out_packet->size = MIN(packet_sample_count(), sound->samples.size - offset);
		out_packet->more_packets = out_packet->size < sound->samples.size - offset;
		lock_sound(sound_index, sound);
	}
}

void c_sound_packet_manager::release_sound_packet(unsigned long packet_id, bool release_sounds)
{
	byte packet_salt = (byte)salt_from_packet_id(packet_id);
	long sound_index = sound_index_from_salt(packet_salt);

	match_vassert(THIS_FILE, 366, IN_RANGE(sound_index, 0, m_sound_count - 1), "releasing invalid sound packet");

	if (IN_RANGE(sound_index, 0, m_sound_count - 1))
	{
		sound_permutation const *sound = m_sounds[sound_index];

		unlock_sound(sound_index, sound);

		if (release_sounds && m_sound_refcounts[sound_index] == 0)
		{
			sound_cache_sound_finished((sound_permutation *)m_sounds[sound_index]);
			match_assert(THIS_FILE, 379, !TEST_FLAG(m_freed_sound_set, sound_index));
			SET_FLAG(m_freed_sound_set, sound_index, true);

			if (sound_index == 0)
			{
				long next_valid_sound_index;

				match_vassert(THIS_FILE, 383, packet_salt==m_first_sound_salt, "out of order release on sound packets");

				next_valid_sound_index = 0;

				while (next_valid_sound_index < m_sound_count && TEST_FLAG(m_freed_sound_set, next_valid_sound_index))
				{
					next_valid_sound_index++;
				}

				match_assert(THIS_FILE, 394, next_valid_sound_index>0);

				for (long index = next_valid_sound_index; index < m_sound_count; index++)
				{
					match_assert(THIS_FILE, 398, !TEST_FLAG(m_freed_sound_set, next_valid_sound_index));
				}

				m_first_sound_salt = increment_packet_salt(m_first_sound_salt, next_valid_sound_index);

				for (long new_sound_index = 0; new_sound_index < m_sound_count - next_valid_sound_index; new_sound_index++)
				{
					m_sounds[new_sound_index] = m_sounds[new_sound_index + next_valid_sound_index];
					m_sound_refcounts[new_sound_index] = m_sound_refcounts[new_sound_index + next_valid_sound_index];
				}

				m_sound_count -= next_valid_sound_index;
				m_freed_sound_set >>= next_valid_sound_index;

				for (long unused_sound_index = m_sound_count; unused_sound_index < k_sound_packet_manager_permutation_count; unused_sound_index++)
				{
					m_sounds[unused_sound_index] = NULL;
					m_sound_refcounts[unused_sound_index] = 0;
				}
			}
		}
	}
}

void c_sound_packet_manager::reset_state(unsigned long last_completed_packet_id, sound_permutation const *sound, sound_permutation const *queued_sound, unsigned long *out_packet_id)
{
	unsigned long offset = offset_from_packet_id(last_completed_packet_id);
	byte packet_salt = (byte)salt_from_packet_id(last_completed_packet_id);
	long sound_index = sound_index_from_salt(packet_salt);

	match_assert(THIS_FILE, 434, sound);

	if (sound == m_sounds[sound_index] && offset > 0)
	{
		*out_packet_id = packet_id_from_salt_and_offset(0, offset - packet_sample_count());
	}
	else
	{
		*out_packet_id = NONE;
	}

	reset();

	sound_cache_sound_add_reference((sound_permutation *)sound);

	if (queued_sound)
	{
		sound_cache_sound_add_reference((sound_permutation *)queued_sound);
	}

	m_sounds[0] = sound;
	m_sounds[1] = queued_sound;
	m_sound_count = queued_sound ? 2 : 1;
}
