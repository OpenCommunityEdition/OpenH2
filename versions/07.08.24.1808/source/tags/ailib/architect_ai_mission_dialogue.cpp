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
#include "architect/h2alang/h2alang.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#ifdef TAG_BUILD
#include "tag_files/files.h"
#endif
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/dialogue_definitions.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"

#ifdef TAG_BUILD
#include <stdio.h>
#include <string.h>
#endif

/* ---------- constants */

#define THIS_FILE "..\\architect\\tags\\ailib\\architect_ai_mission_dialogue.cpp"
#define MISSION_DIALOGUE_DEFINITION_TAG 'mdlg'

enum
{
	k_max_variants_per_line = 10,
	k_max_lines_per_scenario = 500,
	k_max_roles_per_scene = 10,
	k_max_scenes_per_scenario = 100
};

enum
{
	k_maximum_ai_scenes = 128,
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
	_ai_scene_role_group3,
	k_ai_scene_role_group_count
};

/* ---------- types */

struct ai_scene_trigger_reference
{
	unsigned long flags;
	short trigger_index;
};

struct ai_scene_trigger
{
	short combination_rule;
	tag_block triggers;
};

struct ai_scene_role_variant
{
	string_id variant_designation;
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

/* ---------- prototypes */

static mission_dialogue_line *mission_dialogue_find_line_by_name(ai_mission_dialogue *mission_dialogue, char const *line_name);
static mission_dialogue_line *mission_dialogue_find_line(ai_mission_dialogue *mission_dialogue, string_id line_name);
static mission_dialogue_variant *mission_dialogue_line_find_variant_by_name(mission_dialogue_line *line, char const *variant_name);
static mission_dialogue_variant *mission_dialogue_line_find_variant(mission_dialogue_line *line, string_id variant_name);

/* ---------- tag definitions */

#ifdef TAG_BUILD

static tag_reference_definition mission_dialogue_variants_sound_reference = { 4, SOUND_DEFINITION_TAG };

static TAG_REFERENCE_DEFINITION(ai_scenario_mission_dialogue_mission_dialogue_reference, MISSION_DIALOGUE_DEFINITION_TAG);

TAG_BLOCK(mission_dialogue_variants_block, k_max_variants_per_line, sizeof(struct mission_dialogue_variant), NULL, NULL, NULL)
{
	{ _field_string_id, "variant designation#3-letter designation for the character^" },
	{ _field_tag_reference, "sound", &mission_dialogue_variants_sound_reference },
	{ _field_string_id, "sound effect" },
	FIELD_TERMINATOR
};

TAG_BLOCK(mission_dialogue_lines_block, k_max_lines_per_scenario, sizeof(struct mission_dialogue_line), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	{ _field_block, "variants", &mission_dialogue_variants_block },
	{ _field_string_id, "default sound effect" },
	FIELD_TERMINATOR
};

TAG_GROUP(ai_mission_dialogue, MISSION_DIALOGUE_DEFINITION_TAG, 1, sizeof(struct ai_mission_dialogue), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_block, "lines", &mission_dialogue_lines_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(ai_scene_role_variants_block, k_max_variants_per_line, sizeof(struct ai_scene_role_variant), NULL, NULL, NULL)
{
	{ _field_string_id, "variant designation^" },
	FIELD_TERMINATOR
};

TAG_ENUM(ai_scene_role_group_enum, k_ai_scene_role_group_count)
{
	"group 1",
	"group 2",
	"group 3"
};

TAG_BLOCK(ai_scene_role_block, k_max_roles_per_scene, sizeof(struct ai_scene_role), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	{ _field_enum, "group", &ai_scene_role_group_enum },
	FIELD_PAD(2),
	FIELD_USELESS_PAD(36),
	{ _field_block, "role variants", &ai_scene_role_variants_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(ai_scene_trigger_block, 1, sizeof(struct ai_scene_trigger), NULL, NULL, NULL)
{
	{ _field_enum, "combination rule", &trigger_combination_rule_enum },
	FIELD_PAD(2),
	{ _field_block, "triggers", &trigger_references },
	FIELD_TERMINATOR
};

TAG_FLAGS(ai_scene_flags, k_ai_scene_flags_count)
{
	"scene can play multiple times",
	"enable combat dialogue"
};

GLOBAL_TAG_BLOCK(ai_scene_block, k_max_scenes_per_scenario, sizeof(struct ai_scene), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	{ _field_long_flags, "flags", &ai_scene_flags },
	{ _field_block, "trigger conditions", &ai_scene_trigger_block },
	FIELD_USELESS_PAD(32),
	{ _field_block, "roles", &ai_scene_role_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(ai_scenario_mission_dialogue_block, 1, sizeof(struct ai_scenario_mission_dialogue), NULL, NULL, NULL)
{
	{ _field_tag_reference, "mission dialogue", &ai_scenario_mission_dialogue_mission_dialogue_reference },
	FIELD_TERMINATOR
};

#endif

/* ---------- globals */

unsigned long *g_scenes_played;

/* ---------- public code */

void import_mission_dialogue(char **arguments)
{
	char path_name[256];
	s_file_reference directory;

	wprintf(c_string_resource(2172).c_str(), c_string_converter(arguments[0]).get_wide());
	csnzprintf(path_name, sizeof(path_name), sizeof(path_name), "tags\\%s\\mission", arguments[0]);

	if (file_reference_create_from_path(&directory, path_name, true))
	{
		long tag_index = NONE;
		long old_tag_index = NONE;
		char tag_filename_buffer[256];
		char const *directory_name;

		wprintf(c_string_resource(2173).c_str(), c_string_converter(path_name).get_wide());
		directory_name = strrchr(arguments[0], '\\');
		if (directory_name)
		{
			directory_name = directory_name + 1;
			csnzprintf(tag_filename_buffer, sizeof(tag_filename_buffer), sizeof(tag_filename_buffer), "%s\\%s", arguments[0], directory_name);

			if (tag_exists(MISSION_DIALOGUE_DEFINITION_TAG, tag_filename_buffer))
			{
				wprintf(c_string_resource(2174).c_str(), c_string_converter(tag_filename_buffer).get_wide());
				tag_index = tag_load(MISSION_DIALOGUE_DEFINITION_TAG, tag_filename_buffer, 0);
				old_tag_index = tag_new(MISSION_DIALOGUE_DEFINITION_TAG, "booby");
			}
			else
			{
				wprintf(c_string_resource(2175).c_str(), c_string_converter(tag_filename_buffer).get_wide());
				tag_index = tag_new(MISSION_DIALOGUE_DEFINITION_TAG, tag_filename_buffer);
			}
		}

		if (tag_index != NONE)
		{
			ai_mission_dialogue *mission_dialogue;
			ai_mission_dialogue *old_mission_dialogue = NULL;
			s_find_file_data find_file_data;
			s_file_reference current_file;

			wprintf(c_string_resource(2176).c_str());
			mission_dialogue = (ai_mission_dialogue *)tag_get(MISSION_DIALOGUE_DEFINITION_TAG, tag_index);

			if (mission_dialogue->lines.count > 0)
			{
				if (old_tag_index != NONE)
				{
					old_mission_dialogue = (ai_mission_dialogue *)tag_get(MISSION_DIALOGUE_DEFINITION_TAG, old_tag_index);
					tag_block_move(&old_mission_dialogue->lines, &mission_dialogue->lines);
				}
				tag_block_delete_all_elements(&mission_dialogue->lines);
			}

			find_files_start(&find_file_data, FLAG(_find_files_recursive_bit), &directory);
			while (find_files_next(&find_file_data, &current_file, NULL))
			{
				char filename[256];
				char *extension = NULL;

				file_reference_get_filename(&current_file, filename);
				extension = strrchr(filename, '.');

				if (extension && csstricmp(extension + 1, "sound") == 0)
				{
					short length;
					char *line_name;

					*extension = '\0';
					length = (short)csstrnlen(filename, sizeof(filename));
					line_name = strchr(filename, '_');
					if (line_name && line_name + 1 < extension)
					{
						char *variant_name;

						line_name = line_name + 1;
						variant_name = strrchr(line_name, '_');

						if (variant_name && variant_name + 1 < extension)
						{
							mission_dialogue_line *line = NULL;
							mission_dialogue_line *old_line = NULL;

							*variant_name = '\0';
							variant_name = variant_name + 1;

							line = mission_dialogue_find_line_by_name(mission_dialogue, line_name);
							if (!line)
							{
								long line_index = tag_block_add_element(&mission_dialogue->lines);

								if (line_index != NONE)
								{
									line = TAG_BLOCK_GET_ELEMENT(&mission_dialogue->lines, line_index, mission_dialogue_line);
									line->name = string_id_new(line_name);
								}
							}

							if (old_mission_dialogue && line)
							{
								old_line = mission_dialogue_find_line(old_mission_dialogue, line->name);
								if (old_line && line)
								{
									line->default_sound_effect_id = old_line->default_sound_effect_id;
								}
							}

							if (line)
							{
								mission_dialogue_variant *variant = mission_dialogue_line_find_variant_by_name(line, variant_name);

								if (variant)
								{
									error(_error_category_ai, _error_silent, c_string_resource(2177).c_str(), c_string_converter(variant_name).get_wide(), c_string_converter(line_name).get_wide());
								}
								else
								{
									long variant_index = tag_block_add_element(&line->variants);

									if (variant_index != NONE)
									{
										variant = TAG_BLOCK_GET_ELEMENT(&line->variants, variant_index, mission_dialogue_variant);
										variant->variant_name = string_id_new(variant_name);
									}
								}

								if (variant && old_line)
								{
									mission_dialogue_variant *old_variant = mission_dialogue_line_find_variant(old_line, variant->variant_name);

									if (old_variant)
									{
										variant->sound_effect_id = old_variant->sound_effect_id;
									}
								}

								if (variant)
								{
									char tag_reference_name_buffer[256];
									char *tag_reference_name = NULL;

									file_reference_get_name(&current_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), tag_reference_name_buffer);
									if (strncmp(tag_reference_name_buffer, "tags\\", 5) == 0)
									{
										tag_reference_name = tag_reference_name_buffer + 5;
									}
									else
									{
										tag_reference_name = tag_reference_name_buffer;
									}
									tag_reference_set(&variant->sound, SOUND_DEFINITION_TAG, tag_reference_name);
								}
							}
						}
					}
				}
			}

			if (tag_save(tag_index))
			{
				wprintf(c_string_resource(2178).c_str());
			}
			else
			{
				wprintf(c_string_resource(2179).c_str());
			}
		}

		if (old_tag_index != NONE)
		{
			tag_unload(old_tag_index);
		}
	}
}

static mission_dialogue_line *mission_dialogue_find_line_by_name(ai_mission_dialogue *mission_dialogue, char const *line_name)
{
	mission_dialogue_line *result = NULL;

	for (short i = 0; i < mission_dialogue->lines.count; i++)
	{
		char buffer[k_maximum_string_id_length];
		mission_dialogue_line *line = TAG_BLOCK_GET_ELEMENT(&mission_dialogue->lines, i, mission_dialogue_line);

		if (string_id_get_string(line->name, buffer) && csstrnicmp(buffer, line_name, k_maximum_string_id_length) == 0)
		{
			result = line;
			break;
		}
	}

	return result;
}

static mission_dialogue_line *mission_dialogue_find_line(ai_mission_dialogue *mission_dialogue, string_id line_name)
{
	mission_dialogue_line *result = NULL;

	for (short i = 0; i < mission_dialogue->lines.count; i++)
	{
		mission_dialogue_line *line = TAG_BLOCK_GET_ELEMENT(&mission_dialogue->lines, i, mission_dialogue_line);

		if (line->name == line_name)
		{
			result = line;
			break;
		}
	}

	return result;
}

static mission_dialogue_variant *mission_dialogue_line_find_variant_by_name(mission_dialogue_line *line, char const *variant_name)
{
	mission_dialogue_variant *result = NULL;

	for (short i = 0; i < line->variants.count; i++)
	{
		char buffer[k_maximum_string_id_length];
		mission_dialogue_variant *variant = TAG_BLOCK_GET_ELEMENT(&line->variants, i, mission_dialogue_variant);

		if (string_id_get_string(variant->variant_name, buffer) && csstrnicmp(buffer, variant_name, k_maximum_string_id_length) == 0)
		{
			result = variant;
			break;
		}
	}

	return result;
}

static mission_dialogue_variant *mission_dialogue_line_find_variant(mission_dialogue_line *line, string_id variant_name)
{
	mission_dialogue_variant *result = NULL;

	for (short i = 0; i < line->variants.count; i++)
	{
		mission_dialogue_variant *variant = TAG_BLOCK_GET_ELEMENT(&line->variants, i, mission_dialogue_variant);

		if (variant->variant_name == variant_name)
		{
			result = variant;
			break;
		}
	}

	return result;
}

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
	return true;
}

bool mission_dialogue_play_line(long actor_index, long cs_index, string_id line_name, real *duration_reference)
{
	return true;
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
		ai_scenario_mission_dialogue *scenario_mission = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1071, scenario)->ai_mission_dialogue, 0, ai_scenario_mission_dialogue);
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
		error(_error_category_design, _error_silent, c_string_resource(2183).c_str());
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
		ai_scene *scene = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1120, scenario)->ai_mission_dialogue_scenes, i, ai_scene);
		if (scene->name == scene_name)
		{
			scene_index = i;
			break;
		}
	}

	if (scene_index >= 0 && scene_index < scenario->ai_mission_dialogue_scenes.count)
	{
		result = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1131, g_scenes_played), scene_index);
	}
	else
	{
		result = false;
	}

	return result;
}
