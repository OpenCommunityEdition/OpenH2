#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "cutscene/cinematics.h"
#include "data_mining/data_mining.h"
#include "devices/device_machines.h"
#include "effects/effects.h"
#include "game/game_engine.h"
#include "game/game_engine_multiplayer_sounds.h"
#include "game/game_globals.h"
#include "game/game_portals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "main/main.h"
#include "main/main_screenshot.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/impacts.h"
#include "render/render_debug.h"
#include "render/render_weather.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "saved_games/game_state_procs.h"
#include "scenario/fog_definitions.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/game_sound_definitions.h"
#include "sound/game_sound_deterministic.h"
#include "sound/game_sound_player_effects.h"
#include "sound/looping_sound_manager.h"
#include "sound/platform_sound_effect_definitions.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_effect_manager.h"
#include "sound/sound_identifier_generator.h"
#include "sound/sound_manager.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_playback_controller.h"
#include "sound/sound_preferences.h"
#include "sound/sound_scenery.h"
#include "structures/structure_audibility.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/lipsync_animation.h"
#include "units/unit_scripting.h"
#include "units/units.h"
#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\game_sound.cpp"

enum e_game_looping_sound_flag
{
	_game_looping_sound_not_attachment_bit = 0,
	_game_looping_sound_unattached_stop_bit,
	_game_looping_sound_unattached_stop_fixed_fadeout_bit,
	_game_looping_sound_unattached_stop_immediate_fadeout_bit,
	_game_looping_sound_alternate_bit,
	_game_looping_sound_scripted_bit,
	_game_looping_sound_cinematic_music_bit,
	_game_looping_sound_dont_play_details_bit,
	_game_looping_sound_audible_last_frame_bit,
	_game_looping_sound_background_tracked_bit,
	_game_looping_sound_active_last_tick_bit,
	NUMBER_OF_GAME_LOOPING_SOUND_FLAGS,

	_game_looping_sound_stop_first_bit = _game_looping_sound_unattached_stop_bit,
	_game_looping_sound_stop_last_bit = _game_looping_sound_unattached_stop_immediate_fadeout_bit
};

enum e_game_looping_sound_type
{
	_game_looping_sound_unattached = 0,
	_game_looping_sound_on_object,
	_game_looping_sound_impact,
	_game_looping_sound_effect,
	_game_looping_sound_music,
	k_number_of_game_looping_sound_types
};

enum e_sound_attachment_extra_data_bit
{
	_sound_attachment_use_location_override_bit = 0,
	_sound_attachment_use_stereo_mix_bit,
	k_number_of_sound_attachment_extra_data_bits
};

enum e_looping_sound_fadeout_type
{
	_looping_sound_fadeout_none = 0,
	_looping_sound_fadeout_fixed,
	_looping_sound_fadeout_immediate,
	k_number_of_looping_sound_fadeout_types
};

enum
{
	k_game_sound_maximum_scripted_sounds = 16,
	k_game_sound_maximum_portals = 128,
	k_scripted_dialog_tick_pad = 20
};

/* The type of a playback designator is in its two high bits, the index is in the others. */
enum e_game_sound_platform_playback_type
{
	_game_sound_platform_playback_tag = 0,
	_game_sound_platform_playback_global,
	_game_sound_platform_playback_scenario,
	_game_sound_platform_playback_suppress,
	k_number_of_game_sound_platform_playback_types
};

enum
{
	k_maximum_game_looping_sounds = 1024,
	k_number_of_background_sound_meters = 5,
	k_number_of_reverb_meters = 5,
	k_default_speaker_filter_frequency = 8000
};

enum
{
	_background_sound_primary = 0,
	_background_sound_secondary,
	_background_sound_fog,
	k_number_of_background_sounds_per_user,

	_background_sound_meter_active_cluster = k_number_of_background_sounds_per_user,
	_background_sound_meter_weather
};

enum
{
	k_spatialized_game_looping_sound_types = FLAG(_game_looping_sound_on_object) | FLAG(_game_looping_sound_impact) | FLAG(_game_looping_sound_effect)
};

enum
{
	k_maximum_tracked_background_sounds = 2,
	k_maximum_background_sound_palette_entries = 64,
	k_maximum_sound_environment_palette_entries = 64
};

enum
{
	k_platform_playback_index_bits = 30,
	k_platform_playback_index_mask = MASK(k_platform_playback_index_bits),
	k_platform_playback_type_mask = ~k_platform_playback_index_mask
};

/* Clusters that are further away than this cannot be heard. */
static real const k_maximum_cluster_distance = 256.0f;

/* ---------- macros */

#define game_looping_sound_get(game_looping_sound_index) (DATUM_GET(game_looping_sound_data, (game_looping_sound_index), game_looping_sound_datum))

/* ---------- types */

struct s_sound_attachment_data
{
	c_enum<long, byte, 0, 255> node_index;
	c_flags<e_sound_attachment_extra_data_bit, byte, k_number_of_sound_attachment_extra_data_bits> extra_data_flags;
	short unused_short;
	real_point3d local_position;
	real_vector3d local_forward;
	s_sound_stereo_mix_definition stereo_mix;
	long original_weapon_owner_object_index;
};

struct s_game_sound_impulse_internal_parameters
{
	s_sound_source source;
	long playback_designator;
	long object_index;
	s_sound_tracker const *tracker;
	s_sound_attachment_data const *attachment_data;
	s_game_sound_deterministic_permutation const *deterministic_permutation;
};

struct game_looping_sound_datum
{
	bool is_attached_to_object() const
	{
		return type == _game_looping_sound_on_object;
	}

	long get_unattached_background_sound_palette_index() const
	{
		return type == _game_looping_sound_unattached ? unattached.background_sound_palette_index : NONE;
	}

	long get_unattached_background_sound_structure_bsp_index() const
	{
		return type == _game_looping_sound_unattached ? unattached.structure_bsp_index : NONE;
	}

	long get_unattached_cluster_index() const
	{
		return type == _game_looping_sound_unattached ? unattached.cluster_index : NONE;
	}

	real_decibel get_additional_gain_db() const
	{
		return type == _game_looping_sound_unattached ? unattached.additional_gain_db : k_maximum_sound_gain_db;
	}

	long get_music_stop_tick() const
	{
		return type == _game_looping_sound_music ? music.stop_tick : NONE;
	}

	long get_object_index() const
	{
		return is_attached_to_object() ? object.object_index : NONE;
	}

	string_id get_object_attachment_marker_id() const
	{
		string_id marker_id = _string_id_empty_string;

		if (is_attached_to_object() && object_attachment_index != NONE)
		{
			marker_id = object_get_attachment_marker_name(get_object_index(), object_attachment_index);
		}

		return marker_id;
	}

	short identifier;
	c_enum<e_game_looping_sound_state, char, _game_looping_sound_starting, k_number_of_game_looping_sound_states> state;
	c_enum<e_game_looping_sound_type, char, _game_looping_sound_unattached, k_number_of_game_looping_sound_types> type;
	c_flags_no_init<e_game_looping_sound_flag, unsigned short, NUMBER_OF_GAME_LOOPING_SOUND_FLAGS> flags;
	short object_attachment_index;
	real scale;
	long definition_index;
	long remastered_looping_sound_index;
	long original_looping_sound_index;
	union
	{
		struct
		{
			long object_index;
			string_id object_function_reference;
		} object;

		struct
		{
			real_decibel additional_gain_db;
			c_enum<long, char, NONE, k_maximum_background_sound_palette_entries> background_sound_palette_index;
			char structure_bsp_index;
			short cluster_index;
		} unattached;

		struct
		{
			long stop_tick;
		} music;

		struct
		{
			long impact_index;
		} impact;

		struct
		{
			long effect_index;
		} effect;
	};
};

struct s_game_sound_impulse_datum
{
	long sound_definition_index;
	long start_time;
	union
	{
		long sound_impulse_index;
		long attached_to_object_index;
	};
	s_game_sound_deterministic_permutation deterministic_permutation;
	bool fake_cinematic_lipsync;
};

struct s_game_sound_listener
{
	long cluster_loop_index;
	long active_fog_definition_index;
};

struct s_game_sound_globals
{
	c_static_array<s_game_sound_listener, k_number_of_users> listeners;
	long scripted_dialog_stop_tick;
	long dialog_ducker_stop_tick;
	c_static_array<unsigned short, k_game_sound_maximum_portals> portal_occlusions;
	c_static_array<s_game_sound_impulse_datum, k_game_sound_maximum_scripted_sounds> scripted_impulses;
	s_sound_global_environment_parameters global_environment_parameters;
	bool allow_details_in_cinematics;
	bool suppress_ambience_update_on_revert;
};

struct s_cluster_reference
{
	long cluster_index;
};

/* How loud a background sound is inside its clusters, at their portals and outside. */
struct s_cluster_scales
{
	real interior_scale;
	real portal_scale;
	real exterior_scale;
};

/* A background sound of the clusters around the listener. */
struct s_tracked_background_sound
{
	real distance;
	s_cluster_scales scales;
	long palette_index;
	long background_sound_index;
	s_cluster_reference cluster_reference;
	real loop_scale;
	real_decibel gain_db;
	bool use_alternate_track;
};

/* A background sound that should be playing. */
struct s_active_background_sound
{
	long definition_index;
	real scale;
	real max_gain_speed;
	real_decibel gain_db;
	long background_sound_type;
	s_cluster_reference cluster_reference;
	long palette_index;
	bool play_details;
	bool use_alternate_track;
};

template<typename t_palette_entry, tag_reference t_palette_entry::*k_reference, tag_block structure_bsp::*k_palette>
class c_game_sound_structure_palette_helper
{
public:
	static long get_reference_index(structure_bsp *structure, long palette_index)
	{
		match_assert(THIS_FILE, 378, structure);

		long reference_index = NONE;
		if (palette_index != NONE)
		{
			t_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&(structure->*k_palette), palette_index, t_palette_entry);

			match_assert(THIS_FILE, 384, palette_entry);
			reference_index = (palette_entry->*k_reference).index;
		}

		return reference_index;
	}
};

typedef c_game_sound_structure_palette_helper<structure_background_sound_palette_entry, &structure_background_sound_palette_entry::background_sound, &structure_bsp::background_sound_palette> c_background_sound_palette;
typedef c_game_sound_structure_palette_helper<structure_background_sound_palette_entry, &structure_background_sound_palette_entry::active_cluster_sound, &structure_bsp::background_sound_palette> c_active_cluster_sound_palette;
typedef c_game_sound_structure_palette_helper<structure_sound_environment_palette_entry, &structure_sound_environment_palette_entry::sound_environment, &structure_bsp::sound_environment_palette> c_sound_environment_palette;

/* ---------- prototypes */

sound_class_definition const *sound_class_get(sound_definition const *definition);

static bool sound_definition_link_to_owner(long definition_index, long object_index);
static void object_impulse_sound_initialize_attachment_data(long definition_index, long object_index, short node_index, real_point3d const *position, real_vector3d const *forward, s_sound_attachment_data *out_attachment_data);
static long object_impulse_sound_new_internal(long object_index, long definition_index, e_sound_spatialization_mode spatialization_mode, s_sound_attachment_data const *attachment_data, s_sound_tracker const *tracker, real scale, long playback_designator, s_game_sound_deterministic_permutation const *deterministic_permutation);
static void scripted_sound_new_internal(long definition_index, long source_object_index, real scale, real_decibel positional_gain, real_decibel first_person_gain, string_id playback_label, real *out_play_time_seconds);
static long scripted_sound_create_internal(long definition_index);
static long game_sound_impulse_new_internal(long definition_index, s_game_sound_impulse_internal_parameters *internal_impulse_parameters);
long scripted_sound_find_internal(long definition_index);
static inline s_game_sound_listener *get_game_sound_listener(long user_index);
static real game_sound_distance_to_portal(structure_bsp *structure, cluster_portal const *portal, real_point3d const *point);
static void game_sound_update_listeners(real dt);
static void game_sound_play_fog_event(long fog_definition_index, e_fog_sound_event fog_event);
static void game_sound_calculate_azimuth_image(s_sound_listener const *listener, real_point3d const *reference_point, structure_bsp *structure, long cluster_index, long portal_index, real cutoff_distance, bool inside_image, s_sound_azimuth_image *out_azimuth_image);
static bool track_scripted_impulse_sound(long object_index, long definition_index, s_sound_attachment_data const *attachment_data, s_sound_source *source);
static bool track_object_impulse_sound(long object_index, long definition_index, s_sound_attachment_data const *attachment_data, s_sound_source *source);
void object_impulse_playing_in_channel(long object_index, long sound_definition_index, long sound_datum_index, void *update_data);
void notify_object_impulse_sound(long object_index, s_sound_attachment_data const *attachment_data, long sound_definition_index, long range_index, s_sound_permutation const *playing_permutation, real estimated_seconds_played);
bool update_impulse_sound_output(long unused_object_index, long definition_index, s_sound_attachment_data const *attachment_data, s_sound_output_parameters *in_out_output_parameters);
static void on_stop_object_impulse_sound(long object_index, long sound_datum_index, e_sound_event_stop_reason reason);
void on_stop_scripted_impulse_sound(long object_index, long sound_datum_index, e_sound_event_stop_reason reason);
bool are_sound_attachments_equivalent(s_sound_attachment_data const *lhs_attachment, s_sound_attachment_data const *rhs_attachment);
static bool object_identifiers_are_equal(long lhs_identifier, void const *lhs_track_data, long rhs_identifier, void const *rhs_track_data);
static word quantize_occlusion(real occlusion);
static real dequantize_occlusion(word quantized_occlusion);
static e_game_sound_platform_playback_type playback_type_from_designator(long playback_designator);
static long playback_index_from_designator(long playback_designator);
long scripted_looping_sound_get_sound_index(long definition_index);
void scripted_looping_sound_reset_internal(long definition_index, long sound_index);
static char impulse_sound_get_spatialization_mode(long definition_index, long owner_object_index, char default_spatialization, long *out_optional_user_index);
static void update_spatialization_if_first_person(long owner_object_index, char *in_out_new_spatialization, long *out_optional_user_index);
static long playback_designator_from_type_and_index(e_game_sound_platform_playback_type type, long index);
static long sound_effect_collection_find_playback(long sound_effect_collection_index, string_id name);
static void verify_looping_sound(long definition_index);
static real background_sound_palette_get_max_speed(long palette_index, real dt);
static real sound_environment_palette_get_max_speed(long palette_index);
static bool game_sound_distance_compare(long inA, long inB, void const *distance_array);
template<
	short structure_cluster::*palette_index,
	short structure_cluster::*sound_cluster_index,
	tag_block structure_bsp::*palette,
	tag_block structure_bsp::*sound_clusters,
	typename t_palette_entry,
	tag_reference t_palette_entry::*reference,
	long k_maximum_palette_count,
	long k_maximum_attribute_count>
void game_sound_find_cluster_attributes(
	structure_bsp *structure,
	long starting_cluster_index,
	real_point3d const *position,
	real default_cutoff_distance,
	c_static_array<long, k_maximum_attribute_count> *out_palette_indices,
	c_static_array<real_decibel, k_maximum_attribute_count> *out_gains_db,
	c_static_array<long, k_maximum_attribute_count> *out_portal_indices,
	c_static_array<long, k_maximum_attribute_count> *out_cluster_indices,
	long *out_attribute_count);

/* ---------- globals */

s_game_sound_globals *game_sound_globals;
s_data_array *game_looping_sound_data;

bool debug_sound_environment;
bool debug_sound_impulse_time;
bool background_sound_meter_display;
bool g_use_dynamic_object_obstruction;

c_static_flags<MAXIMUM_CLUSTERS_PER_STRUCTURE> g_combined_pas;

s_status_line background_sound_meters[k_number_of_background_sound_meters];
s_status_line reverb_meters[k_number_of_reverb_meters];

static s_sound_tracker const g_object_sound_tracker =
{
	(bool (*)(long, long, void const *, s_sound_source *))track_object_impulse_sound,
	object_impulse_playing_in_channel,
	(void (*)(long, void const *, long, long, s_sound_permutation const *, real))notify_object_impulse_sound,
	NULL,
	on_stop_object_impulse_sound,
	NULL,
	(bool (*)(void const *, void const *))are_sound_attachments_equivalent,
	NULL
};

static s_sound_tracker const g_weapon_sound_tracker =
{
	(bool (*)(long, long, void const *, s_sound_source *))track_object_impulse_sound,
	object_impulse_playing_in_channel,
	(void (*)(long, void const *, long, long, s_sound_permutation const *, real))notify_object_impulse_sound,
	NULL,
	on_stop_object_impulse_sound,
	NULL,
	(bool (*)(void const *, void const *))are_sound_attachments_equivalent,
	object_identifiers_are_equal
};

static s_sound_tracker const g_scripted_sound_tracker =
{
	(bool (*)(long, long, void const *, s_sound_source *))track_scripted_impulse_sound,
	object_impulse_playing_in_channel,
	(void (*)(long, void const *, long, long, s_sound_permutation const *, real))notify_object_impulse_sound,
	(bool (*)(long, long, void const *, s_sound_output_parameters *))update_impulse_sound_output,
	on_stop_scripted_impulse_sound,
	NULL,
	NULL,
	NULL
};

static s_sound_tracker const g_first_person_sound_tracker =
{
	(bool (*)(long, long, void const *, s_sound_source *))track_scripted_impulse_sound,
	object_impulse_playing_in_channel,
	(void (*)(long, void const *, long, long, s_sound_permutation const *, real))notify_object_impulse_sound,
	(bool (*)(long, long, void const *, s_sound_output_parameters *))update_impulse_sound_output,
	on_stop_object_impulse_sound,
	NULL,
	NULL,
	NULL
};

static s_sound_tracker const g_multiplayer_announcer_sound_tracker =
{
	NULL,
	NULL,
	NULL,
	NULL,
	game_engine_on_announcer_sound_stop_proc,
	NULL,
	NULL,
	NULL
};

char const *k_background_sound_type_names[k_number_of_background_sounds_per_user] =
{
	"primary",
	"secondary",
	"fog"
};

/* ---------- code */

static e_game_sound_platform_playback_type playback_type_from_designator(long playback_designator)
{
	return (e_game_sound_platform_playback_type)(((unsigned long)playback_designator & k_platform_playback_type_mask) >> k_platform_playback_index_bits);
}

static long playback_index_from_designator(long playback_designator)
{
	return playback_designator & k_platform_playback_index_mask;
}

static long playback_designator_from_type_and_index(e_game_sound_platform_playback_type type, long index)
{
	return (index & k_platform_playback_index_mask) | ((type << k_platform_playback_index_bits) & k_platform_playback_type_mask);
}

static inline s_game_sound_listener *get_game_sound_listener(long user_index)
{
	match_assert(THIS_FILE, 433, IN_RANGE(user_index, 0, k_number_of_users-1));

	return &game_sound_globals->listeners[user_index];
}

void game_sound_initialize_for_new_structure_bsp(void)
{
	if (game_sound_globals)
	{
		game_sound_update_listeners(0.0f);
		game_sound_globals->portal_occlusions.set_all(quantize_occlusion(0.0f));
	}
}

void game_sound_reset_at_round_finish(void)
{
	if (game_engine_running())
	{
		sound_stop_all_impulse();
	}
}

void game_sound_disable_at_game_finish(void)
{
	if (game_engine_running())
	{
		sound_class_set_gain("", 0.0f, 1.0f);
		sound_class_set_gain("ambient_nature", 0.2f, 1.0f);
		sound_class_set_gain("ambient_machinery", 0.2f, 1.0f);
		sound_class_set_gain("ambient_computers", 0.2f, 1.0f);
	}
}

unsigned long game_sound_quantize_normal3d(real_vector3d const *normal)
{
	unsigned long result =
		(quantize_real(PIN(normal->k, -1.0f, 1.0f), -1.0f, 1.0f, 10, false) << 22) |
		(quantize_real(PIN(normal->j, -1.0f, 1.0f), -1.0f, 1.0f, 11, false) << 11) |
		quantize_real(PIN(normal->i, -1.0f, 1.0f), -1.0f, 1.0f, 11, false);

	return result;
}

real_vector3d *game_sound_dequantize_normal3d(unsigned long quantized_normal, real_vector3d *out_normal)
{
	match_assert(THIS_FILE, 860, out_normal);

	out_normal->i = dequantize_real(quantized_normal & MASK(11), -1.0f, 1.0f, 11, false);
	out_normal->j = dequantize_real((quantized_normal >> 11) & MASK(11), -1.0f, 1.0f, 11, false);
	out_normal->k = dequantize_real((quantized_normal >> 22) & MASK(10), -1.0f, 1.0f, 10, false);
	normalize3d(out_normal);

	return out_normal;
}

long game_looping_sound_attachment_new(long object_index, long definition_index, long attachment_index, string_id object_function_reference)
{
	long sound_index = NONE;

	if (definition_index != NONE)
	{
		sound_index = datum_new(game_looping_sound_data);

		if (sound_index != NONE)
		{
			game_looping_sound_datum *sound = game_looping_sound_get(sound_index);

			sound->definition_index = definition_index;
			sound->state = _game_looping_sound_inactive;
			sound->flags.clear();
			sound->flags.set(_game_looping_sound_audible_last_frame_bit, true);

			if (object_index != NONE)
			{
				sound->type = _game_looping_sound_on_object;
				sound->object.object_index = object_index;
				sound->object.object_function_reference = object_function_reference;
				sound->object_attachment_index = (short)attachment_index;
			}
			else
			{
				match_assert(THIS_FILE, 900, attachment_index==NONE);

				sound->object_attachment_index = NONE;
				sound->type = _game_looping_sound_unattached;
				sound->unattached.additional_gain_db = k_maximum_sound_gain_db;
				sound->unattached.background_sound_palette_index = NONE;
				sound->unattached.cluster_index = NONE;
			}
		}
	}

	return sound_index;
}

c_game_sound_impulse_parameters::c_game_sound_impulse_parameters(long definition_index, real scale) :
	m_playback_label(_string_id_invalid),
	m_definition_index(definition_index),
	m_scale(scale),
	m_deterministic_permutation(NULL)
{
	match_assert(THIS_FILE, 955, IN_RANGE(scale, 0.0f, 1.0f));
}

static bool sound_definition_link_to_owner(long definition_index, long object_index)
{
	bool link_weapon_to_owner = false;

	if (definition_index != NONE &&
		TEST_BIT(match_assert_return(THIS_FILE, 966, sound_definition_get(definition_index))->flags, _sound_definition_link_count_to_controlling_unit_bit) &&
		object_index != NONE &&
		TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_weapon))
	{
		link_weapon_to_owner = true;
	}

	return link_weapon_to_owner;
}

s_sound_tracker const *object_get_sound_tracker(long definition_index, long object_index)
{
	return sound_definition_link_to_owner(definition_index, object_index) ? &g_weapon_sound_tracker : &g_object_sound_tracker;
}

long object_impulse_sound_new(long object_index, long definition_index, short node_index, real_point3d const *position, real_vector3d const *forward, real scale)
{
	s_sound_attachment_data attachment_data;

	object_impulse_sound_initialize_attachment_data(definition_index, object_index, node_index, position, forward, &attachment_data);

	return object_impulse_sound_new_internal(
		object_index,
		definition_index,
		_sound_spatialization_mode_absolute,
		&attachment_data,
		object_get_sound_tracker(definition_index, object_index),
		scale,
		NONE,
		NULL);
}

long c_game_sound_impulse_parameters::submit_attached_sound(long object_index, short node_index, real_point3d const *position, real_vector3d const *forward)
{
	long sound_index = NONE;
	s_sound_attachment_data attachment_data;
	s_game_sound_impulse_internal_parameters impulse_parameters;
	char default_spatialization_mode = _sound_spatialization_mode_absolute;

	update_spatialization_if_first_person(object_index, &default_spatialization_mode, NULL);
	object_impulse_sound_initialize_attachment_data(m_definition_index, object_index, node_index, position, forward, &attachment_data);

	impulse_parameters.source.volume_type = _sound_volume_sphere;
	impulse_parameters.source.flags.clear();
	impulse_parameters.source.spatialization_mode = default_spatialization_mode;
	impulse_parameters.source.default_spatialization_mode = default_spatialization_mode;
	impulse_parameters.source.gain_db = k_maximum_sound_gain_db;
	scenario_location_clear(&impulse_parameters.source.location.game_location);
	impulse_parameters.source.scale = m_scale;
	impulse_parameters.deterministic_permutation = m_deterministic_permutation;

	if (track_object_impulse_sound(object_index, m_definition_index, &attachment_data, &impulse_parameters.source))
	{
		impulse_parameters.object_index = object_index;
		impulse_parameters.attachment_data = &attachment_data;
		impulse_parameters.playback_designator = game_sound_find_platform_playback_by_label(m_playback_label);
		impulse_parameters.tracker = object_get_sound_tracker(m_definition_index, object_index);
		sound_index = game_sound_impulse_new_internal(m_definition_index, &impulse_parameters);
	}

	return sound_index;
}

long c_game_sound_impulse_parameters::submit_attached_sound_from_marker(long object_index, string_id marker_label)
{
	object_marker marker;
	long game_sound_index = NONE;

	object_get_markers_by_string_id(object_index, marker_label, &marker, 1);
	game_sound_index = submit_attached_sound(object_index, marker.node_index, &marker.node_matrix.position, &marker.node_matrix.forward);

	return game_sound_index;
}

long c_game_sound_impulse_parameters::submit_unattached_object_sound(long object_index, string_id marker_label)
{
	match_assert(THIS_FILE, 1065, !m_deterministic_permutation);

	object_marker marker;
	s_sound_location sound_location;

	object_get_markers_by_string_id(object_index, marker_label, &marker, 1);

	sound_location.position = marker.matrix.position;
	sound_location.quantized_forward = game_sound_quantize_normal3d(&marker.matrix.forward);
	sound_location.translational_velocity = *global_zero_vector3d;
	object_get_location(object_index, &sound_location.game_location);

	return object_unattached_impulse_sound_new(object_index, m_definition_index, &sound_location, m_scale);
}

static void object_impulse_sound_initialize_attachment_data(long definition_index, long object_index, short node_index, real_point3d const *position, real_vector3d const *forward, s_sound_attachment_data *out_attachment_data)
{
	match_assert(THIS_FILE, 1084, position && forward);

	out_attachment_data->local_position = *position;
	out_attachment_data->local_forward = *forward;

	if (node_index != NONE)
	{
		out_attachment_data->node_index = node_index;
	}
	else
	{
		out_attachment_data->node_index = 0;
	}

	out_attachment_data->original_weapon_owner_object_index = NONE;

	if (object_index != NONE && sound_definition_link_to_owner(definition_index, object_index))
	{
		if (TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_weapon))
		{
			weapon_datum *weapon = weapon_get(object_index);

			if (weapon->item.flags.test(_item_in_unit_inventory_bit) && weapon->item.inventory_unit_index != NONE)
			{
				out_attachment_data->original_weapon_owner_object_index = weapon->item.inventory_unit_index;
			}
		}
	}
}

static long object_impulse_sound_new_internal(long object_index, long definition_index, e_sound_spatialization_mode spatialization_mode, s_sound_attachment_data const *attachment_data, s_sound_tracker const *tracker, real scale, long playback_designator, s_game_sound_deterministic_permutation const *deterministic_permutation)
{
	match_assert(THIS_FILE, 1129, attachment_data);
	match_assert(THIS_FILE, 1130, tracker);

	s_game_sound_impulse_internal_parameters impulse_parameters;
	long sound_index = NONE;

	match_assert(THIS_FILE, 1136, scale>=0.f && scale<=1.f);
	match_assert(THIS_FILE, 1137, tracker);
	match_assert(THIS_FILE, 1138, tracker->track_proc);

	char default_spatialization_mode = (char)spatialization_mode;

	update_spatialization_if_first_person(object_index, &default_spatialization_mode, NULL);

	impulse_parameters.source.volume_type = _sound_volume_sphere;
	impulse_parameters.source.flags.clear();
	impulse_parameters.source.spatialization_mode = default_spatialization_mode;
	impulse_parameters.source.default_spatialization_mode = default_spatialization_mode;
	impulse_parameters.source.gain_db = k_maximum_sound_gain_db;
	scenario_location_clear(&impulse_parameters.source.location.game_location);
	impulse_parameters.source.scale = scale;
	impulse_parameters.deterministic_permutation = deterministic_permutation;

	if (tracker->track_proc(object_index, definition_index, attachment_data, &impulse_parameters.source))
	{
		impulse_parameters.object_index = object_index;
		impulse_parameters.attachment_data = attachment_data;
		impulse_parameters.playback_designator = playback_designator;
		impulse_parameters.tracker = tracker;
		sound_index = game_sound_impulse_new_internal(definition_index, &impulse_parameters);
	}

	return sound_index;
}

long object_unattached_impulse_sound_new(long object_index, long definition_index, s_sound_location const *location, real scale)
{
	match_assert(THIS_FILE, 1178, location);

	long sound_index = NONE;
	long user_index = NONE;
	bool use_absolute = true;

	if (object_index != NONE)
	{
		use_absolute = impulse_sound_get_spatialization_mode(definition_index, object_index, _sound_spatialization_mode_absolute, &user_index) == _sound_spatialization_mode_absolute;

		if (!use_absolute && user_index != NONE)
		{
			s_sound_listener const *listener = sound_manager_get_listener(user_index);

			use_absolute = !listener->valid;
		}
	}

	if (use_absolute)
	{
		sound_index = unattached_impulse_sound_new(definition_index, location, scale);
	}
	else
	{
		s_sound_attachment_data attachment_data;

		object_impulse_sound_initialize_attachment_data(definition_index, object_index, NONE, global_origin3d, global_forward3d, &attachment_data);

		s_sound_globals_definition *sound_globals = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), sound_globals, 0, s_sound_globals_definition);

		match_assert(THIS_FILE, 1224, sound_globals);

		if (sound_globals->sound_mix_reference.index != NONE)
		{
			s_sound_mix_configuration_definition *mix = (s_sound_mix_configuration_definition *)tag_get(SOUND_MIX_DEFINITION_TAG, sound_globals->sound_mix_reference.index);
			s_sound_listener const *listener = sound_manager_get_listener(user_index);

			match_assert(THIS_FILE, 1230, listener->valid);

			real_plane3d listener_left_right_plane;
			real distance;

			plane3d_from_point_and_normal(&listener_left_right_plane, &listener->matrix.position, &listener->matrix.left);
			distance = plane3d_distance_to_point(&listener_left_right_plane, &location->position);

			if ((real)fabs(distance) <= 0.01f)
			{
				attachment_data.stereo_mix = mix->first_person_mix.middle_mix;
			}
			else if (distance > 0.0f)
			{
				attachment_data.stereo_mix = mix->first_person_mix.left_side_mix;
			}
			else
			{
				attachment_data.stereo_mix = mix->first_person_mix.right_side_mix;
			}

			attachment_data.extra_data_flags.set(_sound_attachment_use_stereo_mix_bit, true);
		}

		sound_index = object_impulse_sound_new_internal(
			object_index,
			definition_index,
			_sound_spatialization_mode_none,
			&attachment_data,
			&g_first_person_sound_tracker,
			scale,
			NONE,
			NULL);
	}

	return sound_index;
}

long unattached_impulse_sound_new(long definition_index, s_sound_location const *location, real scale)
{
	s_game_sound_impulse_internal_parameters impulse_parameters;

	match_assert(THIS_FILE, 1266, location);
	match_assert(THIS_FILE, 1267, scale>=0.f && scale<=1.f);

	impulse_parameters.source.volume_type = _sound_volume_sphere;
	impulse_parameters.source.flags.clear();
	impulse_parameters.source.location = *location;
	impulse_parameters.source.scale = scale;
	impulse_parameters.source.spatialization_mode = _sound_spatialization_mode_absolute;
	impulse_parameters.source.default_spatialization_mode = _sound_spatialization_mode_absolute;
	impulse_parameters.source.gain_db = k_maximum_sound_gain_db;
	impulse_parameters.object_index = NONE;
	impulse_parameters.playback_designator = NONE;
	impulse_parameters.attachment_data = NULL;
	impulse_parameters.tracker = NULL;
	impulse_parameters.deterministic_permutation = NULL;

	return game_sound_impulse_new_internal(definition_index, &impulse_parameters);
}

long c_game_sound_impulse_parameters::submit_unattached_sound(s_sound_location const *location)
{
	s_game_sound_impulse_internal_parameters impulse_parameters;

	match_assert(THIS_FILE, 1291, location);

	impulse_parameters.source.volume_type = _sound_volume_sphere;
	impulse_parameters.source.flags.clear();
	impulse_parameters.source.location = *location;
	impulse_parameters.source.scale = m_scale;
	impulse_parameters.source.spatialization_mode = _sound_spatialization_mode_absolute;
	impulse_parameters.source.default_spatialization_mode = _sound_spatialization_mode_absolute;
	impulse_parameters.source.gain_db = k_maximum_sound_gain_db;
	impulse_parameters.object_index = NONE;
	impulse_parameters.playback_designator = game_sound_find_platform_playback_by_label(m_playback_label);
	impulse_parameters.attachment_data = NULL;
	impulse_parameters.tracker = NULL;
	impulse_parameters.deterministic_permutation = NULL;

	return game_sound_impulse_new_internal(m_definition_index, &impulse_parameters);
}

long unspatialized_impulse_sound_new(long definition_index, real scale)
{
	s_game_sound_impulse_internal_parameters impulse_parameters;

	match_assert(THIS_FILE, 1317, scale>=0.f && scale<=1.f);

	impulse_parameters.source.volume_type = _sound_volume_sphere;
	impulse_parameters.source.flags.clear();
	impulse_parameters.source.spatialization_mode = _sound_spatialization_mode_none;
	impulse_parameters.source.default_spatialization_mode = _sound_spatialization_mode_none;
	impulse_parameters.source.scale = scale;
	impulse_parameters.source.gain_db = k_maximum_sound_gain_db;
	impulse_parameters.object_index = NONE;
	impulse_parameters.playback_designator = NONE;
	impulse_parameters.attachment_data = NULL;
	impulse_parameters.tracker = NULL;
	impulse_parameters.deterministic_permutation = NULL;

	return game_sound_impulse_new_internal(definition_index, &impulse_parameters);
}

long multiplayer_announcer_sound_impulse_new(long definition_index, real scale)
{
	s_game_sound_impulse_internal_parameters impulse_parameters;

	match_assert(THIS_FILE, 1341, scale>=0.f && scale<=1.f);

	impulse_parameters.source.volume_type = _sound_volume_sphere;
	impulse_parameters.source.flags.clear();
	impulse_parameters.source.spatialization_mode = _sound_spatialization_mode_none;
	impulse_parameters.source.default_spatialization_mode = _sound_spatialization_mode_none;
	impulse_parameters.source.scale = scale;
	impulse_parameters.source.gain_db = k_maximum_sound_gain_db;
	impulse_parameters.object_index = NONE;
	impulse_parameters.playback_designator = NONE;
	impulse_parameters.attachment_data = NULL;
	impulse_parameters.tracker = &g_multiplayer_announcer_sound_tracker;
	impulse_parameters.deterministic_permutation = NULL;

	return game_sound_impulse_new_internal(definition_index, &impulse_parameters);
}

long c_game_sound_impulse_parameters::submit_unspatialized_sound()
{
	s_game_sound_impulse_internal_parameters impulse_parameters;

	impulse_parameters.source.volume_type = _sound_volume_sphere;
	impulse_parameters.source.flags.clear();
	impulse_parameters.source.spatialization_mode = _sound_spatialization_mode_none;
	impulse_parameters.source.default_spatialization_mode = _sound_spatialization_mode_none;
	impulse_parameters.source.scale = m_scale;
	impulse_parameters.source.gain_db = k_maximum_sound_gain_db;
	impulse_parameters.object_index = NONE;
	impulse_parameters.playback_designator = game_sound_find_platform_playback_by_label(m_playback_label);
	impulse_parameters.attachment_data = NULL;
	impulse_parameters.tracker = NULL;
	impulse_parameters.deterministic_permutation = NULL;

	return game_sound_impulse_new_internal(m_definition_index, &impulse_parameters);
}

bool projectile_flyby_sound_try_new(long user_index, long owner_player_index, long definition_index, real_point3d const *projectile_position, real_vector3d const *travel_distance, location const *projectile_location)
{
	match_assert(THIS_FILE, 1387, projectile_position);
	match_assert(THIS_FILE, 1388, travel_distance);
	match_assert(THIS_FILE, 1389, projectile_location);
	match_assert(THIS_FILE, 1390, definition_index!=NONE);

	bool success = false;
	s_sound_listener const *listener = sound_manager_get_listener(user_index);

	if (listener->valid &&
		(!first_person_spatialization(user_index) || owner_player_index != player_index_from_user_index(user_index)))
	{
		real_point3d const *first_person_position = &listener->matrix.position;
		real_vector3d ps;
		real_vector3d perp;
		real_vector3d parallel;
		real maximum_distance = sound_definition_get_maximum_distance(definition_index);
		real dot;

		vector_from_points3d(projectile_position, first_person_position, &ps);
		component_vectors_from_direction3d(&ps, travel_distance, &parallel, &perp);
		dot = dot_product3d(&parallel, travel_distance);

		if (dot >= 0.0f && dot < magnitude_squared3d(travel_distance))
		{
			real distance_squared = magnitude_squared3d(&perp);

			if (distance_squared < maximum_distance * maximum_distance)
			{
				s_sound_location sound_location;
				real_vector3d forward;

				point_from_line3d(first_person_position, &perp, -square_root(distance_squared), &sound_location.position);
				forward = *travel_distance;
				normalize3d(&forward);
				sound_location.quantized_forward = game_sound_quantize_normal3d(&forward);
				sound_location.translational_velocity = *global_zero_vector3d;
				sound_location.game_location = *projectile_location;
				unattached_impulse_sound_new(definition_index, &sound_location, 1.0f);

				success = true;
			}
		}
	}

	return success;
}

void scripted_sound_trigger(long definition_index, long source_object_index, real scale, long count)
{
	while (count--)
	{
		c_game_sound_impulse_parameters triggered_impulse(definition_index, scale);

		if (source_object_index != NONE)
		{
			triggered_impulse.submit_attached_sound_from_marker(source_object_index, _string_id_empty_string);
		}
		else
		{
			triggered_impulse.submit_unspatialized_sound();
		}
	}
}

void scripted_sound_new(long definition_index, long source_object_index, real scale)
{
	if (campaign_cinematic_in_progress() && !main_cinematic_sound_sync_completed())
	{
		main_cinematic_sound_sync_begin();
	}

	scripted_sound_new_internal(definition_index, source_object_index, scale, k_maximum_sound_gain_db, k_maximum_sound_gain_db, _string_id_invalid, NULL);
}

void scripted_sound_new_3d(long definition_index, real azimuth, real scale)
{
	s_sound_listener const *listener = sound_manager_get_listener(players_first_active_user());

	if (listener->valid)
	{
		s_sound_location location;
		real_vector3d relative_position;

		vector3d_from_angle(&relative_position, k_degrees_to_radians * azimuth);
		scale_vector3d(&relative_position, sound_definition_get_minimum_distance(definition_index), &relative_position);
		matrix4x3_transform_point(&listener->matrix, (real_point3d *)&relative_position, &location.position);
		location.quantized_forward = game_sound_quantize_normal3d(global_forward3d);
		location.translational_velocity = *global_zero_vector3d;
		scenario_location_from_point(&location.game_location, &location.position);
		unattached_impulse_sound_new(definition_index, &location, scale);
	}
}

void scripted_sound_new_cutscene(long definition_index, long source_object_index, real scale, real positional_gain, real first_person_gain)
{
	scripted_sound_new_internal(
		definition_index,
		source_object_index,
		scale,
		real_gain_to_decibels(positional_gain),
		real_gain_to_decibels(first_person_gain),
		_string_id_invalid,
		NULL);
}

void scripted_sound_new_with_effect(long definition_index, long source_object_index, real scale, string_id playback_name)
{
	scripted_sound_new_with_effect_id(definition_index, source_object_index, scale, playback_name, NULL);
}

void scripted_sound_new_with_effect_id(long definition_index, long source_object_index, real scale, string_id playback_id, real *out_play_time_seconds)
{
	scripted_sound_new_internal(definition_index, source_object_index, scale, k_maximum_sound_gain_db, k_maximum_sound_gain_db, playback_id, out_play_time_seconds);
}

static void scripted_sound_new_internal(long definition_index, long source_object_index, real scale, real_decibel positional_gain, real_decibel first_person_gain, string_id playback_label, real *out_play_time_seconds)
{
	if (sound_is_disabled())
	{
		if (out_play_time_seconds)
		{
			*out_play_time_seconds = 0.0f;
		}

		return;
	}

	long sound_index = NONE;

	if (definition_index != NONE)
	{
		long scripted_sound_index = scripted_sound_create_internal(definition_index);

		if (scripted_sound_index != NONE)
		{
			s_game_sound_impulse_datum *scripted_impulse_sound = &game_sound_globals->scripted_impulses[scripted_sound_index];

			if (out_play_time_seconds)
			{
				*out_play_time_seconds = game_sound_deterministic_get_permutation_playing_time(definition_index, &scripted_impulse_sound->deterministic_permutation);
			}

			if (!movie_recording())
			{
				s_sound_override_playback_location const *override_location = sound_definition_try_and_get_override_location(
					sound_definition_get(definition_index));
				bool use_relative_override = override_location && override_location->override_flags.test(_sound_override_location_azimuth_bit);

				if (data_mine_tracking_event(_event_sp_audio_scripted_sound_start))
				{
					data_mine_insert_sp_audio_event(_event_sp_audio_scripted_sound_start, definition_index, source_object_index, scale);
				}

				scale = PIN(scale, 0.0f, 1.0f);

				if (source_object_index != NONE || use_relative_override)
				{
					s_sound_attachment_data attachment_data;

					if (source_object_index != NONE)
					{
						object_marker head_marker;

						object_get_markers_by_string_id(source_object_index, _string_id_head, &head_marker, 1);
						object_impulse_sound_initialize_attachment_data(
							definition_index,
							source_object_index,
							head_marker.node_index,
							&head_marker.node_matrix.position,
							&head_marker.node_matrix.forward,
							&attachment_data);
					}

					attachment_data.extra_data_flags.set(_sound_attachment_use_location_override_bit, override_location != NULL);

					sound_index = object_impulse_sound_new_internal(
						source_object_index,
						definition_index,
						use_relative_override ? _sound_spatialization_mode_relative : _sound_spatialization_mode_absolute,
						&attachment_data,
						&g_scripted_sound_tracker,
						scale,
						game_sound_find_platform_playback_by_label(playback_label),
						&scripted_impulse_sound->deterministic_permutation);

					if (sound_index != NONE && source_object_index != NONE)
					{
						object_type_notify_impulse_sound(source_object_index, definition_index, sound_index);
					}
				}
				else
				{
					s_game_sound_impulse_internal_parameters impulse_parameters;

					impulse_parameters.source.volume_type = _sound_volume_sphere;
					impulse_parameters.source.flags.clear();
					impulse_parameters.source.flags.set(_sound_source_override_sound_class_disabled_bit, true);
					impulse_parameters.source.spatialization_mode = _sound_spatialization_mode_none;
					impulse_parameters.source.default_spatialization_mode = _sound_spatialization_mode_none;
					impulse_parameters.source.scale = scale;
					impulse_parameters.source.gain_db = k_maximum_sound_gain_db;
					impulse_parameters.object_index = NONE;
					impulse_parameters.playback_designator = game_sound_find_platform_playback_by_label(playback_label);
					impulse_parameters.attachment_data = NULL;
					impulse_parameters.tracker = &g_scripted_sound_tracker;
					impulse_parameters.deterministic_permutation = &scripted_impulse_sound->deterministic_permutation;
					sound_index = game_sound_impulse_new_internal(definition_index, &impulse_parameters);
				}

				scripted_impulse_sound->sound_impulse_index = sound_index;
			}
			else
			{
				scripted_impulse_sound->fake_cinematic_lipsync = true;
				scripted_impulse_sound->attached_to_object_index = source_object_index;
			}
		}
	}

	if (sound_index == NONE && out_play_time_seconds)
	{
		*out_play_time_seconds = 0.0f;
	}
}

static long scripted_sound_create_internal(long definition_index)
{
	long game_sound_impulse_index = NONE;
	long first_unused_sound_impulse_index = NONE;

	for (long scripted_impulse_index = 0; scripted_impulse_index < game_sound_globals->scripted_impulses.get_count(); scripted_impulse_index++)
	{
		s_game_sound_impulse_datum *scripted_impulse_sound = &game_sound_globals->scripted_impulses[scripted_impulse_index];

		if (scripted_impulse_sound->sound_definition_index == definition_index)
		{
			if (!scripted_impulse_sound->fake_cinematic_lipsync)
			{
				game_sound_impulse_stop(scripted_impulse_sound->sound_impulse_index);
			}

			game_sound_impulse_index = scripted_impulse_index;
		}
		else if (first_unused_sound_impulse_index == NONE)
		{
			if (scripted_impulse_sound->sound_definition_index == NONE)
			{
				first_unused_sound_impulse_index = scripted_impulse_index;
			}
			else
			{
				real permutation_time = game_sound_deterministic_get_permutation_playing_time(
					scripted_impulse_sound->sound_definition_index,
					&scripted_impulse_sound->deterministic_permutation);
				long scripting_stop_time = scripted_impulse_sound->start_time + game_seconds_to_ticks_round(permutation_time);

				if (scripting_stop_time <= game_time_get())
				{
					first_unused_sound_impulse_index = scripted_impulse_index;
				}
			}
		}
	}

	if (game_sound_impulse_index == NONE && first_unused_sound_impulse_index != NONE)
	{
		game_sound_impulse_index = first_unused_sound_impulse_index;
	}

	if (game_sound_impulse_index == NONE && first_unused_sound_impulse_index == NONE)
	{
		error(_error_category_design, _error_silent, "ran out of available scripted sounds attempting to play '%s'", tag_get_name(definition_index));
	}
	else
	{
		s_game_sound_impulse_datum *scripted_impulse_sound = &game_sound_globals->scripted_impulses[game_sound_impulse_index];

		game_sound_deterministic_pick_permutation(definition_index, &scripted_impulse_sound->deterministic_permutation, NULL);
		scripted_impulse_sound->start_time = game_time_get();
		scripted_impulse_sound->sound_definition_index = definition_index;
		scripted_impulse_sound->fake_cinematic_lipsync = false;
	}

	return game_sound_impulse_index;
}

void game_sound_impulse_stop(long game_sound_impulse_index)
{
	sound_stop_impulse(game_sound_impulse_index);
}

long scripted_sound_find_internal(long definition_index)
{
	long game_sound_impulse_index = NONE;

	for (long scripted_impulse_index = 0; scripted_impulse_index < game_sound_globals->scripted_impulses.get_count(); scripted_impulse_index++)
	{
		if (game_sound_globals->scripted_impulses[scripted_impulse_index].sound_definition_index == definition_index)
		{
			game_sound_impulse_index = scripted_impulse_index;
			break;
		}
	}

	return game_sound_impulse_index;
}

static long game_sound_impulse_new_internal(long definition_index, s_game_sound_impulse_internal_parameters *internal_impulse_parameters)
{
	long game_sound_index = NONE;

	if (definition_index != NONE)
	{
		unsigned long playback_flags = 0;
		sound_definition *definition = sound_definition_get(definition_index);

		match_assert(THIS_FILE, 1785, definition);

		SET_BIT(playback_flags, _sound_playback_first_person_bit, true);
		SET_BIT(playback_flags, _sound_playback_3d_bit, internal_impulse_parameters->source.spatialization_mode != _sound_spatialization_mode_none);

		s_sound_impulse_definition impulse_definition;

		impulse_definition.valid_flags = FLAG(_sound_impulse_playback_flags_valid_bit) | FLAG(_sound_impulse_source_valid_bit);
		SET_BIT(impulse_definition.valid_flags, _sound_impulse_tracking_valid_bit, internal_impulse_parameters->tracker != NULL);
		SET_BIT(impulse_definition.valid_flags, _sound_impulse_identifier_valid_bit, internal_impulse_parameters->object_index != NONE);
		SET_BIT(impulse_definition.valid_flags, _sound_impulse_playback_designator_valid_bit, internal_impulse_parameters->playback_designator != NONE);
		impulse_definition.sound_playback_flags = playback_flags;
		impulse_definition.source = internal_impulse_parameters->source;
		impulse_definition.source_identifier = internal_impulse_parameters->object_index;
		impulse_definition.sound_tracker = internal_impulse_parameters->tracker;
		impulse_definition.playback_designator = internal_impulse_parameters->playback_designator;

		if (sound_class_get(definition->class_index)->always_use_speakers() &&
			!TEST_BIT(definition->flags, _sound_definition_disrespect_sound_class_speaker_bit))
		{
			impulse_definition.source.flags.set(_sound_source_always_use_speakers_bit, true);
		}

		if (internal_impulse_parameters->attachment_data)
		{
			csmemcpy(impulse_definition.track_data, internal_impulse_parameters->attachment_data, sizeof(s_sound_attachment_data));
			impulse_definition.track_data_size = sizeof(s_sound_attachment_data);
		}
		else
		{
			impulse_definition.track_data_size = 0;
		}

		if (internal_impulse_parameters->deterministic_permutation &&
			game_sound_deterministic_permutation_valid(internal_impulse_parameters->deterministic_permutation))
		{
			SET_BIT(impulse_definition.valid_flags, _sound_impulse_pitch_range_and_permutation_valid_bit, true);
			impulse_definition.override_pitch_range_index = (short)internal_impulse_parameters->deterministic_permutation->pitch_range_index;
			impulse_definition.override_permutation_index = (short)internal_impulse_parameters->deterministic_permutation->permutation_index;
		}

		game_sound_index = sound_effect_manager_create_impulse(definition_index, &impulse_definition);

		if (game_sound_index != NONE)
		{
			long sound_class_index = definition->class_index;

			if (sound_class_get((short)sound_class_index)->is_scripted_speech())
			{
				long duration_ticks = game_seconds_to_ticks_round(definition->maximum_play_milliseconds / 1000.0f);
				long stop_tick = game_time_get() + duration_ticks + k_scripted_dialog_tick_pad;

				game_sound_globals->scripted_dialog_stop_tick = MAX(stop_tick, game_sound_globals->scripted_dialog_stop_tick);

				if (impulse_definition.source.flags.test(_sound_source_radioize_hack_bit) ||
					impulse_definition.source.flags.test(_sound_source_always_use_speakers_bit) ||
					impulse_definition.source.spatialization_mode == _sound_spatialization_mode_none)
				{
					game_sound_globals->dialog_ducker_stop_tick = MAX(stop_tick, game_sound_globals->dialog_ducker_stop_tick);
				}
			}
		}
	}

	return game_sound_index;
}

long scripted_sound_language_time_explicit_hs_ticks(long definition_index)
{
	real time_left = 0.0f;

	if (definition_index != NONE)
	{
		long scripted_datum_index = scripted_sound_find_internal(definition_index);

		if (scripted_datum_index != NONE)
		{
			s_game_sound_impulse_datum *scripted_impulse_sound = &game_sound_globals->scripted_impulses[scripted_datum_index];
			real permutation_time = game_sound_deterministic_get_permutation_playing_time(definition_index, &scripted_impulse_sound->deterministic_permutation);
			long scripting_stop_time = scripted_impulse_sound->start_time + game_seconds_to_ticks_round(permutation_time);

			time_left = game_ticks_to_seconds((real)(scripting_stop_time - game_time_get()));
			time_left = MAX(time_left, 0.0f);
		}

		if (cinematic_in_progress())
		{
			error(_error_silent, "###WARNING: sound_impulse_language_time called on %s during cutscene. BAD CINEMATIC!", tag_get_name(definition_index));
		}
	}

	return hs_seconds_to_ticks(time_left);
}

void scripted_sound_set_tag_parameter_unsafe(char const *tag_name, char const *tag_group_name, long parameter_type, long parameter_index, long parameter_sub_index, real value1, real value2, real value3)
{
	unsigned long group_tag = NONE;
	long tag_index = NONE;

	if (csstricmp(tag_group_name, "sound") == 0)
	{
		group_tag = SOUND_DEFINITION_TAG;
	}
	else if (csstricmp(tag_group_name, "looping_sound") == 0)
	{
		group_tag = LOOPING_SOUND_DEFINITION_TAG;
	}
	else if (csstricmp(tag_group_name, "sound_classes") == 0)
	{
		group_tag = SOUND_CLASS_GROUP_TAG;
	}

	if (group_tag != NONE)
	{
		tag_index = tag_loaded(group_tag, tag_name);
	}

	if (tag_index != NONE)
	{
		switch (group_tag)
		{
		case SOUND_DEFINITION_TAG:
			sound_definition_handle_parameter_update(tag_index, parameter_type, parameter_index, parameter_sub_index, value1, value2, value3);
			goto done;
		case SOUND_CLASS_GROUP_TAG:
			sound_classes_definition_handle_parameter_update(tag_index, parameter_type, parameter_index, parameter_sub_index, value1, value2, value3);
			break;
		}
	}

done:
	return;
}

long remastered_looping_sound_new(long sound_index);

long unattached_looping_sound_start(long definition_index, long source_object_index, real scale)
{
	long game_looping_sound_index = NONE;

	if (definition_index != NONE)
	{
		game_looping_sound_index = game_looping_sound_attachment_new(source_object_index, definition_index, NONE, _string_id_empty_string);
		verify_looping_sound(definition_index);
		if (game_looping_sound_index != NONE)
		{
			game_looping_sound_datum *sound = game_looping_sound_get(game_looping_sound_index);

			sound->flags.set(_game_looping_sound_not_attachment_bit, true);
			sound->scale = scale;
			sound->original_looping_sound_index = NONE;
			sound->remastered_looping_sound_index = remastered_looping_sound_new(game_looping_sound_index);
		}
	}

	return game_looping_sound_index;
}

void remastered_looping_sound_stop(long sound_index);

void unattached_looping_sound_stop(long looping_sound_index)
{
	game_looping_sound_datum *sound = game_looping_sound_get(looping_sound_index);

	match_assert(THIS_FILE, 2377, sound->flags.test(_game_looping_sound_not_attachment_bit));

	sound->flags.set(_game_looping_sound_unattached_stop_bit, true);
	remastered_looping_sound_stop(looping_sound_index);
}

static real game_sound_distance_to_portal(structure_bsp *structure, cluster_portal const *portal, real_point3d const *point)
{
	return structure_distance_to_portal(structure, portal, point);
}

static void game_sound_play_fog_event(long fog_definition_index, e_fog_sound_event fog_event)
{
	match_assert(THIS_FILE, 2757, IN_RANGE(fog_event, 0, k_number_of_fog_sound_events-1));

	if (fog_definition_index != NONE)
	{
		s_planar_fog_definition *fog = planar_fog_definition_get(fog_definition_index);

		match_assert(THIS_FILE, 2762, fog);
		match_assert(THIS_FILE, 2764, _tmpl_IN_RANGE<int>(fog_event, 0, (long)NUMBEROF(fog->sound_events)-1));

		if (fog->sound_events[fog_event].index != NONE)
		{
			unspatialized_impulse_sound_new(fog->sound_events[fog_event].index, 1.0f);
		}
	}
}

static void game_sound_calculate_azimuth_image(s_sound_listener const *listener, real_point3d const *reference_point, structure_bsp *structure, long cluster_index, long portal_index, real cutoff_distance, bool inside_image, s_sound_azimuth_image *out_azimuth_image)
{
	match_assert(THIS_FILE, 2793, listener);
	match_assert(THIS_FILE, 2794, reference_point);
	match_assert(THIS_FILE, 2795, out_azimuth_image);

	bool valid_azimuth_image = false;

	if (portal_index != NONE)
	{
		cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2801, structure)->cluster_portals, portal_index, cluster_portal);
		real_vector3d local_portal_direction;
		real distance;

		vector_from_points3d(&portal->centroid, reference_point, &local_portal_direction);
		distance = structure_distance_to_portal(structure, portal, reference_point);
		matrix4x3_inverse_transform_normal(&listener->matrix, &local_portal_direction, &local_portal_direction);

		if (distance < cutoff_distance)
		{
			if (inside_image)
			{
				distance = -distance;
			}
			else
			{
				negate_vector3d(&local_portal_direction, &local_portal_direction);
			}

			real max_portal_distance = MAX(cutoff_distance, 0.001f);
			real relative_distance = distance / max_portal_distance;

			relative_distance = PIN(relative_distance, -1.0f, 1.0f);

			real angle = arccosine(relative_distance);
			real portal_projection_angle = arctangent(portal->bounding_radius, distance);
			real portal_normal_angle = arctangent(local_portal_direction.j, local_portal_direction.i);
			real image_angle = inside_image ?
				angle :
				PIN(1.0f - (real)fabs(relative_distance), 0.0f, 1.0f) * MAX(portal_projection_angle, angle);

			out_azimuth_image->start_angle = portal_normal_angle - image_angle;
			out_azimuth_image->end_angle = portal_normal_angle + image_angle;

			if (out_azimuth_image->start_angle < -2.0f * _pi)
			{
				out_azimuth_image->start_angle = out_azimuth_image->start_angle + 2.0f * _pi;
				out_azimuth_image->end_angle = out_azimuth_image->end_angle + 2.0f * _pi;
			}
			else if (out_azimuth_image->end_angle > 2.0f * _pi)
			{
				out_azimuth_image->start_angle = out_azimuth_image->start_angle - 2.0f * _pi;
				out_azimuth_image->end_angle = out_azimuth_image->end_angle - 2.0f * _pi;
			}

			if (inside_image)
			{
				out_azimuth_image->gain_fraction = (1.0f + (real)fabs(relative_distance)) / 2.0f;
			}
			else
			{
				out_azimuth_image->gain_fraction = (1.0f - (real)fabs(relative_distance)) / 2.0f;
			}

			out_azimuth_image->gain_fraction = (real)fabs(local_portal_direction.k) * out_azimuth_image->gain_fraction;
			out_azimuth_image->pitch_factor = 1.0f - (real)fabs(local_portal_direction.k);

			match_assert(THIS_FILE, 2858, out_azimuth_image->start_angle<=out_azimuth_image->end_angle);

			valid_azimuth_image = true;
		}
	}

	if (!valid_azimuth_image)
	{
		out_azimuth_image->start_angle = 0.0f;
		out_azimuth_image->end_angle = 2.0f * _pi;
		out_azimuth_image->pitch_factor = inside_image ? 1.0f : 0.0f;
		out_azimuth_image->gain_fraction = 0.0f;
	}
}

static bool game_sound_distance_compare(long inA, long inB, void const *distance_array)
{
	real const *distances = (real const *)distance_array;

	return distances[inA] > distances[inB];
}

#undef memset
extern "C" void *memset(void *dest, int value, size_t size);

template<>
inline void c_static_flags<k_maximum_background_sound_palette_entries>::fill(long count, byte value)
{
	match_vassert(STATIC_ARRAYS_H, 1879, IN_RANGE_INCLUSIVE(count, 0, k_maximum_background_sound_palette_entries), "IN_RANGE_INCLUSIVE(count, 0, t_type_maximum_count)");
	memset(m_flags, value, BIT_VECTOR_SIZE_IN_LONGS(count) * sizeof(unsigned long));
}

/* Finds the palette entries of the clusters that are near enough to be heard, the nearest first. */
template<
	short structure_cluster::*palette_index,
	short structure_cluster::*sound_cluster_index,
	tag_block structure_bsp::*palette,
	tag_block structure_bsp::*sound_clusters,
	typename t_palette_entry,
	tag_reference t_palette_entry::*reference,
	long k_maximum_palette_count,
	long k_maximum_attribute_count>
void game_sound_find_cluster_attributes(
	structure_bsp *structure,
	long starting_cluster_index,
	real_point3d const *position,
	real default_cutoff_distance,
	c_static_array<long, k_maximum_attribute_count> *out_palette_indices,
	c_static_array<real_decibel, k_maximum_attribute_count> *out_gains_db,
	c_static_array<long, k_maximum_attribute_count> *out_portal_indices,
	c_static_array<long, k_maximum_attribute_count> *out_cluster_indices,
	long *out_attribute_count)
{
	match_assert(THIS_FILE, 2905, out_palette_indices);

	tag_block *cluster_palette_block = &(structure->*palette);
	c_static_array<real, k_maximum_palette_count> attribute_distances;
	c_static_flags<k_maximum_palette_count> touched_attributes(k_maximum_palette_count, 0);
	c_static_array<long, k_maximum_palette_count> portal_map;
	c_static_array<long, k_maximum_palette_count> cluster_map;
	real closest_so_far = k_real_max;
	structure_cluster *starting_cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2921, structure)->clusters, starting_cluster_index, structure_cluster);

	match_assert(THIS_FILE, 2922, starting_cluster);

	if (starting_cluster->*palette_index != NONE)
	{
		match_assert(THIS_FILE, 2926, IN_RANGE(starting_cluster->*palette_index, 0, cluster_palette_block->count-1));

		portal_map[starting_cluster->*palette_index] = NONE;
		cluster_map[starting_cluster->*palette_index] = starting_cluster_index;
		attribute_distances[starting_cluster->*palette_index] = 0.0f;
		touched_attributes.set(starting_cluster->*palette_index, true);
	}

	s_structure_sound_cluster *sound_cluster = TAG_BLOCK_GET_ELEMENT(&(structure->*sound_clusters), starting_cluster->*sound_cluster_index, s_structure_sound_cluster);

	match_assert(THIS_FILE, 2936, sound_cluster);

	for (long designator_index = 0; designator_index < sound_cluster->portal_designators.count; designator_index++)
	{
		short sound_portal_designator = *TAG_BLOCK_GET_ELEMENT(&sound_cluster->portal_designators, designator_index, short);
		short portal_index = sound_portal_designator & k_sound_portal_designator_index_mask;
		bool is_exterior = (sound_portal_designator & k_sound_portal_designator_exterior_flag) != 0;
		cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2943, structure)->cluster_portals, portal_index, cluster_portal);
		long cluster_index = portal->cluster_indices[is_exterior];
		structure_cluster *adjacent_cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2945, structure)->clusters, cluster_index, structure_cluster);

		if (!TEST_BIT(portal->flags, _cluster_portal_blocks_sound_bit) &&
			!TEST_BIT(portal->flags, _cluster_portal_no_way_bit) &&
			adjacent_cluster->*palette_index != starting_cluster->*palette_index)
		{
			real cluster_distance = structure_get_cluster_distance(structure, starting_cluster_index, cluster_index);
			real distance = game_sound_distance_to_portal(structure, portal, position);

			distance = distance + cluster_distance;

			if (distance <= closest_so_far && starting_cluster->*palette_index != NONE)
			{
				portal_map[starting_cluster->*palette_index] = portal_index;
				closest_so_far = distance;
			}

			if (adjacent_cluster->*palette_index != NONE)
			{
				t_palette_entry *palette_entry = adjacent_cluster->*palette_index != NONE ? TAG_BLOCK_GET_ELEMENT(cluster_palette_block, adjacent_cluster->*palette_index, t_palette_entry) : NULL;
				real cutoff_distance = palette_entry ? palette_entry->cutoff_distance : default_cutoff_distance;

				if (cluster_distance <= cutoff_distance)
				{
					real old_distance = touched_attributes.test(adjacent_cluster->*palette_index) ? attribute_distances[adjacent_cluster->*palette_index] : cutoff_distance;

					if (distance <= old_distance)
					{
						attribute_distances[adjacent_cluster->*palette_index] = distance;
						portal_map[adjacent_cluster->*palette_index] = portal_index;
						cluster_map[adjacent_cluster->*palette_index] = cluster_index;
						touched_attributes.set(adjacent_cluster->*palette_index, true);
					}
				}
			}
		}
	}

	{
		c_static_array<long, k_maximum_palette_count> palette_map;

		for (long i = 0; i < cluster_palette_block->count; i++)
		{
			palette_map[i] = i;
			if (!touched_attributes.test(i))
			{
				attribute_distances[i] = k_real_max;
			}
		}

		qsort_4byte(palette_map.get_elements(), cluster_palette_block->count, game_sound_distance_compare, attribute_distances.get_elements());

		if (out_attribute_count)
		{
			*out_attribute_count = 0;
		}

		for (long i = 0, count = MIN(k_maximum_attribute_count, cluster_palette_block->count); i < count; i++)
		{
			long sorted_palette_index = palette_map[i];

			if (touched_attributes.test(sorted_palette_index))
			{
				(*out_palette_indices)[i] = sorted_palette_index;

				if (out_gains_db)
				{
					if (sorted_palette_index != NONE)
					{
						t_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(cluster_palette_block, sorted_palette_index, t_palette_entry);

						(*out_gains_db)[i] = scale_real_decibel(_sound_gain_scale_ease_in_out, k_maximum_sound_gain_db,
							normalize_and_clamp_linear(MAX(palette_entry->cutoff_distance, 0.001f), 0.0f, attribute_distances[sorted_palette_index], false));
					}
					else
					{
						(*out_gains_db)[i] = k_minimum_sound_gain_db;
					}
				}

				if (out_portal_indices)
				{
					(*out_portal_indices)[i] = portal_map[sorted_palette_index];
				}

				if (out_cluster_indices)
				{
					(*out_cluster_indices)[i] = cluster_map[sorted_palette_index];
				}

				if (out_attribute_count)
				{
					(*out_attribute_count)++;
				}
			}
			else
			{
				if (out_attribute_count)
				{
					break;
				}
				else
				{
					(*out_palette_indices)[i] = NONE;

					if (out_gains_db)
					{
						(*out_gains_db)[i] = k_minimum_sound_gain_db;
					}

					if (out_portal_indices)
					{
						(*out_portal_indices)[i] = NONE;
					}

					if (out_cluster_indices)
					{
						(*out_cluster_indices)[i] = NONE;
					}
				}
			}
		}
	}
}

void update_background_sound(game_looping_sound_datum *loop_datum, s_active_background_sound const *active_sound)
{
	real current_gain = real_decibels_to_gain(loop_datum->unattached.additional_gain_db);
	real desired_gain = real_decibels_to_gain(active_sound->gain_db);

	interpolate_scalar(&current_gain, desired_gain, active_sound->max_gain_speed);
	loop_datum->unattached.additional_gain_db = real_gain_to_decibels(current_gain);
	loop_datum->flags.set(_game_looping_sound_background_tracked_bit, true);
	loop_datum->flags.set(_game_looping_sound_dont_play_details_bit, !active_sound->play_details);
	loop_datum->flags.set(_game_looping_sound_alternate_bit, active_sound->use_alternate_track);
	loop_datum->unattached.structure_bsp_index = (char)global_structure_bsp_index_get();
	loop_datum->unattached.cluster_index = (short)active_sound->cluster_reference.cluster_index;
	interpolate_scalar(&loop_datum->scale, active_sound->scale, active_sound->max_gain_speed);
	loop_datum->unattached.background_sound_palette_index = active_sound->palette_index;
}

void game_sound_update_background_sound(structure_bsp *structure, long user_index, real_point3d const *listener_position, long cluster_index, long fog_definition_index, real dt)
{
	c_static_stack<s_active_background_sound, k_number_of_background_sounds_per_user> active_background_sounds;
	long cluster_background_sound_palette_index = NONE;

	if (cluster_index != NONE)
	{
		c_static_array<long, k_maximum_background_sound_palette_entries> background_sound_portal_indices;
		c_static_array<real_decibel, k_maximum_background_sound_palette_entries> background_sound_gains_db;
		c_static_array<long, k_maximum_background_sound_palette_entries> background_sound_cluster_indices;
		c_static_array<long, k_maximum_background_sound_palette_entries> background_sound_palette_queue;
		long active_background_sound_count = 0;

		game_sound_find_cluster_attributes<
			&structure_cluster::background_sound_palette_index,
			&structure_cluster::ambience_sound_cluster_index,
			&structure_bsp::background_sound_palette,
			&structure_bsp::ambience_sound_clusters,
			structure_background_sound_palette_entry,
			&structure_background_sound_palette_entry::background_sound,
			k_maximum_background_sound_palette_entries,
			k_maximum_background_sound_palette_entries>(
				structure,
				cluster_index,
				listener_position,
				20.0f,
				&background_sound_palette_queue,
				&background_sound_gains_db,
				&background_sound_portal_indices,
				&background_sound_cluster_indices,
				&active_background_sound_count);

		c_static_stack<s_tracked_background_sound, k_maximum_tracked_background_sounds> tracked_sound_stack;

		for (long palette_queue_index = 0; palette_queue_index < active_background_sound_count && !tracked_sound_stack.full(); palette_queue_index++)
		{
			long palette_index = background_sound_palette_queue[palette_queue_index];
			long background_sound_index = c_background_sound_palette::get_reference_index(structure, palette_index);

			if (background_sound_index != NONE)
			{
				bool found_sound = false;

				for (long background_index = 0; background_index < tracked_sound_stack.count() && !found_sound; background_index++)
				{
					found_sound = tracked_sound_stack.get(background_index)->background_sound_index == background_sound_index;
				}

				if (!found_sound)
				{
					structure_background_sound_palette_entry *background_sound_palette_entry = TAG_BLOCK_GET_ELEMENT(&structure->background_sound_palette, palette_index, structure_background_sound_palette_entry);

					tracked_sound_stack.push();
					s_tracked_background_sound *current_background_sound = tracked_sound_stack.get_top();

					current_background_sound->background_sound_index = background_sound_index;
					current_background_sound->palette_index = palette_index;
					current_background_sound->gain_db = background_sound_gains_db[palette_queue_index];
					current_background_sound->cluster_reference.cluster_index = background_sound_cluster_indices[palette_queue_index];

					if (TEST_BIT(background_sound_palette_entry->scale_flags, _structure_background_sound_override_scale_bit))
					{
						current_background_sound->scales.interior_scale = background_sound_palette_entry->interior_scale;
						current_background_sound->scales.portal_scale = background_sound_palette_entry->portal_scale;
						current_background_sound->scales.exterior_scale = background_sound_palette_entry->exterior_scale;
					}
					else
					{
						current_background_sound->scales.interior_scale = 1.0f;
						current_background_sound->scales.portal_scale = 1.0f;
						current_background_sound->scales.exterior_scale = 1.0f;
					}

					if (TEST_BIT(background_sound_palette_entry->scale_flags, _structure_background_sound_scale_with_weather_intensity_bit))
					{
						real weather_scale = c_weather_scripting::get_weather_intensity();

						current_background_sound->use_alternate_track = c_weather_scripting::get_weather_state() == _weather_state_on;
						current_background_sound->scales.interior_scale = (current_background_sound->scales.interior_scale * weather_scale);
						current_background_sound->scales.portal_scale = (current_background_sound->scales.portal_scale * weather_scale);
						current_background_sound->scales.exterior_scale = (current_background_sound->scales.exterior_scale * weather_scale);
					}
					else
					{
						current_background_sound->use_alternate_track = false;
					}

					if (background_sound_portal_indices[palette_queue_index] != NONE)
					{
						current_background_sound->distance = game_sound_distance_to_portal(
							structure,
							TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3244, structure)->cluster_portals, background_sound_portal_indices[palette_queue_index], cluster_portal),
							listener_position);
					}
					else
					{
						current_background_sound->distance = 0.0f;
					}
				}
			}
		}

		{
			bool inside_active_cluster = cluster_index == background_sound_cluster_indices[0];

			if (active_background_sound_count > 1 && !tracked_sound_stack.empty() && inside_active_cluster)
			{
				s_tracked_background_sound *primary_background_sound = tracked_sound_stack.get(0);
				structure_background_sound_palette_entry *primary_palette_entry = TAG_BLOCK_GET_ELEMENT(&structure->background_sound_palette, primary_background_sound->palette_index, structure_background_sound_palette_entry);

				for (long palette_queue_index = 1; palette_queue_index < active_background_sound_count; palette_queue_index++)
				{
					long other_palette_index = background_sound_palette_queue[palette_queue_index];
					long other_background_sound_index = c_background_sound_palette::get_reference_index(structure, other_palette_index);

					if (other_palette_index != NONE && other_background_sound_index == primary_background_sound->background_sound_index)
					{
						long portal_index = background_sound_portal_indices[palette_queue_index];

						match_assert(THIS_FILE, 3276, portal_index!=NONE);

						primary_background_sound->distance = game_sound_distance_to_portal(
							structure,
							TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3280, structure)->cluster_portals, portal_index, cluster_portal),
							listener_position);

						if (TEST_BIT(primary_palette_entry->scale_flags, _structure_background_sound_use_adjacent_cluster_as_external_scale_bit) ||
							TEST_BIT(primary_palette_entry->scale_flags, _structure_background_sound_use_adjacent_cluster_as_portal_scale_bit))
						{
							structure_background_sound_palette_entry *other_palette_entry = TAG_BLOCK_GET_ELEMENT(&structure->background_sound_palette, other_palette_index, structure_background_sound_palette_entry);

							if (TEST_BIT(primary_palette_entry->scale_flags, _structure_background_sound_use_adjacent_cluster_as_external_scale_bit))
							{
								primary_background_sound->scales.exterior_scale = TEST_BIT(other_palette_entry->scale_flags, _structure_background_sound_override_scale_bit) ? other_palette_entry->interior_scale : 1.0f;
							}

							if (TEST_BIT(primary_palette_entry->scale_flags, _structure_background_sound_use_adjacent_cluster_as_portal_scale_bit))
							{
								primary_background_sound->scales.portal_scale = TEST_BIT(other_palette_entry->scale_flags, _structure_background_sound_override_scale_bit) ? other_palette_entry->interior_scale : 1.0f;
							}
						}

						break;
					}
				}
			}

			for (long tracked_sound_index = 0, actual_background_sound_count = tracked_sound_stack.count(); tracked_sound_index < actual_background_sound_count; tracked_sound_index++)
			{
				s_tracked_background_sound *tracked_background_sound = tracked_sound_stack.get(tracked_sound_index);
				structure_background_sound_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&structure->background_sound_palette, tracked_background_sound->palette_index, structure_background_sound_palette_entry);
				real scale_scale = ease_in_ease_out(normalize_and_clamp_linear(0.0f, palette_entry->cutoff_distance, tracked_background_sound->distance, true));

				tracked_background_sound->loop_scale = interpolate_linear(
					tracked_background_sound->scales.portal_scale,
					inside_active_cluster ? tracked_background_sound->scales.interior_scale : tracked_background_sound->scales.exterior_scale,
					scale_scale);

				active_background_sounds.push();
				s_active_background_sound *active_sound = active_background_sounds.get_top();

				active_sound->definition_index = tracked_background_sound->background_sound_index;
				active_sound->gain_db = tracked_background_sound->gain_db;
				active_sound->scale = tracked_background_sound->loop_scale;
				active_sound->play_details = tracked_sound_index == 0 && (!cinematic_in_progress() || game_sound_globals->allow_details_in_cinematics);
				active_sound->background_sound_type = tracked_sound_index;
				active_sound->cluster_reference.cluster_index = tracked_background_sound->cluster_reference.cluster_index;
				active_sound->palette_index = tracked_background_sound->palette_index;
				active_sound->max_gain_speed = background_sound_palette_get_max_speed(active_sound->palette_index, dt);
				active_sound->use_alternate_track = tracked_background_sound->use_alternate_track;
			}

			if (inside_active_cluster && !tracked_sound_stack.empty())
			{
				cluster_background_sound_palette_index = tracked_sound_stack.get(0)->palette_index;
			}
		}
	}

	if (fog_definition_index != NONE)
	{
		s_planar_fog_definition *fog = planar_fog_definition_get(fog_definition_index);

		match_assert(THIS_FILE, 3355, fog);

		for (long active_background_index = 0; active_background_index < active_background_sounds.count(); active_background_index++)
		{
			s_active_background_sound *active_sound = active_background_sounds.get(active_background_index);

			match_assert(THIS_FILE, 3360, active_sound);
			active_sound->gain_db += real_gain_to_decibels(1.0f - fog->environment_damping_factor);
		}

		if (fog->background_sound.index != NONE)
		{
			active_background_sounds.push();
			s_active_background_sound *fog_sound = active_background_sounds.get_top();

			fog_sound->definition_index = fog->background_sound.index;
			fog_sound->gain_db = real_gain_to_decibels(fog->background_sound_gain);
			fog_sound->scale = 1.0f;
			fog_sound->play_details = true;
			fog_sound->background_sound_type = _background_sound_fog;
		}
	}

	{
		s_game_sound_listener *listener = get_game_sound_listener(user_index);
		c_static_stack<long, k_maximum_background_sound_palette_entries> old_loop_indices;
		c_static_flags<k_maximum_background_sound_palette_entries> used_old_loop;

		used_old_loop.fill(k_maximum_background_sound_palette_entries, 0);

		{
			c_data_iterator<game_looping_sound_datum> game_looping_sound_iterator;

			game_looping_sound_iterator.begin(game_looping_sound_data);
			while (game_looping_sound_iterator.next())
			{
				game_looping_sound_datum *loop_datum = game_looping_sound_iterator.get_datum();
				long palette_index = loop_datum->get_unattached_background_sound_palette_index();

				if (palette_index != NONE)
				{
					loop_datum->flags.set(_game_looping_sound_background_tracked_bit, false);
					old_loop_indices.push_back(game_looping_sound_iterator.get_index());
				}
			}
		}

		for (long background_sound_type = 0; background_sound_type < k_number_of_background_sounds_per_user; background_sound_type++)
		{
			background_sound_meters[background_sound_type].text.print("%s bkgnd snd:", k_background_sound_type_names[background_sound_type]);
		}

		background_sound_meters[_background_sound_meter_weather].text.print("weather: %d, %.2f", c_weather_scripting::get_weather_state(), c_weather_scripting::get_weather_intensity());

		for (long active_background_index = 0; active_background_index < active_background_sounds.count(); active_background_index++)
		{
			s_active_background_sound *active_sound = active_background_sounds.get(active_background_index);

			match_assert(THIS_FILE, 3418, active_sound->definition_index!=NONE);

			long loop_index = NONE;

			for (long old_loop_index_index = 0; old_loop_index_index < old_loop_indices.count(); old_loop_index_index++)
			{
				long old_loop_index = *old_loop_indices.get(old_loop_index_index);

				if (old_loop_index != NONE && game_looping_sound_get(old_loop_index)->definition_index == active_sound->definition_index)
				{
					match_assert(THIS_FILE, 3429, !used_old_loop.test(old_loop_index_index));

					loop_index = old_loop_index;
					used_old_loop.set(old_loop_index_index, true);
					break;
				}
			}

			if (loop_index == NONE)
			{
				loop_index = unattached_looping_sound_start(active_sound->definition_index, NONE, active_sound->scale);
				if (loop_index != NONE)
				{
					game_looping_sound_datum *loop_datum = game_looping_sound_get(loop_index);

					loop_datum->unattached.additional_gain_db = k_minimum_sound_gain_db;
				}
			}

			if (loop_index != NONE)
			{
				game_looping_sound_datum *loop_datum = game_looping_sound_get(loop_index);
				if (loop_datum->remastered_looping_sound_index != NONE)
				{
					game_looping_sound_datum *remastered = game_looping_sound_get(loop_datum->remastered_looping_sound_index);
					update_background_sound(remastered, active_sound);
				}
				update_background_sound(loop_datum, active_sound);
			}

			if (background_sound_meter_display && loop_index != NONE)
			{
				background_sound_meters[active_sound->background_sound_type].text.print("%s bkgnd snd: %.2f, %.2f %s",
					k_background_sound_type_names[active_sound->background_sound_type],
					game_looping_sound_get(loop_index)->scale,
					active_sound->gain_db.to_real(),
					active_sound->definition_index != NONE ? sound_definition_get_debug_name(active_sound->definition_index) : "NONE");
			}
		}

		{
			c_data_iterator<game_looping_sound_datum> game_looping_sound_iterator;

			game_looping_sound_iterator.begin(game_looping_sound_data);
			while (game_looping_sound_iterator.next())
			{
				game_looping_sound_datum *loop_datum = game_looping_sound_iterator.get_datum();
				long palette_index = loop_datum->get_unattached_background_sound_palette_index();

				if (palette_index != NONE && !loop_datum->flags.test(_game_looping_sound_background_tracked_bit))
				{
					real max_gain_speed = background_sound_palette_get_max_speed(palette_index, dt);
					real current_gain = real_decibels_to_gain(loop_datum->unattached.additional_gain_db);
					real desired_gain = 0.0f;

					interpolate_scalar(&current_gain, desired_gain, max_gain_speed);
					interpolate_scalar(&loop_datum->scale, 0.0f, max_gain_speed);

					if ((real)fabs(current_gain - 0.0f) < k_real_epsilon)
					{
						unattached_looping_sound_stop(game_looping_sound_iterator.get_index());
					}
					else
					{
						loop_datum->unattached.additional_gain_db = real_gain_to_decibels(current_gain);
					}
				}
			}
		}

		{
			long cluster_sound_definition_index = c_active_cluster_sound_palette::get_reference_index(structure, cluster_background_sound_palette_index);

			if (listener->cluster_loop_index != NONE && game_looping_sound_get(listener->cluster_loop_index)->definition_index != cluster_sound_definition_index)
			{
				unattached_looping_sound_stop(listener->cluster_loop_index);
				listener->cluster_loop_index = NONE;
			}

			if (listener->cluster_loop_index == NONE && cluster_sound_definition_index != NONE)
			{
				listener->cluster_loop_index = unattached_looping_sound_start(cluster_sound_definition_index, NONE, 1.0f);
			}

			if (background_sound_meter_display)
			{
				if (listener->cluster_loop_index != NONE)
				{
					background_sound_meters[_background_sound_meter_active_cluster].text.print("active cluster snd: %s",
						sound_definition_get_debug_name(game_looping_sound_get(listener->cluster_loop_index)->definition_index));
				}
				else
				{
					background_sound_meters[_background_sound_meter_active_cluster].text.print("active cluster snd: NONE");
				}
			}
		}
	}
}

static void game_sound_update_listeners(real dt)
{
	structure_bsp *structure = global_structure_bsp_get();
	long fog_definition_indices[k_number_of_users];

	memset(fog_definition_indices, NONE, sizeof(fog_definition_indices));

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (players_user_is_active(user_index))
		{
			bool user_is_first_player = user_index == players_first_active_user();
			s_sound_listener const *listener = sound_manager_get_listener(user_index);

			if (user_is_first_player && listener->valid && listener->cluster_index != NONE)
			{
				long fog_definition_index = NONE;
				long cluster_index = listener->cluster_index;
				real_point3d reference_point = listener->matrix.position;
				c_static_array<long, k_number_of_simultaneous_sound_environments> sound_environment_palette_indices;
				c_static_array<long, k_number_of_simultaneous_sound_environments> reverb_portal_indices;
				c_static_array<long, k_number_of_simultaneous_sound_environments> reverb_cluster_indices;
				long active_sound_environment_count;

				game_sound_update_background_sound(structure, user_index, &reference_point, cluster_index, fog_definition_index, dt);

				if (cluster_index != NONE)
				{
					game_sound_find_cluster_attributes<
						&structure_cluster::sound_environment_palette_index,
						&structure_cluster::reverb_sound_cluster_index,
						&structure_bsp::sound_environment_palette,
						&structure_bsp::reverb_sound_clusters,
						structure_sound_environment_palette_entry,
						&structure_sound_environment_palette_entry::sound_environment,
						k_maximum_sound_environment_palette_entries,
						k_number_of_simultaneous_sound_environments>(
							structure,
							cluster_index,
							&reference_point,
							k_real_max,
							&sound_environment_palette_indices,
							NULL,
							&reverb_portal_indices,
							&reverb_cluster_indices,
							&active_sound_environment_count);

					if (active_sound_environment_count <= k_number_of_simultaneous_sound_environments - 1)
					{
						for (long empty_reverb_index = active_sound_environment_count; empty_reverb_index < k_number_of_simultaneous_sound_environments; empty_reverb_index++)
						{
							sound_environment_palette_indices[empty_reverb_index] = NONE;
							reverb_portal_indices[empty_reverb_index] = NONE;
							reverb_cluster_indices[empty_reverb_index] = NONE;
						}

						active_sound_environment_count = k_number_of_simultaneous_sound_environments;
					}

					if (reverb_portal_indices[0] == NONE)
					{
						reverb_portal_indices[0] = reverb_portal_indices[1];
					}
				}

				if (fog_definition_index != NONE)
				{
					s_planar_fog_definition *fog = planar_fog_definition_get(fog_definition_index);

					if (fog->sound_environment.index != NONE)
					{
					}
				}

				{
					s_sound_manager_environment environment;

					for (long reverb_index = 0; reverb_index < environment.reverbs.get_count(); reverb_index++)
					{
						environment.reverbs[reverb_index].sound_environment_index = NONE;
					}

					for (long new_reverb_index_index = 0; new_reverb_index_index < active_sound_environment_count; new_reverb_index_index++)
					{
						long palette_index = sound_environment_palette_indices[new_reverb_index_index];
						long new_reverb_index = c_sound_environment_palette::get_reference_index(structure, palette_index);
						s_sound_azimuth_image new_reverb_azimuth_image;

						environment.reverbs[new_reverb_index_index].interpolation_time = sound_environment_palette_get_max_speed(palette_index);
						environment.reverbs[new_reverb_index_index].sound_environment_index = new_reverb_index;
						environment.reverbs[new_reverb_index_index].reverb_gain = 1.0f;

						if (palette_index != NONE)
						{
							structure_sound_environment_palette_entry *reverb_palette_entry = TAG_BLOCK_GET_ELEMENT(&structure->sound_environment_palette, palette_index, structure_sound_environment_palette_entry);
							bool inside_reverb = cluster_index == reverb_cluster_indices[new_reverb_index_index];

							game_sound_calculate_azimuth_image(
								listener,
								&reference_point,
								structure,
								cluster_index,
								reverb_portal_indices[new_reverb_index_index],
								reverb_palette_entry->cutoff_distance,
								inside_reverb,
								&new_reverb_azimuth_image);
						}
						else
						{
							new_reverb_azimuth_image.start_angle = 0.0f;
							new_reverb_azimuth_image.end_angle = 2.0f * _pi;
							new_reverb_azimuth_image.pitch_factor = new_reverb_index == NONE ? 0.0f : 1.0f;
							new_reverb_azimuth_image.gain_fraction = 0.0f;
						}

						environment.reverbs[new_reverb_index_index].azimuth_image = new_reverb_azimuth_image;
					}

					if (debug_sound_environment)
					{
						reverb_meters[0].text.set("");
						reverb_meters[1].text.set("");
						reverb_meters[2].text.set("");
						reverb_meters[3].text.set("");
						reverb_meters[4].text.set("");

						for (long reverb_index_index = 0; reverb_index_index < active_sound_environment_count; reverb_index_index++)
						{
							long reverb_tag_index = environment.reverbs[reverb_index_index].sound_environment_index;

							if (reverb_index_index == 0 || reverb_tag_index != NONE)
							{
								s_sound_azimuth_image const *azimuth_image = &environment.reverbs[reverb_index_index].azimuth_image;
								real azimuth_gain = interpolate_linear(azimuth_image->gain_fraction, 1.0f, azimuth_image->pitch_factor);

								azimuth_gain = PIN(azimuth_gain, 0.0f, 1.0f);

								reverb_meters[reverb_index_index].text.print("%s: %.2f +- %.2f, %.2f",
									reverb_tag_index != NONE ? tag_name_strip_path(tag_get_name(reverb_tag_index)) : "NONE",
									(azimuth_image->end_angle + azimuth_image->start_angle) / 2.0f,
									(azimuth_image->end_angle - azimuth_image->start_angle) / 2.0f,
									azimuth_gain);
							}

							if (reverb_portal_indices[reverb_index_index] != NONE &&
								(reverb_index_index == 0 || reverb_portal_indices[0] != reverb_portal_indices[reverb_index_index]))
							{
								cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3719, structure)->cluster_portals, reverb_portal_indices[reverb_index_index], cluster_portal);
								real_argb_color portal_color;

								render_debug_polygon_edges(TAG_BLOCK_GET_RANGE(&portal->vertices, 0, portal->vertices.count, real_point3d), (short)portal->vertices.count, global_real_argb_red);
								render_debug_point(true, &portal->centroid, 0.4f, global_real_argb_red);
								portal_color = *global_real_argb_red;
								portal_color.alpha /= 2.0f;
								render_debug_polygon(TAG_BLOCK_GET_RANGE(&portal->vertices, 0, portal->vertices.count, real_point3d), (short)portal->vertices.count, &portal_color);
							}
						}
					}

					sound_manager_set_sound_environment(&environment);
				}
			}

			{
				s_game_sound_listener *game_listener = get_game_sound_listener(user_index);

				if (game_listener->active_fog_definition_index != fog_definition_indices[user_index])
				{
					game_sound_play_fog_event(game_listener->active_fog_definition_index, _fog_sound_event_exit);
					game_sound_play_fog_event(fog_definition_indices[user_index], _fog_sound_event_enter);
					game_listener->active_fog_definition_index = fog_definition_indices[user_index];
				}
			}
		}
	}
}

bool track_scripted_impulse_sound(
	long object_index,
	long definition_index,
	s_sound_attachment_data const *attachment_data,
	s_sound_source *source)
{
	bool object_still_active = object_index == NONE || track_object_impulse_sound(object_index, definition_index, attachment_data, source);

	if (object_index == NONE || object_still_active)
	{
		s_sound_override_playback_location const *override_location =
			sound_definition_try_and_get_override_location(sound_definition_get(definition_index));

		if (override_location && override_location->override_flags.test(_sound_override_location_azimuth_bit))
		{
			source->flags.set(_sound_source_dont_obstruct_bit, true);
			source->location.translational_velocity = *global_zero_vector3d;

			real_vector3d *forward = (real_vector3d *)&source->location.position;

			*forward = *global_forward3d;
			yaw_vectors(forward, global_up3d, sine(override_location->azimuth), cosine(override_location->azimuth));

			object_still_active = true;
		}
	}

	return object_still_active;
}

bool track_object_impulse_sound(
	long object_index,
	long definition_index,
	s_sound_attachment_data const *attachment_data,
	s_sound_source *source)
{
	bool object_still_active = false;
	object_datum *object = object_try_and_get(object_index);

	match_assert(THIS_FILE, 3982, attachment_data);
	match_assert(THIS_FILE, 3983, source);

	if (object && !object_is_hidden(object_index))
	{
		sound_definition *definition = sound_definition_get(definition_index);

		if (object->object.damage_flags.test(_object_dead_bit) && sound_class_get(definition)->stop_when_object_dies())
		{
			/* the sound dies with the object */
		}
		else
		{
			location location;

			object_get_location(object_index, &location);

			if (location.cluster_index != NONE)
			{
				e_object_type object_type = object_get_type(object_index);
				real_matrix4x3 *node_matrix = object_get_node_matrix(
					object_index,
					attachment_data->node_index.in_range() ? attachment_data->node_index : 0);
				real_vector3d forward;

				matrix4x3_transform_point(node_matrix, &attachment_data->local_position, &source->location.position);
				matrix4x3_transform_normal(node_matrix, &attachment_data->local_forward, &forward);
				source->location.quantized_forward = game_sound_quantize_normal3d(&forward);
				object_get_velocities(object_index, &source->location.translational_velocity, NULL);

				if (FLAG(object_type) & _object_mask_unit)
				{
					if (unit_is_playing_custom_animation(object_index))
					{
						scenario_location_from_point(&location, &source->location.position);
					}
				}
				else if (object_type == _object_type_machine)
				{
					machine_datum *machine = machine_get(object_index);

					if (machine->machine.door_machine_first_portal_index != NONE)
					{
						s_sound_listener const *default_listener = sound_manager_try_and_get_default_listener();

						if (default_listener && default_listener->valid && default_listener->cluster_index != NONE)
						{
							structure_bsp *structure = global_structure_bsp_get();
							long door_occluder_index = structure_find_door_occluder_index(structure, machine->machine.door_machine_first_portal_index);

							if (door_occluder_index != NONE)
							{
								long listener_room_index_index = structure_get_closest_door_portal_cluster_index_index(
									structure,
									door_occluder_index,
									default_listener->cluster_index);

								if (listener_room_index_index != NONE)
								{
									long portal_index = game_get_machine_door_portal_index(machine->machine.door_machine_first_portal_index);
									cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4039, structure)->cluster_portals, portal_index, cluster_portal);

									location.cluster_index = portal->cluster_indices[listener_room_index_index];
								}
							}
						}
					}
				}

				source->location.game_location = location;
				source->spatialization_mode = impulse_sound_get_spatialization_mode(
					definition_index,
					object_index,
					source->default_spatialization_mode,
					NULL);

				object_still_active = true;
			}
		}
	}

	return object_still_active;
}

static void on_stop_object_impulse_sound(long object_index, long sound_datum_index, e_sound_event_stop_reason reason)
{
	if (game_looping_sound_data->valid && unit_try_and_get(object_index))
	{
		sound_datum *sound = sound_get(sound_datum_index);

		unit_notify_sound_ending(object_index, sound->definition_index);
	}
}

bool object_identifiers_are_equal(
	long lhs_identifier,
	void const *lhs_track_data,
	long rhs_identifier,
	void const *rhs_track_data)
{
	s_sound_attachment_data const *lhs_attachment = (s_sound_attachment_data const *)lhs_track_data;
	s_sound_attachment_data const *rhs_attachment = (s_sound_attachment_data const *)rhs_track_data;

	return lhs_attachment->original_weapon_owner_object_index != NONE &&
		rhs_attachment->original_weapon_owner_object_index != NONE &&
		lhs_attachment->original_weapon_owner_object_index == rhs_attachment->original_weapon_owner_object_index;
}

bool game_sound_scripted_dialog_is_playing(void)
{
	return game_time_get() < game_sound_globals->scripted_dialog_stop_tick;
}

void game_sound_reset_scripted_dialog_timer(void)
{
	game_sound_globals->scripted_dialog_stop_tick = 0;
	game_sound_globals->dialog_ducker_stop_tick = 0;
}

void game_sound_set_door_occlusion(long machine_door_portal_index, real occlusion)
{
	game_sound_globals->portal_occlusions[machine_door_portal_index] = quantize_occlusion(occlusion);
}

static word quantize_occlusion(real occlusion)
{
	match_assert(THIS_FILE, 4327, IN_RANGE(occlusion, 0.0f, 1.0f));

	return (word)quantize_real(occlusion, 0.0f, 1.0f, SIZEOF_BITS(word), false);
}

real game_sound_get_door_occlusion(long machine_door_portal_index)
{
	return dequantize_occlusion(game_sound_globals->portal_occlusions[machine_door_portal_index]);
}

void scripting_game_sound_set_global_environment(
	real direct_gain,
	real direct_hf_gain,
	real reverb_gain,
	real reverb_hf_gain,
	long speaker_filter_frequency,
	real speaker_filter_gain)
{
	game_sound_globals->global_environment_parameters.direct_gain = direct_gain;
	game_sound_globals->global_environment_parameters.direct_hf_gain = direct_hf_gain;
	game_sound_globals->global_environment_parameters.reverb_gain = reverb_gain;
	game_sound_globals->global_environment_parameters.reverb_hf_gain = reverb_hf_gain;
	game_sound_globals->global_environment_parameters.speaker_filter_frequency = speaker_filter_frequency;
	game_sound_globals->global_environment_parameters.speaker_filter_gain = speaker_filter_gain;

	sound_manager_set_global_environment(&game_sound_globals->global_environment_parameters);
}

void scripting_game_sound_suppress_ambience_update_on_revert(void)
{
	game_sound_globals->suppress_ambience_update_on_revert = true;
}

static real dequantize_occlusion(word quantized_occlusion)
{
	return dequantize_real(quantized_occlusion, 0.0f, 1.0f, SIZEOF_BITS(word), false);
}

void game_looping_sound_get_parameters(long game_looping_sound_index, s_game_looping_sound_parameters *out_loop_parameters)
{
	game_looping_sound_datum *looping_sound = game_looping_sound_get(game_looping_sound_index);

	out_loop_parameters->use_alternate = looping_sound->flags.test(_game_looping_sound_alternate_bit);
	out_loop_parameters->loop_state = looping_sound->state;
}

long game_sound_find_closest_portal(real_point3d const *position, long cluster_index, real *out_closest_distance)
{
	match_assert(THIS_FILE, 4631, position);
	match_assert(THIS_FILE, 4632, out_closest_distance);

	*out_closest_distance = k_real_max;

	long closest_portal_index = NONE;
	structure_bsp *structure = global_structure_bsp_get();
	structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4637, structure)->clusters, cluster_index, structure_cluster);

	match_assert(THIS_FILE, 4638, cluster);

	for (long portal_index_index = 0; portal_index_index < cluster->portal_indices.count; portal_index_index++)
	{
		long portal_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4642, cluster)->portal_indices, portal_index_index, short);
		cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4643, structure)->cluster_portals, portal_index, cluster_portal);
		real distance = distance3d(&portal->centroid, position);

		if (*out_closest_distance > distance)
		{
			*out_closest_distance = distance;
			closest_portal_index = portal_index;
		}
	}

	return closest_portal_index;
}

real game_sound_get_closest_portal_distance(real_point3d const *position, long cluster_index)
{
	real closest_distance = k_real_max;

	game_sound_find_closest_portal(position, cluster_index, &closest_distance);

	return closest_distance;
}

s_platform_sound_playback_definition const *game_sound_get_platform_playback_definition(
	long definition_index,
	long playback_designator)
{
	s_platform_sound_playback_definition const *platform_playback = NULL;

	if (playback_designator == NONE)
	{
		if (definition_index != NONE && tag_get_group_tag(definition_index) == SOUND_DEFINITION_TAG)
		{
			sound_definition *sound = sound_definition_get(definition_index);

			platform_playback = sound_definition_try_and_get_platform_playback(sound);
		}
	}
	else
	{
		e_game_sound_platform_playback_type playback_type = playback_type_from_designator(playback_designator);

		switch (playback_type)
		{
			case _game_sound_platform_playback_tag:
			{
				if (tag_get_group_tag(definition_index) == SOUND_DEFINITION_TAG)
				{
					sound_definition *sound = sound_definition_get(definition_index);

					platform_playback = sound_definition_try_and_get_platform_playback(sound);
				}

				break;
			}

			case _game_sound_platform_playback_scenario:
			{
				scenario *scenario = global_scenario_get();

				if (scenario->sound_effect_collection.index != NONE)
				{
					long playback_index = playback_index_from_designator(playback_designator);
					s_platform_sound_playback_collection *sound_effect_collection = (s_platform_sound_playback_collection *)tag_get(SOUND_EFFECT_COLLECTION_TAG, scenario->sound_effect_collection.index);

					platform_playback = &TAG_BLOCK_GET_ELEMENT(&sound_effect_collection->playback_collection, playback_index, s_platform_sound_playback_named_definition)->playback;
				}

				break;
			}
			case _game_sound_platform_playback_global:
			{
				s_game_globals *game_globals = scenario_get_game_globals();
				s_sound_globals_definition *sound_globals = GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, sound_globals, 0, s_sound_globals_definition);

				if (sound_globals && sound_globals->sound_effect_collection_reference.index != NONE)
				{
					long playback_index = playback_index_from_designator(playback_designator);
					s_platform_sound_playback_collection *sound_effect_collection = (s_platform_sound_playback_collection *)tag_get(SOUND_EFFECT_COLLECTION_TAG, sound_globals->sound_effect_collection_reference.index);

					platform_playback = &TAG_BLOCK_GET_ELEMENT(&sound_effect_collection->playback_collection, playback_index, s_platform_sound_playback_named_definition)->playback;
				}

				break;
			}
		}
	}

	return platform_playback;
}

s_platform_sound_playback_definition const *game_sound_get_default_platform_playback_definition(long definition_index)
{
	return game_sound_get_platform_playback_definition(definition_index, NONE);
}

long scripted_looping_sound_get_sound_index(long definition_index)
{
	long sound_index;

	for (sound_index = data_next_index(game_looping_sound_data, NONE);
		sound_index != NONE;
		sound_index = data_next_index(game_looping_sound_data, sound_index))
	{
		game_looping_sound_datum *sound = game_looping_sound_get(sound_index);

		if (sound->definition_index == definition_index && sound->flags.test(_game_looping_sound_scripted_bit))
		{
			break;
		}
	}

	for (long checked_sound_index = data_next_index(game_looping_sound_data, sound_index);
		checked_sound_index != NONE;
		checked_sound_index = data_next_index(game_looping_sound_data, checked_sound_index))
	{
		game_looping_sound_datum *sound = game_looping_sound_get(checked_sound_index);

		if (sound->definition_index == definition_index && sound->flags.test(_game_looping_sound_scripted_bit))
		{
			match_warn(THIS_FILE, 4811, false);
			error(_error_silent, "multiple scripted instances of sound '%s'", tag_name_strip_path(tag_get_name(definition_index)));
		}
	}

	return sound_index;
}

void scripted_looping_sound_reset_internal(long definition_index, long sound_index)
{
	long playing_sound_index = scripted_looping_sound_get_sound_index(definition_index);

	if (playing_sound_index != NONE)
	{
		game_looping_sound_datum *sound = game_looping_sound_get(playing_sound_index);

		if (sound->definition_index == definition_index)
		{
			sound->flags.set(_game_looping_sound_scripted_bit, false);
		}
	}

	if (sound_index != NONE)
	{
		game_looping_sound_datum *sound = game_looping_sound_get(sound_index);

		if (sound->definition_index == definition_index)
		{
			sound->flags.set(_game_looping_sound_scripted_bit, true);
		}
	}
}

long game_sound_get_scripting_time(long definition_index)
{
	return hs_seconds_to_ticks(match_assert_return(THIS_FILE, 5058, sound_definition_get(definition_index))->maximum_play_milliseconds / 1000.0f);
}

char impulse_sound_get_spatialization_mode(
	long definition_index,
	long owner_object_index,
	char default_spatialization,
	long *out_optional_user_index)
{
	char spatialization_mode = default_spatialization;
	sound_definition *sound = sound_definition_get(definition_index);

	match_assert(THIS_FILE, 5069, sound);

	if (!TEST_BIT(sound->flags, _sound_definition_always_spatialized_bit))
	{
		update_spatialization_if_first_person(owner_object_index, &spatialization_mode, out_optional_user_index);
	}

	return spatialization_mode;
}

void update_spatialization_if_first_person(
	long owner_object_index,
	char *in_out_new_spatialization,
	long *out_optional_user_index)
{
	bool spatialize_as_first_person = false;
	long user_index;

	match_assert(THIS_FILE, 4720, in_out_new_spatialization);

	if (out_optional_user_index)
	{
		*out_optional_user_index = NONE;
	}

	if (*in_out_new_spatialization == _sound_spatialization_mode_absolute)
	{
		for (user_index = 0; user_index < k_number_of_users; user_index++)
		{
			if (players_user_is_active(user_index) && first_person_spatialization(user_index))
			{
				long player_unit_index = player_get_unit_index_from_user_index(user_index);

				if (player_unit_index != NONE &&
					(object_owns_object(player_unit_index, owner_object_index) || object_owns_object(owner_object_index, player_unit_index)))
				{
					spatialize_as_first_person = true;

					if (out_optional_user_index)
					{
						*out_optional_user_index = user_index;
					}

					break;
				}
			}
		}
	}

	if (spatialize_as_first_person)
	{
		*in_out_new_spatialization = _sound_spatialization_mode_none;
	}
}

long game_sound_find_platform_playback_by_label(string_id playback_label)
{
	long playback_designator = NONE;

	if (playback_label != _string_id_empty_string && playback_label != NONE)
	{
		if (playback_label == _string_id_dry)
		{
			playback_designator = playback_designator_from_type_and_index(_game_sound_platform_playback_suppress, 0);
		}
		else
		{
			scenario *scenario = global_scenario_get();
			long scenario_playback_index = sound_effect_collection_find_playback(scenario->sound_effect_collection.index, playback_label);

			if (scenario_playback_index != NONE)
			{
				playback_designator = playback_designator_from_type_and_index(_game_sound_platform_playback_scenario, scenario_playback_index);
			}
		}

		if (playback_designator == NONE)
		{
			s_game_globals *game_globals = scenario_get_game_globals();
			s_sound_globals_definition *sound_globals = GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, sound_globals, 0, s_sound_globals_definition);

			if (sound_globals)
			{
				long global_playback_index = sound_effect_collection_find_playback(sound_globals->sound_effect_collection_reference.index, playback_label);

				if (global_playback_index != NONE)
				{
					playback_designator = playback_designator_from_type_and_index(_game_sound_platform_playback_global, global_playback_index);
				}
			}
		}
	}

	return playback_designator;
}

static long sound_effect_collection_find_playback(long sound_effect_collection_index, string_id name)
{
	long playback_index = NONE;

	if (sound_effect_collection_index != NONE)
	{
		s_platform_sound_playback_collection *sound_effect_collection = (s_platform_sound_playback_collection *)tag_get(SOUND_EFFECT_COLLECTION_TAG, sound_effect_collection_index);

		match_assert(THIS_FILE, 5194, sound_effect_collection);

		for (long element_index = 0; element_index < sound_effect_collection->playback_collection.count; element_index++)
		{
			s_platform_sound_playback_named_definition *named_playback =
				TAG_BLOCK_GET_ELEMENT(&sound_effect_collection->playback_collection, element_index, s_platform_sound_playback_named_definition);

			if (named_playback->name == name)
			{
				playback_index = element_index;
				break;
			}
		}
	}

	return playback_index;
}

/* A stand-in: the unoptimized build of Sep 15 has a local for the identifier and one return. Written like that, two stack slots of
   update_potentially_audible_looping_sound change places in the Windows programs; the cause is not known. */

static void verify_looping_sound(long definition_index)
{
	looping_sound_definition *definition = looping_sound_definition_get(definition_index);

	match_assert(THIS_FILE, 5250, definition != NULL);
}

static real background_sound_palette_get_max_speed(long palette_index, real dt)
{
	structure_background_sound_palette_entry *palette_entry =
		TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->background_sound_palette, palette_index, structure_background_sound_palette_entry);

	match_assert(THIS_FILE, 5280, palette_entry);

	real interpolation_time = ((real)fabs(palette_entry->interpolation_time - 0.0f) < k_real_epsilon) ? 2.0f : palette_entry->interpolation_time;

	return dt / interpolation_time;
}

/* this returns a time in seconds, not a speed */
static real sound_environment_palette_get_max_speed(long palette_index)
{
	real interpolation_time = 2.0f;

	if (palette_index != NONE)
	{
		structure_sound_environment_palette_entry *palette_entry =
			TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->sound_environment_palette, palette_index, structure_sound_environment_palette_entry);

		match_assert(THIS_FILE, 5296, palette_entry);

		if (!((real)fabs(palette_entry->interpolation_time - 0.0f) < k_real_epsilon))
		{
			interpolation_time = palette_entry->interpolation_time;
		}
	}

	return interpolation_time;
}




void on_stop_scripted_impulse_sound(long object_index, long sound_datum_index, e_sound_event_stop_reason reason)
{
	if (object_index != NONE)
	{
		on_stop_object_impulse_sound(object_index, sound_datum_index, reason);
	}

	for (long scripted_impulse_index = 0; scripted_impulse_index < game_sound_globals->scripted_impulses.get_count(); scripted_impulse_index++)
	{
		s_game_sound_impulse_datum *scripted_impulse_sound = &game_sound_globals->scripted_impulses[scripted_impulse_index];

		if (scripted_impulse_sound->sound_impulse_index == sound_datum_index)
		{
			scripted_impulse_sound->sound_definition_index = NONE;
			scripted_impulse_sound->sound_impulse_index = NONE;
			break;
		}
	}
}

long game_sound_find_closest_portal_directed(
	real_point3d const *position,
	real_vector3d const *direction,
	long cluster_index,
	real *out_closest_distance)
{
	match_assert(THIS_FILE, 4662, position);
	match_assert(THIS_FILE, 4663, direction);
	match_assert(THIS_FILE, 4664, out_closest_distance);
	match_assert(THIS_FILE, 4665, valid_real_normal3d(direction));

	*out_closest_distance = k_real_max;

	real closest_weighted_distance = k_real_max;
	long closest_portal_index = NONE;
	structure_bsp *structure = global_structure_bsp_get();
	structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4673, structure)->clusters, cluster_index, structure_cluster);

	for (long portal_index_index = 0; portal_index_index < cluster->portal_indices.count; portal_index_index++)
	{
		long portal_index = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4411, cluster)->portal_indices, portal_index_index, short);
		cluster_portal *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4678, structure)->cluster_portals, portal_index, cluster_portal);
		real_vector3d portal_direction;

		vector_from_points3d(position, &portal->centroid, &portal_direction);

		real distance = normalize3d(&portal_direction);
		real weight = dot_product3d(&portal_direction, direction);

		if (weight >= 0.001f)
		{
			real weighted_distance = distance / weight;

			/* closest_weighted_distance is never updated, so this finds the last portal in the direction */
			if (closest_weighted_distance > weighted_distance)
			{
				*out_closest_distance = distance;
				closest_portal_index = portal_index;
			}
		}
	}

	return closest_portal_index;
}

long game_sound_get_playing_time(long definition_index)
{
	return game_seconds_to_ticks_round(match_assert_return(THIS_FILE, 5051, sound_definition_get(definition_index))->maximum_play_milliseconds / 1000.0f);
}

bool game_sound_reflections_disabled(void)
{
	return game_sound_globals->global_environment_parameters.speaker_filter_frequency == 1000;
}

bool game_sound_uses_low_frequency_filter(void)
{
	return game_sound_globals && game_sound_globals->global_environment_parameters.speaker_filter_frequency == 1000;
}

bool shell_interface_engine_is_using_legacy(void);
bool shell_can_use_remastered_audio(void);

static bool remastered_loops_enabled(void)
{
	return !shell_interface_engine_is_using_legacy() || shell_can_use_remastered_audio();
}

game_looping_sound_datum *remastered_looping_sound_get(long sound_index)
{
	if (sound_index != NONE && remastered_loops_enabled())
	{
		game_looping_sound_datum *sound = game_looping_sound_get(sound_index);
		if (looping_sound_definition_get(sound->definition_index)->remastered_sound.index != NONE && sound->remastered_looping_sound_index != NONE)
		{
			return game_looping_sound_get(sound->remastered_looping_sound_index);
		}
	}

	return NULL;
}

#undef memcpy
extern "C" void *memcpy(void *dest, void const *src, size_t size);

long remastered_looping_sound_new(long sound_index)
{
	if (remastered_loops_enabled())
	{
		game_looping_sound_datum *sound = game_looping_sound_get(sound_index);
		looping_sound_definition *definition = looping_sound_definition_get(sound->definition_index);
		if (definition->remastered_sound.index != NONE)
		{
			long remastered_index = datum_new(game_looping_sound_data);
			if (remastered_index != NONE)
			{
				game_looping_sound_datum *remastered = game_looping_sound_get(remastered_index);

				memcpy(&remastered->state, &sound->state, sizeof(*sound) - sizeof(sound->identifier));
				remastered->definition_index = definition->remastered_sound.index;
				remastered->remastered_looping_sound_index = NONE;
				remastered->original_looping_sound_index = sound_index;
				return remastered_index;
			}
		}
	}
	return NONE;
}

void remastered_looping_sound_stop(long sound_index)
{
	if (remastered_loops_enabled())
	{
		game_looping_sound_datum *remastered = remastered_looping_sound_get(sound_index);
		if (remastered)
		{
			match_assert(THIS_FILE, 4968, remastered->flags.test(_game_looping_sound_not_attachment_bit));
			remastered->flags.set(_game_looping_sound_unattached_stop_bit, true);
		}
	}
}

void remastered_looping_sound_fadeout(long sound_index, e_looping_sound_fadeout_type type)
{
	if (remastered_loops_enabled())
	{
		game_looping_sound_datum *remastered = remastered_looping_sound_get(sound_index);
		if (remastered)
		{
			switch (type)
			{
			case _looping_sound_fadeout_fixed:
				remastered->flags.set(_game_looping_sound_unattached_stop_fixed_fadeout_bit, true);
				break;
			case _looping_sound_fadeout_immediate:
				remastered->flags.set(_game_looping_sound_unattached_stop_immediate_fadeout_bit, true);
				break;
			}
		}
	}
}

long impact_looping_sound_start(long definition_index, long impact_index)
{
	long game_looping_sound_index = NONE;

	verify_looping_sound(definition_index);
	if (definition_index != NONE)
	{
		game_looping_sound_index = datum_new(game_looping_sound_data);
		if (game_looping_sound_index != NONE)
		{
			game_looping_sound_datum *sound = game_looping_sound_get(game_looping_sound_index);

			sound->type = _game_looping_sound_impact;
			sound->state = _game_looping_sound_inactive;
			sound->impact.impact_index = impact_index;
			sound->flags.clear();
			sound->flags.set(_game_looping_sound_audible_last_frame_bit, true);
			sound->scale = 0.0f;
			sound->definition_index = definition_index;
			sound->object_attachment_index = NONE;
			sound->flags.set(_game_looping_sound_not_attachment_bit, true);
			sound->original_looping_sound_index = NONE;
			sound->remastered_looping_sound_index = remastered_looping_sound_new(game_looping_sound_index);
		}
	}

	return game_looping_sound_index;
}

long effect_looping_sound_new(long definition_index, long effect_index)
{
	long game_looping_sound_index = NONE;

	verify_looping_sound(definition_index);
	if (definition_index != NONE)
	{
		game_looping_sound_index = datum_new(game_looping_sound_data);
		if (game_looping_sound_index != NONE)
		{
			game_looping_sound_datum *sound = game_looping_sound_get(game_looping_sound_index);

			sound->type = _game_looping_sound_effect;
			sound->state = _game_looping_sound_inactive;
			sound->effect.effect_index = effect_index;
			sound->flags.clear();
			sound->flags.set(_game_looping_sound_audible_last_frame_bit, true);
			sound->scale = 0.0f;
			sound->definition_index = definition_index;
			sound->object_attachment_index = NONE;
			sound->flags.set(_game_looping_sound_not_attachment_bit, true);
			sound->original_looping_sound_index = NONE;
			sound->remastered_looping_sound_index = remastered_looping_sound_new(game_looping_sound_index);
		}
	}

	return game_looping_sound_index;
}

void impact_looping_sound_stop(long looping_sound_index)
{
	game_looping_sound_datum *sound = game_looping_sound_get(looping_sound_index);

	match_assert(THIS_FILE, 2479, sound->type==_game_looping_sound_impact);
	match_assert(THIS_FILE, 2480, sound->flags.test(_game_looping_sound_not_attachment_bit));

	sound->flags.set(_game_looping_sound_unattached_stop_bit, true);
	remastered_looping_sound_stop(looping_sound_index);
}

void effect_looping_sound_stop(long looping_sound_index)
{
	game_looping_sound_datum *sound = game_looping_sound_get(looping_sound_index);

	match_assert(THIS_FILE, 2526, sound->type==_game_looping_sound_effect);
	match_assert(THIS_FILE, 2527, sound->flags.test(_game_looping_sound_not_attachment_bit));

	sound->flags.set(_game_looping_sound_unattached_stop_bit, true);
	remastered_looping_sound_stop(looping_sound_index);
}


void source_get_position(long listener_index, s_sound_source const *source, real_point3d *position);

long game_sound_find_sound_environment(sound_datum const *sound)
{
	structure_bsp *structure = global_structure_bsp_get();
	long cluster_index = sound->source.spatialization_mode == _sound_spatialization_mode_absolute
		? sound->source.location.game_location.cluster_index
		: sound_manager_get_listener(sound->listener_index)->cluster_index;
	real_point3d position;

	source_get_position(sound->listener_index, &sound->source, &position);

	c_static_array<long, 1> palette_indices;
	c_static_array<long, 1> portal_indices;
	c_static_array<long, 1> cluster_indices;
	long count = 0;

	if (cluster_index != NONE)
	{
		game_sound_find_cluster_attributes<
			&structure_cluster::sound_environment_palette_index,
			&structure_cluster::reverb_sound_cluster_index,
			&structure_bsp::sound_environment_palette,
			&structure_bsp::reverb_sound_clusters,
			structure_sound_environment_palette_entry,
			&structure_sound_environment_palette_entry::sound_environment,
			k_maximum_sound_environment_palette_entries,
			1>(structure, cluster_index, &position, k_real_max, &palette_indices, NULL, &portal_indices, &cluster_indices, &count);
	}

	return c_sound_environment_palette::get_reference_index(structure, count >= 1 ? palette_indices[0] : NONE);
}
void scripted_foley_predict(long definition_index)
{
	if (definition_index != NONE)
	{
		looping_sound_definition *definition = looping_sound_definition_get(definition_index);
		short track_index;

		match_assert(THIS_FILE, 2131, definition);

		for (track_index = 0; track_index < definition->tracks.count; track_index++)
		{
			looping_sound_track *track = TAG_BLOCK_GET_ELEMENT(&definition->tracks, track_index, looping_sound_track);

			scripted_sound_predict(track->loop_sound.index);
		}
		if (definition->remastered_sound.index != NONE)
		{
			scripted_foley_predict(definition->remastered_sound.index);
		}
	}
}

void game_looping_sound_delete(long object_attachment_index, long looping_sound_index, bool delete_remastered)
{
	game_looping_sound_datum *sound = game_looping_sound_get(looping_sound_index);
	match_assert(THIS_FILE, 919, sound->original_looping_sound_index);
	if (sound->original_looping_sound_index != NONE)
	{
		game_looping_sound_get(sound->original_looping_sound_index)->remastered_looping_sound_index = NONE;
	}
	if (sound->remastered_looping_sound_index != NONE)
	{
		game_looping_sound_get(sound->remastered_looping_sound_index)->original_looping_sound_index = NONE;
		if (delete_remastered)
		{
			game_looping_sound_delete(object_attachment_index, sound->remastered_looping_sound_index, true);
		}
	}

	long scripted_sound_index = scripted_looping_sound_get_sound_index(sound->definition_index);

	match_assert(THIS_FILE, 936, scripted_sound_index!=looping_sound_index);
	match_assert(THIS_FILE, 937, scripted_sound_index==NONE || game_looping_sound_get(scripted_sound_index));
	match_assert(THIS_FILE, 938, object_attachment_index==NONE || sound->is_attached_to_object());
	match_assert(THIS_FILE, 939, sound->object_attachment_index==object_attachment_index);

	datum_delete(game_looping_sound_data, looping_sound_index);
}

bool looping_sound_definition_is_music(long definition_index)
{
	bool is_music = false;
	looping_sound_definition *definition = looping_sound_definition_get(definition_index);

	match_assert(THIS_FILE, 5007, definition);

	for (short track_index = 0; track_index < definition->tracks.count; track_index++)
	{
		looping_sound_track *track = TAG_BLOCK_GET_ELEMENT(&definition->tracks, track_index, looping_sound_track);

		if (track->loop_sound.index != NONE)
		{
			sound_definition *track_sound_definition = sound_definition_get(track->loop_sound.index);

			if (sound_class_is_music(track_sound_definition->class_index))
			{
				is_music = true;
				break;
			}
		}
	}

	return is_music;
}

static void game_sound_fade_in_at_game_begin(void)
{
	if (game_engine_running())
	{
		sound_class_set_gain("", 0.0f, 0.0f);
		sound_class_set_gain("", 1.0f, 2.0f);
		sound_class_set_gain("scripted_dialog_player", 1.0f, 0.0f);
	}
}

void game_sound_initialize_for_new_map(void)
{
	if (game_looping_sound_data)
	{
		data_make_valid(game_looping_sound_data);

		memset(game_sound_globals->listeners.get_elements(), NONE, game_sound_globals->listeners.get_total_element_size());
		game_sound_reset_scripted_dialog_timer();
		game_sound_globals->portal_occlusions.set_all(quantize_occlusion(0.0f));
		memset(game_sound_globals->scripted_impulses.get_elements(), NONE, game_sound_globals->scripted_impulses.get_total_element_size());

		game_sound_globals->global_environment_parameters.direct_gain = 1.0f;
		game_sound_globals->global_environment_parameters.direct_hf_gain = 1.0f;
		game_sound_globals->global_environment_parameters.reverb_gain = 1.0f;
		game_sound_globals->global_environment_parameters.reverb_hf_gain = 1.0f;
		game_sound_globals->global_environment_parameters.speaker_filter_frequency = k_default_speaker_filter_frequency;
		game_sound_globals->global_environment_parameters.speaker_filter_gain = 0.0f;

		sound_manager_set_global_environment(&game_sound_globals->global_environment_parameters);
	}

	game_sound_fade_in_at_game_begin();
}

void game_sound_restore(long game_state_proc_flags)
{
	bool keep_playing_cinematic_outros = TEST_BIT(game_state_proc_flags, _keep_playing_cinematic_outros_bit);

	for (long sound_index = data_next_index(game_looping_sound_data, NONE);
		sound_index != NONE;
		sound_index = data_next_index(game_looping_sound_data, sound_index))
	{
		game_looping_sound_datum *sound = game_looping_sound_get(sound_index);

		if (sound->type == _game_looping_sound_impact)
		{
			datum_delete(game_looping_sound_data, sound_index);
		}
		else if (sound->flags.test(_game_looping_sound_scripted_bit))
		{
			if (looping_sound_definition_is_music(sound->definition_index) && keep_playing_cinematic_outros)
			{
				/* The music plays its outro. */
			}
			else
			{
				looping_sound_definition *definition = (looping_sound_definition *)tag_get(LOOPING_SOUND_DEFINITION_TAG, sound->definition_index);

				if (sound->flags.test(_game_looping_sound_cinematic_music_bit) ||
					TEST_BIT(definition->flags, _looping_sound_fake_impulse_sound_bit))
				{
					datum_delete(game_looping_sound_data, sound_index);
				}
				else
				{
					scripted_looping_sound_reset_internal(sound->definition_index, sound_index);
				}
			}
		}
	}

	{
		tag_iterator the_devil;
		long definition_index;

		tag_iterator_new(&the_devil, SOUND_DEFINITION_TAG);
		while ((definition_index = tag_iterator_next(&the_devil)) != NONE)
		{
			sound_definition *definition = sound_definition_get(definition_index);
			s_sound_promotion_parameters *promotion_parameters = sound_definition_try_and_get_promotion_parameters(definition);

			if (promotion_parameters)
			{
				promotion_parameters->runtime_active_promotion_index = NONE;
				promotion_parameters->runtime_last_promotion_time = 0;
				promotion_parameters->runtime_suppression_timeout = 0;
			}
		}
	}

	sound_manager_set_global_environment(&game_sound_globals->global_environment_parameters);
	memset(game_sound_globals->scripted_impulses.get_elements(), NONE, game_sound_globals->scripted_impulses.get_total_element_size());
	game_sound_player_effects_restore();

	if (TEST_BIT(game_state_proc_flags, _restored_by_scripting_bit))
	{
		if (!game_sound_globals->suppress_ambience_update_on_revert)
		{
			game_sound_update_listeners(k_real_max);
		}
	}

	game_sound_globals->suppress_ambience_update_on_revert = false;
}

static long music_looping_sound_start(long definition_index, long source_object_index, real scale)
{
	long game_looping_sound_index = NONE;

	if (definition_index != NONE)
	{
		game_looping_sound_index = datum_new(game_looping_sound_data);
		if (game_looping_sound_index != NONE)
		{
			looping_sound_definition *definition = looping_sound_definition_get(definition_index);
			game_looping_sound_datum *sound = game_looping_sound_get(game_looping_sound_index);

			sound->type = _game_looping_sound_music;
			sound->state = _game_looping_sound_inactive;
			sound->flags.clear();
			sound->flags.set(_game_looping_sound_audible_last_frame_bit, true);
			sound->scale = scale;
			sound->definition_index = definition_index;
			sound->object_attachment_index = NONE;
			sound->flags.set(_game_looping_sound_not_attachment_bit, true);

			if (definition->music_play_time > 0.0f)
			{
				sound->music.stop_tick = game_time_get() + game_seconds_to_ticks_round(definition->music_play_time);
			}
			else
			{
				sound->music.stop_tick = NONE;
			}
			sound->original_looping_sound_index = NONE;
			sound->remastered_looping_sound_index = remastered_looping_sound_new(game_looping_sound_index);
		}
	}

	return game_looping_sound_index;
}

static void scripted_looping_sound_stop_internal(long definition_index, e_looping_sound_fadeout_type fadeout_type)
{
	if (definition_index != NONE)
	{
		long scripted_sound_index = scripted_looping_sound_get_sound_index(definition_index);

		if (scripted_sound_index != NONE)
		{
			game_looping_sound_datum *sound = game_looping_sound_get(scripted_sound_index);

			sound->flags.set(_game_looping_sound_scripted_bit, false);
			unattached_looping_sound_stop(scripted_sound_index);
			scripted_looping_sound_reset_internal(definition_index, NONE);

			switch (fadeout_type)
			{
				case _looping_sound_fadeout_fixed:
					sound->flags.set(_game_looping_sound_unattached_stop_fixed_fadeout_bit, true);
					break;
				case _looping_sound_fadeout_immediate:
					sound->flags.set(_game_looping_sound_unattached_stop_immediate_fadeout_bit, true);
					break;
			}
			remastered_looping_sound_fadeout(scripted_sound_index, fadeout_type);
		}
	}
}

void scripted_looping_sound_stop(long definition_index)
{
	scripted_looping_sound_stop_internal(definition_index, _looping_sound_fadeout_none);
}

void scripted_looping_sound_stop_immediately(long definition_index)
{
	scripted_looping_sound_stop_internal(definition_index, _looping_sound_fadeout_immediate);
}

static void scripted_music_stop_all(void)
{
	for (long sound_index = data_next_index(game_looping_sound_data, NONE);
		sound_index != NONE;
		sound_index = data_next_index(game_looping_sound_data, sound_index))
	{
		game_looping_sound_datum *sound = game_looping_sound_get(sound_index);

		if ((sound->type == _game_looping_sound_unattached || sound->type == _game_looping_sound_music) &&
			looping_sound_definition_is_music(sound->definition_index))
		{
			scripted_looping_sound_stop_internal(sound->definition_index, _looping_sound_fadeout_fixed);
		}
	}
}

void scripted_looping_sound_start(long definition_index, long source_object_index, real scale)
{
	if (definition_index != NONE)
	{
		looping_sound_definition *definition = looping_sound_definition_get(definition_index);

		match_assert(THIS_FILE, 2158, definition);

		scripted_looping_sound_stop(definition_index);
		match_assert(THIS_FILE, 2167, scripted_looping_sound_get_sound_index(definition_index)==NONE);

		if (TEST_BIT(definition->flags, _looping_sound_stops_music_bit))
		{
			scripted_music_stop_all();
		}

		bool sound_is_music = looping_sound_definition_is_music(definition_index);
		long sound_index = sound_is_music ?
			music_looping_sound_start(definition_index, source_object_index, scale) :
			unattached_looping_sound_start(definition_index, source_object_index, scale);
		if (sound_index != NONE)
		{
			scripted_looping_sound_reset_internal(definition_index, sound_index);

			if (sound_is_music && cinematic_in_progress())
			{
				game_looping_sound_datum *sound = game_looping_sound_get(sound_index);

				sound->flags.set(_game_looping_sound_cinematic_music_bit, true);
			}
		}
	}
}

void scripted_looping_sound_set_alternate(long definition_index, bool alternate)
{
	if (definition_index != NONE)
	{
		long scripted_sound_index = scripted_looping_sound_get_sound_index(definition_index);
		if (scripted_sound_index != NONE)
		{
			game_looping_sound_datum *sound = game_looping_sound_get(scripted_sound_index);

			sound->flags.set(_game_looping_sound_alternate_bit, alternate);
			if (sound->remastered_looping_sound_index != NONE)
			{
				game_looping_sound_datum *remastered = game_looping_sound_get(sound->remastered_looping_sound_index);
				remastered->flags.set(_game_looping_sound_alternate_bit, alternate);
			}
		}
	}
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
			if (sound->remastered_looping_sound_index != NONE)
			{
				game_looping_sound_datum *remastered = game_looping_sound_get(sound->remastered_looping_sound_index);
				remastered->scale = PIN(scale, 0.0f, 1.0f);
			}
		}
	}
}
e_language get_active_language(void);

long scripted_sound_time_explicit_game_ticks(long definition_index, long total_playing_time_in_hs_ticks)
{
	long time_left = 0;

	if (definition_index != NONE)
	{
		long scripted_datum_index = scripted_sound_find_internal(definition_index);

		if (scripted_datum_index != NONE)
		{
			s_game_sound_impulse_datum *scripted_impulse_sound = &game_sound_globals->scripted_impulses[scripted_datum_index];
			real playing_time_seconds = hs_ticks_to_seconds(total_playing_time_in_hs_ticks);
			long playing_time_ticks = game_seconds_to_ticks_round(playing_time_seconds);

			time_left = playing_time_ticks - (game_time_get() - scripted_impulse_sound->start_time);
			time_left = MAX(time_left, 0);
		}

		if (total_playing_time_in_hs_ticks != game_sound_get_scripting_time(definition_index) &&
			(get_active_language() == k_first_language || debug_sound_impulse_time))
		{
			error(
				_error_silent,
				"###WARNING: sound_impulse_time called with expected_hs_ticks %d, should be (sound_impulse_time %s %d)",
				total_playing_time_in_hs_ticks,
				tag_get_name(definition_index),
				game_sound_get_scripting_time(definition_index));
		}
	}

	return time_left;
}

long scripted_sound_time_explicit_hs_ticks(long definition_index, long total_playing_time_in_hs_ticks)
{
	long time_left_game_ticks = scripted_sound_time_explicit_game_ticks(definition_index, total_playing_time_in_hs_ticks);
	real time_left_seconds = game_ticks_to_seconds((real)time_left_game_ticks);

	return hs_seconds_to_ticks(time_left_seconds);
}

long scripted_sound_time_legacy_do_not_use(long definition_index)
{
	error(
		_error_silent,
		"###WARNING: Using deprecated version of sound_impulse_time, use (sound_impulse_time %s %d)",
		tag_get_name(definition_index),
		game_sound_get_scripting_time(definition_index));

	return scripted_sound_time_explicit_hs_ticks(definition_index, game_sound_get_scripting_time(definition_index));
}

void scripted_sound_stop(long definition_index)
{
	if (sound_is_disabled())
	{
		return;
	}

	if (definition_index != NONE)
	{
		long scripted_datum_index = scripted_sound_find_internal(definition_index);

		if (scripted_datum_index != NONE)
		{
			s_game_sound_impulse_datum *scripted_impulse_sound = &game_sound_globals->scripted_impulses[scripted_datum_index];

			game_sound_impulse_stop(scripted_impulse_sound->sound_impulse_index);
			scripted_impulse_sound->sound_impulse_index = NONE;
			scripted_impulse_sound->start_time = NONE;
			scripted_impulse_sound->sound_definition_index = NONE;
		}
	}
}

void scripting_game_sound_enable_ambience_details(bool enable)
{
	game_sound_globals->allow_details_in_cinematics = enable;
}

void impact_looping_sound_set_alternate(long looping_sound_index, bool use_alternate)
{
	game_looping_sound_datum *sound = game_looping_sound_get(looping_sound_index);

	match_assert(THIS_FILE, 2462, sound->type==_game_looping_sound_impact);
	match_assert(THIS_FILE, 2463, sound->flags.test(_game_looping_sound_not_attachment_bit));

	sound->flags.set(_game_looping_sound_alternate_bit, use_alternate);
	if (sound->remastered_looping_sound_index != NONE)
	{
		impact_looping_sound_set_alternate(sound->remastered_looping_sound_index, use_alternate);
	}
}

real game_sound_get_cluster_distance(long start_cluster_index, long end_cluster_index)
{
	structure_bsp *structure = global_structure_bsp_get();

	match_assert(THIS_FILE, 4407, IN_RANGE(start_cluster_index, 0, structure->clusters.count-1));
	match_assert(THIS_FILE, 4408, IN_RANGE(end_cluster_index, 0, structure->clusters.count-1));

	return structure_get_cluster_distance(structure, start_cluster_index, end_cluster_index);
}

void game_sound_compute_cluster_pas(long cluster_index, c_static_flags<MAXIMUM_CLUSTERS_PER_STRUCTURE> *out_sound_pas)
{
	match_assert(THIS_FILE, 4380, out_sound_pas);

	structure_bsp *structure = global_structure_bsp_get();

	memset(out_sound_pas, 0, sizeof(*out_sound_pas));

	if (cluster_index != NONE)
	{
		for (short other_cluster_index = 0; other_cluster_index < structure->clusters.count; other_cluster_index++)
		{
			real cluster_distance = structure_get_cluster_distance(structure, cluster_index, other_cluster_index);

			if (cluster_distance < k_maximum_cluster_distance)
			{
				out_sound_pas->set(other_cluster_index, true);
			}
		}
	}
}

void object_impulse_playing_in_channel(
	long object_index,
	long sound_definition_index,
	long sound_datum_index,
	void *update_data)
{
	sound_definition *definition = sound_definition_get(sound_definition_index);

	if (unit_try_and_get(object_index) && sound_class_get(match_assert_return(THIS_FILE, 4069, definition))->is_speech())
	{
		s_sound_definition_extra_info *extra_info = sound_definition_try_and_get_extra_info(definition);

		if (extra_info)
		{
			geometry_cache_block_precache(&extra_info->block_info[get_active_language()], true);
		}
	}
}

static void game_sound_set_mouth_aperture(long object_index, real mouth_aperture)
{
	if (game_looping_sound_data->valid && unit_try_and_get(object_index))
	{
		unit_set_mouth_aperture(object_index, mouth_aperture);
	}
}

static void game_sound_set_lipsync_data(
	long object_index,
	long sound_definition_index,
	s_sound_permutation const *sound_permutation,
	real elapsed_time)
{
	s_sound_permutation_dialogue_info const *dialogue_info =
		sound_definition_get_permutation_dialogue_info(sound_definition_index, sound_permutation->permutation_info_index);

	match_assert(THIS_FILE, 4280, dialogue_info);

	if (dialogue_info->lipsync_data_size > 0 && game_looping_sound_data->valid && unit_try_and_get(object_index))
	{
		s_sound_encoded_dialogue_section *encoded_dialogue_section = sound_definition_get_encoded_dialogue_section(sound_definition_index);
		tag_data fake_lipsync_data;

		fake_lipsync_data.offset_from_base_address = tag_address_to_offset(TAG_DATA_GET_POINTER(
			&encoded_dialogue_section->encoded_data,
			dialogue_info->lipsync_data_offset,
			dialogue_info->lipsync_data_size,
			void));
		fake_lipsync_data.size = dialogue_info->lipsync_data_size;
#ifdef TAG_BUILD
		fake_lipsync_data.definition = &sound_lipsync_data;
#endif

		unit_animation_process_lipsync_data(object_index, sound_definition_index, &fake_lipsync_data, elapsed_time);
	}
}

void update_unit_impulse_sound(
	long object_index,
	long sound_definition_index,
	long range_index,
	long permutation_index,
	real estimated_seconds_played)
{
	sound_definition *definition = sound_definition_get(sound_definition_index);

	match_assert(THIS_FILE, 4119, definition);

	if (!TEST_BIT(definition->flags, _sound_definition_dont_bother_with_lipsync_bit) &&
		sound_class_get(definition)->is_speech())
	{
		s_sound_definition_extra_info *extra_info = sound_definition_try_and_get_extra_info(definition);

		if (extra_info &&
			(geometry_cache_block_precache(&extra_info->block_info[get_active_language()], true) || extra_info->encoded_dialogue_section.count > 0))
		{
			s_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(definition, range_index);

			game_sound_set_mouth_aperture(
				object_index,
				sound_permutation_get_real_mouth_aperture(
					sound_definition_index,
					(short)range_index,
					(short)permutation_index,
					(short)hs_seconds_to_ticks(estimated_seconds_played)));
			game_sound_set_lipsync_data(
				object_index,
				sound_definition_index,
				sound_pitch_range_get_permutation(pitch_range, permutation_index),
				estimated_seconds_played);
		}
	}
}

void notify_object_impulse_sound(
	long object_index,
	s_sound_attachment_data const *attachment_data,
	long sound_definition_index,
	long range_index,
	s_sound_permutation const *playing_permutation,
	real estimated_seconds_played)
{
	if (object_index != NONE && playing_permutation && unit_try_and_get(object_index))
	{
		sound_definition *definition = sound_definition_get(sound_definition_index);

		match_assert(THIS_FILE, 4098, definition);

		update_unit_impulse_sound(
			object_index,
			sound_definition_index,
			range_index,
			playing_permutation - sound_pitch_range_get_permutation(sound_definition_get_pitch_range(definition, range_index), 0),
			estimated_seconds_played);
	}
}

#undef memcmp
extern "C" int memcmp(void const *, void const *, size_t);

bool are_sound_attachments_equivalent(
	s_sound_attachment_data const *lhs_attachment,
	s_sound_attachment_data const *rhs_attachment)
{
	return memcmp(lhs_attachment, rhs_attachment, sizeof(s_sound_attachment_data)) == 0;
}

void game_sound_initialize(void)
{
	status_lines_initialize(background_sound_meters, &background_sound_meter_display, NUMBEROF(background_sound_meters));

	game_looping_sound_data = data_new("object looping sounds", k_maximum_game_looping_sounds, sizeof(game_looping_sound_datum), 0, THIS_FILE, 592, g_gamestate_allocation);
	game_sound_globals = (s_game_sound_globals *)game_state_malloc("game sound globals", NULL, sizeof(s_game_sound_globals));

	status_lines_initialize(reverb_meters, &debug_sound_environment, NUMBEROF(reverb_meters));
}

void game_sound_dispose(void)
{
	if (game_looping_sound_data)
	{
		game_looping_sound_data = NULL;
	}
}

void game_sound_clear(long game_state_proc_flags)
{
	for (long sound_index = data_next_index(game_looping_sound_data, NONE);
		sound_index != NONE;
		sound_index = data_next_index(game_looping_sound_data, sound_index))
	{
		game_looping_sound_datum *sound = game_looping_sound_get(sound_index);
		long scripted_sound_index = scripted_looping_sound_get_sound_index(sound->definition_index);

		if (scripted_sound_index == sound_index)
		{
			match_assert(THIS_FILE, 700, sound->flags.test(_game_looping_sound_scripted_bit));

			scripted_looping_sound_reset_internal(sound->definition_index, NONE);
		}
		else if (scripted_sound_index != NONE)
		{
			game_looping_sound_datum *scripted_sound = game_looping_sound_get(scripted_sound_index);

			match_assert(THIS_FILE, 708, sound->definition_index==scripted_sound->definition_index);
		}
	}
}

void game_sound_dispose_from_old_map(void)
{
	if (game_looping_sound_data && game_looping_sound_data->valid)
	{
		game_sound_clear(0);
		data_make_invalid(game_looping_sound_data);
		game_sound_reset_scripted_dialog_timer();
	}
}

void platform_sound_dispose_from_old_structure_bsp(void);

void game_sound_dispose_from_old_structure_bsp(void)
{
	platform_sound_dispose_from_old_structure_bsp();
}

void scripting_looping_sound_spam(void)
{
	tag_iterator loop_iterator;
	long loop_index;

	tag_iterator_new(&loop_iterator, LOOPING_SOUND_DEFINITION_TAG);
	while ((loop_index = tag_iterator_next(&loop_iterator)) != NONE)
	{
		looping_sound_definition *loop_definition = looping_sound_definition_get(loop_index);

		if (!TEST_BIT(loop_definition->flags, _looping_sound_fake_impulse_sound_bit))
		{
			scripted_looping_sound_start(loop_index, NONE, 1.0f);
		}
	}
}


__declspec(noinline) bool sound_is_first_person(long owner_object_index)
{
	if (owner_object_index != NONE)
	{
		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			if (players_user_is_active(user_index) && first_person_spatialization(user_index))
			{
				long player_unit_index = player_get_unit_index_from_user_index(user_index);
				bool player_owns_object = object_owns_object(player_unit_index, owner_object_index);
				bool object_owns_player = object_owns_object(owner_object_index, player_unit_index);
				bool same_parent = object_get_ultimate_parent(owner_object_index) == object_get_ultimate_parent(player_unit_index);

				if (player_unit_index != NONE && (player_owns_object || object_owns_player || same_parent))
				{
					return true;
				}
			}
		}
	}
	return false;
}

template void c_static_flags<k_maximum_background_sound_palette_entries>::fill(long count, byte value);

long attached_looping_sound_new(long object_index, long definition_index, long attachment_index, string_id object_function_reference)
{
	long sound_index = game_looping_sound_attachment_new(object_index, definition_index, attachment_index, object_function_reference);
	if (sound_index != NONE)
	{
		game_looping_sound_datum *sound = game_looping_sound_get(sound_index);
		sound->original_looping_sound_index = NONE;
		sound->remastered_looping_sound_index = remastered_looping_sound_new(sound_index);
	}
	return sound_index;
}

template<>
void c_static_flags<MAXIMUM_CLUSTERS_PER_STRUCTURE>::clear_range(long count)
{
	long const t_type_maximum_count = MAXIMUM_CLUSTERS_PER_STRUCTURE;
	long const total_flag_count = BIT_VECTOR_SIZE_IN_LONGS(t_type_maximum_count);

	match_assert(STATIC_ARRAYS_H, 2051, IN_RANGE_INCLUSIVE(count, 0, t_type_maximum_count));

	if (count)
	{
		long flag_containing_bit = BIT_VECTOR_SIZE_IN_LONGS(count) - 1;
		match_assert(STATIC_ARRAYS_H, 2065, VALID_INDEX(flag_containing_bit, total_flag_count));

		if (flag_containing_bit)
		{
			long byte_count = flag_containing_bit * sizeof(unsigned long);
			byte *address = (byte *)m_flags;
			match_assert(STATIC_ARRAYS_H, 2072, (address + byte_count) <= (byte*)&m_flags[total_flag_count]);
			memset(address, 0, byte_count);
		}

		m_flags[flag_containing_bit] &= ~((1ULL << (count - flag_containing_bit * LONG_BITS)) - 1);
	}
}

template void c_static_flags<MAXIMUM_CLUSTERS_PER_STRUCTURE>::clear_range(long count);

void compute_combined_pas(void)
{
	structure_bsp *structure = global_structure_bsp_get();

	g_combined_pas.clear_range(structure->clusters.count);

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		s_sound_listener const *listener = sound_manager_get_listener(user_index);

		if (listener->valid && listener->cluster_index != NONE)
		{
			for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
			{
				real distance = structure_get_cluster_distance(structure, cluster_index, listener->cluster_index);

				if (distance < k_maximum_cluster_distance)
				{
					g_combined_pas.set(cluster_index, true);
				}
			}
		}
	}
}

static char looping_sound_get_spatialization_mode(long definition_index, long owner_object_index, char default_spatialization)
{
	char spatialization_mode = default_spatialization;

	update_spatialization_if_first_person(owner_object_index, &spatialization_mode, NULL);

	return spatialization_mode;
}

void game_looping_sound_get_source(long game_looping_sound_index, s_sound_source *out_source)
{
	game_looping_sound_datum *looping_sound = game_looping_sound_get(game_looping_sound_index);
	looping_sound_definition *definition = looping_sound_definition_get(looping_sound->definition_index);

	out_source->flags.clear();
	out_source->gain_db = looping_sound->get_additional_gain_db();
	out_source->volume_type = _sound_volume_sphere;

	switch (looping_sound->type)
	{
		case _game_looping_sound_impact:
		{
			out_source->spatialization_mode = _sound_spatialization_mode_absolute;

			if (!looping_sound->flags.test(_game_looping_sound_unattached_stop_bit))
			{
				(DATUM_GET(g_impact_data, looping_sound->impact.impact_index, c_impact))->update_looping_sound(&out_source->location, &out_source->scale);
			}
			else
			{
				out_source->flags.set(_sound_source_invalid_bit, true);
				out_source->scale = 0.0f;
				memset(&out_source->location, 0, sizeof(out_source->location));
				scenario_location_from_point(&out_source->location.game_location, global_origin3d);
				out_source->location.quantized_forward = game_sound_quantize_normal3d(global_up3d);
			}

			break;
		}

		case _game_looping_sound_effect:
		{
			bool use_old_source = true;

			out_source->spatialization_mode = _sound_spatialization_mode_absolute;

			if (!looping_sound->flags.test(_game_looping_sound_unattached_stop_bit))
			{
				real_vector3d forward;

				use_old_source = !effect_update_attached_sound(
					looping_sound->effect.effect_index,
					&out_source->location.position,
					&forward,
					&out_source->scale);

				if (!use_old_source)
				{
					out_source->location.quantized_forward = game_sound_quantize_normal3d(&forward);
					out_source->location.translational_velocity = *effect_get_velocity(looping_sound->effect.effect_index);
					scenario_location_from_point(&out_source->location.game_location, &out_source->location.position);
				}
			}

			if (use_old_source)
			{
				out_source->flags.set(_sound_source_invalid_bit, true);
				out_source->scale = 0.0f;
				memset(&out_source->location, 0, sizeof(out_source->location));
				scenario_location_from_point(&out_source->location.game_location, global_origin3d);
				out_source->location.quantized_forward = game_sound_quantize_normal3d(global_up3d);
			}

			break;
		}

		case _game_looping_sound_unattached:
		{
			if (looping_sound->get_unattached_cluster_index() != NONE)
			{
				out_source->location.game_location.cluster_index = (short)looping_sound->get_unattached_cluster_index();
				out_source->location.game_location.leaf_index = NONE;
				out_source->location.game_location.structure_bsp_index = (short)looping_sound->get_unattached_background_sound_structure_bsp_index();
				out_source->flags.set(_sound_source_unspatialized_cluster_valid_bit, true);
			}

			/* falls through: the original has an empty loop here, probably a macro that says so */
			do { } while (0);
		}

		default:
		{
			if (!looping_sound->flags.test(_game_looping_sound_not_attachment_bit))
			{
				if (FLAG(object_get_type(looping_sound->get_object_index())) & _object_mask_sound_scenery)
				{
					sound_scenery_datum *sound_scenery = sound_scenery_get(looping_sound->object.object_index);

					out_source->volume_type = sound_scenery->sound_scenery.volume_type;
					out_source->cylinder_height = sound_scenery->sound_scenery.height;

					if (sound_scenery->sound_scenery.override_minimum_distance > 0.0f)
					{
						out_source->flags.set(_sound_source_overrides_minimum_distance_bit, true);
						out_source->override_minimum_distance = sound_scenery->sound_scenery.override_minimum_distance;
					}

					if (sound_scenery->sound_scenery.override_maximum_distance > 0.0f)
					{
						out_source->flags.set(_sound_source_overrides_maximum_distance_bit, true);
						out_source->override_maximum_distance = sound_scenery->sound_scenery.override_maximum_distance;
					}

					if (sound_scenery->sound_scenery.override_inner_cone_angle > 0.0f)
					{
						out_source->flags.set(_sound_source_overrides_inner_cone_angle_bit, true);
						out_source->quantized_override_inner_cone_angle =
							sound_source_quantize_cone_angle(sound_scenery->sound_scenery.override_inner_cone_angle);
					}

					if (sound_scenery->sound_scenery.override_outer_cone_angle > 0.0f)
					{
						out_source->flags.set(_sound_source_overrides_outer_cone_angle_bit, true);
						out_source->quantized_override_outer_cone_angle =
							sound_source_quantize_cone_angle(sound_scenery->sound_scenery.override_outer_cone_angle);
					}

					if (sound_scenery->sound_scenery.override_outer_cone_gain_db.to_real() < 0.0f)
					{
						out_source->flags.set(_sound_source_overrides_outer_cone_gain_bit, true);
						out_source->override_outer_cone_gain_db = sound_scenery->sound_scenery.override_outer_cone_gain_db;
					}
				}

				object_get_function_value(
					looping_sound->get_object_index(),
					looping_sound->object.object_function_reference,
					&out_source->scale);
			}
			else
			{
				out_source->scale = looping_sound->scale;
			}

			if (looping_sound->is_attached_to_object())
			{
				object_marker marker;

				object_get_markers_by_string_id(
					looping_sound->get_object_index(),
					looping_sound->get_object_attachment_marker_id(),
					&marker,
					1);

				out_source->location.position = marker.matrix.position;
				out_source->location.quantized_forward = game_sound_quantize_normal3d(&marker.matrix.forward);
				object_get_velocities(looping_sound->get_object_index(), &out_source->location.translational_velocity, NULL);
				object_get_location(looping_sound->get_object_index(), &out_source->location.game_location);

				out_source->spatialization_mode = looping_sound_get_spatialization_mode(
					looping_sound->definition_index,
					looping_sound->get_object_index(),
					_sound_spatialization_mode_absolute);

				if (TEST_BIT(definition->flags, _looping_sound_always_spatialized_bit) &&
					out_source->spatialization_mode == _sound_spatialization_mode_none)
				{
					out_source->spatialization_mode = _sound_spatialization_mode_absolute;
					out_source->flags.set(_sound_source_dont_obstruct_bit, true);
				}
			}
			else
			{
				out_source->spatialization_mode = _sound_spatialization_mode_none;
			}

			if (looping_sound->flags.test(_game_looping_sound_scripted_bit))
			{
				out_source->flags.set(_sound_source_override_sound_class_disabled_bit, true);
			}

			break;
		}
	}
}

long game_ticks_to_scaled_ticks(long ticks);

static long generate_game_looping_sound_controller_identifier(long game_looping_sound_index, long object_index)
{
	return object_index == NONE ?
		create_sound_identifier(game_looping_sound_index, _sound_identifier_game_sound) :
		create_sound_identifier(object_index, _sound_identifier_object);
}

static bool audible_to_any_listener(real_point3d const *sound_source, real max_distance)
{
	bool audible = false;
	real max_distance_squared = max_distance * max_distance;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		s_sound_listener const *listener = sound_manager_get_listener(user_index);

		if (listener->valid && distance_squared3d(sound_source, &listener->matrix.position) <= max_distance_squared)
		{
			audible = true;
			break;
		}
	}

	return audible;
}

static real game_sound_get_fixed_fadeout_time(void)
{
	real fadeout_time = 4.0f;
	s_sound_globals_definition *sound_globals = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), sound_globals, 0, s_sound_globals_definition);

	match_assert(THIS_FILE, 5262, sound_globals);

	if (sound_globals->sound_mix_reference.index != NONE)
	{
		s_sound_mix_configuration_definition *sound_mix = (s_sound_mix_configuration_definition *)tag_get(SOUND_MIX_DEFINITION_TAG, sound_globals->sound_mix_reference.index);

		match_assert(THIS_FILE, 5267, sound_mix);
		fadeout_time = sound_mix->global_mix.game_music_fade_out_time;
	}

	return fadeout_time;
}

static long game_sound_get_loop_identifier(long game_loop_sound_index)
{
	game_looping_sound_datum *game_loop = game_looping_sound_get(game_loop_sound_index);
	long identifier = game_loop_sound_index;
	long palette_index = game_loop->get_unattached_background_sound_palette_index();

	if (palette_index != NONE)
	{
		identifier = create_sound_identifier(game_loop->definition_index, _sound_identifier_background_sound);
	}

	return identifier;
}

void update_potentially_audible_looping_sound(long sound_index)
{
	game_looping_sound_datum *looping_sound = game_looping_sound_get(sound_index);
	looping_sound_definition *definition = looping_sound_definition_get(looping_sound->definition_index);

	match_assert(THIS_FILE, 2540, definition);

	real unused_object_function_output = looping_sound->scale;
	bool audible_last_frame = looping_sound->flags.test(_game_looping_sound_audible_last_frame_bit);
	bool active = !looping_sound->flags.test(_game_looping_sound_not_attachment_bit) ?
		object_get_function_value(looping_sound->get_object_index(), looping_sound->object.object_function_reference, &unused_object_function_output) :
		!looping_sound->flags.test(_game_looping_sound_unattached_stop_bit);

	long loop_identifier = game_sound_get_loop_identifier(sound_index);
	long controller_identifier = NONE;

	if ((TEST_BIT(definition->flags, _looping_sound_synchronize_bit) && looping_sound->is_attached_to_object()) ||
		TEST_BIT(definition->flags, _looping_sound_synchronize_tracks_bit))
	{
		controller_identifier = generate_game_looping_sound_controller_identifier(sound_index, looping_sound->get_object_index());
	}

	if (active || (looping_sound->state != _game_looping_sound_inactive && audible_last_frame))
	{
		unsigned long playback_flags = 0;
		SET_FLAG(playback_flags, _sound_playback_first_person_bit, !TEST_BIT(definition->flags, _looping_sound_always_spatialized_bit));
		SET_FLAG(playback_flags, _sound_playback_3d_bit,
			TEST_BIT(k_spatialized_game_looping_sound_types, looping_sound->type) &&
			!TEST_BIT(definition->flags, _looping_sound_fake_spatialized_bit));

		if (looping_sound->is_attached_to_object() && sound_is_first_person(looping_sound->get_object_index()))
		{
			SET_BIT(playback_flags, 7, true);
		}

		s_sound_source source;

		memset(&source, 0, sizeof(source));
		game_looping_sound_get_source(sound_index, &source);

		real max_distance = source.flags.test(_sound_source_overrides_maximum_distance_bit) ?
			source.override_maximum_distance :
			definition->runtime_maximum_distance;

		unsigned long loop_flags = 0;
		SET_FLAG(loop_flags, _looping_sound_use_alternate_bit, looping_sound->flags.test(_game_looping_sound_alternate_bit));
		SET_FLAG(loop_flags, _looping_sound_dont_play_details_bit, looping_sound->flags.test(_game_looping_sound_dont_play_details_bit));
		SET_FLAG(loop_flags, _looping_sound_music_bit, looping_sound->type == _game_looping_sound_music);

		if (!TEST_BIT(playback_flags, _sound_playback_3d_bit) ||
			source.flags.test(_sound_source_invalid_bit) ||
			audible_to_any_listener(&source.location.position, max_distance))
		{
			if (active)
			{
				e_looping_sound_refresh_state command;
				bool never_use_start = false;

				if (cinematic_in_progress() && looping_sound->is_attached_to_object())
				{
					e_object_type object_type = object_get_type(looping_sound->get_object_index());

					if (TEST_BIT(_object_mask_vehicle, object_type))
					{
						never_use_start = true;
					}
				}

				if (never_use_start || TEST_BIT(k_game_looping_sound_active_flags, looping_sound->state))
				{
					command = _looping_sound_refresh_loop;
					looping_sound->state = _game_looping_sound_active;
				}
				else
				{
					command = _looping_sound_refresh_start;
					looping_sound->state = _game_looping_sound_starting;
				}

				if (sound_refresh_looping(looping_sound->definition_index, playback_flags, loop_identifier, controller_identifier, &source, command, loop_flags, 0.0f))
				{
					match_assert(THIS_FILE, 2660, TEST_BIT(definition->flags, _looping_sound_fake_impulse_sound_bit));

					looping_sound->flags.set(_game_looping_sound_unattached_stop_bit, true);
					looping_sound->state = _game_looping_sound_inactive;
				}
				else
				{
					sound_effect_manager_refresh_from_loop(looping_sound->definition_index, loop_identifier, controller_identifier, playback_flags, command);

					if (controller_identifier != NONE)
					{
						s_sound_source controller_source = source;

						if (looping_sound->is_attached_to_object())
						{
							real_vector3d forward;

							object_get_origin(looping_sound->get_object_index(), &controller_source.location.position);
							object_get_orientation(looping_sound->get_object_index(), &forward, NULL);
							/* the direction goes to the wrong source: nothing uses this one any more */
							source.location.quantized_forward = game_sound_quantize_normal3d(&forward);
							object_get_velocities(looping_sound->get_object_index(), &controller_source.location.translational_velocity, NULL);
						}

						sound_playback_controller_refresh(controller_identifier, &controller_source);
					}
				}
			}
			else
			{
				real fadeout_time = looping_sound->flags.test(_game_looping_sound_unattached_stop_fixed_fadeout_bit) ?
					game_sound_get_fixed_fadeout_time() :
					looping_sound->flags.test(_game_looping_sound_unattached_stop_immediate_fadeout_bit) ? 0.01f : 0.0f;

				if (!audible_last_frame ||
					sound_refresh_looping(looping_sound->definition_index, playback_flags, loop_identifier, controller_identifier, &source, _looping_sound_refresh_stop, loop_flags, fadeout_time))
				{
					looping_sound->state = _game_looping_sound_inactive;
				}
				else
				{
					looping_sound->state = _game_looping_sound_deactivating;
					sound_effect_manager_refresh_from_loop(looping_sound->definition_index, loop_identifier, controller_identifier, playback_flags, _looping_sound_refresh_stop);
				}
			}

			looping_sound->flags.set(_game_looping_sound_audible_last_frame_bit, true);
		}
		else
		{
			sound_effect_manager_loop_inaudible(looping_sound->definition_index, loop_identifier, controller_identifier);
			looping_sound->flags.set(_game_looping_sound_audible_last_frame_bit, false);
		}
	}
	else
	{
		if (looping_sound->state != _game_looping_sound_inactive)
		{
			looping_sound->state = _game_looping_sound_inactive;
		}
	}

	if (looping_sound->state == _game_looping_sound_inactive &&
		looping_sound->flags.test_range(_game_looping_sound_unattached_stop_bit, _game_looping_sound_unattached_stop_immediate_fadeout_bit))
	{
		sound_effect_manager_loop_stopped(looping_sound->definition_index, loop_identifier, controller_identifier);

		if (looping_sound->flags.test(_game_looping_sound_not_attachment_bit))
		{
			if (scripted_looping_sound_get_sound_index(looping_sound->definition_index) == sound_index)
			{
				scripted_looping_sound_reset_internal(looping_sound->definition_index, NONE);
			}

			game_looping_sound_delete(NONE, sound_index, false);
		}
	}
}

static void game_sound_impulses_update(void)
{
	for (long scripted_impulse_index = 0; scripted_impulse_index < game_sound_globals->scripted_impulses.get_count(); scripted_impulse_index++)
	{
		s_game_sound_impulse_datum *scripted_impulse_sound = &game_sound_globals->scripted_impulses[scripted_impulse_index];

		if (scripted_impulse_sound->fake_cinematic_lipsync)
		{
			bool finished = true;

			if (unit_try_and_get(scripted_impulse_sound->attached_to_object_index))
			{
				real elapsed_seconds = game_ticks_to_seconds((real)(game_time_get() - scripted_impulse_sound->start_time));
				real total_seconds = game_sound_deterministic_get_permutation_playing_time(
					scripted_impulse_sound->sound_definition_index,
					&scripted_impulse_sound->deterministic_permutation);

				update_unit_impulse_sound(
					scripted_impulse_sound->attached_to_object_index,
					scripted_impulse_sound->sound_definition_index,
					scripted_impulse_sound->deterministic_permutation.pitch_range_index,
					scripted_impulse_sound->deterministic_permutation.permutation_index,
					elapsed_seconds);

				finished = elapsed_seconds > game_ticks_to_seconds((real)game_ticks_to_scaled_ticks(10)) + total_seconds;
			}

			if (finished)
			{
				scripted_impulse_sound->sound_definition_index = NONE;
				scripted_impulse_sound->fake_cinematic_lipsync = false;
				scripted_impulse_sound->attached_to_object_index = NONE;
			}
		}
	}
}

static bool location_potentially_audible(location *location)
{
	match_assert(THIS_FILE, 4445, location->cluster_index>=NONE && location->cluster_index<global_structure_bsp_get()->clusters.count);

	return location->cluster_index != NONE && g_combined_pas.test(location->cluster_index);
}

void game_sound_update(real dt)
{
	if (sound_is_disabled())
	{
		return;
	}

	sound_update();
	compute_combined_pas();
	game_sound_update_listeners(dt);
	game_sound_player_effects_update(dt);
	game_sound_impulses_update();

	e_sound_class_ducker ducker = _sound_class_ducker_none;

	if (cinematic_in_progress())
	{
		ducker = _sound_class_ducker_cutscene;
	}
	else if (game_sound_globals->dialog_ducker_stop_tick >= game_time_get())
	{
		ducker = _sound_class_ducker_scripted_dialog;
	}

	sound_manager_set_ducker(ducker);

	{
		c_data_iterator<game_looping_sound_datum> loop_iterator;

		loop_iterator.begin(game_looping_sound_data);
		while (loop_iterator.next())
		{
			game_looping_sound_datum *sound = loop_iterator.get_datum();
			long sound_index = loop_iterator.get_index();

			if (sound->type == _game_looping_sound_music)
			{
				long stop_tick = sound->get_music_stop_tick();

				if (stop_tick != NONE && stop_tick <= game_time_get())
				{
					unattached_looping_sound_stop(sound_index);
				}
			}

			if (!sound->is_attached_to_object())
			{
				update_potentially_audible_looping_sound(sound_index);
			}
			else if (sound->flags.test(_game_looping_sound_not_attachment_bit) &&
				!object_try_and_get(sound->get_object_index()))
			{
				if (scripted_looping_sound_get_sound_index(sound->definition_index) == sound_index)
				{
					scripted_looping_sound_reset_internal(sound->definition_index, NONE);
				}

				game_looping_sound_delete(NONE, sound_index, true);
			}
			else if (object_is_connected_to_map(sound->get_object_index()))
			{
				location location;

				object_get_location(sound->get_object_index(), &location);
				if (location_potentially_audible(&location))
				{
					update_potentially_audible_looping_sound(sound_index);
				}
				else
				{
					sound->flags.set(_game_looping_sound_audible_last_frame_bit, false);
				}
			}
		}
	}

	sound_update_frame();
	sound_effects_update();
}

bool update_impulse_sound_output(
	long unused_object_index,
	long definition_index,
	s_sound_attachment_data const *attachment_data,
	s_sound_output_parameters *in_out_output_parameters)
{
	match_assert(THIS_FILE, 4164, attachment_data);

	if (attachment_data->extra_data_flags.test(_sound_attachment_use_location_override_bit))
	{
		s_sound_override_playback_location const *override_location =
			sound_definition_try_and_get_override_location(sound_definition_get(definition_index));

		if (override_location)
		{
			if (override_location->override_flags.test(_sound_override_location_azimuth_bit))
			{
				in_out_output_parameters->output_flags |= FLAG(_sound_playback_3d_bit);
			}

			if (override_location->override_flags.test(_sound_override_location_positional_gain_bit))
			{
				in_out_output_parameters->positional_gain_db = override_location->positional_gain_db;
			}

			if (override_location->override_flags.test(_sound_override_location_first_person_gain_bit))
			{
				in_out_output_parameters->output_flags |= FLAG(_sound_playback_first_person_bit);
				in_out_output_parameters->first_person_gain_db = override_location->first_person_gain_db;
			}
		}
	}

	if (attachment_data->extra_data_flags.test(_sound_attachment_use_stereo_mix_bit))
	{
		in_out_output_parameters->output_flags = FLAG(_sound_playback_first_person_bit);
		in_out_output_parameters->first_person_gain_db = k_maximum_sound_gain_db;
		in_out_output_parameters->positional_gain_db = k_minimum_sound_gain_db;
		in_out_output_parameters->stereo_mix = attachment_data->stereo_mix;
	}

	return attachment_data->extra_data_flags.get_unsafe() != 0;
}
