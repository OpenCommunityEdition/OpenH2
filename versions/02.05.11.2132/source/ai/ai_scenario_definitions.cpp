/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_definitions.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/ai_script.h"
#include "ai/cl_engine.h"
#include "ai/firing_positions.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "cseries/cseries_errors.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "sound/sound_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\ai_scenario_definitions.cpp"

enum
{
	NUMBER_OF_AI_SOUND_VOLUMES = 5
};

/* ---------- types */

struct ai_animation_reference_definition
{
	char animation_name[32];
	tag_reference animation_graph;
	unsigned long unused[3];
};

struct ai_script_reference_definition
{
	char script_name[32];
	unsigned long unused[2];
};

struct ai_recording_reference_definition
{
	char recording_name[32];
	unsigned long unused[2];
};

/* the name of a sound tells which dialogue variant speaks it */
struct dialogue_variant_entry
{
	char const *substring;
	char const *excluded_substring;
	short variant;
};

/* ---------- prototypes */

short choose_random_array_element(void *array, short element_size, short element_count, short weight_field_offset, unsigned long *used_bit_vector);
static char *format_participant_block_element(long tag_index, tag_block *block, long element_index, char *string);
static short ai_scenario_find_cluster_index(structure_bsp *structure_bsp, real_point3d const *position);
static bool test_point_set_attachment(cs_point_set *point_set, short structure_bsp_index, structure_bsp *structure_bsp);

/* ---------- tag definitions */

GLOBAL_TAG_ENUM(ai_sound_volume_enum, NUMBER_OF_AI_SOUND_VOLUMES)
{
	"silent",
	"medium",
	"loud",
	"shout",
	"quiet"
};

static TAG_REFERENCE_DEFINITION(actor_palette_reference, ACTOR_VARIANT_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(actor_palette_block, 64, sizeof(tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "reference^", &actor_palette_reference },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(character_palette_reference, CHARACTER_DEFINITION_TAG);

GLOBAL_TAG_BLOCK(character_palette_block, 64, sizeof(tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "reference^", &character_palette_reference },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(firing_positions_block, 512, sizeof(firing_position_definition), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("CONTROLS~", "Ctrl-N: Creates a new area and assigns it to the current selection of firing points."),
	{ _field_real_point3d, "position" },
	{ _field_short_block_index, "area^", &areas_block },
	FIELD_SKIP(10),
	FIELD_CUSTOM('cfpf'),
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(ai_animation_graph_reference, MODEL_ANIMATION_GRAPH_TAG);

GLOBAL_TAG_BLOCK(ai_animation_reference_block, 128, sizeof(ai_animation_reference_definition), NULL, NULL, NULL)
{
	{ _field_string, "animation name^" },
	{ _field_tag_reference, "animation graph#leave this blank to use the unit's normal animation graph", &ai_animation_graph_reference },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(ai_script_reference_block, 128, sizeof(ai_script_reference_definition), NULL, NULL, NULL)
{
	{ _field_string, "script name^" },
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(ai_recording_reference_block, 128, sizeof(ai_recording_reference_definition), NULL, NULL, NULL)
{
	{ _field_string, "recording name^" },
	FIELD_PAD(8),
	FIELD_TERMINATOR
};

TAG_FLAGS(ai_conversation_flags, NUMBER_OF_CONVERSATION_DEFINITION_FLAGS)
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

TAG_FLAGS(ai_conversation_participant_flags, NUMBER_OF_CONVERSATION_PARTICIPANT_DEFINITION_FLAGS)
{
	"optional#the conversation can continue even if nobody for this participant was found",
	"has alternate#if nobody for this participant can be found, we use a participant marked as 'is alternate' instead, e.g. someone from over the radio",
	"is alternate#this participant is only used if some participant in this conversation was marked as 'has alternate' could not be found"
};

TAG_FLAGS(ai_conversation_line_flags, NUMBER_OF_CONVERSATION_LINE_FLAGS)
{
	"addressee look at speaker",
	"everyone look at speaker",
	"everyone look at addressee",
	"wait after until told to advance",
	"wait until speaker nearby",
	"wait until everyone nearby"
};

TAG_ENUM(ai_conversation_participant_selection_type_enum, NUMBER_OF_CONVERSATION_SELECTION_TYPES)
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

TAG_ENUM(ai_conversation_line_addressee_enum, NUMBER_OF_CONVERSATION_ADDRESS_TYPES)
{
	"none",
	"player",
	"participant"
};

TAG_BLOCK(ai_conversation_participant_block, 8, sizeof(ai_conversation_participant), NULL, format_participant_block_element, NULL)
{
	FIELD_PAD(2),
	{ _field_word_flags, "flags", &ai_conversation_participant_flags },
	{ _field_enum, "selection type", &ai_conversation_participant_selection_type_enum },
	{ _field_enum, "actor type", &actor_type_enum },
	{ _field_short_block_index, "use this object#if a unit with this name exists, we try to pick them to start the conversation", &scenario_object_names_block },
	{ _field_short_block_index, "set new name#once we pick a unit, we name it this", &scenario_object_names_block },
	FIELD_PAD(12),
	FIELD_PAD(12),
	{ _field_string, "encounter name" },
	FIELD_PAD(4),
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

TAG_BLOCK(ai_conversation_line_block, 32, sizeof(ai_conversation_line), NULL, NULL, NULL)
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

GLOBAL_TAG_BLOCK(ai_conversation_block, 128, sizeof(ai_conversation), NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_word_flags, "flags", &ai_conversation_flags },
	FIELD_PAD(2),
	{ _field_real, "trigger distance:world units#distance the player must enter before the conversation can trigger" },
	{ _field_real, "run-to-player dist:world units#if the 'involves player' flag is set, when triggered the conversation's participant(s) will run to within this distance of the player" },
	FIELD_PAD(36),
	{ _field_block, "participants", &ai_conversation_participant_block },
	{ _field_block, "lines", &ai_conversation_line_block },
	FIELD_PAD(12),
	FIELD_TERMINATOR
};

/* ---------- globals */

static dialogue_variant_entry dialogue_variant_entries[] =
{
	{ "bisenti", NULL, 2 },
	{ "fitzgerald", NULL, 4 },
	{ "jenkins", NULL, 4 },
	{ "aussie", NULL, 5 },
	{ "mendoza", NULL, 6 },
	{ "sarge", "sarge2", 100 },
	{ "johnson", NULL, 100 },
	{ "sarge2", NULL, 101 },
	{ "lehto", NULL, 101 },
	{ NULL, NULL, NONE }
};

/* ---------- code */

void ai_scenario_postprocess(scenario *scenario, bool editing)
{
	short conversation_index;
	short squad_index;

	for (conversation_index = 0; conversation_index < scenario->ai_conversations.count; conversation_index++)
	{
		ai_conversation *conversation = TAG_BLOCK_GET_ELEMENT(&scenario->ai_conversations, conversation_index, ai_conversation);
		short participant_index;

		for (participant_index = 0; participant_index < conversation->participants.count; participant_index++)
		{
			ai_conversation_participant *participant = TAG_BLOCK_GET_ELEMENT(&conversation->participants, participant_index, ai_conversation_participant);
			char const *participant_name = "unnamed";
			bool warned = false;
			short variants[MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT];
			short variant_source_line_indices[MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT];
			dialogue_variant_entry *variant_source_substrings[MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT];
			bool variant_warned[MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT];
			short line_index;

			csmemset(variants, NONE, sizeof(variants));
			csmemset(variant_source_line_indices, NONE, sizeof(variant_source_line_indices));
			csmemset(variant_source_substrings, 0, sizeof(variant_source_substrings));
			csmemset(variant_warned, 0, sizeof(variant_warned));

			if (participant->preexisting_object_name_index >= 0 && participant->preexisting_object_name_index < scenario->object_names.count)
			{
				participant_name = TAG_BLOCK_GET_ELEMENT(&scenario->object_names, participant->preexisting_object_name_index, scenario_object_name)->name;
			}
			else if (participant->new_attach_object_name_index >= 0 && participant->new_attach_object_name_index < scenario->object_names.count)
			{
				participant_name = TAG_BLOCK_GET_ELEMENT(&scenario->object_names, participant->new_attach_object_name_index, scenario_object_name)->name;
			}

			participant->runtime_ai_index = NONE;
			ai_index_from_string(scenario, participant->ai_index_name, &participant->runtime_ai_index);

			for (line_index = 0; line_index < conversation->lines.count; line_index++)
			{
				ai_conversation_line *line = TAG_BLOCK_GET_ELEMENT(&conversation->lines, line_index, ai_conversation_line);

				if (line->participant_index == participant_index)
				{
					short variant_index;

					for (variant_index = 0; variant_index < MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT; variant_index++)
					{
						if (line->dialogue[variant_index].name[0] != '\0')
						{
							dialogue_variant_entry *matched_entry = NULL;
							short matched_variant = 0;
							dialogue_variant_entry *entry;

							for (entry = dialogue_variant_entries; entry->substring != NULL; entry++)
							{
								if (csstristr(line->dialogue[variant_index].name, entry->substring) &&
									(entry->excluded_substring == NULL || !csstristr(line->dialogue[variant_index].name, entry->excluded_substring)))
								{
									if (matched_entry != NULL && matched_variant != entry->variant)
									{
										error(_error_silent, "WARNING: %s: conversation line %d/%d: the sound '%s' matches multiple variants '%s' (%d) and '%s' (%d)",
											conversation->name, line_index, variant_index, line->dialogue[variant_index].name,
											matched_entry->substring, matched_variant, entry->substring, entry->variant);
									}
									else
									{
										matched_entry = entry;
										matched_variant = entry->variant;
									}
								}
							}

							if (matched_entry == NULL)
							{
								matched_variant = 0;
							}

							if (variants[variant_index] == NONE || variants[variant_index] == 0)
							{
								variants[variant_index] = matched_variant;
								variant_source_line_indices[variant_index] = line_index;
								variant_source_substrings[variant_index] = matched_entry;
							}
							else if (matched_variant != 0 && variants[variant_index] != matched_variant)
							{
								ai_conversation_line *source_line;

								match_assert(THIS_FILE, 653, variant_source_line_indices[variant_index] != NONE);
								match_assert(THIS_FILE, 654, variant_source_substrings[variant_index] != NULL);
								match_assert(THIS_FILE, 655, matched_entry != NULL);

								source_line = TAG_BLOCK_GET_ELEMENT(&conversation->lines, variant_source_line_indices[variant_index], ai_conversation_line);
								if (!warned)
								{
									error(_error_silent, "WARNING: %s: conversation participant %d (%s) matches multiple dialogue variants, this NEEDS TO BE FIXED, please",
										conversation->name, participant_index, participant_name);
								}
								if (!variant_warned[variant_index])
								{
									error(_error_silent, "  line %d permutation %d: sound '%s' matched variant '%s' (%d)",
										variant_source_line_indices[variant_index], variant_index, source_line->dialogue[variant_index].name,
										variant_source_substrings[variant_index]->substring, variants[variant_index]);
								}
								error(_error_silent, "  line %d permutation %d: sound '%s' matched variant '%s' (%d)",
									line_index, variant_index, line->dialogue[variant_index].name, matched_entry->substring, matched_variant);
								warned = true;
								variant_warned[variant_index] = true;
							}
						}
					}
				}
			}

			csmemcpy(participant->dialogue_variants, variants, sizeof(variants));
		}
	}

	if (!editing)
	{
		for (squad_index = 0; squad_index < scenario->ai_squads.count; squad_index++)
		{
			squad_definition *squad = TAG_BLOCK_GET_ELEMENT(&scenario->ai_squads, squad_index, squad_definition);

			if (squad->character_palette_index != NONE && (squad->character_palette_index < 0 || squad->character_palette_index >= scenario->ai_character_palette.count))
			{
				error(_error_silent, "WARNING: squad %s has an invalid actor type specified - %d outside [0, %d)", squad->name, squad->character_palette_index, scenario->ai_character_palette.count);
				squad->character_palette_index = NONE;
			}
		}
	}
}

static char *format_participant_block_element(long tag_index, tag_block *block, long element_index, char *string)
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

	_snprintf(string, 256, "%d: %s%s%s%s",
		element_index,
		preexisting_name ? preexisting_name : "",
		preexisting_name && new_name ? " / " : "",
		new_name ? new_name : "",
		preexisting_name || new_name ? "" : "unnamed");

	return string;
}

static short ai_scenario_find_cluster_index(structure_bsp *structure_bsp, real_point3d const *position)
{
	short cluster_index = NONE;
	real_point3d adjusted_position;
	long leaf_index;

	point_from_line3d(position, global_up3d, 0.1f, &adjusted_position);
	leaf_index = small_bsp3d_test_point(&TAG_BLOCK_GET_ELEMENT(&structure_bsp->collision_bsp, 0, collision_bsp)->bsp3d, 0, &adjusted_position);
	if (leaf_index != NONE)
	{
		cluster_index = TAG_BLOCK_GET_ELEMENT(&structure_bsp->leaves, leaf_index, structure_leaf)->cluster_index;
	}

	return cluster_index;
}

static bool test_point_set_attachment(cs_point_set *point_set, short structure_bsp_index, structure_bsp *structure_bsp)
{
	short count = 0;
	short point_index;

	for (point_index = 0; point_index < point_set->point_data.count; point_index++)
	{
		cs_point *point = TAG_BLOCK_GET_ELEMENT(&point_set->point_data, point_index, cs_point);

		if (ai_scenario_find_cluster_index(structure_bsp, &point->position) != NONE)
		{
			count++;
		}
	}

	return 2 * count > point_set->point_data.count;
}

void ai_scenario_attach_structure_bsp(scenario *scenario, short structure_bsp_index, structure_bsp *structure_bsp, bool editing)
{
	short zone_index;
	short squad_index;

	if (!editing)
	{
		if (scenario->cs_script_data.count > 0)
		{
			cs_script_data *script_data = TAG_BLOCK_GET_ELEMENT(&scenario->cs_script_data, 0, cs_script_data);
			short point_set_index;

			for (point_set_index = 0; point_set_index < script_data->point_sets.count; point_set_index++)
			{
				cs_point_set *point_set = cs_get_point_set(point_set_index);

				if (test_point_set_attachment(point_set, structure_bsp_index, structure_bsp))
				{
					point_set->structure_bsp_index = structure_bsp_index;
				}
			}
		}

		for (zone_index = 0; zone_index < scenario->ai_zones.count; zone_index++)
		{
			zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, zone_index, zone_definition);
			bool manual = TEST_BIT(zone->flags, _zone_manual_structure_bsp_index_bit);

			if ((manual && zone->runtime_structure_bsp_reference_index == structure_bsp_index) ||
				(!manual && zone_in_structure_bsp(zone_index, structure_bsp)))
			{
				short fp_index;

				zone->runtime_structure_bsp_reference_index = structure_bsp_index;
				for (fp_index = 0; fp_index < zone->firing_points.count; fp_index++)
				{
					firing_position_definition *fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, fp_index, firing_position_definition);

					fp->cluster_index = ai_scenario_find_cluster_index(structure_bsp, &fp->position);
					if (fp->area_index != NONE)
					{
						if (fp->area_index >= 0 && fp->area_index < zone->areas.count)
						{
							area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, fp->area_index, area_definition);

							if (fp->cluster_index != NONE)
							{
								BIT_VECTOR_SET_FLAG(area->cluster_occupancy_bitvector, fp->cluster_index, true);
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

		for (squad_index = 0; squad_index < scenario->ai_squads.count; squad_index++)
		{
			if (squad_starting_within_structure_bsp(squad_index, structure_bsp))
			{
				squad_definition *squad = TAG_BLOCK_GET_ELEMENT(&scenario->ai_squads, squad_index, squad_definition);
				short location_index;

				for (location_index = 0; location_index < squad->starting_locations.count; location_index++)
				{
					actor_starting_location_definition *location = TAG_BLOCK_GET_ELEMENT(&squad->starting_locations, location_index, actor_starting_location_definition);

					location->cluster_index = ai_scenario_find_cluster_index(structure_bsp, &location->position);
				}
			}
		}
	}
}

short choose_random_array_element(void *array, short element_size, short element_count, short weight_field_offset, unsigned long *used_bit_vector)
{
	short random_index = NONE;
	real total_weight = 0.0f;
	short index;
	real *weight;

	for (index = 0, weight = (real *)((byte *)array + weight_field_offset); index < element_count; index++, weight = (real *)((byte *)weight + element_size))
	{
		if (!BIT_VECTOR_TEST_FLAG(used_bit_vector, index))
		{
			total_weight += *weight;
		}
	}

	if (total_weight > 0.0f)
	{
		real random_weight = real_random() * total_weight;

		total_weight = 0.0f;
		for (index = 0, weight = (real *)((byte *)array + weight_field_offset); index < element_count; index++, weight = (real *)((byte *)weight + element_size))
		{
			if (!BIT_VECTOR_TEST_FLAG(used_bit_vector, index))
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

void structure_attach_sectors(void)
{
	scenario *scenario = global_scenario_get();
	pathfinding_data *pf_data = global_pathfinding_data_get();
	collision_bsp *bsp = global_collision_bsp_get();
	short zone_index;

	for (zone_index = 0; zone_index < scenario->ai_zones.count; zone_index++)
	{
		zone_definition *zone = TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, zone_index, zone_definition);

		if (zone->runtime_structure_bsp_reference_index == global_structure_bsp_index)
		{
			short fp_index;

			for (fp_index = 0; fp_index < zone->firing_points.count; fp_index++)
			{
				firing_position_definition *fp = TAG_BLOCK_GET_ELEMENT(&zone->firing_points, fp_index, firing_position_definition);

				fp->sector_index = sector_index_from_point(pf_data, bsp, &fp->position);
			}
		}
	}

	if (scenario->cs_script_data.count > 0)
	{
		cs_script_data *script_data = TAG_BLOCK_GET_ELEMENT(&scenario->cs_script_data, 0, cs_script_data);
		short point_set_index;

		for (point_set_index = 0; point_set_index < script_data->point_sets.count; point_set_index++)
		{
			cs_point_set *point_set = cs_get_point_set(point_set_index);

			if (point_set->structure_bsp_index == global_structure_bsp_index)
			{
				short point_index;

				for (point_index = 0; point_index < point_set->point_data.count; point_index++)
				{
					cs_point *point = TAG_BLOCK_GET_ELEMENT(&point_set->point_data, point_index, cs_point);

					point->sector_index = sector_index_from_point(pf_data, bsp, &point->position);
				}
			}
		}
	}
}
