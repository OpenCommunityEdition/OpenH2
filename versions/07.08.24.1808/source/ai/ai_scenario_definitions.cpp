/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/firing_positions.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\ai\\ai_scenario_definitions.cpp"

enum
{
	MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT = 6
};

enum
{
	_zone_manual_structure_bsp_index_bit = 0
};

#ifdef TAG_BUILD

/* ---------- structures */

struct firing_position_definition_v1
{
	real_point3d position;
	short area_index;
	short cluster_index;
	long unknown10;
	long sector_index;
	word flags;
	byte pad1a[0x2];
	real_point3d local_position;
	short reference_frame;
	byte pad2a[0x2];
};

struct firing_position_definition_v2
{
	word flags;
	byte pad2[0x2];
	ai_point3d position;
	short area_index;
	short cluster_index;
	long unknown18;
	long sector_index;
};

struct firing_position_definition_v3
{
	word flags;
	byte pad2[0x2];
	ai_point3d position;
	short area_index;
	short cluster_index;
	long sector_index;
	long unknown1c;
};

struct actor_palette_entry
{
	tag_reference reference;
};

struct character_palette_entry
{
	tag_reference reference;
};

struct ai_animation_reference_definition
{
	char name[32];
	tag_reference animation_graph;
	unsigned long unused[3];
};

struct ai_script_reference_definition
{
	char name[32];
	unsigned long unused[2];
};

struct ai_recording_reference_definition
{
	char name[32];
	unsigned long unused[2];
};

struct ai_conversation_participant
{
	word pad;
	word flags;
	short selection_type;
	short actor_type;
	short preexisting_object_name_index;
	short new_attach_object_name_index;
	unsigned long unused[3];
	short dialogue_variants[MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT];
	char ai_index_name[32];
	long runtime_ai_index;
	unsigned long unused2[3];
};

struct ai_conversation_line
{
	word flags;
	short participant_index;
	short address_type;
	short address_participant_index;
	unsigned long unused;
	real delay_time;
	unsigned long unused2[3];
	tag_reference dialogue[MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT];
};

/* ---------- prototypes */

extern tag_block_definition areas_block;
extern tag_block_definition g_null_block;
extern tag_block_definition scenario_object_names_block;
extern tag_reference_definition global_animation_graph_reference;
extern tag_reference_definition global_sound_reference;

bool zone_postprocess(long tag_index, void *element, bool for_editing);

static bool firing_position_definition_convert_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool firing_position_definition_convert_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool firing_position_definition_convert_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static char *format_participant_block_element(long tag_index, tag_block *block, long element_index, char *string, long string_size);

/* ---------- tag definitions */

GLOBAL_TAG_ENUM(ai_sound_volume_enum, 5)
{
	"silent",
	"medium",
	"loud",
	"shout",
	"quiet"
};

GLOBAL_TAG_BLOCK(actor_palette_block, 64, sizeof(struct actor_palette_entry), NULL, NULL, NULL)
{
	FIELD_PAD(16),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(character_palette_character_reference, CHARACTER_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(character_palette_block, 64, sizeof(struct character_palette_entry), NULL, NULL, NULL)
{
	{ _field_tag_reference, "reference^", &character_palette_character_reference },
	FIELD_TERMINATOR
};

TAG_FLAGS(firing_positions_flags, 8)
{
	"open",
	"partial",
	"closed",
	"mobile",
	"wall lean",
	"perch",
	"ground point",
	"dynamic cover point"
};

static tag_field firing_position_fields_v1[] =
{
	FIELD_EXPLANATION("CONTROLS~", "Ctrl-N: Creates a new area and assigns it to the current selection of firing points."),
	{ _field_real_point3d, "placement position" },
	{ _field_short_block_index, "area^", &areas_block },
	FIELD_PAD(2),
	FIELD_SKIP(8),
	FIELD_CUSTOM('cfpf'),
	{ _field_word_flags, "flags*", &firing_positions_flags },
	FIELD_PAD(2),
	{ _field_real_point3d, "local position*" },
	{ _field_short_integer, "reference frame" },
	FIELD_PAD(2),
	FIELD_TERMINATOR
};

static tag_field firing_position_fields_v2[] =
{
	FIELD_EXPLANATION("CONTROLS~", "Ctrl-N: Creates a new area and assigns it to the current selection of firing points."),
	{ _field_word_flags, "flags*", &firing_positions_flags },
	FIELD_PAD(2),
	{ _field_real_point3d, "position (local)" },
	{ _field_short_integer, "reference frame" },
	FIELD_PAD(2),
	{ _field_short_block_index, "area^", &areas_block },
	{ _field_short_integer, "cluster index*" },
	FIELD_SKIP(8),
	FIELD_CUSTOM('cfpf'),
	FIELD_TERMINATOR
};

static tag_field firing_position_fields_v3[] =
{
	FIELD_EXPLANATION("CONTROLS~", "Ctrl-N: Creates a new area and assigns it to the current selection of firing points."),
	{ _field_word_flags, "flags*", &firing_positions_flags },
	FIELD_PAD(2),
	{ _field_real_point3d, "position (local)" },
	{ _field_short_integer, "reference frame" },
	FIELD_PAD(2),
	{ _field_short_block_index, "area^", &areas_block },
	{ _field_short_integer, "cluster index*" },
	FIELD_SKIP(8),
	FIELD_CUSTOM('cfpf'),
	FIELD_TERMINATOR
};

static tag_field firing_position_fields_v4[] =
{
	FIELD_EXPLANATION("CONTROLS~", "Ctrl-N: Creates a new area and assigns it to the current selection of firing points."),
	{ _field_real_point3d, "position (local)" },
	{ _field_short_integer, "reference frame" },
	{ _field_word_flags, "flags*", &firing_positions_flags },
	{ _field_short_block_index, "area^", &areas_block },
	{ _field_short_integer, "cluster index*" },
	FIELD_SKIP(4),
	{ _field_real_euler_angles2d, "normal" },
	FIELD_CUSTOM('cfpf'),
	FIELD_TERMINATOR
};

static tag_field_set firing_positions_block_field_sets[] =
{
	TAG_FIELD_SET(firing_position_fields_v1, 0, firing_position_definition_convert_v1, sizeof(firing_position_definition_v1)),
	TAG_FIELD_SET(firing_position_fields_v2, 0, firing_position_definition_convert_v2, sizeof(firing_position_definition_v2)),
	TAG_FIELD_SET(firing_position_fields_v3, 0, firing_position_definition_convert_v3, sizeof(struct firing_position_definition_v3)),
	TAG_FIELD_SET(firing_position_fields_v4, 0, NULL, sizeof(struct firing_position_definition))
};

TAG_BLOCK_WITH_FIELD_SETS(firing_positions_block, "firing_positions_block", 512, firing_positions_block_field_sets, NULL, NULL, NULL, NULL);

GLOBAL_TAG_BLOCK(ai_animation_reference_block, 128, sizeof(struct ai_animation_reference_definition), NULL, NULL, NULL)
{
	{ _field_string, "animation name^" },
	{ _field_tag_reference, "animation graph#leave this blank to use the unit's normal animation graph", &global_animation_graph_reference },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(ai_script_reference_block, 128, sizeof(struct ai_script_reference_definition), NULL, NULL, NULL)
{
	{ _field_string, "script name^" },
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(ai_recording_reference_block, 128, sizeof(struct ai_recording_reference_definition), NULL, NULL, NULL)
{
	{ _field_string, "recording name^" },
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

TAG_FLAGS(ai_conversation_flags, 8)
{
	"stop if death#this conversation will be aborted if any participant dies",
	"stop if damaged#an actor will abort this conversation if they are damaged",
	"stop if visible enemy#an actor will abort this conversation if they see an enemy",
	"stop if alerted to enemy#an actor will abort this conversation if they suspect an enemy",
	"player must be visible#this conversation cannot take place unless the participants can _see_ a nearby player",
	"stop other actions#participants stop doing whatever they were doing in order to perform this conversation",
	"keep trying to play#if this conversation fails initially, it will keep testing to see when it can play",
	"player must be looking#this conversation will not start until the player is looking at one of the participants"
};

TAG_FLAGS(ai_conversation_participant_flags, 3)
{
	"optional#the conversation can continue even if nobody for this participant was found",
	"has alternate#if nobody for this participant can be found, we use a participant marked as 'is alternate' instead, e.g. someone from over the radio",
	"is alternate#this participant is only used if some participant in this conversation was marked as 'has alternate' could not be found"
};

TAG_FLAGS(ai_conversation_line_flags, 6)
{
	"addressee look at speaker",
	"everyone look at speaker",
	"everyone look at addressee",
	"wait after until told to advance",
	"wait until speaker nearby",
	"wait until everyone nearby"
};

TAG_ENUM(ai_conversation_participant_selection_type_enum, 8)
{
	"friendly actor",
	"disembodied",
	"in player's vehicle",
	"not in a vehicle",
	"prefer sergeant",
	"any actor",
	"radio unit",
	"radio sergeant"
};

TAG_ENUM(ai_conversation_line_addressee_enum, 3)
{
	"none",
	"player",
	"participant"
};

TAG_BLOCK(ai_conversation_participant_block, 8, sizeof(struct ai_conversation_participant), NULL, format_participant_block_element, NULL)
{
	FIELD_PAD(8),
	{ _field_short_block_index, "use this object#if a unit with this name exists, we try to pick them to start the conversation", &scenario_object_names_block },
	{ _field_short_block_index, "set new name#once we pick a unit, we name it this", &scenario_object_names_block },
	FIELD_PAD(12),
	FIELD_PAD(12),
	{ _field_string, "encounter name" },
	FIELD_PAD(4),
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

TAG_BLOCK(ai_conversation_line_block, 32, sizeof(struct ai_conversation_line), NULL, NULL, NULL)
{
	{ _field_word_flags, "flags", &ai_conversation_line_flags },
	{ _field_short_block_index, "participant", &ai_conversation_participant_block },
	{ _field_enum, "addressee", &ai_conversation_line_addressee_enum },
	{ _field_short_block_index, "addressee participant#this field is only used if the addressee type is 'participant'", &ai_conversation_participant_block },
	FIELD_PAD(4),
	{ _field_real, "line delay time" },
	FIELD_PAD(12),
	{ _field_tag_reference, "variant 1", &global_sound_reference },
	{ _field_tag_reference, "variant 2", &global_sound_reference },
	{ _field_tag_reference, "variant 3", &global_sound_reference },
	{ _field_tag_reference, "variant 4", &global_sound_reference },
	{ _field_tag_reference, "variant 5", &global_sound_reference },
	{ _field_tag_reference, "variant 6", &global_sound_reference },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(ai_conversation_block, 128, sizeof(struct ai_conversation), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_word_flags, "flags", &ai_conversation_flags },
	FIELD_PAD(2),
	{ _field_real, "trigger distance:world units#distance the player must enter before the conversation can trigger" },
	{ _field_real, "run-to-player dist:world units#if the 'involves player' flag is set, when triggered the conversation's participant(s) will run to within this distance of the player" },
	FIELD_PAD(36),
	{ _field_block, "participants", &ai_conversation_participant_block },
	{ _field_block, "lines", &ai_conversation_line_block },
	{ _field_block, "", &g_null_block },
	FIELD_TERMINATOR
};

/* ---------- tag code */

static bool firing_position_definition_convert_v1(
	unsigned long version,
	tag_field const *old_fields,
	long old_count,
	long old_element_size,
	void *old_elements,
	tag_field const *new_fields,
	long new_count,
	long new_element_size,
	void *new_elements)
{
	if (version == 0 && old_element_size == sizeof(firing_position_definition_v1))
	{
		firing_position_definition_v1 *old_position = (firing_position_definition_v1 *)old_elements;
		firing_position_definition *new_position = (firing_position_definition *)new_elements;

		new_position->position.point = old_position->position;
		new_position->position.reference_frame = NONE;
		new_position->flags = old_position->flags;
		new_position->area_index = old_position->area_index;
		new_position->cluster_index = old_position->cluster_index;
		new_position->sector_index = old_position->sector_index;
		new_position->normal.pitch = _pi / 2.0f;
		new_position->normal.yaw = 0.0f;

		return true;
	}

	match_assert(THIS_FILE, 101, 0);

	return false;
}

static bool firing_position_definition_convert_v2(
	unsigned long version,
	tag_field const *old_fields,
	long old_count,
	long old_element_size,
	void *old_elements,
	tag_field const *new_fields,
	long new_count,
	long new_element_size,
	void *new_elements)
{
	if (version == 1 && old_element_size == sizeof(firing_position_definition_v2))
	{
		firing_position_definition_v2 *old_position = (firing_position_definition_v2 *)old_elements;
		firing_position_definition *new_position = (firing_position_definition *)new_elements;

		new_position->position = old_position->position;
		new_position->flags = old_position->flags;
		new_position->area_index = old_position->area_index;
		new_position->cluster_index = old_position->cluster_index;
		new_position->sector_index = old_position->sector_index;
		new_position->normal.pitch = _pi / 2.0f;
		new_position->normal.yaw = 0.0f;

		return true;
	}

	match_assert(THIS_FILE, 135, 0);

	return false;
}

static bool firing_position_definition_convert_v3(
	unsigned long version,
	tag_field const *old_fields,
	long old_count,
	long old_element_size,
	void *old_elements,
	tag_field const *new_fields,
	long new_count,
	long new_element_size,
	void *new_elements)
{
	if (version == 2 && old_element_size == sizeof(firing_position_definition_v3))
	{
		firing_position_definition_v3 *old_position = (firing_position_definition_v3 *)old_elements;
		firing_position_definition *new_position = (firing_position_definition *)new_elements;

		new_position->position = old_position->position;
		new_position->flags = old_position->flags;
		new_position->area_index = old_position->area_index;
		new_position->cluster_index = old_position->cluster_index;
		new_position->sector_index = old_position->sector_index;
		new_position->normal.pitch = _pi / 2.0f;
		new_position->normal.yaw = 0.0f;

		return true;
	}

	match_assert(THIS_FILE, 167, 0);

	return false;
}

void ai_scenario_postprocess(scenario *scenario, bool editing)
{
	tag_iterator iterator;
	long character_definition_index;

	tag_iterator_new(&iterator, CHARACTER_DEFINITION_TAG);
	while ((character_definition_index = tag_iterator_next(&iterator)) != NONE)
	{
		character_definition_resolve_references(character_definition_index);
	}

	if (!editing)
	{
		for (short squad_index = 0; squad_index < scenario->ai_squads.count; squad_index++)
		{
			squad_definition *squad = TAG_BLOCK_GET_ELEMENT(&scenario->ai_squads, squad_index, squad_definition);

			if (squad->character_palette_index != NONE &&
				(squad->character_palette_index < 0 || squad->character_palette_index >= scenario->ai_character_palette.count))
			{
				error(_error_silent, "WARNING: squad %s has an invalid actor type specified - %d outside [0, %d)",
					squad->name, squad->character_palette_index, scenario->ai_character_palette.count);
				squad->character_palette_index = NONE;
			}
		}
	}
}

static char *format_participant_block_element(
	long tag_index,
	tag_block *block,
	long element_index,
	char *string,
	long string_size)
{
	ai_conversation_participant *participant = TAG_BLOCK_GET_ELEMENT(block, element_index, ai_conversation_participant);
	scenario *scenario = (struct scenario *)tag_get(SCENARIO_GROUP_TAG, tag_index);
	char const *preexisting_name = NULL;
	char const *new_name = NULL;

	if (participant->preexisting_object_name_index >= 0 && participant->preexisting_object_name_index < scenario->object_names.count)
	{
		preexisting_name = TAG_BLOCK_GET_ELEMENT(&scenario->object_names, participant->preexisting_object_name_index, scenario_object_name)->name;
	}

	if (participant->new_attach_object_name_index >= 0 && participant->new_attach_object_name_index < scenario->object_names.count)
	{
		new_name = TAG_BLOCK_GET_ELEMENT(&scenario->object_names, participant->new_attach_object_name_index, scenario_object_name)->name;
	}

	csnzprintf(string, string_size, "%d: %s%s%s%s",
		element_index,
		preexisting_name ? preexisting_name : "",
		preexisting_name && new_name ? " / " : "",
		new_name ? new_name : "",
		preexisting_name || new_name ? "" : "unnamed");

	return string;
}

#endif // TAG_BUILD

/* ---------- public code */

short ai_scenario_find_cluster_index(structure_bsp *structure_bsp, real_point3d const *position)
{
	short cluster_index = NONE;
	real_point3d adjusted_position;

	point_from_line3d(position, global_up3d, 0.1f, &adjusted_position);
	long leaf_index = bsp3d_test_point(
		(bsp3d const *)TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 704, structure_bsp)->collision_bsp, 0, collision_bsp),
		0,
		&adjusted_position);
	if (leaf_index != NONE)
	{
		cluster_index = (TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 708, structure_bsp)->leaves, leaf_index, structure_leaf const))->cluster_index;
	}

	return cluster_index;
}

#ifdef TAG_BUILD

bool test_point_set_attachment(cs_point_set *point_set, short structure_bsp_index, structure_bsp *structure_bsp)
{
	long attached_count = 0;

	for (short point_index = 0; point_index < point_set->point_data.count; point_index++)
	{
		real_point3d position;
		cs_point *point = TAG_BLOCK_GET_ELEMENT(&point_set->point_data, point_index, cs_point);

		ai_point_get_position(&point->position, &position);

		if (ai_scenario_find_cluster_index(structure_bsp, &position) != NONE)
		{
			attached_count++;
		}
	}

	return 2 * (short)attached_count > point_set->point_data.count;
}

void ai_scenario_attach_structure_bsp(scenario *scenario, short structure_bsp_index, structure_bsp *structure_bsp)
{
	for (short zone_index = 0; zone_index < scenario->ai_zones.count; zone_index++)
	{
		zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, zone_index, zone_definition);
		bool manual = TEST_BIT(zone->flags, _zone_manual_structure_bsp_index_bit);

		if ((manual && zone->runtime_structure_bsp_reference_index == structure_bsp_index) ||
			(!manual && zone_in_structure_bsp(zone_index, structure_bsp)))
		{
			zone->runtime_structure_bsp_reference_index = structure_bsp_index;
			zone_postprocess(global_scenario_index, zone, false);

			for (short firing_position_index = 0; firing_position_index < zone->firing_points.count; firing_position_index++)
			{
				firing_position_definition *firing_position = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, firing_position_index, firing_position_definition);
				real_point3d position;

				ai_point_get_position(&firing_position->position, &position);
				firing_position->cluster_index = ai_scenario_find_cluster_index(structure_bsp, &position);

				if (firing_position->area_index != NONE)
				{
					if (firing_position->area_index >= 0 && firing_position->area_index < zone->areas.count)
					{
						area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, firing_position->area_index, area_definition);

						if (firing_position->cluster_index != NONE)
						{
							BIT_VECTOR_SET_FLAG(area->cluster_occupancy_bitvector, firing_position->cluster_index, true);
						}
					}
					else
					{
						error(_error_silent, "WARNING: Firing position found with invalid area index (restting to NONE)\n");
					}
				}
				else
				{
					error(_error_silent, "WARNING: Firing position found with area index NONE\n");
				}
			}
		}
	}
}

#endif // TAG_BUILD

short choose_random_array_element(void *array, short element_size, short element_count, short weight_field_offset, unsigned long *used_bit_vector)
{
	short random_index = NONE;
	real total_weight = 0.0f;
	short index;
	real *weight;

	for (index = 0, weight = (real *)((byte *)array + weight_field_offset);
		index < element_count;
		index++, weight = (real *)((byte *)weight + element_size))
	{
		if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 735, used_bit_vector), index))
		{
			total_weight += *weight;
		}
	}

	if (total_weight > 0.0f)
	{
		real random_weight = _real_random_range(get_random_seed_address(), "ai-random-array", THIS_FILE, 744, 0.0f, total_weight);

		total_weight = 0.0f;
		for (index = 0, weight = (real *)((byte *)array + weight_field_offset);
			index < element_count;
			index++, weight = (real *)((byte *)weight + element_size))
		{
			if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 751, used_bit_vector), index))
			{
				total_weight += *weight;
				if (random_weight <= total_weight)
				{
					random_index = index;
					break;
				}
			}
		}
	}

	return random_index;
}
