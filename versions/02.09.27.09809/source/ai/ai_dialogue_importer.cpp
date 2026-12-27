/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_dialogue_definitions.h"
#include "ai/ai_dialogue_importer.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "game/game_globals.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "toolbox/file_parser.h"
#include "units/dialogue_definitions.h"
#include "units/unit_dialogue.h"

#include <stdio.h>
#include <string.h>

#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\ai\\ai_dialogue_importer.cpp"
#define AI_DIALOGUE_GLOBALS_NAME "ai\\ai_dialogue_globals"
#define AI_DIALOGUE_GLOBALS_FILE "data\\ai\\ai_dialogue_globals.csv"

enum
{
	k_field_delimiter = ',',
	k_maximum_vocalization_name_length = 128,
	k_maximum_vocalization_depth = 10
};

/* ---------- types */

struct s_vocalization_defaults
{
	short priority;
	short overlap_priority;
	real allowable_queue_delay;
	real pre_delay;
	real notification_delay;
	real post_delay;
	short max_combat_status;
	short perception_type;
};

/* ---------- globals */

extern tag_block_definition sound_references_block;

static s_vocalization_defaults const g_vocalization_defaults[k_dialogue_priority_count] =
{
	{ _dialogue_priority_none, _dialogue_priority_none, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0 },
	{ _dialogue_priority_recall, _dialogue_priority_none, 180.0f, 0.0f, 0.5f, 0.5f, 2, 0 },
	{ _dialogue_priority_idle, _dialogue_priority_none, 3.0f, 0.0f, 0.5f, 0.5f, 2, 0 },
	{ _dialogue_priority_comment, _dialogue_priority_none, 5.0f, 1.0f, 0.5f, 0.5f, 2, 0 },
	{ _dialogue_priority_idle_response, _dialogue_priority_none, 1.0f, 0.0f, 0.5f, 0.5f, 2, 0 },
	{ _dialogue_priority_postcombat, _dialogue_priority_none, 5.0f, 1.0f, 0.5f, 0.5f, 2, 0 },
	{ _dialogue_priority_combat, _dialogue_priority_comment, 2.0f, 0.0f, 0.5f, 0.5f, 9, 0 },
	{ _dialogue_priority_status, _dialogue_priority_combat, 3.0f, 0.0f, 0.5f, 0.5f, 9, 0 },
	{ _dialogue_priority_respond, _dialogue_priority_combat, 1.0f, 0.0f, 0.5f, 0.5f, 9, 0 },
	{ _dialogue_priority_warn, _dialogue_priority_combat, 3.0f, 0.0f, 0.5f, 0.5f, 9, 0 },
	{ _dialogue_priority_act, _dialogue_priority_warn, 0.2f, 0.0f, 0.5f, 0.5f, 9, 0 },
	{ _dialogue_priority_react, _dialogue_priority_act, 0.2f, 0.0f, 0.5f, 0.5f, 9, 0 },
	{ _dialogue_priority_involuntary, _dialogue_priority_react, 0.0f, 0.0f, 0.5f, 0.5f, 9, 0 },
	{ _dialogue_priority_scream, _dialogue_priority_react, 0.0f, 0.0f, 0.5f, 0.5f, 9, 0 },
	{ _dialogue_priority_scripted, _dialogue_priority_involuntary, 0.0f, 0.0f, 0.5f, 0.5f, 9, 0 },
	{ _dialogue_priority_death, _dialogue_priority_scripted, 0.0f, 0.0f, 0.5f, 0.5f, 9, 0 }
};

/* ---------- code */

/* a vocalization and all below it */
static short vocalization_count(vocalization *vocalization)
{
	short count = 0;

	for (short i = 0; i < vocalization->vocalization_children.count; i++)
	{
		struct vocalization *child = TAG_BLOCK_GET_ELEMENT(&vocalization->vocalization_children, i, struct vocalization);

		count += vocalization_count(child);
	}

	return count + 1;
}

short ai_dialogue_definitions_vocalization_count(ai_dialogue_definitions *dialogue_globals)
{
	short count = 0;

	for (short i = 0; i < dialogue_globals->vocalizations.count; i++)
	{
		vocalization *vocalization = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->vocalizations, i, struct vocalization);

		count += vocalization_count(vocalization);
	}

	return count;
}

/* fills the sounds of a dialogue in the order of the vocalizations; those that existed keep their sound */
void update_vocalization_sounds(tag_block *vocalizations, tag_block *sounds, tag_block *old_sounds, short *sound_index)
{
	for (short i = 0; i < vocalizations->count; i++)
	{
		vocalization *vocalization = TAG_BLOCK_GET_ELEMENT(vocalizations, i, struct vocalization);
		s_vocalization_sound *sound = TAG_BLOCK_GET_ELEMENT(sounds, *sound_index, s_vocalization_sound);
		char name[200];
		bool found = false;

		sound->vocalization_name = vocalization->vocalization_name;
		string_id_get_string(sound->vocalization_name, name);

		for (short j = 0; j < old_sounds->count; j++)
		{
			s_vocalization_sound *old_sound = TAG_BLOCK_GET_ELEMENT(old_sounds, j, s_vocalization_sound);

			if (old_sound->vocalization_name == sound->vocalization_name)
			{
				reassign_tag_reference_and_memory(&sound->sound, &old_sound->sound);
				sound->flags = old_sound->flags;
				tag_block_delete_element(old_sounds, j);
				found = true;
				break;
			}
		}

		if (!found)
		{
			sound->flags |= FLAG(0);
		}

		(*sound_index)++;
		update_vocalization_sounds(&vocalization->vocalization_children, sounds, old_sounds, sound_index);
	}
}

void dialogue_definition_update_vocalizations(long dialogue_index)
{
	s_dialogue_definition *dialogue = (s_dialogue_definition *)tag_get(DIALOGUE_DEFINITION_TAG, dialogue_index);
	long dialogue_globals_index = tag_loaded(AI_DIALOGUE_DEFINITION_TAG, AI_DIALOGUE_GLOBALS_NAME);

	if (dialogue_globals_index != NONE)
	{
		ai_dialogue_definitions *dialogue_globals = (ai_dialogue_definitions *)tag_get(AI_DIALOGUE_DEFINITION_TAG, dialogue_globals_index);
		short count = ai_dialogue_definitions_vocalization_count(dialogue_globals);
		short sound_index = 0;
		tag_block old_sounds;

		tag_block_initialize(&old_sounds, &sound_references_block);
		tag_block_move(&old_sounds, &dialogue->vocalizations);
		tag_block_resize(&dialogue->vocalizations, count);
		update_vocalization_sounds(&dialogue_globals->vocalizations, &dialogue->vocalizations, &old_sounds, &sound_index);
		tag_block_resize(&old_sounds, 0);
	}
	else
	{
		error(_error_silent, "AI WARNING: No AI_DIALOGUE_GLOBALS tag loaded!");
	}
}

short enum_find_string(enum_definition const *definition, char const *string, short maximum_length)
{
	short result = NONE;

	for (short i = 0; i < definition->count; i++)
	{
		if (csstrnicmp(string, definition->strings[i], maximum_length) == 0)
		{
			result = i;
			break;
		}
	}

	return result;
}

/* "..re: name": the dots are the level in the hierarchy; "re:" makes it a response and "trg:" one that triggers a dialogue event */
bool parse_vocalization_name(char const *string, short string_length, char *name, short name_length, short *depth, bool *is_response, bool *is_trigger)
{
	bool success;
	short offset = 0;

	while (*string == '.')
	{
		string++;
		offset++;
	}

	if (depth)
	{
		*depth = offset;
	}
	if (is_response)
	{
		*is_response = false;
	}
	if (is_trigger)
	{
		*is_trigger = false;
	}

	if (*string)
	{
		if (csstrnicmp(string, "re:", 3) == 0)
		{
			if (is_response)
			{
				*is_response = true;
			}
			string += 3;
			offset += 3;
		}
		else if (csstrnicmp(string, "trg:", 4) == 0)
		{
			if (is_trigger)
			{
				*is_trigger = true;
			}
			if (is_response)
			{
				*is_response = true;
			}
			string += 4;
			offset += 4;
		}

		while (*string == ' ')
		{
			string++;
			offset++;
		}

		if (*string)
		{
			strncpy(name, string, MIN(name_length, string_length - offset));
			success = csstrnlen(name, name_length) > 0;
		}
		else
		{
			success = false;
		}
	}
	else
	{
		success = false;
	}

	if (!success)
	{
		error(_error_silent, "Warning: Invalid vocalization name");
	}

	return success;
}

bool parse_response(validating_file_parser *parser, char const *name, response *response, bool is_trigger)
{
	bool success = false;
	char string[256];

	if (!is_trigger)
	{
		response->vocalization_name = string_id_new(name);
		if (response->vocalization_name != _string_id_empty_string && response->vocalization_name != NONE)
		{
			response->flags = 0;
			response->vocalization_index = NONE;
			response->response_type = _response_type_listener;
			response->dialogue_index = NONE;

			parser->get_string(string, sizeof(string), k_field_delimiter);
			if (csstrnlen(string, sizeof(string)) > 0)
			{
				short response_type = enum_find_string(&response_type_enum, string, sizeof(string));

				if (response_type != NONE)
				{
					response->response_type = response_type;
				}
			}
			success = true;
		}
	}
	else
	{
		response->vocalization_name = _string_id_empty_string;
		response->flags = FLAG(_response_trigger_bit);
		response->vocalization_index = NONE;
		response->response_type = _response_type_listener;
		response->dialogue_index = enum_find_string(&dialogue_type_enum, name, sizeof(string));
		success = true;
	}

	return success;
}

static void parse_real(validating_file_parser *parser, real *field)
{
	real value;

	parser->get_real(&value, k_field_delimiter);
	if (parser->last_field_valid())
	{
		*field = value;
	}
}

static bool parse_vocalization(validating_file_parser *parser, char const *name, vocalization *vocalization, struct vocalization *parent)
{
	char string[256];
	bool success = true;

	vocalization->vocalization_name = string_id_new(name);
	if (vocalization->vocalization_name == _string_id_empty_string || vocalization->vocalization_name == NONE)
	{
		success = false;
	}
	else
	{
		if (parent)
		{
			vocalization->flags = parent->flags;
		}

		short priority = NONE;

		parser->get_string(string, sizeof(string), k_field_delimiter);
		if (csstrnlen(string, sizeof(string)) > 0)
		{
			priority = enum_find_string(&dialogue_priority_enum, string, sizeof(string));
		}

		if (parent && (priority == NONE || parent->priority == priority))
		{
			vocalization->priority = parent->priority;
			vocalization->overlap_priority = parent->overlap_priority;
			vocalization->weight = parent->weight;
			vocalization->flags = parent->flags;
			vocalization->allowable_queue_delay = parent->allowable_queue_delay;
			vocalization->pre_delay = parent->pre_delay;
			vocalization->notification_delay = parent->notification_delay;
			vocalization->post_delay = parent->post_delay;
			vocalization->repeat_delay = parent->repeat_delay;
			vocalization->perception_type = parent->perception_type;
			vocalization->max_combat_status = parent->max_combat_status;
			vocalization->speaker_freeze_time = parent->speaker_freeze_time;
			vocalization->listener_freeze_time = parent->listener_freeze_time;
			vocalization->skip_fraction = parent->skip_fraction;
			vocalization->animation_impulse = parent->animation_impulse;
			vocalization->sound_disallowed_delay = parent->sound_disallowed_delay;
			vocalization->speaker_emotion = parent->speaker_emotion;
			vocalization->listener_emotion = parent->listener_emotion;
		}
		else
		{
			s_vocalization_defaults const *defaults;

			if (priority != NONE)
			{
				vocalization->priority = priority;
			}
			else
			{
				vocalization->priority = _dialogue_priority_combat;
			}
			defaults = &g_vocalization_defaults[vocalization->priority];

			vocalization->overlap_priority = defaults->overlap_priority;
			vocalization->weight = 1.0f;
			vocalization->flags = 0;
			vocalization->allowable_queue_delay = defaults->allowable_queue_delay;
			vocalization->pre_delay = defaults->pre_delay;
			vocalization->notification_delay = defaults->notification_delay;
			vocalization->post_delay = defaults->post_delay;
			vocalization->repeat_delay = vocalization->priority >= _dialogue_priority_scream ? 3.0f : 15.0f;
			vocalization->perception_type = defaults->perception_type;
			vocalization->max_combat_status = defaults->max_combat_status;
			vocalization->speaker_freeze_time = 0.0f;
			vocalization->listener_freeze_time = 0.0f;
			vocalization->skip_fraction = 0.0f;
			vocalization->animation_impulse = _dialogue_animation_none;
			vocalization->sound_disallowed_delay = 10.0f;
			vocalization->speaker_emotion = 0;
			vocalization->listener_emotion = 0;
		}

		parser->get_string(string, sizeof(string), k_field_delimiter);
		vocalization->sample_line = string_id_new(string);

		parse_real(parser, &vocalization->weight);

		parse_real(parser, &vocalization->skip_fraction);

		vocalization->player_skip_fraction = vocalization->skip_fraction;
		parse_real(parser, &vocalization->player_skip_fraction);

		parser->get_string(string, sizeof(string), k_field_delimiter);
		if (csstrnlen(string, sizeof(string)) > 0)
		{
			short index = enum_find_string(&dialogue_combat_status_enum, string, sizeof(string));

			if (index != NONE)
			{
				vocalization->max_combat_status = index;
			}
		}

		parser->get_string(string, sizeof(string), k_field_delimiter);
		if (csstrnlen(string, sizeof(string)) > 0)
		{
			short index = enum_find_string(&dialogue_animation_enum, string, sizeof(string));

			if (index != NONE)
			{
				vocalization->animation_impulse = index;
			}
		}

		parser->get_string(string, sizeof(string), k_field_delimiter);
		if (csstrnlen(string, sizeof(string)) > 0)
		{
			short index = enum_find_string(&dialogue_perception_type_enum, string, sizeof(string));

			if (index != NONE)
			{
				vocalization->perception_type = index;
			}
		}

		parse_real(parser, &vocalization->speaker_freeze_time);

		parse_real(parser, &vocalization->listener_freeze_time);

		parser->get_string(string, sizeof(string), k_field_delimiter);
		if (csstrnlen(string, sizeof(string)) > 0)
		{
			short index = enum_find_string(&dialogue_emotion_enum, string, sizeof(string));

			if (index != NONE)
			{
				vocalization->speaker_emotion = index;
			}
		}

		parser->get_string(string, sizeof(string), k_field_delimiter);
		if (csstrnlen(string, sizeof(string)) > 0)
		{
			short index = enum_find_string(&dialogue_emotion_enum, string, sizeof(string));

			if (index != NONE)
			{
				vocalization->listener_emotion = index;
			}
		}

		parse_real(parser, &vocalization->allowable_queue_delay);

		parse_real(parser, &vocalization->pre_delay);

		parse_real(parser, &vocalization->notification_delay);

		parse_real(parser, &vocalization->post_delay);

		parse_real(parser, &vocalization->repeat_delay);

		parse_real(parser, &vocalization->sound_disallowed_delay);
	}

	return success;
}

bool import_vocalizations(validating_file_parser *parser, ai_dialogue_definitions *dialogue_globals, short *vocalization_count)
{
	/* the last vocalization of each level */
	short last_depth = NONE;
	short count = 0;
	vocalization *hierarchy[k_maximum_vocalization_depth] = {};

	tag_block_delete_all_elements(&dialogue_globals->vocalizations);

	do
	{
		if (parser->at_end_of_line())
		{
			break;
		}

		char string[256];
		char name[k_maximum_vocalization_name_length];
		short depth = 0;
		bool is_response = false;
		bool is_trigger = false;

		parser->get_string(string, sizeof(string), k_field_delimiter);

		if (parse_vocalization_name(string, sizeof(string), name, sizeof(name), &depth, &is_response, &is_trigger)
			&& csstrnicmp(name, "VOCALIZATIONS", sizeof(name)) != 0
			&& csstrnicmp(name, "/*", 2) != 0)
		{
			vocalization *parent_vocalization = NULL;

			depth = PIN(depth, 0, last_depth + 1);
			if (depth > 0)
			{
				parent_vocalization = hierarchy[depth - 1];
				match_assert(THIS_FILE, 697, parent_vocalization != NULL);
			}

			if (is_response)
			{
				if (parent_vocalization)
				{
					long response_index = tag_block_add_element(&parent_vocalization->responses);

					if (response_index != NONE)
					{
						response *response = TAG_BLOCK_GET_ELEMENT(&parent_vocalization->responses, response_index, struct response);

						if (!parse_response(parser, name, response, is_trigger))
						{
							tag_block_delete_element(&parent_vocalization->responses, response_index);
						}
					}
					else
					{
						error(_error_silent, "Warning: ran out of maximum allowable response");
					}
				}
				else
				{
					error(_error_silent, "Warning: cannot have response at top level of the hierarchy");
				}
			}
			else
			{
				vocalization *vocalization = NULL;
				long vocalization_index;

				if (parent_vocalization)
				{
					vocalization_index = tag_block_add_element(&parent_vocalization->vocalization_children);
					if (vocalization_index != NONE)
					{
						vocalization = TAG_BLOCK_GET_ELEMENT(&parent_vocalization->vocalization_children, vocalization_index, struct vocalization);
					}
					else
					{
						error(_error_silent, "Warning: ran out of allowable vocalization children");
					}
				}
				else
				{
					vocalization_index = tag_block_add_element(&dialogue_globals->vocalizations);
					if (vocalization_index != NONE)
					{
						vocalization = TAG_BLOCK_GET_ELEMENT(&dialogue_globals->vocalizations, vocalization_index, struct vocalization);
					}
					else
					{
						error(_error_silent, "Warning: ran out of allowable vocalizations at root");
					}
				}

				if (vocalization)
				{
					if (parent_vocalization)
					{
						char parent_name[k_maximum_vocalization_name_length];

						string_id_get_string(parent_vocalization->vocalization_name, parent_name);
						error(_error_silent, "parsing level %d vocalization %s (child of %s)", depth, name, parent_name);
					}
					else
					{
						error(_error_silent, "parsing root level vocalization %s", name);
					}

					if (parse_vocalization(parser, name, vocalization, parent_vocalization))
					{
						last_depth = depth;
						hierarchy[depth] = vocalization;
						count++;
					}
					else
					{
						if (parent_vocalization)
						{
							tag_block_delete_element(&parent_vocalization->vocalization_children, vocalization_index);
						}
						else
						{
							tag_block_delete_element(&dialogue_globals->vocalizations, vocalization_index);
						}
					}
				}
			}
		}
	}
	while (parser->try_to_advance_line());

	if (vocalization_count)
	{
		*vocalization_count = count;
	}

	return true;
}

void import_dialogue_globals(void)
{
	long globals_index = tag_load(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals", FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));

	if (globals_index != NONE)
	{
		s_game_globals *globals = (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, globals_index);

		if (globals && globals->ai_globals.count > 0)
		{
			s_ai_globals_definition *ai_globals = TAG_BLOCK_GET_ELEMENT(&globals->ai_globals, 0, s_ai_globals_definition);

			if (ai_globals->global_dialogue.name_length > 0)
			{
				long dialogue_globals_index = tag_load(ai_globals->global_dialogue.group_tag, ai_globals->global_dialogue.name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));

				if (dialogue_globals_index != NONE)
				{
					if (!tag_file_read_only(ai_globals->global_dialogue.group_tag, ai_globals->global_dialogue.name))
					{
						ai_dialogue_definitions *dialogue_globals = (ai_dialogue_definitions *)tag_get(AI_DIALOGUE_DEFINITION_TAG, dialogue_globals_index);
						s_file_reference file;
						unsigned long error_code;

						file_reference_create_from_path(&file, AI_DIALOGUE_GLOBALS_FILE, false);

						if (file_open(&file, FLAG(_permission_read_bit) | FLAG(_file_open_silent_bit), &error_code))
						{
							unsigned long size;
							char *data = (char *)file_read_into_memory(&file, &size);
							validating_file_parser parser(data, size, "\r\n");
							char string[256];

							do
							{
								while (!parser.try_to_advance_line())
								{
								}
								parser.get_string(string, sizeof(string), k_field_delimiter);
							}
							while (csstrnicmp(string, "vocalizations", sizeof(string)) != 0);

							if (parser.try_to_advance_line())
							{
								short count = 0;

								if (import_vocalizations(&parser, dialogue_globals, &count))
								{
									error(_error_silent, "Vocalization import successful");
									error(_error_silent, "%i vocalizations created", count);

									if (tag_save(dialogue_globals_index))
									{
										error(_error_silent, "dialogue globals tag %s saved", ai_globals->global_dialogue.name);
									}
									else
									{
										error(_error_silent, "ERROR: Unable to save dialogue globals tag %s", ai_globals->global_dialogue.name);
									}
								}
								else
								{
									error(_error_silent, "ERROR: Unable to parse vocalization data");
								}
							}

							debug_free(data, THIS_FILE, 881);
						}
						else
						{
							switch (error_code)
							{
							case _file_open_no_exist:
								error(_error_silent, "ERROR: Unable to open data\\ai\\ai_dialogue_globals.csv: file not found");
								break;
							case _file_open_bad_path:
								error(_error_silent, "ERROR: Unable to open data\\ai\\ai_dialogue_globals.csv: bad path");
								break;
							case _file_open_bad_drive:
								error(_error_silent, "ERROR: Unable to open data\\ai\\ai_dialogue_globals.csv: bad drive");
								break;
							case _file_open_access_denied:
								error(_error_silent, "ERROR: Unable to open data\\ai\\ai_dialogue_globals.csv: access denied");
								break;
							case _file_open_sharing_violation:
								error(_error_silent, "ERROR: Unable to open data\\ai\\ai_dialogue_globals.csv: sharing violation (close other programs with file open)");
								break;
							}
						}
					}
					else
					{
						error(_error_silent, "Error: global dialogue tag not writeable");
					}

					tag_unload(dialogue_globals_index);
				}
				else
				{
					error(_error_silent, "Error: unable to load global dialogue tag referenced in globals.globals");
				}
			}
			else
			{
				error(_error_silent, "Error: no global dialogue tag referenced in globals.globals");
			}
		}
		else
		{
			error(_error_silent, "Error: unable to find ai block in globals.globals");
		}

		tag_unload(globals_index);
	}
	else
	{
		error(_error_silent, "Error: unable to load globals.globals");
	}
}

bool import_dialogue_directory(s_file_reference *directory)
{
	bool success = false;
	char path[256];

	if (file_reference_get_name(directory, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), path))
	{
		char *tag_name = strncmp(path, "tags\\", 5) == 0 ? path + 5 : path;
		long dialogue_index;

		printf("found subfolder %s\n", tag_name);

		if (tag_exists(DIALOGUE_DEFINITION_TAG, tag_name))
		{
			printf("...loading sound tag %s.dialogue\n", tag_name);
			dialogue_index = tag_load(DIALOGUE_DEFINITION_TAG, tag_name, 0);
		}
		else
		{
			printf("...creating sound tag %s.dialogue\n", tag_name);
			dialogue_index = tag_new(DIALOGUE_DEFINITION_TAG, tag_name);
		}

		if (dialogue_index != NONE)
		{
			printf("...success\n");

			if (tag_load(AI_DIALOGUE_DEFINITION_TAG, AI_DIALOGUE_GLOBALS_NAME, FLAG(_tag_load_for_editing_bit)) != NONE)
			{
				s_dialogue_definition *dialogue = (s_dialogue_definition *)tag_get(DIALOGUE_DEFINITION_TAG, dialogue_index);
				s_find_file_data find_file_data;
				s_file_reference file;

				dialogue_definition_update_vocalizations(dialogue_index);
				success = true;

				find_files_start(&find_file_data, FLAG(_find_files_recursive_bit), directory);
				while (find_files_next(&find_file_data, &file, NULL))
				{
					char name[256];
					char *extension;

					file_reference_get_name(&file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), name);
					extension = strrchr(name, '.');

					if (extension && csstricmp(extension + 1, "sound") == 0)
					{
						*extension = '\0';

						for (short i = 0; i < dialogue->vocalizations.count; i++)
						{
							s_vocalization_sound *sound = TAG_BLOCK_GET_ELEMENT(&dialogue->vocalizations, i, s_vocalization_sound);
							char vocalization_name[k_maximum_vocalization_name_length];

							if (sound->sound.name_length == 0)
							{
								string_id_get_string(sound->vocalization_name, vocalization_name);
								if (_strnicmp(vocalization_name, name, k_maximum_vocalization_name_length) == 0)
								{
									char sound_name[256];

									file_reference_get_name(&file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), sound_name);
									tag_reference_set(&sound->sound, SOUND_DEFINITION_TAG, strncmp(sound_name, "tags\\", 5) == 0 ? sound_name + 5 : sound_name);
									break;
								}
							}
						}
					}
				}
				find_files_end(&find_file_data);
			}

			printf("...saving tag\n");
			if (tag_save(dialogue_index))
			{
				printf("...tag successfully imported\n");
			}
			else
			{
				printf("...error saving tag\n");
			}
		}
		else
		{
			printf("...failed\n");
			success = false;
		}
	}

	return success;
}

void import_dialogue(char **arguments)
{
	char path[256];
	s_file_reference directory;

	printf("Importing dialogue sounds for path %s\n", arguments[0]);
	csnzprintf(path, sizeof(path), "tags\\%s", arguments[0]);

	if (file_reference_create_from_path(&directory, path, true))
	{
		import_dialogue_directory(&directory);
	}
	else
	{
		printf("error: invalid directory");
	}
}

#endif // TAG_BUILD
