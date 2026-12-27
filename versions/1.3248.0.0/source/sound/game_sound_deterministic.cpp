#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cache/cache_files.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_time.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "saved_games/game_state.h"
#include "sound/game_sound_deterministic.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\game_sound_deterministic.cpp"

enum
{
	k_maximum_deterministic_sound_flags = 50176,
	k_sound_delay_timer_bits = 5
};

static real const k_maximum_sound_delay_seconds = 1800.0f;

template __declspec(noinline) void c_static_flags<k_maximum_deterministic_sound_flags>::set(long index, bool value);

/* ---------- types */

/* Every sound has a flag for each of its permutations, then the last one played, then its delay timer. */
struct s_game_sound_deterministic_globals
{
	c_static_flags<k_maximum_deterministic_sound_flags> deterministic_permutation_flags;
};

/* ---------- globals */

s_game_sound_deterministic_globals *g_game_sound_deterministic_globals;
s_game_sound_deterministic_globals *g_future_development_game_sound_deterministic_globals;
s_game_sound_deterministic_globals *g_malloc_state_game_sound_deterministic_globals;

/* ---------- public code */

void game_sound_deterministic_dispose(void)
{
	match_free(THIS_FILE, 65, g_malloc_state_game_sound_deterministic_globals);
	g_malloc_state_game_sound_deterministic_globals = NULL;
	g_future_development_game_sound_deterministic_globals = NULL;
	g_game_sound_deterministic_globals = NULL;
}

short game_sound_deterministic_get_permutation_state(long sound_definition_index, unsigned long *state_out)
{
	short result = 0;

	if (sound_definition_index != NONE)
	{
		sound_definition *sound = sound_definition_get(sound_definition_index);

		if (sound_definition_get_pitch_range_count(sound) == 1)
		{
			s_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(sound, 0);
			long permutation_count = sound_pitch_range_get_permutation_count(pitch_range);
			long first_deterministic_flag_index = pitch_range->get_first_deterministic_flag_index(sound);
			long state_vector = 0;

			for (long flag_index = 0; flag_index < permutation_count && flag_index < LONG_BITS; flag_index++)
			{
				long deterministic_flag_index = flag_index + first_deterministic_flag_index;

				SET_BIT(state_vector, flag_index, g_game_sound_deterministic_globals->deterministic_permutation_flags.test(deterministic_flag_index));
			}

			*state_out = state_vector;
			result = (short)permutation_count;
		}
	}

	return result;
}

bool game_sound_deterministic_set_permutation_state(long sound_definition_index, unsigned long state_in)
{
	bool result = false;

	if (sound_definition_index != NONE)
	{
		sound_definition *sound = sound_definition_get(sound_definition_index);

		if (sound_definition_get_pitch_range_count(sound) == 1)
		{
			s_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(sound, 0);
			long permutation_count = sound_pitch_range_get_permutation_count(pitch_range);
			long first_deterministic_flag_index = pitch_range->get_first_deterministic_flag_index(sound);

			for (long flag_index = 0; flag_index < permutation_count && flag_index < LONG_BITS; flag_index++)
			{
				long deterministic_flag_index = flag_index + first_deterministic_flag_index;

				g_game_sound_deterministic_globals->deterministic_permutation_flags.set(deterministic_flag_index, TEST_BIT(state_in, flag_index));
			}

			result = true;
		}
	}

	return result;
}

real game_sound_deterministic_get_permutation_playing_time(long sound_definition_index, s_game_sound_deterministic_permutation const *deterministic_permutation)
{
	real game_time = 0.0f;

	match_assert(THIS_FILE, 289, deterministic_permutation);

	if (sound_definition_index != NONE)
	{
		if (game_sound_deterministic_permutation_valid(deterministic_permutation))
		{
			if (game_is_language_neutral())
			{
				game_time = sound_definition_get_permutation_language_neutral_play_time(sound_definition_index, deterministic_permutation->pitch_range_index, deterministic_permutation->permutation_index);
			}
			else
			{
				game_time = sound_definition_get_permutation_play_time(sound_definition_index, deterministic_permutation->pitch_range_index, deterministic_permutation->permutation_index, 0.0f);
			}
		}
		else
		{
			sound_definition *sound = sound_definition_get(sound_definition_index);

			match_assert(THIS_FILE, 314, sound);
			game_time = (real)sound->maximum_play_milliseconds;
		}
	}

	game_time /= 1000.0f;

	return game_time;
}

bool game_sound_deterministic_reset_timer(long sound_definition_index, real delay_in_seconds)
{
	bool result = false;

	delay_in_seconds = PIN(delay_in_seconds, 0.0f, k_maximum_sound_delay_seconds);

	short timer = (short)((real)MASK(k_sound_delay_timer_bits) * delay_in_seconds / k_maximum_sound_delay_seconds);

	if (sound_definition_index != NONE)
	{
		sound_definition *sound = sound_definition_get(sound_definition_index);

		if (sound_definition_get_pitch_range_count(sound) == 1)
		{
			s_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(sound, 0);
			long first_permutation_flag_index = pitch_range->get_first_deterministic_flag_index(sound);

			if (first_permutation_flag_index != NONE)
			{
				long permutation_count = sound_pitch_range_get_permutation_count(pitch_range);
				long first_deterministic_timer_flag_index = first_permutation_flag_index + permutation_count + ceiling_log2(permutation_count);

				for (long timer_bit = 0; timer_bit < k_sound_delay_timer_bits; timer_bit++)
				{
					long timer_flag_index = timer_bit + first_deterministic_timer_flag_index;

					g_game_sound_deterministic_globals->deterministic_permutation_flags.set(timer_flag_index, TEST_BIT(timer, timer_bit));
				}

				result = true;
			}
		}
	}

	return result;
}

bool game_sound_deterministic_sound_delayed(long sound_definition_index)
{
	bool result = false;

	if (sound_definition_index != NONE)
	{
		sound_definition *sound = sound_definition_get(sound_definition_index);

		if (sound_definition_get_pitch_range_count(sound) == 1)
		{
			s_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(sound, 0);
			long first_permutation_flag_index = pitch_range->get_first_deterministic_flag_index(sound);

			if (first_permutation_flag_index != NONE)
			{
				long permutation_count = sound_pitch_range_get_permutation_count(pitch_range);
				long first_deterministic_timer_flag_index = first_permutation_flag_index + permutation_count + ceiling_log2(permutation_count);

				for (long timer_bit = 0; timer_bit < k_sound_delay_timer_bits; timer_bit++)
				{
					long timer_flag_index = timer_bit + first_deterministic_timer_flag_index;

					if (g_game_sound_deterministic_globals->deterministic_permutation_flags.test(timer_flag_index))
					{
						result = true;
						break;
					}
				}
			}
		}
	}

	return result;
}

bool game_sound_deterministic_permutation_valid(s_game_sound_deterministic_permutation const *permutation)
{
	match_assert(THIS_FILE, 397, permutation);

	return permutation->permutation_index != NONE && permutation->pitch_range_index != NONE;
}

void game_sound_deterministic_initialize(void)
{
	g_future_development_game_sound_deterministic_globals = (s_game_sound_deterministic_globals *)game_state_malloc("deterministic game sound globals", NULL, sizeof(s_game_sound_deterministic_globals));
	match_assert(THIS_FILE, 52, g_future_development_game_sound_deterministic_globals);

	g_malloc_state_game_sound_deterministic_globals = (s_game_sound_deterministic_globals *)match_malloc(THIS_FILE, 54, sizeof(s_game_sound_deterministic_globals));
	match_assert(THIS_FILE, 55, g_malloc_state_game_sound_deterministic_globals);

	g_game_sound_deterministic_globals = g_malloc_state_game_sound_deterministic_globals;
}

#undef memset
extern "C" void *memset(void *dest, int value, size_t size);

void game_sound_deterministic_initialize_for_new_map(void)
{
	memset(g_game_sound_deterministic_globals, 0, sizeof(*g_game_sound_deterministic_globals));
}

void game_sound_deterministic_dispose_from_old_map(void)
{
}

static unsigned long *get_game_sound_deterministic_random_seed_address(void)
{
	return get_random_seed_address();
}

static long get_game_sound_deterministic_random_range(long lower_bound, long upper_bound)
{
	return _random_range(get_random_seed_address(), "game-sound-random-range", THIS_FILE, 158, (short)lower_bound, (short)upper_bound);
}

void game_sound_deterministic_pick_permutation(long sound_definition_index, s_game_sound_deterministic_permutation *out_deterministic_permutation, bool *exhausted_permutations)
{
	match_assert(THIS_FILE, 172, out_deterministic_permutation);

	bool success = false;

	if (exhausted_permutations != NULL)
	{
		*exhausted_permutations = false;
	}

	if (sound_definition_index != NONE)
	{
		sound_definition *sound = sound_definition_get(sound_definition_index);

		if (sound_definition_get_pitch_range_count(sound) == 1)
		{
			s_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(sound, 0);
			long permutation_count = sound_pitch_range_get_permutation_count(pitch_range);
			long first_deterministic_flag_index = pitch_range->get_first_deterministic_flag_index(sound);

			if (permutation_count == 0)
			{
				out_deterministic_permutation->pitch_range_index = NONE;
				out_deterministic_permutation->permutation_index = NONE;
				return;
			}

			if (permutation_count == 1)
			{
				out_deterministic_permutation->permutation_index = 0;

				if (exhausted_permutations != NULL)
				{
					*exhausted_permutations = true;
				}
			}
			else if (first_deterministic_flag_index != NONE)
			{
				unsigned long permutation_flags = 0;
				long last_permutation_played_index = 0;
				long permutation_count_bits = ceiling_log2(permutation_count);

				for (long flag_index = 0; flag_index < permutation_count; flag_index++)
				{
					long deterministic_flag_index = flag_index + first_deterministic_flag_index;

					SET_BIT(permutation_flags, flag_index, g_game_sound_deterministic_globals->deterministic_permutation_flags.test(deterministic_flag_index));
				}

				for (long last_played_bit = 0; last_played_bit < permutation_count_bits; last_played_bit++)
				{
					long last_played_flag_index = last_played_bit + permutation_count + first_deterministic_flag_index;

					SET_BIT(last_permutation_played_index, last_played_bit, g_game_sound_deterministic_globals->deterministic_permutation_flags.test(last_played_flag_index));
				}

				out_deterministic_permutation->permutation_index = sound_definition_next_permutation_deterministic(sound, 0, (short)last_permutation_played_index,
					&permutation_flags, get_game_sound_deterministic_random_seed_address(), exhausted_permutations, ice_cream_flavor_available(_ice_cream_flavor_iwhbyd));

				for (long last_played_bit = 0; last_played_bit < permutation_count_bits; last_played_bit++)
				{
					long last_played_flag_index = last_played_bit + permutation_count + first_deterministic_flag_index;

					g_game_sound_deterministic_globals->deterministic_permutation_flags.set(last_played_flag_index, TEST_BIT(out_deterministic_permutation->permutation_index, last_played_bit));
				}

				for (long flag_index = 0; flag_index < permutation_count; flag_index++)
				{
					long deterministic_flag_index = flag_index + first_deterministic_flag_index;

					g_game_sound_deterministic_globals->deterministic_permutation_flags.set(deterministic_flag_index, TEST_BIT(permutation_flags, flag_index));
				}
			}
			else
			{
				out_deterministic_permutation->permutation_index = get_game_sound_deterministic_random_range(0, permutation_count);
			}

			out_deterministic_permutation->pitch_range_index = 0;
			success = true;
		}
	}

	if (!success)
	{
		out_deterministic_permutation->pitch_range_index = NONE;
		out_deterministic_permutation->permutation_index = NONE;
	}
}

sound_class_definition const *sound_class_get(sound_definition const *definition);

void game_sound_deterministic_update_timers(void)
{
	real seconds_per_update = k_maximum_sound_delay_seconds / (real)FLAG(k_sound_delay_timer_bits);
	short ticks_per_update = (short)game_seconds_to_ticks_round(seconds_per_update);

	if (game_is_campaign() && game_time_get() % ticks_per_update == 0)
	{
		long sound_definition_index;
		tag_iterator sound_iterator;

		tag_iterator_new(&sound_iterator, SOUND_DEFINITION_TAG);

		while ((sound_definition_index = tag_iterator_next(&sound_iterator)) != NONE)
		{
			sound_definition *sound = sound_definition_get(sound_definition_index);

			if (sound_class_get(sound)->is_deterministic() && sound_definition_get_pitch_range_count(sound) == 1)
			{
				s_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(sound, 0);
				long first_permutation_flag_index = pitch_range->get_first_deterministic_flag_index(sound);

				if (first_permutation_flag_index != NONE)
				{
					long permutation_count = sound_pitch_range_get_permutation_count(pitch_range);
					long first_deterministic_timer_flag_index = first_permutation_flag_index + permutation_count + ceiling_log2(permutation_count);
					short timer = 0;

					for (long timer_bit = 0; timer_bit < k_sound_delay_timer_bits; timer_bit++)
					{
						long timer_flag_index = timer_bit + first_deterministic_timer_flag_index;

						SET_BIT(timer, timer_bit, g_game_sound_deterministic_globals->deterministic_permutation_flags.test(timer_flag_index));
					}

					if (timer > 0)
					{
						timer--;
					}

					for (long timer_bit = 0; timer_bit < k_sound_delay_timer_bits; timer_bit++)
					{
						long timer_flag_index = timer_bit + first_deterministic_timer_flag_index;

						g_game_sound_deterministic_globals->deterministic_permutation_flags.set(timer_flag_index, TEST_BIT(timer, timer_bit));
					}
				}
			}
		}
	}
}
