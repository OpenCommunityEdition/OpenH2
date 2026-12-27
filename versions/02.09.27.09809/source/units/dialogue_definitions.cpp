/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_dialogue_definitions.h"
#include "cache/cache_files.h"
#include "editor/editor_stubs.h"
#include "scenario/scenario.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/dialogue_definitions.h"

#ifdef TAG_BUILD

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\units\\dialogue_definitions.cpp"

/* ---------- prototypes */

static bool convert_vocalization_sound_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool vocalization_sound_postprocess(long tag_index, void *element, bool for_editing);
static bool dialogue_postprocess(long tag_index, bool for_editing);
static bool convert_dialogue_definition_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

/* ---------- globals */

bool editor_strip_dialogue_sounds;

static tag_reference_definition dialogue_sound_reference = { 4, SOUND_DEFINITION_TAG };

static TAG_REFERENCE_DEFINITION(dialogue_global_dialogue_info_reference, AI_DIALOGUE_DEFINITION_TAG);

TAG_FLAGS(sound_references_flags, 1)
{
	"new vocalization"
};

static tag_field g_vocalization_sound_references_fields_v1[] =
{
	{ _field_word_flags, "flags", &sound_references_flags },
	FIELD_PAD(2),
	FIELD_PAD(20),
	{ _field_string_id, "vocalization^" },
	{ _field_tag_reference, "sound", &dialogue_sound_reference },
	FIELD_TERMINATOR
};

static tag_field g_vocalization_sound_references_fields_v2[] =
{
	{ _field_word_flags, "flags", &sound_references_flags },
	FIELD_PAD(2),
	{ _field_string_id, "vocalization^" },
	{ _field_tag_reference, "sound", &dialogue_sound_reference },
	FIELD_TERMINATOR
};

static tag_field_set sound_references_block_field_sets[] =
{
	TAG_FIELD_SET(g_vocalization_sound_references_fields_v1, 0, convert_vocalization_sound_v1, sizeof(s_vocalization_sound_v1)),
	TAG_FIELD_SET(g_vocalization_sound_references_fields_v2, 0, NULL, sizeof(s_vocalization_sound))
};

TAG_BLOCK_WITH_FIELD_SETS(sound_references_block, "sound_references_block", 500, sound_references_block_field_sets, vocalization_sound_postprocess, NULL, NULL, NULL);

TAG_FLAGS(dialogue_flags, k_dialogue_flags_count)
{
	"female"
};

static tag_field g_dialogue_definition_fields_v1[] =
{
	{ _field_tag_reference, "global dialogue info", &dialogue_global_dialogue_info_reference },
	{ _field_long_flags, "flags", &dialogue_flags },
	FIELD_PAD(20),
	{ _field_block, "vocalizations", &sound_references_block },
	{ _field_string_id, "mission dialogue designator#3-letter mission dialogue designator name" },
	FIELD_TERMINATOR
};

static tag_field g_dialogue_definition_fields_v2[] =
{
	{ _field_tag_reference, "global dialogue info", &dialogue_global_dialogue_info_reference },
	{ _field_long_flags, "flags", &dialogue_flags },
	{ _field_block, "vocalizations", &sound_references_block },
	{ _field_string_id, "mission dialogue designator#3-letter mission dialogue designator name" },
	FIELD_TERMINATOR
};

static tag_field_set dialogue_block_field_sets[] =
{
	TAG_FIELD_SET(g_dialogue_definition_fields_v1, 0, convert_dialogue_definition_v1, sizeof(s_dialogue_definition_v1)),
	TAG_FIELD_SET(g_dialogue_definition_fields_v2, 0, NULL, sizeof(s_dialogue_definition))
};

static TAG_BLOCK_WITH_FIELD_SETS(dialogue_block, "dialogue", 1, dialogue_block_field_sets, NULL, NULL, NULL, NULL);

TAG_GROUP_WITH_BLOCK(dialogue, DIALOGUE_DEFINITION_TAG, 1, FLAG(_tag_group_can_be_reloaded_bit) | FLAG(_tag_group_is_part_of_scenario_bit), NONE, dialogue_postprocess, dialogue_block);

/* ---------- private code */

static bool convert_vocalization_sound_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	s_vocalization_sound_v1 const *old_sound = (s_vocalization_sound_v1 const *)old_elements;
	s_vocalization_sound *new_sound = (s_vocalization_sound *)new_elements;

	match_assert(THIS_FILE, 89, old_element_size==sizeof(s_vocalization_sound_v1));
	match_assert(THIS_FILE, 90, new_element_size==sizeof(s_vocalization_sound));
	match_assert(THIS_FILE, 91, old_count==1);
	match_assert(THIS_FILE, 92, new_count==1);

	new_sound->flags = old_sound->flags;
	new_sound->vocalization_name = old_sound->vocalization_name;
	new_sound->sound = old_sound->sound;

	return true;
}

static bool vocalization_sound_postprocess(long tag_index, void *element, bool for_editing)
{
	s_vocalization_sound *sound = (s_vocalization_sound *)element;

	if (!for_editing)
	{
		bool strip = editor_strip_dialogue_sounds && game_in_editor();

		switch (global_scenario_type_try_and_get())
		{
		case _scenario_type_multiplayer:
		case _scenario_type_multiplayer_shared:
			strip = true;

			for (long index = 0; index < k_involuntary_vocalization_count; index++)
			{
				if (sound->vocalization_name == g_involuntary_vocalization_names[index])
				{
					strip = false;
				}
			}
			break;

		case _scenario_type_main_menu:
			strip = true;
			break;
		}

		if (strip)
		{
			destroy_tag_reference(&sound->sound);
		}
	}

	return true;
}

static bool dialogue_postprocess(long tag_index, bool for_editing)
{
	long dialogue_globals_index = tag_loaded(AI_DIALOGUE_DEFINITION_TAG, "ai\\ai_dialogue_globals");

	if (dialogue_globals_index == NONE)
	{
		dialogue_globals_index = for_editing ? tag_load(AI_DIALOGUE_DEFINITION_TAG, "ai\\ai_dialogue_globals", FLAG(_tag_load_for_editing_bit)) : tag_load(AI_DIALOGUE_DEFINITION_TAG, "ai\\ai_dialogue_globals", 0);
	}

	if (dialogue_globals_index != NONE)
	{
		dialogue_definition_update_vocalizations(tag_index);
	}

	return true;
}

static bool convert_dialogue_definition_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	s_dialogue_definition_v1 const *old_dialogue = (s_dialogue_definition_v1 const *)old_elements;
	s_dialogue_definition *new_dialogue = (s_dialogue_definition *)new_elements;

	match_assert(THIS_FILE, 242, old_element_size==sizeof(s_dialogue_definition_v1));
	match_assert(THIS_FILE, 243, new_element_size==sizeof(s_dialogue_definition));
	match_assert(THIS_FILE, 244, old_count==1);
	match_assert(THIS_FILE, 245, new_count==1);

	new_dialogue->global_dialogue_reference = old_dialogue->global_dialogue_reference;
	new_dialogue->flags = old_dialogue->flags;
	new_dialogue->vocalizations = old_dialogue->vocalizations;
	new_dialogue->designator = old_dialogue->designator;

	return true;
}

#endif // TAG_BUILD
