/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "effects/effect_definitions.h"
#include "effects/material_effect_definitions.h"
#include "effects/material_effects.h"
#include "game/game_globals.h"
#include "game/materials.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\effects\\material_effect_definitions.cpp"

#ifdef TAG_BUILD

enum
{
	NUMBER_OF_MATERIAL_TYPES = 33,
	k_material_effect_v1_type_count = 14,
	k_maximum_material_effect_blocks = 500
};

/* ---------- forward declarations */

class c_material_string_editor;

/* ---------- prototypes */

inline ENUM_POSTFIX_INCREMENT(e_effect_type)

c_global_material_type global_material_name_resolve_internal(s_game_globals const *game_globals, string_id name);
s_global_material_definition *global_get_material_internal(s_game_globals const *game_globals, c_global_material_type type);
e_scenario_type global_scenario_type_get(void);

static wchar_t *material_effect_format(long tag_index, tag_block *block, long event_index, wchar_t *string, long string_size);
static void material_effect_convert_old_materials(long tag_index, e_effect_type effect_type, void *element, bool for_editing);
static bool material_effect_materials_compare(void const *a, void const *b, void const *data);
static void material_effect_sort_materials(long tag_index, e_effect_type effect_type, void *element, bool for_editing);
static void material_effect_postprocess_sounds(long tag_index, e_effect_type effect_type, void *element, bool for_editing);
static void material_effect_postprocess_effects(long tag_index, e_effect_type effect_type, void *element, bool for_editing);
static bool material_effect_postprocess(long tag_index, e_effect_type effect_type, s_material_effect *material_effect, bool for_editing);
static bool material_effects_block_postprocess(long tag_index, void *element, bool for_editing);
static bool material_effects_postprocess(long tag_index, bool for_editing);
static bool material_effect_material_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static void material_effect_convert_v1(s_material_effect *new_material_effect, s_material_effect_v1 const *old_material_effect);
static bool material_effects_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

/* ---------- globals */

extern c_material_string_editor g_material_string_editor;

static char const *material_effect_names[k_material_effect_type_count] =
{
	"walk",
	"run",
	"sliding",
	"shuffle",
	"jump",
	"jump land",
	"sprint",
	"body fall",
	"bipde unused 1",
	"bipde unused 2",
	"collision small",
	"collision medium",
	"collision large",
	"grinding",
	"rolling",
	"impact/detonate (projectile)",
	"fizzle (projectile)",
	"overpenetrate (projectile)",
	"attach (projectile)",
	"bounce (projectile)",
	"ricochet/bounce dud (projectile)"
};

static unsigned long material_effect_or_sound_reference_group_tags[] = { SOUND_DEFINITION_TAG, LOOPING_SOUND_DEFINITION_TAG, EFFECT_DEFINITION_TAG, NONE };
static tag_reference_definition material_effect_or_sound_reference = { 4, NONE, material_effect_or_sound_reference_group_tags };

TAG_REFERENCE_DEFINITION(global_material_effects_reference, MATERIAL_EFFECTS_DEFINITION_TAG);

static unsigned long material_effect_sound_reference_group_tags[] = { SOUND_DEFINITION_TAG, LOOPING_SOUND_DEFINITION_TAG, NONE };
static tag_reference_definition material_effect_sound_reference = { 4, NONE, material_effect_sound_reference_group_tags };

TAG_ENUM(material_effect_sweetener_mode_enum, k_sweetener_mode_count)
{
	"sweetener default",
	"sweetener enabled",
	"sweetener disabled"
};

TAG_BLOCK(material_effect_material_block_old_v1, NUMBER_OF_MATERIAL_TYPES, sizeof(s_material_effect_material_old_v1), NULL, NULL, NULL)
{
	{ _field_tag_reference, "effect", &global_effect_reference },
	{ _field_tag_reference, "sound", &material_effect_sound_reference },
	{ _field_string_id, "material name", &g_material_string_editor, 'sted' },
	FIELD_SKIP(4),
	{ _field_char_enum, "sweetener mode", &material_effect_sweetener_mode_enum },
	FIELD_PAD(3),
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_BLOCK(old_material_effect_material_block, NUMBER_OF_MATERIAL_TYPES, sizeof(s_material_effect_material_old), NULL, NULL, NULL)
{
	{ _field_tag_reference, "effect", &global_effect_reference },
	{ _field_tag_reference, "sound", &material_effect_sound_reference },
	{ _field_string_id, "material name^", &g_material_string_editor, 'sted' },
	FIELD_SKIP(4),
	{ _field_char_enum, "sweetener mode", &material_effect_sweetener_mode_enum },
	FIELD_PAD(3),
	FIELD_USELESS_PAD(4),
	FIELD_TERMINATOR
};

static tag_field material_effect_material_fields_v1[] =
{
	{ _field_tag_reference, "tag (effect or sound)", &material_effect_or_sound_reference },
	{ _field_string_id, "material name^", &g_material_string_editor, 'sted' },
	FIELD_SKIP(2),
	{ _field_char_enum, "sweetener mode", &material_effect_sweetener_mode_enum },
	FIELD_PAD(1),
	FIELD_TERMINATOR
};

static tag_field material_effect_material_fields_v2[] =
{
	{ _field_tag_reference, "tag (effect or sound)", &material_effect_or_sound_reference },
	{ _field_tag_reference, "secondary tag (effect or sound)", &material_effect_or_sound_reference },
	{ _field_string_id, "material name^", &g_material_string_editor, 'sted' },
	FIELD_SKIP(2),
	{ _field_char_enum, "sweetener mode", &material_effect_sweetener_mode_enum },
	FIELD_PAD(1),
	FIELD_TERMINATOR
};

static tag_field_set material_effect_material_block_field_sets[] =
{
	TAG_FIELD_SET(material_effect_material_fields_v1, 0, material_effect_material_convert_v1, sizeof(s_material_effect_material_v1)),
	TAG_FIELD_SET(material_effect_material_fields_v2, 0, NULL, sizeof(s_material_effect_material))
};

static TAG_BLOCK_WITH_FIELD_SETS(material_effect_material_block, "material_effect_material_block", k_maximum_material_effect_blocks, material_effect_material_block_field_sets, NULL, NULL, NULL, NULL);

TAG_BLOCK(material_effect_block_v1, k_material_effect_v1_type_count, sizeof(s_material_effect_v1), NULL, material_effect_format, NULL)
{
	{ _field_block, "materials", &material_effect_material_block_old_v1 },
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

TAG_BLOCK(material_effect_block_v2, k_material_effect_type_count, sizeof(s_material_effect), NULL, material_effect_format, NULL)
{
	{ _field_block, "old materials (DO NOT USE)", &old_material_effect_material_block },
	{ _field_block, "sounds", &material_effect_material_block },
	{ _field_block, "effects", &material_effect_material_block },
	FIELD_TERMINATOR
};

TAG_GROUP(material_effects_v1, MATERIAL_EFFECTS_DEFINITION_TAG, 1, sizeof(s_material_effects_definition_v1), FLAG(_tag_group_can_be_reloaded_bit), NONE, material_effects_postprocess)
{
	{ _field_block, "effects", &material_effect_block_v1 },
	FIELD_PAD(128),
	FIELD_TERMINATOR
};

TAG_GROUP(material_effects_v2, MATERIAL_EFFECTS_DEFINITION_TAG, 1, sizeof(s_material_effects_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, material_effects_postprocess)
{
	{ _field_block, "effects", &material_effect_block_v2 },
	FIELD_USELESS_PAD(128),
	FIELD_TERMINATOR
};

static tag_field material_effects_tags_v1[] =
{
	{ _field_block, "effects", &material_effect_block_v1 },
	FIELD_PAD(128),
	FIELD_TERMINATOR
};

static tag_field material_effects_tags_v2[] =
{
	{ _field_block, "effects", &material_effect_block_v2 },
	FIELD_USELESS_PAD(128),
	FIELD_TERMINATOR
};

static tag_field_set material_effects_block_field_sets[] =
{
	TAG_FIELD_SET(material_effects_tags_v1, 0, material_effects_convert_v1, sizeof(struct s_material_effects_definition_v1)),
	TAG_FIELD_SET(material_effects_tags_v2, 1, NULL, sizeof(struct s_material_effects_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(material_effects_block, "material_effects", 1, material_effects_block_field_sets, material_effects_block_postprocess, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(material_effects, MATERIAL_EFFECTS_DEFINITION_TAG, 1, FLAG(_tag_group_can_be_reloaded_bit), NONE, material_effects_postprocess, material_effects_block);

/* ---------- private code */

static wchar_t *material_effect_format(long tag_index, tag_block *block, long event_index, wchar_t *string, long string_size)
{
	match_assert(THIS_FILE, 108, event_index>=0 && event_index<k_material_effect_type_count);

	return csstrnzcpy(string, c_string_resource(material_effect_names[event_index]).c_str(), string_size);
}

static void material_effect_convert_old_materials(long tag_index, e_effect_type effect_type, void *element, bool for_editing)
{
	s_material_effect *material_effect = (s_material_effect *)element;
	long material_count = material_effect->old_materials.count;
	s_game_globals const *game_globals = (s_game_globals const *)tag_get(GAME_GLOBALS_DEFINITION_TAG, tag_loaded(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals"));

	for (long material_index = 0; material_index < material_count; material_index++)
	{
		s_material_effect_material_old *old_material = TAG_BLOCK_GET_ELEMENT(&material_effect->old_materials, material_index, s_material_effect_material_old);

		if (old_material->material_name == _string_id_empty_string && material_index >= 0 && material_index < game_globals->old_materials.count)
		{
			material_definition const *material = TAG_BLOCK_GET_ELEMENT(&game_globals->old_materials, material_index, material_definition);
			c_global_material_type global_material_type = global_material_name_resolve_internal(game_globals, material->general_material_name);

			s_global_material_definition const *global_material = global_get_material_internal(game_globals, global_material_type);

			match_assert(THIS_FILE, 140, global_material);
			old_material->material_name = global_material->material_name;
		}
	}

	if (material_count > 0)
	{
		if (material_effect->effects.count == 0 && material_effect->sounds.count == 0)
		{
			bool any_effects = false;
			bool any_sounds = false;

			for (long material_index = 0; material_index < material_count; material_index++)
			{
				s_material_effect_material_old const *old_material = TAG_BLOCK_GET_ELEMENT(&material_effect->old_materials, material_index, s_material_effect_material_old);
				long effect_index = tag_block_add_element(&material_effect->effects);
				long sound_index = tag_block_add_element(&material_effect->sounds);
				s_material_effect_material *effect = TAG_BLOCK_GET_ELEMENT(&material_effect->effects, effect_index, s_material_effect_material);
				s_material_effect_material *sound = TAG_BLOCK_GET_ELEMENT(&material_effect->sounds, sound_index, s_material_effect_material);

				if (old_material->effect.name_length)
				{
					any_effects = true;
				}

				if (old_material->sound.name_length)
				{
					any_sounds = true;
				}

				if (effect)
				{
					tag_reference_copy(&old_material->effect, &effect->effect);
					effect->material_name = old_material->material_name;
					effect->sweetener_mode = old_material->sweetener_mode;
				}

				if (sound)
				{
					tag_reference_copy(&old_material->sound, &sound->sound);
					sound->material_name = old_material->material_name;
					sound->sweetener_mode = old_material->sweetener_mode;
				}
			}

			if (!any_effects)
			{
				tag_block_resize(&material_effect->effects, 0);
			}

			if (!any_sounds)
			{
				tag_block_resize(&material_effect->sounds, 0);
			}
		}
	}

	if (material_count > 0)
	{
		tag_block_resize(&material_effect->old_materials, 0);
	}
}

/* The default material comes first, one without a name last. */
static bool material_effect_materials_compare(void const *a, void const *b, void const *data)
{
	bool result = false;
	s_material_effect_material const *material_a = (s_material_effect_material const *)a;
	s_material_effect_material const *material_b = (s_material_effect_material const *)b;
	char const *string_a = string_id_get_string_const(material_a->material_name);
	char const *string_b = string_id_get_string_const(material_b->material_name);

	if (material_b->material_name == _string_id_default_material || material_a->material_name == _string_id_empty_string)
	{
		result = true;
	}
	else if (material_a->material_name == _string_id_default_material || material_b->material_name == _string_id_empty_string)
	{
		result = false;
	}
	else
	{
		match_assert(THIS_FILE, 236, string_a && string_b);
		result = strcmp(string_a, string_b) > 0;
	}

	return result;
}

static void material_effect_sort_materials(long tag_index, e_effect_type effect_type, void *element, bool for_editing)
{
	s_material_effect *material_effect = (s_material_effect *)element;

	match_assert(THIS_FILE, 251, material_effect);

	if (material_effect->sounds.count != 0)
	{
		qsort_elements(match_assert_return(THIS_FILE, 257, tag_block_get_address(&material_effect->sounds)), material_effect->sounds.count, sizeof(s_material_effect_material), material_effect_materials_compare, NULL);
	}

	if (material_effect->effects.count != 0)
	{
		qsort_elements(match_assert_return(THIS_FILE, 268, tag_block_get_address(&material_effect->effects)), material_effect->effects.count, sizeof(s_material_effect_material), material_effect_materials_compare, NULL);
	}
}

static void material_effect_postprocess_sounds(long tag_index, e_effect_type effect_type, void *element, bool for_editing)
{
	s_game_globals const *game_globals = (s_game_globals const *)tag_get(GAME_GLOBALS_DEFINITION_TAG, tag_loaded(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals"));
	bool looping = effect_type_is_looping(effect_type);
	s_material_effect *material_effect = (s_material_effect *)element;
	long material_count = material_effect->sounds.count;

	for (long material_index = 0; material_index < material_count; material_index++)
	{
		s_material_effect_material *material = TAG_BLOCK_GET_ELEMENT(&material_effect->sounds, material_index, s_material_effect_material);

		if (material->sound.index != NONE)
		{
			if (looping)
			{
				if (material->sound.group_tag != LOOPING_SOUND_DEFINITION_TAG)
				{
					match_assert(THIS_FILE, 299, IN_RANGE(effect_type, 0, k_material_effect_type_count-1));
					error(_error_category_sound, _error_delayed, "material effect tag (%s) has impulse sound set for effect type (%s) on material (%s).  Should be looping sound or not set at all",
						tag_get_name(tag_index),
						material_effect_names[effect_type],
						string_id_get_string_const(material->material_name));
					tag_reference_set(&material->sound, NONE, "");
				}
			}
			else if (material->sound.group_tag != SOUND_DEFINITION_TAG)
			{
				match_assert(THIS_FILE, 309, IN_RANGE(effect_type, 0, k_material_effect_type_count-1));
				error(_error_category_sound, _error_delayed, "material effect tag (%s) has looping sound (%s) set for effect type (%s) on material (%s).  Should be impulse sound or not set at all",
					tag_get_name(tag_index),
					material->sound.name,
					material_effect_names[effect_type],
					string_id_get_string_const(material->material_name));
				tag_reference_set(&material->sound, NONE, "");
			}
		}

		if (!for_editing && material->sweetener_mode == _sweetener_mode_default)
		{
			switch (effect_type)
			{
			case _material_effect_biped_bodyfall:
			case _material_effect_collision_small:
			case _material_effect_collision_medium:
			case _material_effect_collision_large:
			case _material_effect_grinding:
				material->sweetener_mode = _sweetener_mode_enabled;
				break;
			default:
				material->sweetener_mode = _sweetener_mode_disabled;
				break;
			}
		}

		material->runtime_material_type = global_material_name_resolve_internal(game_globals, material->material_name);
	}
}

static void material_effect_postprocess_effects(long tag_index, e_effect_type effect_type, void *element, bool for_editing)
{
	s_game_globals const *game_globals = (s_game_globals const *)tag_get(GAME_GLOBALS_DEFINITION_TAG, tag_loaded(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals"));
	s_material_effect *material_effect = (s_material_effect *)element;
	long material_count = material_effect->effects.count;

	for (long material_index = 0; material_index < material_count; material_index++)
	{
		s_material_effect_material *material = TAG_BLOCK_GET_ELEMENT(&material_effect->effects, material_index, s_material_effect_material);

		if (!for_editing)
		{
			if (material->sweetener_mode == _sweetener_mode_default)
			{
				material->sweetener_mode = _sweetener_mode_enabled;
			}

			if (material->effect.index != NONE && IN_RANGE(effect_type, _material_effect_grinding, _material_effect_rolling))
			{
				effect_definition const *effect = effect_definition_get(material->effect.index);

				if (effect->loop_start_index == NONE)
				{
					error(_error_category_effects, _error_silent, "WARNING: looping effect '%s' in material effects tag '%s' agiants material '%s' doesn't have its loop start event set",
						tag_get_name(material->effect.index),
						tag_get_name(tag_index),
						string_id_get_string_const(material->material_name));
				}
			}
		}

		material->runtime_material_type = global_material_name_resolve_internal(game_globals, material->material_name);
	}
}

static bool material_effect_postprocess(long tag_index, e_effect_type effect_type, s_material_effect *material_effect, bool for_editing)
{
	material_effect_convert_old_materials(tag_index, effect_type, material_effect, for_editing);
	material_effect_sort_materials(tag_index, effect_type, material_effect, for_editing);
	material_effect_postprocess_sounds(tag_index, effect_type, material_effect, for_editing);
	material_effect_postprocess_effects(tag_index, effect_type, material_effect, for_editing);

	return true;
}

static bool material_effects_block_postprocess(long tag_index, void *element, bool for_editing)
{
	s_material_effects_definition *definition = (s_material_effects_definition *)element;

	if (!for_editing)
	{
		e_scenario_type scenario_type = global_scenario_type_get();

		if (scenario_type == _scenario_type_main_menu)
		{
			tag_block_resize(&definition->effects, 0);
		}
	}

	return true;
}

static bool material_effects_postprocess(long tag_index, bool for_editing)
{
	long loaded_globals_index = NONE;
	s_material_effects_definition *material_effect = (s_material_effects_definition *)tag_get(MATERIAL_EFFECTS_DEFINITION_TAG, tag_index);

	match_assert(THIS_FILE, 442, material_effect);

	long effect_count = material_effect->effects.count;

	if (tag_loaded(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals") == NONE)
	{
		loaded_globals_index = tag_load(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals", FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));
	}

	for (e_effect_type effect_type = _material_effect_biped_walk; effect_type < effect_count; effect_type++)
	{
		s_material_effect *effect = TAG_BLOCK_GET_ELEMENT(&material_effect->effects, effect_type, s_material_effect);

		material_effect_postprocess(tag_index, effect_type, effect, for_editing);
	}

	if (loaded_globals_index != NONE)
	{
		tag_unload(loaded_globals_index);
	}

	return true;
}

static bool material_effect_material_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	s_material_effect_material_v1 const *old_material = (s_material_effect_material_v1 const *)old_elements;
	s_material_effect_material *new_material = (s_material_effect_material *)new_elements;

	tag_reference_set(&new_material->effect, old_material->effect_or_sound.group_tag, old_material->effect_or_sound.name);
	new_material->material_name = old_material->material_name;
	new_material->runtime_material_type = old_material->runtime_material_type;
	new_material->sweetener_mode = old_material->sweetener_mode;

	return true;
}

static void material_effect_convert_v1(s_material_effect *new_material_effect, s_material_effect_v1 const *old_material_effect)
{
	match_assert(THIS_FILE, 708, new_material_effect->old_materials.count==0);

	for (long material_index = 0; material_index < old_material_effect->materials.count; material_index++)
	{
		tag_block_add_element(&new_material_effect->old_materials);

		s_material_effect_material_old *new_material = TAG_BLOCK_GET_ELEMENT(&new_material_effect->old_materials, material_index, s_material_effect_material_old);
		s_material_effect_material_old_v1 const *old_material = TAG_BLOCK_GET_ELEMENT(&old_material_effect->materials, material_index, s_material_effect_material_old_v1);

		if (old_material->effect.name_length)
		{
			tag_reference_set(&new_material->effect, old_material->effect.group_tag, old_material->effect.name);
		}

		if (old_material->sound.name_length)
		{
			tag_reference_set(&new_material->sound, old_material->sound.group_tag, old_material->sound.name);
		}

		new_material->material_name = old_material->material_name;
		new_material->runtime_material_type = old_material->runtime_material_type;
	}
}

static bool material_effects_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(THIS_FILE, 736, old_count==new_count);
	match_vassert(THIS_FILE, 737, old_count==1, "tag_groups can't have more than one instance");
	match_assert(THIS_FILE, 738, version == 0);
	match_assert(THIS_FILE, 739, old_element_size == sizeof(struct s_material_effects_definition_v1));
	match_assert(THIS_FILE, 740, new_element_size == sizeof(struct s_material_effects_definition));

	s_material_effects_definition_v1 *old_definition = (s_material_effects_definition_v1 *)old_elements;
	s_material_effects_definition *new_definition = (s_material_effects_definition *)new_elements;
	bool has_vehicle_effects = old_definition->effects.count > 9 && TAG_BLOCK_GET_ELEMENT(&old_definition->effects, 9, s_material_effect_v1)->materials.count > 0 ? true : false;

	for (long old_effect_index = 0; old_effect_index < old_definition->effects.count; old_effect_index++)
	{
		s_material_effect_v1 *old_material_effect = TAG_BLOCK_GET_ELEMENT(&old_definition->effects, old_effect_index, s_material_effect_v1);

		if (old_material_effect->materials.count > 0)
		{
			long new_effect_index = NONE;

			switch (old_effect_index)
			{
			case 0:
				new_effect_index = _material_effect_biped_walk;
				break;
			case 1:
				new_effect_index = _material_effect_biped_run;
				break;
			case 2:
				new_effect_index = _material_effect_biped_sliding;
				break;
			case 3:
				new_effect_index = _material_effect_biped_shuffle;
				break;
			case 4:
				new_effect_index = _material_effect_biped_jump;
				break;
			case 5:
				new_effect_index = _material_effect_biped_jump_land;
				break;
			case 6:
				new_effect_index = _material_effect_biped_sprint;
				break;
			case 8:
				if (!has_vehicle_effects)
				{
					new_effect_index = _material_effect_collision_small;
				}
				break;
			case 9:
				new_effect_index = _material_effect_collision_small;
				break;
			case 10:
				new_effect_index = _material_effect_collision_medium;
				break;
			case 11:
				new_effect_index = _material_effect_collision_large;
				break;
			case 12:
				new_effect_index = _material_effect_grinding;
				break;
			case 13:
				new_effect_index = _material_effect_rolling;
				break;
			default:
				match_unreachable(THIS_FILE, 779);
				break;
			}

			if (new_effect_index != NONE)
			{
				while (new_definition->effects.count <= new_effect_index)
				{
					tag_block_add_element(&new_definition->effects);
				}

				material_effect_convert_v1(TAG_BLOCK_GET_ELEMENT(&new_definition->effects, new_effect_index, s_material_effect), old_material_effect);
			}
		}

		tag_block_delete_all_elements(&old_material_effect->materials);
	}

	tag_block_delete_all_elements(&old_definition->effects);

	return true;
}

#endif // TAG_BUILD

/* ---------- public code */

e_effect_type get_collision_material_effect_type_from_sweetener_size(long sweetener_size)
{
	match_assert(THIS_FILE, 837, IN_RANGE(sweetener_size, 0, k_sweetener_size_count-1));

	return (e_effect_type)(sweetener_size + _material_effect_collision_small);
}
