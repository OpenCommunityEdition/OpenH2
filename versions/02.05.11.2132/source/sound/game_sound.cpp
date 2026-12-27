/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/sound_cache.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cutscene/cinematics.h"
#include "effects/player_effects.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/looping_sound_manager.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "sound/sound_manager.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\sound\\game_sound.cpp"

enum
{
	MAXIMUM_GAME_LOOPING_SOUNDS_PER_MAP = 1024
};

enum e_game_looping_sound_flag
{
	_game_looping_sound_unattached_bit = 0,
	_game_looping_sound_unattached_stop_bit,
	_game_looping_sound_unattached_stop_fixed_fadeout_bit,
	_game_looping_sound_alternate_bit,
	_game_looping_sound_scripted_bit,
	NUMBER_OF_GAME_LOOPING_SOUND_FLAGS
};

/* ---------- macros */

#define game_looping_sound_get(game_looping_sound_index) (DATUM_GET(game_looping_sound_data, (game_looping_sound_index), game_looping_sound_datum))

/* ---------- types */

/* object looping sounds */
struct game_looping_sound_datum
{
	short identifier;
	short state;
	unsigned long flags;
	real scale;
	long definition_index;
	long object_index;
	long last_audible_frame_index;
	sound_attachment_data attachment;
};

struct game_sound_global_data
{
	long frame_index;
	long background_loop_index;
	long scripted_dialog_stop_tick;
};

/* ---------- prototypes */

static long game_sound_impulse_new_internal(long definition_index, sound_source *source, long source_identifier, sound_track_proc track_proc, sound_notify_proc notify_proc, void const *track_data, short track_data_size);
static void update_potentially_audible_looping_sound(long sound_index, location const *location);
static void update_object_impulse_sound(long object_index, sound_attachment_data const *attachment_data, long definition_index, long pitch_range_index, sound_permutation const *permutation, real playing_time);
static void compute_combined_pas(void);
static byte location_potentially_audible(location *location);
static long scripted_looping_sound_get_sound_index(long definition_index);
static void scripted_looping_sound_reset_internal(long definition_index, long sound_index);
static void scripted_looping_sound_stop_internal(long definition_index, unsigned char fixed_fadeout);
static void scripted_music_stop_all(void);
static unsigned char looping_sound_definition_is_music(long definition_index);
static long sound_get_total_play_time(long definition_index);
static char impulse_sound_get_spatialization_mode(long definition_index, long owner_object_index, char default_spatialization);
static char looping_sound_get_spatialization_mode(long definition_index, long owner_object_index, char default_spatialization);
static void update_spatialization_if_first_person(long owner_object_index, char *out_new_spatialization);
static long generate_controller_identifier(long game_looping_sound_index, long object_index);

/* ---------- globals */

unsigned long combined_pas[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
game_sound_global_data *game_sound_globals;
s_data_array *game_looping_sound_data;

/* ---------- code */

void game_sound_initialize(void)
{
	game_looping_sound_data = game_state_data_new("object looping sounds", MAXIMUM_GAME_LOOPING_SOUNDS_PER_MAP, sizeof(game_looping_sound_datum));
	game_sound_globals = (game_sound_global_data *)game_state_malloc("game sound globals", NULL, sizeof(game_sound_global_data));
}

void game_sound_dispose(void)
{
	if (game_looping_sound_data)
	{
		game_looping_sound_data = NULL;
	}
}

void game_sound_initialize_for_new_map(void)
{
	if (game_looping_sound_data)
	{
		data_make_valid(game_looping_sound_data);
		game_sound_globals->background_loop_index = NONE;
		game_sound_globals->frame_index = 0;
		game_sound_reset_scripted_dialog_timer();
	}
}

void game_sound_dispose_from_old_map(void)
{
	if (game_looping_sound_data && game_looping_sound_data->valid)
	{
		game_sound_clear();
		data_make_invalid(game_looping_sound_data);
		game_sound_reset_scripted_dialog_timer();
	}
}

void game_sound_clear(void)
{
	for (long sound_index = data_next_index(game_looping_sound_data, NONE);
		sound_index != NONE;
		sound_index = data_next_index(game_looping_sound_data, sound_index))
	{
		game_looping_sound_datum *sound = game_looping_sound_get(sound_index);
		long scripted_sound_index = scripted_looping_sound_get_sound_index(sound->definition_index);

		if (scripted_sound_index == sound_index)
		{
			match_assert(THIS_FILE, 216, TEST_FLAG(sound->flags, _game_looping_sound_scripted_bit));
			scripted_looping_sound_reset_internal(sound->definition_index, NONE);
		}
		else if (scripted_sound_index != NONE)
		{
			game_looping_sound_datum *scripted_sound = game_looping_sound_get(scripted_sound_index);

			match_assert(THIS_FILE, 224, sound->definition_index==scripted_sound->definition_index);
		}
	}
}

void game_sound_restore(void)
{
	for (long sound_index = data_next_index(game_looping_sound_data, NONE);
		sound_index != NONE;
		sound_index = data_next_index(game_looping_sound_data, sound_index))
	{
		game_looping_sound_datum *sound = game_looping_sound_get(sound_index);

		if (TEST_FLAG(sound->flags, _game_looping_sound_scripted_bit))
		{
			looping_sound_definition *definition = looping_sound_definition_get(sound->definition_index);

			if (!TEST_FLAG(definition->flags, _looping_sound_fake_impulse_sound_bit))
			{
				scripted_looping_sound_reset_internal(sound->definition_index, sound_index);
			}
			else
			{
				datum_delete(game_looping_sound_data, sound_index);
			}
		}
	}

	{
		tag_iterator the_devil;
		long definition_index;

		tag_iterator_new(&the_devil, SOUND_DEFINITION_TAG);
		while ((definition_index = tag_iterator_next(&the_devil)) != NONE)
		{
			sound_definition_get(definition_index)->runtime_scripting_time = NONE;
		}
	}
}

long game_looping_sound_new(long object_index, long definition_index, char const *marker_name, short function_index)
{
	long looping_sound_index = NONE;

	match_assert(THIS_FILE, 281, marker_name);

	if (definition_index != NONE)
	{
		object_marker marker;

		if (object_index == NONE || object_get_markers_by_name(object_index, marker_name, &marker, 1))
		{
			looping_sound_index = datum_new(game_looping_sound_data);

			if (looping_sound_index != NONE)
			{
				game_looping_sound_datum *sound = game_looping_sound_get(looping_sound_index);

				sound->object_index = object_index;
				sound->definition_index = definition_index;
				sound->state = _game_looping_sound_inactive;
				sound->flags = 0;
				sound->attachment.function_index = function_index;
				sound->last_audible_frame_index = NONE;

				if (object_index != NONE)
				{
					sound->attachment.node_index = marker.node_index;
					sound->attachment.position = marker.node_matrix.position;
					sound->attachment.forward = marker.node_matrix.forward;
				}
			}
		}
	}

	return looping_sound_index;
}

void game_looping_sound_delete(long looping_sound_index)
{
	game_looping_sound_datum *sound = game_looping_sound_get(looping_sound_index);
	long scripted_sound_index = scripted_looping_sound_get_sound_index(sound->definition_index);

	match_assert(THIS_FILE, 323, scripted_sound_index!=looping_sound_index);
	match_assert(THIS_FILE, 324, scripted_sound_index==NONE || game_looping_sound_get(scripted_sound_index));

	datum_delete(game_looping_sound_data, looping_sound_index);
}

long object_impulse_sound_new(long object_index, long definition_index, short node_index, real_point3d const *position, real_vector3d const *forward, real scale)
{
	sound_source source;
	sound_attachment_data attachment_data;
	long sound_index = NONE;

	match_assert(THIS_FILE, 344, position && forward);
	match_assert(THIS_FILE, 345, scale>=0.f && scale<=1.f);

	source.flags = 0;
	source.spatialization_mode = _sound_spatialization_mode_absolute;
	update_spatialization_if_first_person(object_index, &source.spatialization_mode);
	source.default_spatialization_mode = source.spatialization_mode;
	source.gain = 1.0f;
	attachment_data.definition_index = definition_index;
	attachment_data.position = *position;
	attachment_data.forward = *forward;
	attachment_data.node_index = node_index;
	source.location.game_location.cluster_index = NONE;

	if (track_object_impulse_sound(object_index, &attachment_data, &source))
	{
		source.scale = scale;
		sound_index = game_sound_impulse_new_internal(definition_index, &source, object_index, (sound_track_proc)track_object_impulse_sound, (sound_notify_proc)update_object_impulse_sound, &attachment_data, sizeof(attachment_data));
	}

	return sound_index;
}

long unattached_impulse_sound_new(long definition_index, sound_location const *location, real scale)
{
	sound_source source;

	match_assert(THIS_FILE, 377, location);
	match_assert(THIS_FILE, 378, scale>=0.f && scale<=1.f);

	source.flags = 0;
	source.location = *location;
	source.scale = scale;
	source.spatialization_mode = _sound_spatialization_mode_absolute;
	source.default_spatialization_mode = _sound_spatialization_mode_absolute;
	source.gain = 1.0f;

	return game_sound_impulse_new_internal(definition_index, &source, NONE, NULL, NULL, NULL, 0);
}

long unspatialized_impulse_sound_new(long definition_index, real scale)
{
	sound_source source;

	match_assert(THIS_FILE, 396, scale>=0.f && scale<=1.f);

	source.flags = 0;
	source.spatialization_mode = _sound_spatialization_mode_none;
	source.default_spatialization_mode = _sound_spatialization_mode_none;
	source.scale = scale;
	source.gain = 1.0f;

	return game_sound_impulse_new_internal(definition_index, &source, NONE, NULL, NULL, NULL, 0);
}

void scripted_sound_new(long definition_index, long source_object_index, real scale)
{
	long sound_index = NONE;

	if (definition_index != NONE)
	{
		sound_definition *definition = sound_definition_get(definition_index);

		sound_stop_impulse(definition->runtime_scripting_sound_index);
		definition->runtime_scripting_time = game_time_get() + sound_get_total_play_time(definition_index);
		scale = PIN(scale, 0.0f, 1.0f);

		if (source_object_index != NONE)
		{
			object_marker head_marker;
			real_point3d node_position;
			real_vector3d node_forward;
			short node_index;

			if (object_get_markers_by_string_id(source_object_index, _string_id_head, &head_marker, 1))
			{
				node_index = head_marker.node_index;
				node_position = head_marker.node_matrix.position;
				node_forward = head_marker.node_matrix.forward;
			}
			else
			{
				node_index = 0;
				node_position = *global_origin3d;
				node_forward = *global_forward3d;
			}

			sound_index = object_impulse_sound_new(source_object_index, definition_index, node_index, &node_position, &node_forward, scale);

			if (sound_index != NONE)
			{
				object_type_notify_impulse_sound(source_object_index, definition_index, sound_index);
			}
		}
		else
		{
			sound_index = unspatialized_impulse_sound_new(definition_index, scale);
		}

		definition->runtime_scripting_sound_index = sound_index;
	}
}

static long game_sound_impulse_new_internal(long definition_index, sound_source *source, long source_identifier, sound_track_proc track_proc, sound_notify_proc notify_proc, void const *track_data, short track_data_size)
{
	unsigned long playback_flags = 0;
	sound_definition *definition = sound_definition_get(definition_index);

	if (definition->class_index == _sound_class_scripted_dialog_to_player ||
		definition->class_index == _sound_class_scripted_dialog_to_other ||
		definition->class_index == _sound_class_scripted_dialog_force_unspatialized)
	{
		short const k_scripted_dialog_pad = 10;
		long stop_tick = game_time_get() + definition->runtime_maximum_play_time * TICKS_PER_SECOND / 1000 + k_scripted_dialog_pad;

		game_sound_globals->scripted_dialog_stop_tick = MAX(stop_tick, game_sound_globals->scripted_dialog_stop_tick);

		if (loud_dialog_hack)
		{
			source->spatialization_mode = _sound_spatialization_mode_none;
		}
	}

	if (definition->class_index == _sound_class_scripted_dialog_force_unspatialized)
	{
		source->spatialization_mode = _sound_spatialization_mode_none;
	}

	SET_FLAG(playback_flags, _sound_playback_first_person_bit, true);
	SET_FLAG(playback_flags, _sound_playback_3d_bit, source->spatialization_mode != _sound_spatialization_mode_none);

	return sound_new_impulse(definition_index, playback_flags, source, source_identifier, track_proc, notify_proc, track_data, track_data_size);
}

long scripted_sound_time(long definition_index)
{
	long time = 0;

	if (definition_index != NONE)
	{
		sound_definition *definition = sound_definition_get(definition_index);

		if (definition->runtime_scripting_time != NONE)
		{
			time = definition->runtime_scripting_time - game_time_get();
			time = MAX(time, 0);
		}
	}

	return time;
}

void scripted_sound_stop(long definition_index)
{
	if (definition_index != NONE)
	{
		sound_definition *definition = sound_definition_get(definition_index);

		if (definition->runtime_scripting_sound_index != NONE)
		{
			sound_stop_impulse(definition->runtime_scripting_sound_index);
			definition->runtime_scripting_sound_index = NONE;
			definition->runtime_scripting_time = NONE;
		}
	}
}

void scripted_sound_predict(long definition_index)
{
	if (definition_index != NONE)
	{
		sound_definition *sound = sound_definition_get(definition_index);

		if (sound->pitch_ranges.count == 1)
		{
			sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, 0, sound_pitch_range);

			if (range->permutations.count)
			{
				sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, 0, sound_permutation);

				_sound_cache_sound_request(permutation, FLAG(_sound_cache_request_load_bit));
			}
		}
	}
}

void scripted_foley_predict(long definition_index)
{
	if (definition_index != NONE)
	{
		short track_index;
		looping_sound_definition *definition = looping_sound_definition_get(definition_index);

		for (track_index = 0; track_index < definition->tracks.count; track_index++)
		{
			looping_sound_track *track = TAG_BLOCK_GET_ELEMENT(&definition->tracks, track_index, looping_sound_track);

			scripted_sound_predict(track->loop_sound.index);
		}
	}
}

void scripted_looping_sound_start(long definition_index, long source_object_index, real scale)
{
	if (definition_index != NONE)
	{
		looping_sound_definition *definition = looping_sound_definition_get(definition_index);
		long sound_index;

		scripted_looping_sound_stop(definition_index);
		match_assert(THIS_FILE, 594, scripted_looping_sound_get_sound_index(definition_index)==NONE);

		if (TEST_FLAG(definition->flags, _looping_sound_stops_music_bit))
		{
			scripted_music_stop_all();
		}

		sound_index = unattached_looping_sound_start(definition_index, source_object_index, scale);

		if (sound_index != NONE)
		{
			scripted_looping_sound_reset_internal(definition_index, sound_index);
		}
	}
}

void scripted_looping_sound_stop(long definition_index)
{
	scripted_looping_sound_stop_internal(definition_index, false);
}

void scripted_looping_sound_set_scale(long definition_index, real scale)
{
	if (definition_index != NONE)
	{
		long scripted_sound_index = scripted_looping_sound_get_sound_index(definition_index);
		if (scripted_sound_index != NONE)
		{
			game_looping_sound_datum *sound = game_looping_sound_get(scripted_sound_index);

			sound->scale = PIN(scale, 0.0f, 1.0f);
		}
	}
}

void scripted_looping_sound_set_alternate(long definition_index, unsigned char alternate)
{
	if (definition_index != NONE)
	{
		long scripted_sound_index = scripted_looping_sound_get_sound_index(definition_index);

		if (scripted_sound_index != NONE)
		{
			game_looping_sound_datum *sound = game_looping_sound_get(scripted_sound_index);

			SET_FLAG(sound->flags, _game_looping_sound_alternate_bit, alternate);
		}
	}
}

long unattached_looping_sound_start(long definition_index, long source_object_index, real scale)
{
	long looping_sound_index = game_looping_sound_new(source_object_index, definition_index, "", NONE);

	if (looping_sound_index != NONE)
	{
		game_looping_sound_datum *sound = game_looping_sound_get(looping_sound_index);

		SET_FLAG(sound->flags, _game_looping_sound_unattached_bit, true);
		sound->scale = scale;
	}

	return looping_sound_index;
}

void unattached_looping_sound_stop(long looping_sound_index)
{
	game_looping_sound_datum *sound = game_looping_sound_get(looping_sound_index);

	SET_FLAG(sound->flags, _game_looping_sound_unattached_stop_bit, true);
}

void game_sound_update(real dt)
{
	bool crossed_water_boundary;
	sound_environment const *sound_environment;
	long desired_background_definition_index;
	long sound_index;

	scenario_get_sound_environment(&desired_background_definition_index, &sound_environment, &crossed_water_boundary);
	sound_manager_set_sound_environment(sound_environment);
	compute_combined_pas();
	sound_update();

	if (desired_background_definition_index == NONE)
	{
		if (game_sound_globals->background_loop_index != NONE)
		{
			unattached_looping_sound_stop(game_sound_globals->background_loop_index);
			game_sound_globals->background_loop_index = NONE;
		}
	}
	else if (game_sound_globals->background_loop_index != NONE)
	{
		game_looping_sound_datum *sound = game_looping_sound_get(game_sound_globals->background_loop_index);

		if (sound->definition_index != desired_background_definition_index)
		{
			unattached_looping_sound_stop(game_sound_globals->background_loop_index);
			game_sound_globals->background_loop_index = unattached_looping_sound_start(desired_background_definition_index, NONE, 1.0f);
		}
	}
	else
	{
		game_sound_globals->background_loop_index = unattached_looping_sound_start(desired_background_definition_index, NONE, 1.0f);
	}

	for (sound_index = data_next_index(game_looping_sound_data, NONE);
		sound_index != NONE;
		sound_index = data_next_index(game_looping_sound_data, sound_index))
	{
		game_looping_sound_datum *sound = game_looping_sound_get(sound_index);

		if (sound->object_index == NONE)
		{
			update_potentially_audible_looping_sound(sound_index, NULL);
		}
		else if (TEST_FLAG(sound->flags, _game_looping_sound_unattached_bit) && !object_try_and_get(sound->object_index))
		{
			if (scripted_looping_sound_get_sound_index(sound->definition_index) == sound_index)
			{
				scripted_looping_sound_reset_internal(sound->definition_index, NONE);
			}

			game_looping_sound_delete(sound_index);
		}
		else if (TEST_FLAG(object_get(sound->object_index)->object.flags, _object_connected_to_map_bit))
		{
			location location;

			object_get_location(sound->object_index, &location);

			if (location_potentially_audible(&location))
			{
				update_potentially_audible_looping_sound(sound_index, &location);
			}
		}
	}

	game_sound_globals->frame_index++;
}

static void update_potentially_audible_looping_sound(long sound_index, location const *location)
{
	game_looping_sound_datum *looping_sound = game_looping_sound_get(sound_index);
	looping_sound_definition *definition = looping_sound_definition_get(looping_sound->definition_index);
	sound_source source;
	bool active;
	bool audible_last_frame;
	unsigned long playback_flags;
	long controller_identifier;

	source.flags = 0;
	audible_last_frame = looping_sound->last_audible_frame_index == NONE || looping_sound->last_audible_frame_index == game_sound_globals->frame_index - 1 ? true : false;
	playback_flags = 0;
	controller_identifier = NONE;
	SET_FLAG(playback_flags, _sound_playback_first_person_bit, !TEST_FLAG(definition->flags, _looping_sound_always_spatialized_bit));
	SET_FLAG(playback_flags, _sound_playback_3d_bit, !TEST_FLAG(looping_sound->flags, _game_looping_sound_unattached_bit));

	if (!TEST_FLAG(looping_sound->flags, _game_looping_sound_unattached_bit))
	{
		active = object_get_function_value(looping_sound->object_index, looping_sound->attachment.function_index, &source.scale);
	}
	else
	{
		active = TEST_FLAG(looping_sound->flags, _game_looping_sound_unattached_stop_bit) ? false : true;
		source.scale = looping_sound->scale;
	}

	if (TEST_FLAG(definition->flags, _looping_sound_synchronize_bit) || TEST_FLAG(definition->flags, _looping_sound_synchronize_tracks_bit))
	{
		controller_identifier = generate_controller_identifier(sound_index, looping_sound->object_index);
	}

	if (active || (looping_sound->state != _game_looping_sound_inactive && audible_last_frame))
	{
		source.gain = 1.0f;

		if (looping_sound->object_index != NONE)
		{
			real_vector3d unused_velocity;
			real_matrix4x3 *node_matrix = object_get_node_matrix(looping_sound->object_index, looping_sound->attachment.node_index);

			match_assert(THIS_FILE, 734, location);

			matrix4x3_transform_point(node_matrix, &looping_sound->attachment.position, &source.location.position);
			matrix4x3_transform_normal(node_matrix, &looping_sound->attachment.forward, &source.location.forward);
			object_get_velocities(looping_sound->object_index, &source.location.translational_velocity, &unused_velocity);
			source.location.game_location = *location;
			source.spatialization_mode = looping_sound_get_spatialization_mode(looping_sound->definition_index, looping_sound->object_index, _sound_spatialization_mode_absolute);

			if (TEST_FLAG(definition->flags, _looping_sound_fake_spatialized_bit))
			{
				SET_FLAG(playback_flags, _sound_playback_3d_bit, false);
			}

			if (TEST_FLAG(definition->flags, _looping_sound_always_spatialized_bit) && source.spatialization_mode == _sound_spatialization_mode_none)
			{
				source.spatialization_mode = _sound_spatialization_mode_absolute;
				SET_FLAG(source.flags, _sound_source_dont_obstruct_bit, true);
			}
		}
		else
		{
			source.spatialization_mode = _sound_spatialization_mode_none;
		}

		if (active)
		{
			short refresh_state;

			if (looping_sound->state == _game_looping_sound_active || !audible_last_frame)
			{
				refresh_state = _looping_sound_refresh_loop;
				looping_sound->state = _game_looping_sound_active;
			}
			else
			{
				refresh_state = _looping_sound_refresh_start;
				looping_sound->state = _game_looping_sound_active;
			}

			if (sound_refresh_looping(looping_sound->definition_index, playback_flags, sound_index, controller_identifier, &source, refresh_state, TEST_FLAG(looping_sound->flags, _game_looping_sound_alternate_bit), 0.0f))
			{
				match_assert(THIS_FILE, 784, TEST_FLAG(definition->flags, _looping_sound_fake_impulse_sound_bit));

				if (TEST_FLAG(looping_sound->flags, _game_looping_sound_unattached_bit))
				{
					if (scripted_looping_sound_get_sound_index(looping_sound->definition_index) == sound_index)
					{
						scripted_looping_sound_reset_internal(looping_sound->definition_index, NONE);
					}

					game_looping_sound_delete(sound_index);

					return;
				}

				looping_sound->state = _game_looping_sound_inactive;
			}
			else if (controller_identifier != NONE)
			{
				sound_source controller_source = source;

				if (looping_sound->object_index != NONE)
				{
					object_get_origin(looping_sound->object_index, &controller_source.location.position);
				}

				sound_refresh_looping_controller(controller_identifier, &controller_source);
			}
		}
		else
		{
			if (!audible_last_frame ||
				sound_refresh_looping(looping_sound->definition_index, playback_flags, sound_index, controller_identifier, &source, _looping_sound_refresh_stop, TEST_FLAG(looping_sound->flags, _game_looping_sound_alternate_bit), TEST_FLAG(looping_sound->flags, _game_looping_sound_unattached_stop_fixed_fadeout_bit) ? 4.0f : 0.0f))
			{
				if (TEST_FLAG(looping_sound->flags, _game_looping_sound_unattached_bit))
				{
					game_looping_sound_delete(sound_index);

					return;
				}

				looping_sound->state = _game_looping_sound_inactive;
			}
			else
			{
				looping_sound->state = _game_looping_sound_deactivating;
			}
		}
	}
	else if (looping_sound->state != _game_looping_sound_inactive)
	{
		looping_sound->state = _game_looping_sound_inactive;
	}

	if (looping_sound->state == _game_looping_sound_active && definition->continuous_damage_effect.index != NONE)
	{
		player_effect_continuous_refresh(definition->continuous_damage_effect.index, &source.location.position);
	}

	looping_sound->last_audible_frame_index = game_sound_globals->frame_index;
}

bool track_object_impulse_sound(long object_index, sound_attachment_data const *attachment_data, sound_source *source)
{
	object_datum *object = object_try_and_get(object_index);

	match_assert(THIS_FILE, 948, attachment_data);
	match_assert(THIS_FILE, 949, source);

	if (object)
	{
		location location;

		object_get_location(object_index, &location);

		if (location.cluster_index != NONE)
		{
			real_matrix4x3 *matrix = object_get_node_matrix(object_index, attachment_data->node_index == NONE ? 0 : attachment_data->node_index);

			source->location.game_location = location;
			matrix4x3_transform_point(matrix, &attachment_data->position, &source->location.position);
			matrix4x3_transform_normal(matrix, &attachment_data->forward, &source->location.forward);
			object_get_velocities(object_index, &source->location.translational_velocity, NULL);
			source->spatialization_mode = impulse_sound_get_spatialization_mode(attachment_data->definition_index, object_index, source->default_spatialization_mode);

			return true;
		}
	}

	return false;
}

static void update_object_impulse_sound(long object_index, sound_attachment_data const *attachment_data, long definition_index, long pitch_range_index, sound_permutation const *permutation, real playing_time)
{
	if (permutation)
	{
		sound_definition *definition = sound_definition_get(definition_index);

		if (sound_class_get(definition->class_index)->speech)
		{
			game_sound_set_mouth_aperture(object_index, sound_permutation_get_real_mouth_aperture(definition_index, (short)pitch_range_index, permutation->runtime_permutation_index, (short)playing_time));
		}
	}
}

void game_sound_set_mouth_aperture(long object_index, real mouth_aperture)
{
	if (game_looping_sound_data->valid && unit_try_and_get(object_index))
	{
		unit_set_mouth_aperture(object_index, mouth_aperture);
	}
}

bool game_sound_scripted_dialog_is_playing(void)
{
	return game_time_get() < game_sound_globals->scripted_dialog_stop_tick;
}

void game_sound_reset_scripted_dialog_timer(void)
{
	game_sound_globals->scripted_dialog_stop_tick = 0;
}

static void compute_combined_pas(void)
{
	structure_bsp *structure_bsp = global_structure_bsp_get();
	long user_index;

	csmemset(combined_pas, 0, BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count) * sizeof(unsigned long));

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (players_user_is_active(user_index))
		{
			observer_result const *camera = observer_get_camera(user_index);

			if (camera->location.cluster_index != NONE)
			{
				for (short cluster_index = 0; cluster_index < structure_bsp->clusters.count; cluster_index++)
				{
					if ((structure_bsp_get_cluster_encoded_sound_distance(structure_bsp, cluster_index, camera->location.cluster_index) & ~0x80) * 256.0f / 127.0f < 256.0f)
					{
						BIT_VECTOR_SET_FLAG(combined_pas, cluster_index, true);
					}
				}
			}
		}
	}
}

static byte location_potentially_audible(location *location)
{
	match_assert(THIS_FILE, 1062, location->cluster_index>=NONE && location->cluster_index<global_structure_bsp_get()->clusters.count);

	return location->cluster_index != NONE && BIT_VECTOR_TEST_FLAG(combined_pas, location->cluster_index) ? true : false;
}

void compute_sound_obstruction(long local_player_index, sound_source *source, real distance)
{
	observer_result const *camera = observer_get_camera(local_player_index);

	if (TEST_FLAG(source->flags, _sound_source_dont_obstruct_bit))
	{
		source->obstruction = 0.0f;
		source->occlusion = 0.0f;
	}
	else
	{
		collision_log_begin_user(THIS_FILE, 1081, _collision_user_sounds);

		source->obstruction = 0.6f;
		source->occlusion = 1.0f;

		match_assert(THIS_FILE, 1086, source->spatialization_mode==_sound_spatialization_mode_absolute);

		if (source->location.game_location.cluster_index != NONE && camera->location.cluster_index != NONE)
		{
			structure_bsp *structure_bsp = global_structure_bsp_get();
			unsigned char encoded_distance = structure_bsp_get_cluster_encoded_sound_distance(structure_bsp, camera->location.cluster_index, source->location.game_location.cluster_index);
			real path_distance = (encoded_distance & ~0x80) * 256.0f / 127.0f;

			if (path_distance < 256.0f)
			{
				if (BIT_VECTOR_TEST_FLAG(structure_bsp_get_cluster_pvs(global_structure_bsp_get(), camera->location.cluster_index), source->location.game_location.cluster_index))
				{
					real_vector3d listener_to_source;
					collision_result collision;

					source->obstruction = 0.45f;
					vector_from_points3d(&camera->position, &source->location.position, &listener_to_source);

					if (!collision_test_vector(_collision_test_environment_flags, &camera->position, &listener_to_source, NONE, &collision))
					{
						source->obstruction = 0.0f;
						source->occlusion = 0.0f;
					}
				}

				if (source->obstruction != 0.0f)
				{
					real total_distance = distance + path_distance;

					source->occlusion = total_distance < _real_epsilon ? 0.0f : 1.0f - distance / total_distance;
					source->occlusion = PIN(source->occlusion * 1.4f, 0.0f, 1.0f);
				}
			}
		}

		collision_log_end_user(THIS_FILE, 1127);
	}
}

static long scripted_looping_sound_get_sound_index(long definition_index)
{
	long sound_index;

	for (sound_index = data_next_index(game_looping_sound_data, NONE);
		sound_index != NONE;
		sound_index = data_next_index(game_looping_sound_data, sound_index))
	{
		game_looping_sound_datum *sound = game_looping_sound_get(sound_index);

		if (sound->definition_index == definition_index && TEST_FLAG(sound->flags, _game_looping_sound_scripted_bit))
		{
			break;
		}
	}

	for (long checked_sound_index = data_next_index(game_looping_sound_data, sound_index);
		checked_sound_index != NONE;
		checked_sound_index = data_next_index(game_looping_sound_data, checked_sound_index))
	{
		game_looping_sound_datum *sound = game_looping_sound_get(checked_sound_index);

		if (sound->definition_index == definition_index && TEST_FLAG(sound->flags, _game_looping_sound_scripted_bit))
		{
			match_warn(THIS_FILE, 1163, false);
			error(_error_silent, "multiple scripted instances of sound '%d'", tag_name_strip_path(tag_get_name(definition_index)));
		}
	}

	return sound_index;
}

static void scripted_looping_sound_reset_internal(long definition_index, long sound_index)
{
	long playing_sound_index = scripted_looping_sound_get_sound_index(definition_index);

	if (playing_sound_index != NONE)
	{
		game_looping_sound_datum *sound = game_looping_sound_get(playing_sound_index);

		if (sound->definition_index == definition_index)
		{
			SET_FLAG(sound->flags, _game_looping_sound_scripted_bit, false);
		}
	}

	if (sound_index != NONE)
	{
		game_looping_sound_datum *sound = game_looping_sound_get(sound_index);

		if (sound->definition_index == definition_index)
		{
			SET_FLAG(sound->flags, _game_looping_sound_scripted_bit, true);
		}
	}
}

static void scripted_looping_sound_stop_internal(long definition_index, unsigned char fixed_fadeout)
{
	if (definition_index != NONE)
	{
		long sound_index = scripted_looping_sound_get_sound_index(definition_index);

		if (sound_index != NONE)
		{
			game_looping_sound_datum *sound = game_looping_sound_get(sound_index);

			SET_FLAG(sound->flags, _game_looping_sound_scripted_bit, false);
			unattached_looping_sound_stop(sound_index);
			scripted_looping_sound_reset_internal(definition_index, NONE);

			if (fixed_fadeout)
			{
				SET_FLAG(sound->flags, _game_looping_sound_unattached_stop_fixed_fadeout_bit, true);
			}
		}
	}
}

static void scripted_music_stop_all(void)
{
	for (long sound_index = data_next_index(game_looping_sound_data, NONE);
		sound_index != NONE;
		sound_index = data_next_index(game_looping_sound_data, sound_index))
	{
		game_looping_sound_datum *sound = game_looping_sound_get(sound_index);

		if (sound->object_index == NONE && looping_sound_definition_is_music(sound->definition_index))
		{
			scripted_looping_sound_stop_internal(sound->definition_index, true);
		}
	}
}

static unsigned char looping_sound_definition_is_music(long definition_index)
{
	short track_index;
	looping_sound_definition *definition = looping_sound_definition_get(definition_index);

	for (track_index = 0; track_index < definition->tracks.count; track_index++)
	{
		looping_sound_track *track = TAG_BLOCK_GET_ELEMENT(&definition->tracks, track_index, looping_sound_track);

		if (track->loop_sound.index != NONE)
		{
			sound_definition *track_sound_definition = sound_definition_get(track->loop_sound.index);

			if (track_sound_definition->class_index == _sound_class_music)
			{
				return true;
			}
		}
	}

	return false;
}

static long sound_get_total_play_time(long definition_index)
{
	sound_definition *definition = sound_definition_get(definition_index);
	long ticks_per_second = cinematic_globals->cinematic_in_progress ? TICKS_PER_SECOND : TICKS_PER_SECOND;

	return definition->runtime_maximum_play_time * ticks_per_second / 1000;
}

static char impulse_sound_get_spatialization_mode(long definition_index, long owner_object_index, char default_spatialization)
{
	char spatialization_mode = default_spatialization;
	sound_definition *sound = sound_definition_get(definition_index);

	if (!TEST_FLAG(sound->flags, _sound_definition_always_spatialized_bit))
	{
		update_spatialization_if_first_person(owner_object_index, &spatialization_mode);
	}

	return spatialization_mode;
}

static char looping_sound_get_spatialization_mode(long definition_index, long owner_object_index, char default_spatialization)
{
	char spatialization_mode = default_spatialization;

	update_spatialization_if_first_person(owner_object_index, &spatialization_mode);

	return spatialization_mode;
}

static void update_spatialization_if_first_person(long owner_object_index, char *out_new_spatialization)
{
	bool spatialize_as_first_person = false;
	long user_index;

	match_assert(THIS_FILE, 1315, out_new_spatialization);

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (players_user_is_active(user_index) &&
			TEST_MASK(FLAG(director_get_perspective(user_index)), FLAG(_director_perspective_first_person) | FLAG(_director_perspective_third_person)))
		{
			long player_unit_index = players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;

			if (player_unit_index != NONE &&
				(object_owns_object(player_unit_index, owner_object_index) || object_owns_object(owner_object_index, player_unit_index)))
			{
				spatialize_as_first_person = true;
				break;
			}
		}
	}

	if (spatialize_as_first_person)
	{
		*out_new_spatialization = _sound_spatialization_mode_none;
	}
}

static long generate_controller_identifier(long game_looping_sound_index, long object_index)
{
	long identifier;

	if (object_index == NONE)
	{
		identifier = game_looping_sound_index ^ object_index;
	}
	else
	{
		identifier = object_index;
	}

	return identifier;
}
