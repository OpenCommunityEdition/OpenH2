#ifndef __SOUND_PLAYBACK_CONTROLLER_H__
#define __SOUND_PLAYBACK_CONTROLLER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_maximum_number_of_sound_playback_controllers = 64,
	k_number_of_sound_manager_listeners = 4
};

/* ---------- forward declarations */

struct s_data_array;
struct s_sound_source;

/* ---------- classes */

class c_sound_playback_controller
{
public:
	unsigned long get_random_seed();
	void update();
	long get_identifier() const;
	bool matches_identifier(long controller_identifier) const;
	void update_controller_source(s_sound_source const *source, bool flip_flop);
	real get_doppler_shift(long listener_index) const;
	bool started_synchronized_sounds() const;
	bool can_start_synchronized_sounds() const;
	bool can_restart_synchronized_sound() const;
	char synchronized_sound_ready(char synchronized_marker);
	void add_synch_count(long additional_sounds);
	void on_synch_playback();

private:
	friend long sound_playback_controller_find_add_reference(long controller_identifier);
	friend long sound_playback_controller_find_or_create(long controller_identifier);
	friend void sound_playback_controller_release_reference(long controller_index);
	friend bool sound_playback_controllers_initialize(void);

	void initialize(long controller_identifier, unsigned long starting_seed, bool flip_flop);
	char add_reference();
	char release_reference();

	short identifier;
	byte m_reference_count : 7;
	bool m_flip_flop : 1;
	byte m_ready_count : 7;
	bool m_synchronized_yet : 1;
	long m_controller_identifier;
	unsigned long m_random_seed;
	real m_doppler_shift[k_number_of_sound_manager_listeners];
};

/* ---------- prototypes */

c_sound_playback_controller *sound_playback_controller_get(long index);
c_sound_playback_controller *sound_playback_controller_try_and_get(long index);
long sound_playback_controller_find_add_reference(long controller_identifier);
long sound_playback_controller_find_or_create(long controller_identifier);
long sound_playback_controller_get_identifier(long controller_index);
bool sound_playback_controllers_initialize(void);
void sound_playback_controllers_dispose_from_old_map(void);
void sound_playback_controllers_dispose(void);
void sound_playback_controller_refresh(long controller_identifier, s_sound_source const *controller_source);
void sound_playback_controller_release_reference(long controller_index);
void sound_playback_controllers_update(void);
void sound_playback_controllers_synch_playback(bool restart_from_pause);
void render_debug_sound_playback_controllers(void);

/* ---------- globals */

extern s_data_array *g_sound_playback_controller_data;
extern c_sound_playback_controller *g_default_playback_controller;

#endif // __SOUND_PLAYBACK_CONTROLLER_H__
