#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_scenario_definitions.h"
#include "cache/predicted_resources.h"
#include "effects/effect_definitions.h"
#include "interface/new_hud_definitions.h"
#include "items/equipment.h"
#include "items/projectile_definitions.h"
#include "items/weapon_definitions.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_reporting.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\items\\weapon_definitions.cpp"

#define DEFAULT_DAMAGE_PYRAMID_SIZE 0.2f
#define DEFAULT_DAMAGE_PYRAMID_DEPTH 0.8f

enum
{
	MAXIMUM_NUMBER_OF_MAGAZINE_OBJECTS_PER_MAGAZINE = 8
};

/* ---------- macros */

/* what to add every second to get from 0 to 1 in this time (as good as at once if there is none) */
#define TIME_TO_RATE(time, immediate_rate) ((time) > _real_epsilon ? 1.0f / (time) : (immediate_rate))

/* ---------- private code */

/* name of the function is ours */
weapon_first_person_interface_definition const *weapon_definition_get_first_person_interface(weapon_definition const *definition, long player_character_type)
{
	match_assert(THIS_FILE, 3192, definition);

	weapon_first_person_interface_definition const *first_person_interface = NULL;
	long interface_index = 0;

	switch (player_character_type)
	{
	case _player_character_type_masterchief:
	case _player_character_type_spartan:
		interface_index = 0;
		break;
	case _player_character_type_dervish:
	case _player_character_type_elite:
		interface_index = 1;
		break;
	}

	if (interface_index >= 0 && interface_index < definition->weapon.interface_definition.first_person.count)
	{
		first_person_interface = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3213, definition)->weapon.interface_definition.first_person, interface_index, weapon_first_person_interface_definition const);
	}
	else if (definition->weapon.interface_definition.first_person.count > 0)
	{
		first_person_interface = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3218, definition)->weapon.interface_definition.first_person, 0, weapon_first_person_interface_definition const);
	}

	return first_person_interface;
}
