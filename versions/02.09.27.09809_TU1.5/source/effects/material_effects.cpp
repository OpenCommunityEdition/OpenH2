/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "effects/effects.h"
#include "effects/material_effect_definitions.h"
#include "effects/material_effects.h"
#include "game/game.h"
#include "game/materials.h"
#include "main/console.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\effects\\material_effects.cpp"

enum e_material_effect_search
{
	_material_effect_search_sounds = 0,
	_material_effect_search_effects,
	k_number_of_material_effect_search_types
};

enum
{
	_material_effects_component_base = 0,
	_material_effects_component_sweetener,
	_material_effects_component_secondary,
	k_material_effects_component_count
};

/* ---------- prototypes */

static s_material_effect_material *material_effect_find_material(long effects_definition_index, e_effect_type generic_effect_type, e_material_effect_search search_type, c_global_material_type surface_material_type);
static s_material_effect_material *material_effect_find_material_internal(s_material_effect const *effect, e_material_effect_search search_type, c_global_material_type surface_material_type);
static e_effect_type material_effect_resolve_effect_type(long effects_definition_index, e_material_effect_search search_type, e_effect_type effect_type);
static e_effect_type effect_type_get_parent(e_effect_type effect_type);
static bool material_effect_has_effect_type(long effects_definition_index, e_material_effect_search search_type, e_effect_type effect_type);
static s_material_effect_material *global_material_material_effect_find_material_recursive(c_global_material_type object_material_type, e_effect_type effect_type, e_material_effect_search search_type, c_global_material_type surface_material_type);
static char const *effect_type_get_string(e_effect_type effect_type);
static char const *sweetener_size_get_string(e_sweetener_size sweetener_size);

/* ---------- globals */

bool debug_material_effects = false;
bool debug_material_default_effects = false;

/* ---------- public code */

bool effect_type_is_looping(e_effect_type effect_type)
{
	bool looping_effect = false;

	switch (effect_type)
	{
	case _material_effect_grinding:
	case _material_effect_rolling:
		looping_effect = true;
		break;
	}

	return looping_effect;
}

void material_effect_new(long definition_index, long object_index, e_effect_type effect_type, e_sweetener_size sweetener_size, c_global_material_type material_type, real_point3d const *position, real_vector3d const *direction, real_vector3d const *normal, location const *location, real scale)
{
	real_point3d impact_point;
	long effect_definition_indices[k_material_effects_component_count] = { NONE, NONE, NONE };
	long sound_definition_indices[k_material_effects_component_count] = { NONE, NONE, NONE };

	point_from_line3d(position, normal, 0.01f, &impact_point);
	material_effect_find_effects(
		false,
		position,
		definition_index,
		k_global_material_type_invalid,
		material_type,
		effect_type,
		sweetener_size,
		&sound_definition_indices[_material_effects_component_base],
		&effect_definition_indices[_material_effects_component_base],
		&sound_definition_indices[_material_effects_component_sweetener],
		&effect_definition_indices[_material_effects_component_sweetener],
		&sound_definition_indices[_material_effects_component_secondary],
		&effect_definition_indices[_material_effects_component_secondary]);

	for (long effect_index = 0; effect_index < NUMBEROF(effect_definition_indices); effect_index++)
	{
		if (effect_definition_indices[effect_index] != NONE)
		{
			effect_new_from_point_vector(effect_definition_indices[effect_index], &impact_point, direction, normal, _match_normal_markers, _effect_not_deterministic);
		}
	}

	{
		s_sound_location sound_location;

		sound_location.position = impact_point;
		sound_location.quantized_forward = game_sound_quantize_normal3d(normal);
		sound_location.translational_velocity = *global_zero_vector3d;
		sound_location.game_location = *location;

		for (long sound_index = 0; sound_index < NUMBEROF(sound_definition_indices); sound_index++)
		{
			if (sound_definition_indices[sound_index] != NONE)
			{
				object_unattached_impulse_sound_new(object_index, sound_definition_indices[sound_index], &sound_location, scale);
			}
		}
	}

	if (debug_material_effects)
	{
		render_debug_sphere(false, position, 0.05f, global_real_argb_cyan);
	}
}

real material_effect_max_distance(long material_effects_definition_index, e_effect_type effect_type)
{
	real max_distance = 10.0f;

	switch (effect_type)
	{
	case _material_effect_biped_walk:
	case _material_effect_biped_run:
	case _material_effect_biped_sliding:
	case _material_effect_biped_shuffle:
	case _material_effect_biped_jump:
	case _material_effect_biped_jump_land:
	case _material_effect_biped_sprint:
	case _material_effect_biped_bodyfall:
	case _material_effect_biped_unused_1:
	case _material_effect_biped_unused_2:
		max_distance = 10.0f;
		break;
	case _material_effect_collision_small:
		max_distance = 10.0f;
		break;
	case _material_effect_collision_medium:
		max_distance = 20.0f;
		break;
	case _material_effect_collision_large:
		max_distance = 40.0f;
		break;
	case _material_effect_grinding:
	case _material_effect_rolling:
		max_distance = 15.0f;
		break;
	case _material_effect_impact:
		max_distance = 50.0f;
		break;
	case _material_effect_fizzle:
	case _material_effect_overpenetrate:
	case _material_effect_attach:
	case _material_effect_bounce:
	case _material_effect_ricochet:
		max_distance = 20.0f;
		break;
	}

	return max_distance;
}

bool material_effect_visible(real_point3d const *point, long material_effects_definition_index, e_effect_type effect_type)
{
	real max_distance = material_effect_max_distance(material_effects_definition_index, effect_type);
	bool should_create_effects = active_user_close_to_point_not_deterministic(point, max_distance, _dont_adjust_for_fov_scale);

	return should_create_effects;
}

void material_effect_find_effects(bool always_create_effects, real_point3d const *point, long material_effects_definition_index, c_global_material_type object_material_type, c_global_material_type surface_material_type, e_effect_type effect_type, e_sweetener_size sweetener_size, long *base_sound_index, long *base_effect_index, long *sweetener_sound_index, long *sweetener_effect_index, long *secondary_sound_index, long *secondary_effect_index)
{
	s_global_material_definition const *surface_material = global_get_material(surface_material_type);
	e_effect_type sound_effect_type = effect_type == _material_effect_grinding ? _material_effect_rolling : effect_type;
	long sound_definition_index = NONE;
	long effect_definition_index = NONE;
	long sweetener_sound_definition_index = NONE;
	long sweetener_effect_definition_index = NONE;
	long secondary_sound_definition_index = NONE;
	long secondary_effect_definition_index = NONE;

	if (always_create_effects || material_effect_visible(point, material_effects_definition_index, effect_type))
	{
		s_material_effect_material const *sound_material = NULL;
		s_material_effect_material const *effect_material = NULL;

		if (material_effects_definition_index != NONE)
		{
			sound_material = material_effect_find_material(material_effects_definition_index, sound_effect_type, _material_effect_search_sounds, surface_material_type);
			effect_material = material_effect_find_material(material_effects_definition_index, effect_type, _material_effect_search_effects, surface_material_type);
		}

		if (sound_material == NULL)
		{
			sound_material = global_material_material_effect_find_material_recursive(object_material_type, sound_effect_type, _material_effect_search_sounds, surface_material_type);
		}

		if (effect_material == NULL)
		{
			effect_material = global_material_material_effect_find_material_recursive(object_material_type, effect_type, _material_effect_search_effects, surface_material_type);
		}

		if (sound_material != NULL)
		{
			if (sound_material->sweetener_mode == _sweetener_mode_enabled && sweetener_size != _no_sweetener)
			{
				if (effect_type_is_looping(effect_type))
				{
					switch (effect_type)
					{
					case _material_effect_grinding:
					case _material_effect_rolling:
						sweetener_sound_definition_index = surface_material->sweeteners.rolling_sound.index;
						break;
					}
				}
				else
				{
					match_assert(THIS_FILE, 503, IN_RANGE(sweetener_size, 0, k_sweetener_size_count-1));
					sweetener_sound_definition_index = surface_material->sweeteners.sound[sweetener_size].index;
				}
			}

			sound_definition_index = sound_material->sound.index;
			secondary_sound_definition_index = sound_material->secondary_sound.index;
		}

		if (effect_material != NULL)
		{
			if (effect_material->sweetener_mode == _sweetener_mode_enabled && sweetener_size != _no_sweetener)
			{
				if (effect_type_is_looping(effect_type))
				{
					switch (effect_type)
					{
					case _material_effect_grinding:
						sweetener_effect_definition_index = surface_material->sweeteners.grinding_effect.index;
						break;
					case _material_effect_rolling:
						sweetener_effect_definition_index = surface_material->sweeteners.rolling_effect.index;
						break;
					}
				}
				else
				{
					match_assert(THIS_FILE, 530, IN_RANGE(sweetener_size, 0, k_sweetener_size_count-1));
					sweetener_effect_definition_index = surface_material->sweeteners.effect[sweetener_size].index;
				}
			}

			effect_definition_index = effect_material->effect.index;
			secondary_effect_definition_index = effect_material->secondary_effect.index;
		}

		if (debug_material_effects || debug_material_default_effects)
		{
			s_game_globals const *globals = scenario_get_game_globals();
			char const *tag_name = "<none>";
			char const *object_material_name = "<none>";
			char const *surface_material_name = "<none>";
			char const *effect_type_string = "<none>";
			char const *sweetener_size_string = "<none>";
			char const *sound_definition_string = sound_definition_index != NONE ? tag_get_name(sound_definition_index) : NULL;
			char const *effect_definition_string = effect_definition_index != NONE ? tag_get_name(effect_definition_index) : NULL;
			char const *sweetener_sound_definition_string = sweetener_sound_definition_index != NONE ? tag_get_name(sweetener_sound_definition_index) : NULL;
			char const *sweetener_effect_definition_string = sweetener_effect_definition_index != NONE ? tag_get_name(sweetener_effect_definition_index) : NULL;
			bool default_result = false;

			if (sound_definition_string)
			{
				default_result = default_result || strstr(sound_definition_string, "default");
			}

			if (sweetener_sound_definition_string)
			{
				default_result = default_result || strstr(sweetener_sound_definition_string, "default");
			}

			if (material_effects_definition_index != NONE)
			{
				tag_name = tag_name_strip_path(tag_get_name(material_effects_definition_index));
			}

			if (object_material_type.valid())
			{
				object_material_name = string_id_get_string_const(object_material_type.get_material(globals)->material_name);
			}

			if (surface_material_type.valid())
			{
				surface_material_name = string_id_get_string_const(surface_material_type.get_material(globals)->material_name);
			}

			effect_type_string = effect_type_get_string(effect_type);
			sweetener_size_string = sweetener_size_get_string(sweetener_size);

			if (debug_material_effects || (debug_material_default_effects && default_result))
			{
				console_printf("%s, %s (%s): %s)", tag_name, effect_type_string, sweetener_size_string, object_material_name);
				console_printf("vs %s)", surface_material_name);

				if (sound_definition_string)
				{
					console_printf("sound: %s", sound_definition_string);
				}

				if (sweetener_sound_definition_string)
				{
					console_printf("sound: %s", sweetener_sound_definition_string);
				}

				if (effect_definition_string)
				{
					console_printf("effect: %s", effect_definition_string);
				}

				if (sweetener_effect_definition_string)
				{
					console_printf("effect: %%s", sweetener_effect_definition_string);
				}
			}
		}
	}

	if (base_sound_index)
	{
		*base_sound_index = sound_definition_index;
	}

	if (base_effect_index)
	{
		*base_effect_index = effect_definition_index;
	}

	if (sweetener_sound_index)
	{
		*sweetener_sound_index = sweetener_sound_definition_index;
	}

	if (sweetener_effect_index)
	{
		*sweetener_effect_index = sweetener_effect_definition_index;
	}

	if (secondary_sound_index)
	{
		*secondary_sound_index = secondary_sound_definition_index;
	}

	if (secondary_effect_index)
	{
		*secondary_effect_index = secondary_effect_definition_index;
	}
}

/* ---------- private code */

static s_material_effect_material *material_effect_find_material(long effects_definition_index, e_effect_type generic_effect_type, e_material_effect_search search_type, c_global_material_type surface_material_type)
{
	s_material_effects_definition const *effects = (s_material_effects_definition *)tag_get(MATERIAL_EFFECTS_DEFINITION_TAG, effects_definition_index);
	e_effect_type effect_type = material_effect_resolve_effect_type(effects_definition_index, search_type, generic_effect_type);
	s_material_effect_material *result_material = NULL;

	if (effect_type != _material_effect_none)
	{
		s_material_effect const *effect = TAG_BLOCK_GET_ELEMENT(&effects->effects, effect_type, s_material_effect);

		result_material = material_effect_find_material_internal(effect, search_type, surface_material_type);
	}

	return result_material;
}

static s_material_effect_material *material_effect_find_material_internal(s_material_effect const *effect, e_material_effect_search search_type, c_global_material_type surface_material_type)
{
	bool search_sound = search_type == _material_effect_search_sounds;
	s_material_effect_material *result = NULL;
	long material_count = search_sound ? effect->sounds.count : effect->effects.count;
	c_global_material_type current_global_material_type = surface_material_type;

	while (result == NULL && global_get_material(current_global_material_type) != NULL)
	{
		s_global_material_definition const *material = global_get_material(current_global_material_type);

		for (long index = 0; index < material_count; index++)
		{
			s_material_effect_material *material_effect_material = search_sound
				? TAG_BLOCK_GET_ELEMENT(&effect->sounds, index, s_material_effect_material)
				: TAG_BLOCK_GET_ELEMENT(&effect->effects, index, s_material_effect_material);

			if (material_effect_material->runtime_material_type == current_global_material_type)
			{
				result = material_effect_material;
				break;
			}
		}

		current_global_material_type = material->parent_type;
	}

	return result;
}

static e_effect_type material_effect_resolve_effect_type(long effects_definition_index, e_material_effect_search search_type, e_effect_type effect_type)
{
	e_effect_type result = _material_effect_none;

	for (e_effect_type current_effect = effect_type; current_effect != _material_effect_none; current_effect = effect_type_get_parent(current_effect))
	{
		if (material_effect_has_effect_type(effects_definition_index, search_type, current_effect))
		{
			result = current_effect;
			break;
		}
	}

	return result;
}

static e_effect_type effect_type_get_parent(e_effect_type effect_type)
{
	e_effect_type result = _material_effect_none;

	switch (effect_type)
	{
	case _material_effect_fizzle:
		result = _material_effect_impact;
		break;
	case _material_effect_overpenetrate:
		result = _material_effect_impact;
		break;
	case _material_effect_bounce:
		result = _material_effect_fizzle;
		break;
	case _material_effect_ricochet:
		result = _material_effect_bounce;
		break;
	case _material_effect_grinding:
		result = _material_effect_rolling;
		break;
	}

	return result;
}

static bool material_effect_has_effect_type(long effects_definition_index, e_material_effect_search search_type, e_effect_type effect_type)
{
	bool search_sound = search_type == _material_effect_search_sounds;
	bool has_effect_type = false;
	s_material_effects_definition const *effects = (s_material_effects_definition *)tag_get(MATERIAL_EFFECTS_DEFINITION_TAG, effects_definition_index);

	if (effect_type < effects->effects.count)
	{
		s_material_effect const *effect = TAG_BLOCK_GET_ELEMENT(&effects->effects, effect_type, s_material_effect);

		if (search_sound)
		{
			if (effect->sounds.count > 0)
			{
				has_effect_type = true;
			}
		}
		else if (effect->effects.count > 0)
		{
			has_effect_type = true;
		}
	}

	return has_effect_type;
}

static s_material_effect_material *global_material_material_effect_find_material_recursive(c_global_material_type object_material_type, e_effect_type effect_type, e_material_effect_search search_type, c_global_material_type surface_material_type)
{
	c_global_material_type current_object_material_type = object_material_type;
	s_material_effect_material *result = NULL;

	while (result == NULL && global_get_material(current_object_material_type) != NULL)
	{
		s_global_material_definition const *current_object_material = global_get_material(current_object_material_type);

		if (current_object_material->material_effects.index != NONE)
		{
			result = material_effect_find_material(current_object_material->material_effects.index, effect_type, search_type, surface_material_type);
		}

		current_object_material_type = current_object_material->parent_type;
	}

	return result;
}

static char const *effect_type_get_string(e_effect_type effect_type)
{
	char const *result = "<unknown>";

	switch (effect_type)
	{
	case _material_effect_biped_walk:
		result = "biped_walk";
		break;
	case _material_effect_biped_run:
		result = "biped_run";
		break;
	case _material_effect_biped_sliding:
		result = "biped_sliding";
		break;
	case _material_effect_biped_shuffle:
		result = "biped_shuffle";
		break;
	case _material_effect_biped_jump:
		result = "biped_jump";
		break;
	case _material_effect_biped_jump_land:
		result = "biped_jump_land";
		break;
	case _material_effect_biped_sprint:
		result = "biped_sprint";
		break;
	case _material_effect_biped_bodyfall:
		result = "biped_bodyfall";
		break;
	case _material_effect_biped_unused_1:
		result = "biped_unused_1";
		break;
	case _material_effect_biped_unused_2:
		result = "biped_unused_2";
		break;
	case _material_effect_collision_small:
		result = "collision_small";
		break;
	case _material_effect_collision_medium:
		result = "collision_medium";
		break;
	case _material_effect_collision_large:
		result = "collision_large";
		break;
	case _material_effect_grinding:
		result = "grinding";
		break;
	case _material_effect_rolling:
		result = "rolling";
		break;
	case _material_effect_impact:
		result = "impact";
		break;
	case _material_effect_fizzle:
		result = "fizzle";
		break;
	case _material_effect_overpenetrate:
		result = "overpenetrate";
		break;
	case _material_effect_attach:
		result = "attach";
		break;
	case _material_effect_bounce:
		result = "bounce";
		break;
	case _material_effect_ricochet:
		result = "ricochet";
		break;
	}

	return result;
}

static char const *sweetener_size_get_string(e_sweetener_size sweetener_size)
{
	char const *result = "<unknown>";

	switch (sweetener_size)
	{
	case _small_sweetener:
		result = "small";
		break;
	case _medium_sweetener:
		result = "medium";
		break;
	case _large_sweetener:
		result = "large";
		break;
	}

	return result;
}
