/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_mission_dialogue.h"
#include "ai/ai_orders.h"
#include "ai/ai_script.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "cache/cache_files.h"
#ifdef OPENH2_NATIVE
/* port: AI definitions use shared tag blocks. */
#include "cache/cache_file_tag_blocks.h"
#endif
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/dialogue_definitions.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\ai\\ai_mission_dialogue.cpp"
#define MISSION_DIALOGUE_DEFINITION_TAG 'mdlg'

enum
{
	k_maximum_ai_scenes = 128,
	k_maximum_role_sets = 12,
	k_maximum_scene_roles = 10,
	k_maximum_string_id_length = 128
};

enum
{
	_ai_scene_flag_can_play_multiple_times_bit = 0
};

enum
{
	_ai_scene_trigger_flag_not_bit = 0
};

enum
{
	_ai_scene_role_group1 = 0,
	_ai_scene_role_group2,
	_ai_scene_role_group3
};

/* ---------- types */

struct ai_scene_trigger
{
	unsigned long flags;
	short trigger_index;
};

struct ai_scene_trigger_condition
{
	short combination_rule;
	tag_block triggers;
};

struct ai_scenario_mission_dialogue
{
	tag_reference mission_dialogue;
};

struct mission_dialogue_variant
{
	string_id variant_name;
	tag_reference sound;
	string_id sound_effect_id;
};

struct mission_dialogue_line
{
	string_id name;
	tag_block variants;
	string_id default_sound_effect_id;
};

struct ai_mission_dialogue
{
	tag_block lines;
};

struct role_set
{
	long actor_indices[k_maximum_scene_roles];
	real weights[k_maximum_scene_roles];
	string_id variant_names[k_maximum_scene_roles];
	short model_variant_indices[k_maximum_scene_roles];
};

/* ---------- prototypes */

static void fill_roles(ai_scene *scene, role_set *role_sets, short *role_set_count, short max_role_sets, short role_index, short role_count, long ai_index0, long ai_index1, long ai_index2);
static real actor_can_fill_role(long actor_index, ai_scene_role *role, role_set *current_set, short role_index, string_id *variant_name_out, short *model_variant_index_out);
static string_id get_appropriate_dialogue_sound_effect_id(string_id current_string_id, string_id potential_string_id);
static string_id get_default_mission_dialogue_sound_effect_id(void);

/* ---------- globals */

unsigned long *g_scenes_played;

/* ---------- public code */

#ifdef OPENH2_NATIVE
/* port: check the scene flags and role array limits before a mission starts. */
bool mission_dialogue_scenes_valid(scenario const *scenario)
{
	tag_block const &scenes = scenario->ai_mission_dialogue_scenes;
	if (scenes.count > k_maximum_ai_scenes || !cache_file_tag_block_valid<ai_scene>(scenes))
		return false;
	for (long index = 0; index < scenes.count; index++)
	{
		ai_scene const *scene = TAG_BLOCK_GET_ELEMENT(&scenes, index, ai_scene const);
		if (scene->roles.count <= 0 || scene->roles.count > k_maximum_scene_roles ||
			!cache_file_tag_block_valid<ai_scene_role>(scene->roles))
			return false;
	}
	return true;
}
#endif

void mission_dialogue_initialize(void)
{
	g_scenes_played = (unsigned long *)game_state_malloc(
		"scenes played",
		NULL,
		BIT_VECTOR_SIZE_IN_LONGS(k_maximum_ai_scenes) * sizeof(unsigned long));
}

void mission_dialogue_initialize_for_new_map(void)
{
	csmemset(
		g_scenes_played,
		0,
		BIT_VECTOR_SIZE_IN_LONGS(k_maximum_ai_scenes) * sizeof(unsigned long));
}

bool mission_dialogue_start_scene(string_id scene_name, long cs_index, long ai_index0, long ai_index1, long ai_index2)
{
	scenario *scenario = global_scenario_get();
	bool result = false;
	ai_scene *scene = NULL;
	short scene_index = NONE;

	for (short i = 0; i < scenario->ai_mission_dialogue_scenes.count; i++)
	{
		ai_scene *current_scene = TAG_BLOCK_GET_ELEMENT(&scenario->ai_mission_dialogue_scenes, i, ai_scene);
		if (current_scene->name == scene_name)
		{
			scene = current_scene;
			scene_index = i;
			break;
		}
	}

	if (scene != NULL)
	{
		role_set role_sets[k_maximum_role_sets];
		short set_count = 0;

#ifdef DEBUG
		if (ai_debug.render_scene_failures)
		{
			for (short i = 0; i < k_maximum_role_sets; i++)
			{
				for (short j = 0; j < k_maximum_scene_roles; j++)
				{
					role_sets[i].actor_indices[j] = NONE;
				}
			}
		}
#endif

		if (TEST_BIT(scene->flags, _ai_scene_flag_can_play_multiple_times_bit) ||
			!BIT_VECTOR_TEST_FLAG(g_scenes_played, scene_index))
		{
			bool trigger_passed = true;

			if (scene->trigger_conditions.count > 0)
			{
				ai_scene_trigger_condition *trigger_condition = TAG_BLOCK_GET_ELEMENT(&scene->trigger_conditions, 0, ai_scene_trigger_condition);
				if (trigger_condition->triggers.count > 0)
				{
					short squad_index = NONE;
					short squad_group_index = NONE;
					bool or_rule = (trigger_condition->combination_rule == _trigger_combination_rule_or);

					switch (AI_INDEX_GET_TYPE(ai_index0))
					{
					case _ai_index_squad:
						squad_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index0);
						break;
					case _ai_index_squad_group:
						squad_group_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index0);
						break;
					case _ai_index_actor:
					case _ai_index_starting_location:
						{
							long actor_index = ai_index_get_actor(ai_index0);
							if (actor_index != NONE)
							{
								actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
								squad_index = (short)actor->meta.squad_index;
							}
						}
						break;
					}

					if (or_rule)
					{
						trigger_passed = false;
					}
					else
					{
						trigger_passed = true;
					}

					for (short i = 0; i < trigger_condition->triggers.count; i++)
					{
						ai_scene_trigger *trigger = TAG_BLOCK_GET_ELEMENT(&trigger_condition->triggers, i, ai_scene_trigger);
						bool test_result = trigger_test(trigger->trigger_index, squad_index, squad_group_index);
						if (TEST_BIT(trigger->flags, _ai_scene_trigger_flag_not_bit))
						{
							test_result = !test_result;
						}

						if (test_result && or_rule)
						{
							trigger_passed = true;
							break;
						}
						if (!test_result && !or_rule)
						{
							trigger_passed = false;
							break;
						}
					}
				}
			}

			if (trigger_passed)
			{
				fill_roles(scene, role_sets, &set_count, k_maximum_role_sets, 0, (short)scene->roles.count, ai_index0, ai_index1, ai_index2);

				if (set_count > 0)
				{
					real best_weight = 0.0f;
					short best_index = NONE;

					for (short i = 0; i < set_count; i++)
					{
						real total_weight = 0.0f;
						for (short j = 0; j < scene->roles.count; j++)
						{
							total_weight += role_sets[i].weights[j];
						}
						if (total_weight > best_weight)
						{
							best_weight = total_weight;
							best_index = i;
						}
					}

					if (best_index != NONE)
					{
						role_set *selected_role_set = &role_sets[best_index];

						for (short i = 0; i < scene->roles.count; i++)
						{
							actor_datum *actor = DATUM_GET(actor_data, selected_role_set->actor_indices[i], actor_datum);
							unit_datum *unit = (unit_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);
							s_unit_speech *speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(actor->meta.unit_index, unit, &unit->unit.speech_storage);
							short model_variant_index = selected_role_set->model_variant_indices[i];

							if (speech->designator != selected_role_set->variant_names[i] &&
								selected_role_set->variant_names[i] != _string_id_empty_string &&
								model_variant_index != NONE)
							{
								unit_definition *unit_definition = (struct unit_definition *)tag_get(UNIT_DEFINITION_TAG, unit->definition_index);
								s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, unit_definition->object.model.index);

								if (model_variant_index >= 0 && model_variant_index < model->variants.count)
								{
									s_model_variant *model_variant = TAG_BLOCK_GET_ELEMENT(&model->variants, model_variant_index, s_model_variant);
									unit_dialogue_set(
										actor->meta.unit_index,
										model_variant->dialogue.index,
										selected_role_set->variant_names[i]);
								}
							}
						}

						result = cs_attach_joint_command_script(
							(short)cs_index,
							scene_index,
							selected_role_set->actor_indices,
							(short)scene->roles.count);
						if (result)
						{
							BIT_VECTOR_SET_FLAG(g_scenes_played, scene_index, true);
						}
					}
				}
#ifdef DEBUG
				else if (ai_debug.render_scene_failures)
				{
					for (short i = 0; i < scene->roles.count; i++)
					{
						bool filled = false;
						for (short j = 0; j < k_maximum_role_sets; j++)
						{
							if (role_sets[j].actor_indices[i] != NONE)
							{
								filled = true;
								break;
							}
						}

						if (!filled)
						{
							ai_scene_role *role = TAG_BLOCK_GET_ELEMENT(&scene->roles, i, ai_scene_role);
							char name_buffer[k_maximum_string_id_length];
							string_id_get_string(role->name, name_buffer);
							error(
								_error_silent,
								"AI SCENES: Unable to fill role #%i: %s",
								i,
								name_buffer);
							break;
						}
					}
				}
#endif
			}
#ifdef DEBUG
			else if (ai_debug.render_scene_failures)
			{
				char name_buffer[k_maximum_string_id_length];
				string_id_get_string(scene->name, name_buffer);
				error(
					_error_silent,
					"AI SCENES: scene %s failed due to trigger conditions",
					name_buffer);
			}
#endif
		}
#ifdef DEBUG
		else if (ai_debug.render_scene_failures)
		{
			char name_buffer[k_maximum_string_id_length];
			string_id_get_string(scene->name, name_buffer);
			error(
				_error_silent,
				"AI SCENES: scene %s failed because it already played",
				name_buffer);
		}
#endif
	}

	return result;
}

bool mission_dialogue_play_line(long actor_index, long cs_index, string_id line_name, real *duration_reference)
{
	scenario *scenario = global_scenario_get();
	bool result = false;

	if (duration_reference != NULL)
	{
		*duration_reference = 0.0f;
	}

	if (scenario->ai_mission_dialogue.count > 0)
	{
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		if (actor->meta.unit_index != NONE)
		{
			ai_scenario_mission_dialogue *scenario_mission = TAG_BLOCK_GET_ELEMENT(&scenario->ai_mission_dialogue, 0, ai_scenario_mission_dialogue);
			if (scenario_mission->mission_dialogue.index != NONE)
			{
				ai_mission_dialogue *mission = (ai_mission_dialogue *)tag_get(MISSION_DIALOGUE_DEFINITION_TAG, scenario_mission->mission_dialogue.index);
				for (short line_index = 0; line_index < mission->lines.count; line_index++)
				{
					mission_dialogue_line *line = TAG_BLOCK_GET_ELEMENT(&mission->lines, line_index, mission_dialogue_line);
					if (line->name == line_name)
					{
						string_id sound_effect_id = get_appropriate_dialogue_sound_effect_id(get_default_mission_dialogue_sound_effect_id(), line->default_sound_effect_id);
						unit_datum *unit = (unit_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);
						s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(actor->meta.unit_index, unit, &unit->unit.speech_storage);

						if (unit_speech->dialogue_index != NONE)
						{
							s_dialogue_definition *dialogue_definition = dialogue_definition_get(unit_speech->dialogue_index);
							sound_effect_id = get_appropriate_dialogue_sound_effect_id(sound_effect_id, unit_speech->dialogue_effect_id);
							if (sound_effect_id == _string_id_invalid || sound_effect_id == _string_id_empty_string)
							{
								sound_effect_id = unit_speech->dialogue_effect_id;
							}

							for (short variant_index = 0; variant_index < line->variants.count; variant_index++)
							{
								mission_dialogue_variant *variant = TAG_BLOCK_GET_ELEMENT(&line->variants, variant_index, mission_dialogue_variant);
								if (variant->variant_name == dialogue_definition->designator)
								{
									if (variant->sound.index != NONE)
									{
										sound_effect_id = get_appropriate_dialogue_sound_effect_id(sound_effect_id, variant->sound_effect_id);
										if (variant->sound_effect_id != _string_id_empty_string && variant->sound_effect_id != _string_id_invalid)
										{
											sound_effect_id = variant->sound_effect_id;
										}

										real duration = ai_scripting_play_sound_internal(
											actor_index,
											cs_index,
											variant->sound.index,
											sound_effect_id,
											1.0f,
											1.0f);
										if (duration_reference != NULL)
										{
											*duration_reference = duration;
										}
										result = true;
									}
									break;
								}
							}
						}
						break;
					}
				}
			}
		}
	}
	else
	{
		error(_error_category_design, _error_silent, "DESIGN AI ERROR: This scenario has no mission dialogue tag");
	}

	return result;
}

bool mission_dialogue_play_line_on_object(long object_index, string_id line_name, real *duration)
{
	scenario *scenario = global_scenario_get();
	bool result = false;

	if (duration != NULL)
	{
		*duration = 0.0f;
	}

	if (scenario->ai_mission_dialogue.count > 0)
	{
		ai_scenario_mission_dialogue *scenario_mission = TAG_BLOCK_GET_ELEMENT(&scenario->ai_mission_dialogue, 0, ai_scenario_mission_dialogue);
		if (scenario_mission->mission_dialogue.index != NONE)
		{
			ai_mission_dialogue *mission = (ai_mission_dialogue *)tag_get(MISSION_DIALOGUE_DEFINITION_TAG, scenario_mission->mission_dialogue.index);
			for (short line_index = 0; line_index < mission->lines.count; line_index++)
			{
				mission_dialogue_line *line = TAG_BLOCK_GET_ELEMENT(&mission->lines, line_index, mission_dialogue_line);
				if (line->name == line_name)
				{
					string_id sound_effect_id = line->default_sound_effect_id;

					if (line->variants.count > 0)
					{
						mission_dialogue_variant *variant = TAG_BLOCK_GET_ELEMENT(&line->variants, 0, mission_dialogue_variant);
						if (variant->sound_effect_id != _string_id_empty_string && variant->sound_effect_id != _string_id_invalid)
						{
							sound_effect_id = variant->sound_effect_id;
						}

						scripted_sound_new_with_effect_id(
							variant->sound.index,
							object_index,
							1.0f,
							sound_effect_id,
							duration);
						result = true;
					}
					break;
				}
			}
		}
	}
	else
	{
		error(_error_category_design, _error_silent, "DESIGN AI ERROR: This scenario has no mission dialogue tag");
	}

	return result;
}

bool mission_dialogue_scene_played(string_id scene_name)
{
	scenario *scenario = global_scenario_get();
	short scene_index = NONE;
	bool result = false;

	for (short i = 0; i < scenario->ai_mission_dialogue_scenes.count; i++)
	{
		ai_scene *scene = TAG_BLOCK_GET_ELEMENT(&scenario->ai_mission_dialogue_scenes, i, ai_scene);
		if (scene->name == scene_name)
		{
			scene_index = i;
			break;
		}
	}

	if (scene_index >= 0 && scene_index < scenario->ai_mission_dialogue_scenes.count)
	{
		result = BIT_VECTOR_TEST_FLAG(g_scenes_played, scene_index);
	}
	else
	{
		result = false;
	}

	return result;
}

/* ---------- private code */

static void fill_roles(ai_scene *scene, role_set *role_sets, short *role_set_count, short max_role_sets, short role_index, short role_count, long ai_index0, long ai_index1, long ai_index2)
{
	actor_datum *actor;
	ai_scene_role *role_def = TAG_BLOCK_GET_ELEMENT(&scene->roles, role_index, ai_scene_role);
	struct role_set *role_set = &role_sets[*role_set_count];
	bool last_role = (role_index + 1 >= role_count);
	ai_index_actor_iterator iterator;
	long ai_index = NONE;

	switch (role_def->group)
	{
	case _ai_scene_role_group1:
		ai_index = ai_index0;
		break;
	case _ai_scene_role_group2:
		ai_index = ai_index1;
		break;
	case _ai_scene_role_group3:
		ai_index = ai_index2;
		break;
	}

	if (ai_index != NONE)
	{
		ai_index_actor_iterator_new(ai_index, &iterator);

		while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL && *role_set_count < max_role_sets)
		{
			string_id variant_name;
			short variant_index;
			real weight = actor_can_fill_role(iterator.actor_index, role_def, role_set, role_index, &variant_name, &variant_index);

			if (weight > 0.0f)
			{
				role_set->actor_indices[role_index] = iterator.actor_index;
				role_set->weights[role_index] = weight;
				role_set->variant_names[role_index] = variant_name;
				role_set->model_variant_indices[role_index] = variant_index;

				if (last_role)
				{
					*role_set_count += 1;
					if (*role_set_count < max_role_sets)
					{
						role_set = &role_sets[*role_set_count];
						*role_set = role_sets[*role_set_count - 1];
					}
					else
					{
						break;
					}
				}
				else
				{
					fill_roles(scene, role_sets, role_set_count, max_role_sets, role_index + 1, role_count, ai_index0, ai_index1, ai_index2);
					role_set = &role_sets[*role_set_count];
				}
			}
		}
	}
}

static real actor_can_fill_role(long actor_index, ai_scene_role *role, role_set *current_set, short role_index, string_id *variant_name_out, short *model_variant_index_out)
{
	bool found = false;
	bool found_exact = false;
	real score = 0.0f;

	*variant_name_out = _string_id_empty_string;
	*model_variant_index_out = NONE;

	for (short i = 0; i < role_index; i++)
	{
		if (current_set->actor_indices[i] == actor_index)
		{
			found = true;
			break;
		}
	}

	if (!found)
	{
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		if (actor->meta.unit_index != NONE)
		{
			if (role->role_variants.count > 0)
			{
				unit_datum *unit = (unit_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);
				s_unit_speech *unit_speech = (s_unit_speech *)OBJECT_HEADER_BLOCK_GET(actor->meta.unit_index, unit, &unit->unit.speech_storage);

				if (unit_speech->dialogue_index != NONE)
				{
					bool default_variant_disallowed = false;
					for (short i = 0; i < role_index; i++)
					{
						if (current_set->variant_names[i] == unit_speech->designator)
						{
							default_variant_disallowed = true;
							break;
						}
					}

					if (!default_variant_disallowed)
					{
						for (short member_index = 0; member_index < role->role_variants.count; member_index++)
						{
							string_id *role_variant = TAG_BLOCK_GET_ELEMENT(&role->role_variants, member_index, string_id);
							if (*role_variant == unit_speech->designator)
							{
								*variant_name_out = unit_speech->designator;
								found = true;
								found_exact = true;
								break;
							}
						}
					}

					if (!found)
					{
						struct character_definition *character_definition = (struct character_definition *)tag_get(CHARACTER_DEFINITION_TAG, actor->meta.character_definition_index);
						if (character_definition->variants.count > 0)
						{
							for (short variant_index = 0; variant_index < role->role_variants.count; variant_index++)
							{
								string_id *role_variant = TAG_BLOCK_GET_ELEMENT(&role->role_variants, variant_index, string_id);
								bool variant_disallowed = false;

								for (short j = 0; j < role_index; j++)
								{
									if (current_set->variant_names[j] == *role_variant)
									{
										variant_disallowed = true;
										break;
									}
								}

								if (!variant_disallowed)
								{
									for (short j = 0; j < character_definition->variants.count; j++)
									{
										character_variant *variant = TAG_BLOCK_GET_ELEMENT(&character_definition->variants, j, character_variant);
										if (variant->dialogue_variant == *role_variant)
										{
											*variant_name_out = variant->dialogue_variant;
											*model_variant_index_out = variant->variant_index;
											found = true;
											found_exact = false;
											break;
										}
									}
								}

								if (found)
								{
									break;
								}
							}
						}
					}
				}
			}
			else
			{
				found_exact = true;
				found = true;
			}

			if (found)
			{
				score = dialogue_player_weighting(actor->meta.unit_index);
			}

			if (found_exact)
			{
				match_assert(THIS_FILE, 608, found);
				score += 1.0f;
			}
		}
	}

	return score;
}

static string_id get_appropriate_dialogue_sound_effect_id(string_id current_string_id, string_id potential_string_id)
{
	return (potential_string_id == _string_id_empty_string || potential_string_id == _string_id_invalid)
		? current_string_id
		: potential_string_id;
}

static string_id get_default_mission_dialogue_sound_effect_id(void)
{
	string_id sound_effect_id = _string_id_empty_string;
	s_game_globals *game_globals = scenario_get_game_globals();
	if (game_globals != NULL && game_globals->ai_globals.count > 0)
	{
		s_ai_globals_definition *sglobals = TAG_BLOCK_GET_ELEMENT(&game_globals->ai_globals, 0, s_ai_globals_definition);
		sound_effect_id = sglobals->default_mission_dialogue_sound_effect_id;
	}
	return sound_effect_id;
}
