#ifndef __SOUND_DSOUND_XBOX_PACKETS_H__
#define __SOUND_DSOUND_XBOX_PACKETS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_sound_packet_manager_permutation_count = 4
};

/* ---------- forward declarations */

struct sound_permutation;

/* ---------- types */

struct s_sound_packet
{
	void *data;
	unsigned long size;
	bool more_packets;
};

/* ---------- classes */

/* Cuts the sounds that are queued on a stream into packets. A packet is known by the salt of its sound and its offset in the samples. */
class c_sound_packet_manager
{
public:
	void queue_sound_permutation(sound_permutation const *sound, short source_state);
	void initialize(char channel_count);
	bool verify_sound_permutations(sound_permutation const *sound, sound_permutation const *queued_sound);
	bool verify_sound_playing(sound_permutation const *sound);
	void reset();
	bool packet_id_is_last(unsigned long packet_id);
	unsigned long request_first_packet_id();
	unsigned long request_previous_packet_id(unsigned long packet_id);
	unsigned long request_next_packet_id(unsigned long packet_id);
	bool packet_is_available(unsigned long packet_id);
	void acquire_sound_packet(unsigned long packet_id, s_sound_packet *out_packet);
	void release_sound_packet(unsigned long packet_id, bool release_sounds);
	void reset_state(unsigned long last_completed_packet_id, sound_permutation const *sound, sound_permutation const *queued_sound, unsigned long *out_packet_id);

private:
	long sound_index_from_salt(byte salt) const;
	unsigned long packet_sample_count() const;
	void lock_sound(long sound_index, sound_permutation const *sound);
	void unlock_sound(long sound_index, sound_permutation const *sound);

	sound_permutation const *m_sounds[k_sound_packet_manager_permutation_count];
	char m_sound_count;
	byte m_first_sound_salt;
	byte m_freed_sound_set;
	char m_channel_count;
	char m_sound_refcounts[k_sound_packet_manager_permutation_count];
};

#endif // __SOUND_DSOUND_XBOX_PACKETS_H__
