#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/runtime_state.h"
#include "game/players.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "render/render_debug.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_manager.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_playback_controller.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_playback_controller.cpp"

/* ---------- prototypes */

long sound_playback_controller_find_existing(long controller_identifier);

/* ---------- globals */

s_data_array *g_sound_playback_controller_data = NULL;
c_sound_playback_controller *g_default_playback_controller = NULL;

/* ---------- code */

#undef memset
extern "C" void *memset(void *dest, int value, size_t size);

c_sound_playback_controller *sound_playback_controller_get(long index)
{
	c_sound_playback_controller *controller = g_default_playback_controller;

	if (index != NONE)
	{
		controller = DATUM_GET(g_sound_playback_controller_data, index, c_sound_playback_controller);
	}

	return controller;
}

c_sound_playback_controller *sound_playback_controller_try_and_get(long index)
{
	c_sound_playback_controller *controller = g_default_playback_controller;

	if (index != NONE)
	{
		controller = (c_sound_playback_controller *)datum_try_and_get(g_sound_playback_controller_data, index);
	}

	return controller;
}

long sound_playback_controller_find_add_reference(long controller_identifier)
{
	long controller_index = NONE;
	if (sound_is_active() && controller_identifier != NONE)
	{
		controller_index = sound_playback_controller_find_existing(controller_identifier);
		if (controller_index != NONE)
		{
			c_sound_playback_controller *controller = sound_playback_controller_get(controller_index);
			char new_reference_count = NONE;

			new_reference_count = controller->add_reference();
			match_assert(THIS_FILE, 81, new_reference_count>1);
		}
	}
	return controller_index;
}

long sound_playback_controller_find_existing(long controller_identifier)
{
	long controller_index = NONE;
	if (sound_is_active() && controller_identifier != NONE)
	{
		for (controller_index = data_next_index(g_sound_playback_controller_data, NONE);
			controller_index != NONE;
			controller_index = data_next_index(g_sound_playback_controller_data, controller_index))
		{
			c_sound_playback_controller const *controller = sound_playback_controller_get(controller_index);
			if (controller->matches_identifier(controller_identifier))
			{
				break;
			}
		}
	}
	return controller_index;
}

long sound_playback_controller_find_or_create(long controller_identifier)
{
	long controller_index = NONE;
	if (sound_is_active() && controller_identifier != NONE)
	{
		controller_index = sound_playback_controller_find_existing(controller_identifier);
		if (controller_index == NONE)
		{
			controller_index = datum_new(g_sound_playback_controller_data);
		}
		if (controller_index != NONE)
		{
			c_sound_playback_controller *controller = sound_playback_controller_get(controller_index);
			char new_reference_count = controller->add_reference();
			if (new_reference_count == 1)
			{
				controller->initialize(controller_identifier, generate_random_seed(), sound_manager_get_flip_flop() & 1);
			}
		}
	}
	return controller_index;
}

long sound_playback_controller_get_identifier(long controller_index)
{
	c_sound_playback_controller const *controller = sound_playback_controller_get(controller_index);
	return controller->get_identifier();
}

bool sound_playback_controllers_initialize(void)
{
	match_assert(THIS_FILE, 128, !g_sound_playback_controller_data);
	match_assert(THIS_FILE, 129, !g_default_playback_controller);

	g_sound_playback_controller_data = runtime_state_data_new("sound playback controllers", k_maximum_number_of_sound_playback_controllers, sizeof(c_sound_playback_controller));
	g_default_playback_controller = (c_sound_playback_controller *)runtime_state_malloc("default sound playback controller", NULL, sizeof(c_sound_playback_controller));
	if (g_sound_playback_controller_data != NULL && g_default_playback_controller != NULL)
	{
		data_make_valid(g_sound_playback_controller_data);
		g_default_playback_controller->initialize(NONE, generate_random_seed(), sound_manager_get_flip_flop() & 1);
	}
	return g_sound_playback_controller_data != NULL && g_default_playback_controller != NULL;
}

void sound_playback_controllers_dispose_from_old_map(void)
{
	if (g_sound_playback_controller_data != NULL)
	{
		data_delete_all(g_sound_playback_controller_data);
	}
}

void sound_playback_controllers_dispose(void)
{
	if (g_sound_playback_controller_data)
	{
		g_sound_playback_controller_data = NULL;
	}

	if (g_default_playback_controller)
	{
		g_default_playback_controller = NULL;
	}
}

void sound_playback_controller_refresh(long controller_identifier, s_sound_source const *controller_source)
{
	if (sound_is_active() && controller_identifier != NONE)
	{
		long controller_index = sound_playback_controller_find_existing(controller_identifier);
		if (controller_index != NONE)
		{
			c_sound_playback_controller *controller = sound_playback_controller_try_and_get(controller_index);
			if (controller != NULL)
			{
				controller->update_controller_source(controller_source, sound_manager_get_flip_flop() & 1);
			}
		}
	}
}

void sound_playback_controller_release_reference(long controller_index)
{
	if (controller_index != NONE)
	{
		c_sound_playback_controller *controller = sound_playback_controller_get(controller_index);
		char reference_count = controller->release_reference();
		if (reference_count == 0)
		{
			datum_delete(g_sound_playback_controller_data, controller_index);
		}
	}
}

void sound_playback_controllers_update(void)
{
	for (long controller_index = data_next_index(g_sound_playback_controller_data, NONE);
		controller_index != NONE;
		controller_index = data_next_index(g_sound_playback_controller_data, controller_index))
	{
		c_sound_playback_controller *controller = sound_playback_controller_get(controller_index);
		controller->update();
	}
}

void sound_playback_controllers_synch_playback(bool restart_from_pause)
{
	if (!sound_is_active())
	{
		return;
	}

	for (long controller_index = data_next_index(g_sound_playback_controller_data, NONE);
		controller_index != NONE;
		controller_index = data_next_index(g_sound_playback_controller_data, controller_index))
	{
		c_sound_playback_controller *controller = sound_playback_controller_get(controller_index);
		bool start_synchronized_sounds = restart_from_pause
			? controller->can_restart_synchronized_sound()
			: controller->can_start_synchronized_sounds();
		if (start_synchronized_sounds && !restart_from_pause)
		{
			controller->on_synch_playback();
		}
	}
}

void render_debug_sound_playback_controllers(void)
{
	char debug_text[1024] = "|n|n|n|n|n|n|n|n";
	for (long controller_index = data_next_index(g_sound_playback_controller_data, NONE);
		controller_index != NONE;
		controller_index = data_next_index(g_sound_playback_controller_data, controller_index))
	{
		c_sound_playback_controller *controller = sound_playback_controller_get(controller_index);
		if (!controller->matches_identifier(NONE))
		{
			csnzappendf(debug_text, NUMBEROF(debug_text), "%x: %x|n", controller_index, controller->get_random_seed());
		}
	}
	render_debug_string(debug_text);
}

unsigned long c_sound_playback_controller::get_random_seed()
{
	if (m_controller_identifier == NONE)
	{
		update();
	}
	return m_random_seed;
}

void c_sound_playback_controller::update()
{
	_random(&m_random_seed, NULL, THIS_FILE, 284);
}

long c_sound_playback_controller::get_identifier() const
{
	return m_controller_identifier;
}

bool c_sound_playback_controller::matches_identifier(long controller_identifier) const
{
	return m_controller_identifier == controller_identifier;
}

char c_sound_playback_controller::add_reference()
{
	match_vassert(THIS_FILE, 300, m_reference_count < CHAR_MAX, "looping sound controller reference count overflow");
	m_reference_count += 1;

	return m_reference_count;
}

char c_sound_playback_controller::release_reference()
{
	match_vassert(THIS_FILE, 308, m_reference_count > 0, "looping sound controller reference count underflow");
	m_reference_count -= 1;

	return m_reference_count;
}

void c_sound_playback_controller::initialize(long controller_identifier, unsigned long starting_seed, bool flip_flop)
{
	m_controller_identifier = controller_identifier;
	m_random_seed = starting_seed;
	m_flip_flop = !flip_flop;
	m_ready_count = 0;
	m_synchronized_yet = true;
	memset(m_doppler_shift, 0, sizeof(m_doppler_shift));
}

void c_sound_playback_controller::update_controller_source(s_sound_source const *source, bool flip_flop)
{
	if (m_controller_identifier != NONE && m_flip_flop != flip_flop)
	{
		if (source->spatialization_mode == _sound_spatialization_mode_absolute)
		{
			for (long listener_index = players_first_active_user();
				listener_index != NONE;
				listener_index = players_next_active_user(listener_index))
			{
				m_doppler_shift[listener_index] = calculate_doppler_shift_cents(listener_index, &source->location);
			}
		}
		else
		{
			memset(m_doppler_shift, 0, sizeof(m_doppler_shift));
		}
		m_flip_flop = flip_flop;
	}
}

real c_sound_playback_controller::get_doppler_shift(long listener_index) const
{
	match_assert(THIS_FILE, 357, listener_index!=NONE);
	match_assert(THIS_FILE, 358, IN_RANGE(listener_index, 0, k_number_of_sound_manager_listeners-1));

	return m_controller_identifier != NONE ? m_doppler_shift[listener_index] : 0.0f;
}

bool c_sound_playback_controller::started_synchronized_sounds() const
{
	return m_synchronized_yet;
}

bool c_sound_playback_controller::can_start_synchronized_sounds() const
{
	return !m_synchronized_yet && m_controller_identifier != NONE && m_ready_count == 0;
}

bool c_sound_playback_controller::can_restart_synchronized_sound() const
{
	return m_synchronized_yet && m_controller_identifier != NONE && m_ready_count == 0;
}

char c_sound_playback_controller::synchronized_sound_ready(char synchronized_marker)
{
	if (m_controller_identifier != NONE)
	{
		if (synchronized_marker == NONE)
		{
			match_assert(THIS_FILE, 383, m_ready_count>0);
			synchronized_marker = m_ready_count;
			m_ready_count -= 1;
			m_synchronized_yet = false;
		}
		else
		{
			match_assert(THIS_FILE, 390, synchronized_marker>m_ready_count);
		}
	}

	return synchronized_marker;
}

void c_sound_playback_controller::add_synch_count(long additional_sounds)
{
	if (m_controller_identifier != NONE)
	{
		match_vassert(THIS_FILE, 401, m_ready_count + additional_sounds <= CHAR_MAX, "can't synchronize more than 127 tracks at once");
		m_ready_count += additional_sounds;
	}
}

void c_sound_playback_controller::on_synch_playback()
{
	m_synchronized_yet = true;
}
