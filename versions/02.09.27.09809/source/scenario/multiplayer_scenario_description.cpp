/* ---------- headers */

#include "bitmaps/bitmap_group.h"
#include "cseries/cseries.h"
#include "scenario/multiplayer_scenario_description.h"
#include "text/text_group.h"

/* ---------- globals */

extern tag_reference_definition global_unicode_string_list_reference;

TAG_BLOCK(scenario_description_block, MAXIMUM_NUMBER_OF_MULTIPLAYER_SCENARIOS, sizeof(multiplayer_scenario_description_item), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("net map info", "these provide the info required by the UI to load a net map"),
	{ _field_tag_reference, "descriptive bitmap", &global_bitmap_reference },
	{ _field_tag_reference, "displayed map name", &global_unicode_string_list_reference },
	{ _field_string, "scenario tag directory path#this is the path to the directory containing the scenario tag file of the same name" },
	FIELD_PAD(4),
	FIELD_TERMINATOR
};

TAG_GROUP(multiplayer_scenario_description, MULTIPLAYER_SCENARIO_DESCRIPTION_TAG, 1, sizeof(multiplayer_scenario_description_definition), 0, NONE, NULL)
{
	{ _field_block, "multiplayer scenarios", &scenario_description_block },
	FIELD_TERMINATOR
};
