/* ---------- headers */

#include "bitmaps/bitmap_group.h"
#include "cseries/cseries.h"
#include "scenario/multiplayer_scenario_description.h"
#include "text/text_group.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\scenario\\multiplayer_scenario_description.cpp"

/* ---------- globals */

TAG_BLOCK(scenario_description_block, MAXIMUM_NUMBER_OF_MULTIPLAYER_SCENARIOS, sizeof(multiplayer_scenario_description_item), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("net map info", "these provide the info required by the UI to load a net map"),
	{ _field_tag_reference, "descriptive bitmap", &global_bitmap_reference },
	{ _field_tag_reference, "displayed map name", &global_unicode_string_list_reference },
	{ _field_string, "scenario tag directory path#this is the path to the directory containing the scenario tag file of the same name" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_GROUP(multiplayer_scenario_description, MULTIPLAYER_SCENARIO_DESCRIPTION_TAG, 1, sizeof(multiplayer_scenario_description), 0, NONE, NULL)
{
	{ _field_block, "multiplayer scenarios", &scenario_description_block },
	FIELD_TERMINATOR
};

/* ---------- code */

#ifdef TAG_BUILD

multiplayer_scenario_description_item *multiplayer_scenario_description_get_list(unsigned short *count)
{
	multiplayer_scenario_description_item *result;
	long scenario_list_index;

	match_assert(THIS_FILE, 61, count);
	scenario_list_index = tag_loaded(MULTIPLAYER_SCENARIO_DESCRIPTION_TAG, "ui\\multiplayer_scenarios");

	if (scenario_list_index != NONE)
	{
		multiplayer_scenario_description *scenario_list = (multiplayer_scenario_description *)tag_get(MULTIPLAYER_SCENARIO_DESCRIPTION_TAG, scenario_list_index);

		match_assert(THIS_FILE, 67, scenario_list);
		result = (multiplayer_scenario_description_item *)scenario_list->multiplayer_scenarios.address;
		*count = (unsigned short)scenario_list->multiplayer_scenarios.count;
	}
	else
	{
		result = NULL;
		*count = 0;
	}

	return result;
}

unsigned char map_name_from_multiplayer_scenario_description_item(multiplayer_scenario_description_item *item, char *buffer, int buffer_size)
{
	long i;

	match_assert(THIS_FILE, 89, item);
	buffer[0] = '\0';

	for (i = strlen(item->scenario_tag_directory_path); i >= 0; i--)
	{
		if (item->scenario_tag_directory_path[i] == '\\')
		{
			_snprintf(buffer, buffer_size, "%s\\%s", item->scenario_tag_directory_path, &item->scenario_tag_directory_path[i + 1]);
			break;
		}
	}

	return true;
}

#endif // TAG_BUILD
